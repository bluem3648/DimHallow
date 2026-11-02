"""Tileable ground textures: forest floor, field floor and four module floors.

Run with plain Python (numpy only):
    python build_ground.py              # every texture
    python build_ground.py Mud Gravel   # only some

Each texture is a 2 m tile at 2048 px (about 1 mm per pixel) and writes
Textures/T_Ground_<Name>_{BC,N,R,H}.png
  BC  base colour (sRGB)
  N   normal map, DirectX green like UE expects
  R   roughness (linear)
  H   height, normalised 0..1 (linear). The decal material uses it to break up its edge

The floor is built like a real one: a soil base, then single needles, blades, leaves, twigs,
stones and chips are stamped one by one. Each stamp sits on whatever is already there and
only shows where it ends up on top, so piles, overlaps and shadows between them come out of
the height map instead of being painted. Heights are in pixels, so slopes are physically sized.
"""

import os
import struct
import sys
import time
import zlib

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "Textures")
N = 2048                 # pixels per tile
PX_PER_CM = N / 200.0    # the tile is 2 m

_fy = np.fft.fftfreq(N)[:, None]
_fx = np.fft.fftfreq(N)[None, :]
MIN_CYCLES = 3.0         # no noise feature larger than a third of the tile (see noise)


# ---------------------------------------------------------------- tileable helpers

def noise(beta, seed, sx=1.0, sy=1.0, kmin=MIN_CYCLES):
    """Tileable 1/f^beta noise, zero mean and unit deviation. Larger beta = smoother.
    Waves longer than 1/kmin of the tile are removed: one big blob per tile repeats as a visible grid"""
    w = np.random.default_rng(seed).standard_normal((N, N))
    k = np.sqrt((_fx * sx) ** 2 + (_fy * sy) ** 2)
    k[0, 0] = 1
    f = np.fft.fft2(w) / k ** (beta / 2)
    f *= 1 - np.exp(-(k * N / kmin) ** 4)
    f[0, 0] = 0
    n = np.real(np.fft.ifft2(f))
    return ((n - n.mean()) / (n.std() + 1e-8)).astype(np.float32)


def blur(a, sigma):
    """Tileable gaussian blur, sigma in pixels"""
    g = np.exp(-2 * (np.pi * sigma) ** 2 * (_fx ** 2 + _fy ** 2))
    return np.real(np.fft.ifft2(np.fft.fft2(a) * g)).astype(np.float32)


def norm01(a):
    return (a - a.min()) / (a.max() - a.min() + 1e-8)


def sstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)


def lerp(a, b, t):
    return a + (b - a) * t


def mix_colors(a, b, t):
    """Per-pixel blend of two colours by a 2D mask"""
    return lerp(np.asarray(a, np.float32), np.asarray(b, np.float32), t[..., None])


def normal_map(h, strength):
    """DirectX normal from a height map whose rows go down the image"""
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5 * strength
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5 * strength
    n = np.dstack([-dx, -dy, np.ones_like(h)])
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    return n * 0.5 + 0.5


def write_png(path, img, srgb):
    """8-bit PNG. Colours are linear in this script and encoded to sRGB here when asked"""
    img = np.clip(img, 0, 1)
    if srgb:
        img = np.where(img <= 0.0031308, img * 12.92, 1.055 * np.power(img, 1 / 2.4) - 0.055)
    if img.ndim == 2:
        img = np.dstack([img] * 3)
    raw = np.round(img * 255).astype(np.uint8)
    h, w, _ = raw.shape
    rows = b"".join(b"\x00" + raw[y].tobytes() for y in range(h))

    def chunk(tag, body):
        return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(rows, 6)))
        f.write(chunk(b"IEND", b""))


# ---------------------------------------------------------------- stamping

class Canvas:
    """Height, colour and roughness of a floor being built up layer by layer"""

    def __init__(self, height, color, rough):
        self.h = np.ascontiguousarray(height, np.float32)
        self.col = np.ascontiguousarray(np.broadcast_to(color, (N, N, 3)), np.float32).copy()
        self.r = np.ascontiguousarray(np.broadcast_to(rough, (N, N)), np.float32).copy()

    def stamp(self, cx, cy, sprite, color, rough, sink=0.0):
        """Lay one element centred on (cx, cy). It rests on the surface under it, minus `sink` px"""
        sh, mask = sprite
        hh, ww = sh.shape
        ys = (np.arange(hh) + int(cy) - hh // 2) % N
        xs = (np.arange(ww) + int(cx) - ww // 2) % N
        ix = np.ix_(ys, xs)
        cur = self.h[ix]
        solid = mask > 0.5
        base = cur[solid].mean() if solid.any() else cur.mean()
        new = base - sink + sh
        a = mask * (new > cur)
        self.h[ix] = np.where(a > 0, cur + (new - cur) * np.clip(a * 1.5, 0, 1), cur)
        c = self.col[ix]
        self.col[ix] = c + (np.asarray(color, np.float32) - c) * a[..., None]
        r = self.r[ix]
        self.r[ix] = r + (rough - r) * a

    def overlay(self, mask, color, rough=None, height=0.0):
        """Blend a full-size layer (moss, dust, oil) over everything"""
        self.col = lerp(self.col, np.asarray(color, np.float32), mask[..., None])
        if rough is not None:
            self.r = lerp(self.r, rough, mask)
        self.h = self.h + height * mask


def _grid(radius, ang):
    r = int(np.ceil(radius)) + 2
    yy, xx = np.mgrid[-r:r + 1, -r:r + 1].astype(np.float32)
    c, s = np.cos(ang), np.sin(ang)
    return xx * c + yy * s, -xx * s + yy * c


def strand(length, width, ang, bend=0.0, taper=0.5):
    """Needle, grass blade, twig or sliver: a round strand thinning toward its tip"""
    u, v = _grid(length / 2 + width + abs(bend) * length, ang)
    t = u / (length / 2)
    vc = v - bend * length * 0.5 * (t * t - 1 / 3)
    w = width * (1 - taper * 0.5 * (t + 1))
    ends = sstep(1.0, 0.9, np.abs(t))
    d = np.abs(vc) / np.maximum(w, 0.3)
    h = np.sqrt(np.clip(1 - d * d, 0, 1)) * w * ends
    mask = np.clip(w - np.abs(vc) + 0.5, 0, 1) * ends
    return h, mask


def leaf(length, width, ang, curl, rng):
    """Dead leaf: pointed ellipse, edges curled up, a groove along the middle"""
    u, v = _grid(length / 2 + 2, ang)
    a = length / 2
    b = width / 2 * np.clip(1 - 0.35 * u / a, 0.2, 2)
    d = np.sqrt((u / a) ** 2 + (v / b) ** 2)
    edge = np.clip((1 - d) * a * 0.5 + 0.5, 0, 1)
    h = (0.15 * width * (1 - d) + curl * width * (v / (width / 2)) ** 2 - 0.6 * np.exp(-(v / 0.8) ** 2)) * (d < 1)
    holes = rng.random() < 0.3
    if holes:
        edge *= np.clip(np.sin(u * 0.7 + rng.uniform(0, 6)) * np.sin(v * 0.9) * 3 + 2.4, 0, 1)
    return np.maximum(h, 0.3) * (edge > 0), edge


def stone(radius, ang, rng, sides=0, elong=1.0, flat=0.5, bumps=0.15, plate=False):
    """Pebble (sides 0, rounded), angular piece (gravel) with flat facets, or flat-topped plate (wood chip)"""
    u, v = _grid(radius * max(elong, 1) * 1.3 + 2, ang)
    if plate:
        # flat-topped rectangle with a narrow bevel and slightly uneven ends, tilted a little
        L, W = radius * elong, radius * rng.uniform(0.35, 0.7)
        d = np.maximum(np.abs(u) / (L * (1 + 0.15 * np.sign(v) * rng.uniform(-1, 1))), np.abs(v) / W)
        h = W * flat * 2 * np.clip((1 - d) * 6, 0, 1) * (1 + 0.3 * u / L * rng.uniform(-1, 1))
        return h, np.clip((1 - d) * W + 0.5, 0, 1)
    u = u / elong
    if sides:
        # spread the faces all the way round, or the shape is open and fills its whole box
        th = rng.uniform(0, 2 * np.pi) + (np.arange(sides) + rng.uniform(-0.3, 0.3, sides)) * 2 * np.pi / sides
        rk = radius * rng.uniform(0.8, 1.15, sides)
        d = np.max([(u * np.cos(t) + v * np.sin(t)) / r for t, r in zip(th, rk)], axis=0)
        # half dome, half pyramid: flat faces with worn, rounded edges
        h = radius * flat * (0.5 * np.clip(1 - d, 0, 1) ** 0.6 + 0.5 * np.sqrt(np.clip(1 - d * d, 0, 1)))
    else:
        phi = np.arctan2(v, u)
        rr = radius * (1 + bumps * (np.sin(2 * phi + rng.uniform(0, 6)) * rng.uniform(0.3, 1)
                                    + 0.5 * np.sin(3 * phi + rng.uniform(0, 6))))
        d = np.hypot(u, v) / rr
        h = radius * flat * np.sqrt(np.clip(1 - d * d, 0, 1))
    mask = np.clip((1 - d) * radius + 0.5, 0, 1)
    return h, mask


def cone(length, ang):
    """Spruce cone: a long dome covered in overlapping scales"""
    u, v = _grid(length / 2 + 2, ang)
    a, b = length / 2, length * 0.19
    d = np.sqrt((u / a) ** 2 + (v / b) ** 2)
    scales = 0.5 + 0.5 * np.sin(u * 0.55 + np.abs(v) * 0.9)
    h = b * np.sqrt(np.clip(1 - d * d, 0, 1)) * (0.8 + 0.25 * scales)
    return h, np.clip((1 - d) * b + 0.5, 0, 1)


def shade(rng, *colors, spread=0.2):
    """Pick one of the colours and vary its brightness a little"""
    c = np.asarray(colors[rng.integers(len(colors))], np.float32)
    return c * rng.uniform(1 - spread, 1 + spread)


def scatter(cv, rng, count, make, colors, rough, density=None, sink=0.0, spread=0.2):
    """Stamp `count` elements at random spots. `density` (0..1 map) thins them out"""
    for _ in range(count):
        x, y = rng.uniform(0, N, 2)
        if density is not None and density[int(y), int(x)] < rng.random():
            continue
        s = make(rng)
        k = sink(rng) if callable(sink) else sink
        cv.stamp(x, y, s, shade(rng, *colors, spread=spread), rough if np.isscalar(rough) else rng.uniform(*rough), k)


def soil(seed, dark, light, bumps):
    """Base soil: colour and height from two noise scales"""
    n = 0.65 * noise(2.3, seed) + 0.35 * noise(1.3, seed + 1)
    return Canvas(bumps * n + 0.4 * bumps * noise(0.8, seed + 2), mix_colors(dark, light, norm01(n)), 0.88)


# ---------------------------------------------------------------- floors

def forest():
    """Spruce forest floor: dark humus, rust and grey needle litter, moss, twigs, cones"""
    rng = np.random.default_rng(100)
    cv = soil(101, (0.025, 0.019, 0.014), (0.07, 0.05, 0.035), 4)

    moss = sstep(0.6, 1.7, noise(2.5, 102))
    fuzz = norm01(noise(0.5, 103))
    cv.overlay(moss * 0.95, (0.035, 0.055, 0.016), 0.95, 0)
    cv.col *= (1 + (moss * (fuzz - 0.5) * 0.8))[..., None]
    cv.h += moss * (5 + 4 * fuzz)

    bare = 1 - 0.85 * moss
    needle_colors = [(0.24, 0.11, 0.045), (0.17, 0.085, 0.04), (0.12, 0.085, 0.06), (0.06, 0.04, 0.028)]
    needle = lambda r: strand(r.uniform(13, 24), r.uniform(0.75, 1.05), r.uniform(0, np.pi), r.uniform(-0.1, 0.1))
    leaves = lambda r: leaf(r.uniform(28, 48), r.uniform(18, 30), r.uniform(0, 2 * np.pi), r.uniform(0.05, 0.25), r)

    scatter(cv, rng, 45000, needle, needle_colors[2:], 0.85, bare)
    scatter(cv, rng, 140, leaves, [(0.16, 0.09, 0.03), (0.09, 0.05, 0.025), (0.2, 0.14, 0.05)], 0.75, bare)
    scatter(cv, rng, 45000, needle, needle_colors, 0.8, bare)

    for _ in range(40):
        x, y = rng.uniform(0, N, 2)
        L, ang = rng.uniform(140, 420), rng.uniform(0, np.pi)
        col = shade(rng, (0.1, 0.075, 0.055), (0.16, 0.13, 0.1))
        cv.stamp(x, y, strand(L, rng.uniform(2.5, 5), ang, rng.uniform(-0.12, 0.12), 0.4), col, 0.8)
        for _ in range(rng.integers(1, 5)):
            t = rng.uniform(-0.4, 0.4) * L
            sa = ang + rng.choice([-1, 1]) * rng.uniform(0.4, 0.9)
            sl = rng.uniform(40, 110)
            bx = x + np.cos(ang) * t + np.cos(sa) * sl / 2
            by = y + np.sin(ang) * t + np.sin(sa) * sl / 2
            cv.stamp(bx, by, strand(sl, rng.uniform(1.2, 2.2), sa, rng.uniform(-0.2, 0.2), 0.6), col * 0.9, 0.8)

    scatter(cv, rng, 25000, needle, needle_colors, 0.8, bare)
    scatter(cv, rng, 7, lambda r: cone(r.uniform(80, 115), r.uniform(0, np.pi)), [(0.17, 0.085, 0.035), (0.11, 0.06, 0.03)], 0.7)
    scatter(cv, rng, 30, lambda r: stone(r.uniform(6, 20), r.uniform(0, np.pi), r), [(0.13, 0.13, 0.12), (0.2, 0.19, 0.17)], 0.6,
            sink=lambda r: r.uniform(2, 8))

    wet = sstep(0.9, 2.2, noise(2.7, 104))
    cv.col *= (1 - 0.35 * wet)[..., None]
    cv.r = lerp(cv.r, cv.r * 0.55, wet)
    return cv, dict(normal=1.0, ao=0.7, flatten=0.8)


def field():
    """Dry field: pale cracked soil, flattened dead grass with stubble tufts, grit and pebbles"""
    rng = np.random.default_rng(200)
    cv = soil(201, (0.11, 0.09, 0.065), (0.24, 0.2, 0.15), 3)

    cracks = sstep(0.07, 0.0, np.abs(noise(2.3, 202))) * sstep(-0.3, 0.8, noise(2.5, 203))
    cv.h -= cracks * 5
    cv.col *= (1 - 0.6 * cracks)[..., None]
    grit = sstep(2.0, 2.8, noise(0.2, 204))
    cv.overlay(grit * 0.6, (0.32, 0.3, 0.27), None, 1.5)

    flow = noise(3.2, 205) * 1.6
    tuft = sstep(-0.4, 1.2, noise(2.4, 206))
    straw = [(0.36, 0.28, 0.13), (0.48, 0.4, 0.24), (0.25, 0.21, 0.15), (0.2, 0.19, 0.08)]

    for _ in range(16000):
        x, y = rng.uniform(0, N, 2)
        if (0.25 + 0.75 * tuft[int(y), int(x)]) < rng.random():
            continue
        ang = flow[int(y), int(x)] + rng.normal(0, 0.35)
        s = strand(rng.uniform(80, 260), rng.uniform(1.2, 2.4), ang, rng.uniform(-0.15, 0.15), 0.6)
        cv.stamp(x, y, s, shade(rng, *straw), 0.85)

    # stubble tufts: a few short blades fanning out from one side, roughly with the flow
    for _ in range(220):
        cx, cy = rng.uniform(0, N, 2)
        base = flow[int(cy), int(cx)]
        for _ in range(rng.integers(8, 22)):
            a = base + rng.normal(0, 0.7)
            L = rng.uniform(25, 90)
            off = rng.uniform(0, 12, 2)
            cv.stamp(cx + off[0] + np.cos(a) * L * 0.5, cy + off[1] + np.sin(a) * L * 0.5,
                     strand(L, rng.uniform(1.0, 1.8), a, rng.uniform(-0.15, 0.15), 0.5), shade(rng, *straw) * 0.8, 0.85)

    scatter(cv, rng, 70, lambda r: stone(r.uniform(5, 16), r.uniform(0, np.pi), r), [(0.3, 0.29, 0.27), (0.4, 0.38, 0.34)], 0.7,
            sink=lambda r: r.uniform(1, 5))
    scatter(cv, rng, 10, lambda r: strand(r.uniform(100, 250), r.uniform(2, 3.5), r.uniform(0, np.pi), r.uniform(-0.1, 0.1), 0.4),
            [(0.2, 0.16, 0.12)], 0.85)
    return cv, dict(normal=1.0, ao=0.6, flatten=0.8)


def dirt():
    """Packed dirt path: smooth trodden soil with embedded grit and stones, a few blown-in needles"""
    rng = np.random.default_rng(300)
    cv = soil(301, (0.12, 0.08, 0.055), (0.21, 0.15, 0.1), 3)
    cv.h = blur(cv.h, 6) + 0.8 * noise(0.6, 302)
    cracks = sstep(0.04, 0.0, np.abs(noise(2.4, 303))) * sstep(0.3, 1.2, noise(2.4, 304))
    cv.h -= cracks * 3
    cv.col *= (1 - 0.4 * cracks)[..., None]

    grit = lambda r: stone(r.uniform(2, 6), r.uniform(0, np.pi), r, sides=r.integers(0, 7) if r.random() < 0.5 else 0)
    scatter(cv, rng, 5000, grit, [(0.16, 0.13, 0.1), (0.21, 0.18, 0.15), (0.1, 0.08, 0.06)], 0.75, sink=lambda r: r.uniform(1, 3))
    scatter(cv, rng, 70, lambda r: stone(r.uniform(8, 26), r.uniform(0, np.pi), r, sides=5 if r.random() < 0.4 else 0),
            [(0.17, 0.16, 0.14), (0.23, 0.21, 0.18)], 0.7, sink=lambda r: r.uniform(4, 10))
    scatter(cv, rng, 700, lambda r: strand(r.uniform(13, 24), r.uniform(0.75, 1.0), r.uniform(0, np.pi), r.uniform(-0.1, 0.1)),
            [(0.17, 0.085, 0.04), (0.12, 0.085, 0.06)], 0.85)
    scatter(cv, rng, 180, lambda r: strand(r.uniform(60, 180), r.uniform(1.2, 2), r.uniform(0, np.pi), r.uniform(-0.15, 0.15), 0.6),
            [(0.36, 0.28, 0.13), (0.25, 0.21, 0.15)], 0.85)
    scatter(cv, rng, 12, lambda r: leaf(r.uniform(28, 45), r.uniform(18, 28), r.uniform(0, 2 * np.pi), 0.2, r),
            [(0.14, 0.08, 0.03)], 0.75)
    cv.r = np.clip(cv.r - 0.06, 0, 1)
    return cv, dict(normal=1.0, ao=0.5)


def mud():
    """Mud: smeared wet soil, boot prints, puddles that fill the low spots"""
    rng = np.random.default_rng(400)
    cv = soil(401, (0.04, 0.03, 0.02), (0.09, 0.065, 0.045), 6)
    cv.h += 6 * noise(2.6, 402, sx=3.0) + 2 * noise(1.2, 403)

    for _ in range(9):
        x, y = rng.uniform(0, N, 2)
        ang = rng.uniform(0, 2 * np.pi)
        u, v = _grid(160, ang)
        sole = np.sqrt((u / 135) ** 2 + (v / (48 - 10 * (u < -40))) ** 2)
        tread = 0.5 + 0.5 * np.sign(np.sin(u * 0.35))
        print_h = -(8 + 2 * tread) * sstep(1.05, 0.85, sole) + 3 * np.exp(-((sole - 1.1) / 0.12) ** 2)
        hh, ww = print_h.shape
        ys = (np.arange(hh) + int(y) - hh // 2) % N
        xs = (np.arange(ww) + int(x) - ww // 2) % N
        cv.h[np.ix_(ys, xs)] += print_h

    scatter(cv, rng, 150, lambda r: strand(r.uniform(60, 200), r.uniform(1.2, 2), r.uniform(0, np.pi), r.uniform(-0.15, 0.15), 0.6),
            [(0.22, 0.17, 0.08), (0.15, 0.12, 0.08)], 0.6, sink=lambda r: r.uniform(0.5, 2))
    scatter(cv, rng, 40, lambda r: stone(r.uniform(5, 18), r.uniform(0, np.pi), r), [(0.12, 0.11, 0.1), (0.18, 0.17, 0.15)], 0.45,
            sink=lambda r: r.uniform(3, 9))

    level = np.percentile(cv.h, 22)
    water = sstep(level + 0.5, level - 1.0, cv.h)
    shore = sstep(level + 8, level, cv.h)
    cv.col *= (1 - 0.45 * shore)[..., None]
    cv.r = lerp(np.clip(cv.r - 0.35, 0.3, 1), 0.18, shore)
    cv.overlay(water, (0.012, 0.011, 0.01), 0.03)
    cv.h = np.maximum(cv.h, level)
    return cv, dict(normal=1.0, ao=0.5, flatten=0.25)


def gravel():
    """Crushed gravel with dust between the stones, oil stains and a few rust flakes"""
    rng = np.random.default_rng(500)
    cv = soil(501, (0.12, 0.115, 0.1), (0.2, 0.19, 0.17), 2)
    greys = [(0.14, 0.135, 0.12), (0.2, 0.19, 0.17), (0.08, 0.075, 0.07), (0.18, 0.155, 0.12), (0.25, 0.235, 0.21)]
    piece = lambda r: stone(r.uniform(8, 26), r.uniform(0, np.pi), r, sides=r.integers(5, 9), elong=r.uniform(1, 1.6), flat=0.55)
    scatter(cv, rng, 9000, piece, greys, (0.6, 0.8), spread=0.25)
    scatter(cv, rng, 3000, lambda r: stone(r.uniform(3, 8), r.uniform(0, np.pi), r, sides=r.integers(4, 8)), greys, 0.75)

    dust = sstep(0.4, 1.8, noise(2.3, 502)) * 0.5
    low = sstep(np.percentile(cv.h, 60), np.percentile(cv.h, 20), cv.h)
    cv.overlay(dust * low, (0.2, 0.18, 0.15), 0.85)

    oil = np.clip(sstep(0.9, 2.0, noise(2.5, 503)) + sstep(1.6, 2.4, noise(2.0, 504)), 0, 1)
    cv.col *= (1 - 0.85 * oil)[..., None]
    cv.col += (oil * 0.006)[..., None] * np.array([1.0, 0.8, 0.5], np.float32)
    cv.r = lerp(cv.r, 0.12, oil * 0.9)

    scatter(cv, rng, 50, lambda r: stone(r.uniform(4, 12), r.uniform(0, np.pi), r, sides=4, elong=r.uniform(1, 2.5), flat=0.15),
            [(0.15, 0.075, 0.04), (0.1, 0.055, 0.035)], 0.7)
    return cv, dict(normal=1.0, ao=0.75, flatten=0.25)


def sawdust():
    """Logging yard: dirt under drifts of sawdust, wood chips, slivers and bark bits"""
    rng = np.random.default_rng(600)
    cv = soil(601, (0.07, 0.05, 0.035), (0.14, 0.1, 0.07), 3)

    drift = sstep(-0.3, 0.9, noise(2.3, 602))
    grain = norm01(noise(0.15, 603))
    cv.h += drift * (8 * norm01(noise(1.8, 604)) + 3 * grain)
    cv.overlay(drift * 0.95, (0.0, 0.0, 0.0), 0.9)
    cv.col += (drift[..., None] * np.array([0.42, 0.31, 0.17], np.float32) * (0.75 + 0.5 * grain)[..., None])

    fresh = [(0.5, 0.38, 0.22), (0.42, 0.31, 0.17), (0.3, 0.27, 0.22), (0.24, 0.2, 0.15)]
    # chips are 1-5 cm long. They lie thicker where there is no sawdust drift
    chip = lambda r: stone(r.uniform(4, 11), r.uniform(0, np.pi), r, sides=4, elong=r.uniform(1.5, 3.5), flat=0.3, plate=True)
    sparse = 0.2 + 0.8 * (1 - drift)
    scatter(cv, rng, 5000, chip, fresh[:2] * 3 + fresh[2:], 0.8, sparse, spread=0.15)
    scatter(cv, rng, 700, chip, [(0.09, 0.06, 0.04), (0.13, 0.09, 0.06)], 0.85, sparse)
    scatter(cv, rng, 500, lambda r: strand(r.uniform(30, 90), r.uniform(1.2, 2.5), r.uniform(0, np.pi), r.uniform(-0.1, 0.1), 0.6),
            fresh[:2], 0.8, sparse)

    dust = drift * sstep(0.55, 0.85, grain) * 0.5
    cv.overlay(dust, (0.45, 0.34, 0.19), 0.9, 0.5)
    return cv, dict(normal=1.0, ao=0.6, flatten=0.4)


FLOORS = {"Forest": forest, "Field": field, "Dirt": dirt, "Mud": mud, "Gravel": gravel, "Sawdust": sawdust}


def finish(name, cv, normal=1.0, ao=0.6, flatten=0.6):
    """Bake cavity darkening and write the four maps.
    flatten evens out brightness at the scale of the whole tile, so the tile does not show as a grid
    once repeated. Large-scale variation comes from the material instead"""
    lum = cv.col.mean(-1) + 1e-4
    cv.col *= (1 + flatten * (blur(lum, N / 12) ** -1 * lum.mean() - 1))[..., None]
    h = cv.h - cv.h.mean()
    h -= flatten * blur(h, N / 12)
    cavity = np.clip(blur(h, 10) - h, 0, None)
    occl = 1 - ao * np.clip(cavity / (h.std() + 1e-3), 0, 1)
    col = cv.col * occl[..., None] * (1 + 0.1 * noise(2.6, 999))[..., None]
    lo, hi = np.percentile(h, 0.5), np.percentile(h, 99.5)

    os.makedirs(OUT, exist_ok=True)
    base = os.path.join(OUT, "T_Ground_" + name)
    write_png(base + "_BC.png", col, True)
    write_png(base + "_N.png", normal_map(h, normal), False)
    write_png(base + "_R.png", cv.r, False)
    write_png(base + "_H.png", (h - lo) / (hi - lo), False)


def main(names):
    for name in names or FLOORS:
        t = time.time()
        cv, opts = FLOORS[name]()
        finish(name, cv, **opts)
        print("%s done in %.0fs" % (name, time.time() - t))


if __name__ == "__main__":
    main(sys.argv[1:])
