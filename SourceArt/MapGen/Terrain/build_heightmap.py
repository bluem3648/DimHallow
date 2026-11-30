"""Heightmap for the Lv_MapGen_Main Landscape.

Run with plain Python (numpy only):  python build_heightmap.py
Writes HM_MapGen_Main.png next to this script (1009x1009, 16-bit grayscale)
and HM_MapGen_Main_preview.png (8-bit, contrast stretched, slots marked).

Landscape import settings (Landscape mode > Import from File):
  Section size 63x63 quads, 1 section per component, 16x16 components = 1009x1009
  Location (-50400, -50400, 0), Scale (100, 100, 100)
  At Z scale 100 one height unit is 1/128 m and 32768 is Z = 0.

Rules (docs/MAP_GENERATION.md):
  - every anchor slot stays flat at Z = 0, plus a margin, then ramps into the hills
  - the outer 40 m field band (|x| or |y| > 460 m) is flat at Z = 0
  - gentle hills, height 0..MAX_H. Nothing goes below 0, so the old ground plane
    can sit just under Z = 0 outside the Landscape as a skirt
"""

import os
import struct
import zlib

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "HM_MapGen_Main.png")
OUT_PREVIEW = os.path.join(HERE, "HM_MapGen_Main_preview.png")

N = 1009            # vertices per side, 1 m apart
HALF = (N - 1) / 2  # 504 m from the centre to the edge
SEED = 7
MAX_H = 18.0        # m, tallest hill
DETAIL_H = 1.5      # m, small bumps on top of the hills
FLAT_MARGIN = 6.0   # m of flat ground around each slot square
RAMP = 45.0         # m over which the ground rises from a slot to full hills
FIELD_IN = 420.0    # m, hills start fading out here ...
FIELD_OUT = 460.0   # m, ... and are gone here (inner edge of the field band)

# (x, y, half size) in metres, UE axes. Matches the anchor slots in Lv_MapGen_Main.
# Six were added on 2026-11-26 (slots 12-17, marked below) to make room for three shelters and the
# five modules that came in with feat/map-modules. Neighbouring slots keep at least ~60 m between
# their edges, which leaves the 5-10 m of forest the modules are supposed to blend into
SLOTS = [
    (-280, 260, 30), (300, -270, 30), (-250, -330, 30),                                     # L (12)
    (0, 0, 20), (-300, -200, 20), (270, 220, 20), (50, -340, 20), (-50, 330, 20),
    (-370, -90, 20), (-170, 90, 20), (180, -300, 20), (150, 340, 20),                       # M (13-16)
    (-360, 30, 10), (360, -20, 10), (140, 120, 10), (-140, -90, 10), (160, -140, 10),
    (-80, 180, 10),                                                                         # S (17)
]
# keep the area in front of the player starts (0, -440) flat as well
EXTRA_FLAT = [(0, -440, 12)]


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def value_noise(shape, cells, rng):
    """Smooth value noise with `cells` lattice cells across the map, range 0..1"""
    lattice = rng.random((cells + 2, cells + 2))
    u = np.linspace(0, cells, shape[0])
    i = np.floor(u).astype(int)
    f = u - i
    f = f * f * (3 - 2 * f)
    a = lattice[i][:, i]
    b = lattice[i][:, i + 1]
    c = lattice[i + 1][:, i]
    d = lattice[i + 1][:, i + 1]
    fx = f[None, :]
    fy = f[:, None]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def fbm(shape, rng, base_cells=4, octaves=5):
    total = np.zeros(shape)
    amp, norm = 1.0, 0.0
    for o in range(octaves):
        total += amp * value_noise(shape, base_cells * 2 ** o, rng)
        norm += amp
        amp *= 0.45
    return total / norm


def build():
    rng = np.random.default_rng(SEED)
    # row index = UE Y, column index = UE X (Landscape import reads rows along +Y)
    coords = np.linspace(-HALF, HALF, N)
    X = coords[None, :]
    Y = coords[:, None]

    # rolling hills: stretch the fbm so the middle values become slopes and the tops round off
    n = fbm((N, N), rng)
    n = (n - n.min()) / (n.max() - n.min())
    hills = smoothstep(0.1, 0.95, n) * (MAX_H - DETAIL_H)

    # small bumps so no open area is dead flat
    hills += fbm((N, N), rng, base_cells=24, octaves=3) * DETAIL_H

    # 0 at slots / field band, 1 in open forest
    mask = np.ones((N, N))
    for sx, sy, hs in SLOTS + EXTRA_FLAT:
        # distance from the slot square (0 inside it)
        dx = np.maximum(np.abs(X - sx) - hs, 0.0)
        dy = np.maximum(np.abs(Y - sy) - hs, 0.0)
        dist = np.sqrt(dx * dx + dy * dy)
        mask = np.minimum(mask, smoothstep(FLAT_MARGIN, FLAT_MARGIN + RAMP, dist))

    # rounded square, so the fade has no diagonal crease at the corners
    edge = (np.abs(X) ** 8 + np.abs(Y) ** 8) ** (1 / 8)
    mask = np.minimum(mask, 1.0 - smoothstep(FIELD_IN, FIELD_OUT, edge))

    return hills * mask


def write_png(path, img, bit_depth):
    h, w = img.shape
    if bit_depth == 16:
        raw = img.astype(">u2").tobytes()
        row = w * 2
    else:
        raw = img.astype(np.uint8).tobytes()
        row = w
    data = b"".join(b"\x00" + raw[y * row:(y + 1) * row] for y in range(h))

    def chunk(tag, body):
        return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, bit_depth, 0, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(data, 9)))
        f.write(chunk(b"IEND", b""))


def main():
    h = build()
    write_png(OUT, np.round(32768 + h * 128).astype(np.uint16), 16)

    preview = (h / MAX_H * 255).clip(0, 255)
    for sx, sy, hs in SLOTS:
        x0, x1 = int(sx - hs + HALF), int(sx + hs + HALF)
        y0, y1 = int(sy - hs + HALF), int(sy + hs + HALF)
        preview[y0, x0:x1] = preview[y1, x0:x1] = 255
        preview[y0:y1, x0] = preview[y0:y1, x1] = 255
    # flip so +Y is up like the top view in the editor
    write_png(OUT_PREVIEW, preview[::-1], 8)

    gy, gx = np.gradient(h)
    slope = np.degrees(np.arctan(np.hypot(gx, gy)))
    print("height %.1f..%.1f m, mean %.1f m, max slope %.1f deg, 95%% slope %.1f deg"
          % (h.min(), h.max(), h.mean(), slope.max(), np.percentile(slope, 95)))


if __name__ == "__main__":
    main()
