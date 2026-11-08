"""Shared prop material library: tileable surfaces reused by every module prop (tractor, graves, bales, ...).

Run with plain Python (numpy only), reusing the helpers of ../Ground/build_ground.py:
    python build_matlib.py                  # every surface
    python build_matlib.py Paint Rubber     # only some

Each texture is a 1 m tile at 2048 px (1 px = about 0.5 mm) and writes
Library/T_Lib_<Name>_{BC,N,R}.png
  BC  base colour (sRGB) with the cavity shading baked in
  N   normal map, DirectX green like UE expects
  R   roughness (linear)
In UE they become MI_Lib_<Name> instances of M_MapGen_Horror with Tiling 1 (UV 1 = 1 m).
Image X is the mesh U, which the Blender builder lays along the longest side of a part (along a plank, along
a bale strand, round a tyre), so anything with a grain runs along X here.

Surfaces
    Paint      enamel over steel, near white so the instance Tint picks the colour; chipped to rust, scratched
    Rust       heavy flaking rust, pitted, orange to near black
    Galv       galvanised sheet: dull zinc with spangle, white bloom and rust spots (troughs, buckets, bins)
    Rubber     worn black rubber, fine scuffs, grey dust settled in the low spots
    Straw      hay/straw strands along X, gold to grey, darker rotting patches
    Stone      weathered limestone for graves: fine grain, pits, black soiling, grey and orange lichen
    Iron       black-painted cast iron, paint gone matt and flaking to rust (railings, bell frame, stove)
    Wood       weathered bare boards, silver grey with brown grooves (pews, wagon bed, fence rails)
"""

import os
import sys
import time

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "Ground"))
sys.path.insert(0, os.path.join(HERE, "..", "Walls"))
from build_ground import (N, noise, blur, norm01, sstep, lerp, mix_colors, normal_map, write_png, Canvas,  # noqa: E402
                          strand, shade)
import build_walls as W  # noqa: E402

OUT = os.path.join(HERE, "Library")
XX = np.broadcast_to(np.arange(N, dtype=np.float32)[None, :], (N, N))
YY = np.broadcast_to(np.arange(N, dtype=np.float32)[:, None], (N, N))


def _sm(k, beta, sigma, **kw):
    """Smooth unit-deviation noise (blurred so masks have clean edges)"""
    f = blur(noise(beta, k, **kw), sigma)
    return (f - f.mean()) / (f.std() + 1e-6)


def _spots(rng, count, rmin, rmax):
    """Tileable soft round spots: returns a 0..1 field"""
    out = np.zeros((N, N), np.float32)
    for _ in range(count):
        cx, cy = rng.uniform(0, N, 2)
        r = rng.uniform(rmin, rmax)
        dx = (XX - cx + N / 2) % N - N / 2
        dy = (YY - cy + N / 2) % N - N / 2
        out = np.maximum(out, sstep(r, r * 0.4, np.sqrt(dx * dx + dy * dy)))
    return out


def _scratches(rng, count, seed, length=(80, 420), width=(0.8, 2.0)):
    """Thin straight scratches at random angles (tileable by wrapping)"""
    out = np.zeros((N, N), np.float32)
    for _ in range(count):
        cx, cy = rng.uniform(0, N, 2)
        a = rng.uniform(0, np.pi)
        L, w = rng.uniform(*length), rng.uniform(*width)
        dx = (XX - cx + N / 2) % N - N / 2
        dy = (YY - cy + N / 2) % N - N / 2
        along = dx * np.cos(a) + dy * np.sin(a)
        across = -dx * np.sin(a) + dy * np.cos(a)
        out = np.maximum(out, sstep(w, 0, np.abs(across)) * sstep(L / 2, L / 2 - 30, np.abs(along)))
    return out * sstep(-0.6, 0.4, noise(1.4, seed, sx=1.0))


def _rust_layer(seed, dark=(0.06, 0.03, 0.018), mid=(0.22, 0.085, 0.03), light=(0.42, 0.19, 0.07)):
    """Rust colour, roughness and a flaky height: patches of loose scale with pits"""
    t = norm01(0.7 * noise(2.0, seed) + 0.3 * noise(1.2, seed + 1))
    col = mix_colors(dark, mid, sstep(0.1, 0.55, t))
    col = lerp(col, np.asarray(light, np.float32), sstep(0.55, 0.95, t)[..., None])
    scale = sstep(0.2, 0.9, _sm(seed + 2, 2.2, 2))
    pits = sstep(1.6, 2.4, noise(0.9, seed + 3))
    h = 1.5 * noise(1.8, seed + 4) + 3.0 * scale + 1.0 * noise(2.6, seed + 5) - 4.0 * pits
    col = lerp(col, np.asarray(dark, np.float32) * 0.7, pits[..., None])
    r = 0.78 + 0.15 * norm01(noise(1.5, seed + 6))
    return col, h, r


# ---------------------------------------------------------------- surfaces

def paint():
    """Enamel over steel. Base near white so the material Tint sets the colour. Paint is chalky and mottled,
    chipped (chips show dark primer then rust), scratched, with rust blooming under the paint at the chips."""
    seed = 3100
    rng = np.random.default_rng(seed)
    base = 0.62 + 0.10 * norm01(_sm(seed, 2.4, 6)) + 0.04 * noise(1.0, seed + 1)
    col = np.dstack([base, base * 0.985, base * 0.96])
    h = 0.3 * noise(1.2, seed + 2) + 0.6 * _sm(seed + 3, 2.6, 8)     # orange peel and waviness
    cv = Canvas(h, col, 0.55)
    cv.r = 0.48 + 0.18 * norm01(_sm(seed + 4, 2.0, 4))
    # chips: clustered (big field) with ragged edges (fine noise)
    field = 0.75 * _sm(seed + 5, 2.6, 10) + 0.35 * noise(1.6, seed + 6)
    chip = sstep(1.15, 1.25, field)
    halo = sstep(0.75, 1.15, field) * (1 - chip)                    # rust bloom lifting the paint round a chip
    rc, rh, rr = _rust_layer(seed + 10)
    primer = np.array([0.10, 0.09, 0.085], np.float32)
    inner = sstep(1.35, 1.6, field)                                 # deep chips go through the primer to rust
    under = lerp(np.broadcast_to(primer, (N, N, 3)), rc, inner[..., None])
    cv.col = lerp(cv.col, under, chip[..., None])
    cv.r = lerp(cv.r, lerp(0.7, rr, inner), chip)
    cv.h = cv.h - chip * 3.5 + inner * 0.5 * rh
    cv.col = lerp(cv.col, cv.col * np.array([0.78, 0.66, 0.55], np.float32), (halo * 0.7)[..., None])
    cv.h += halo * 0.8
    sc = _scratches(rng, 70, seed + 20)
    cv.col = lerp(cv.col, np.array([0.12, 0.11, 0.1], np.float32), (sc * 0.8)[..., None])
    cv.h -= sc * 1.2
    # grime in a soft mottle (the material adds the height-based grime on top)
    g = sstep(0.4, 1.6, _sm(seed + 30, 2.2, 12)) * 0.35
    cv.overlay(g, (0.16, 0.13, 0.10), 0.8)
    return cv, dict(normal=1.2, ao=0.5, flatten=0.4)


def rust():
    """Heavy flaking rust over steel: layered scale, blisters, pits, a few darker wet runs"""
    seed = 3200
    col, h, r = _rust_layer(seed)
    blist = sstep(1.0, 1.6, _sm(seed + 20, 2.4, 3))
    h += blist * 3
    col = lerp(col, col * 1.25, (blist * 0.5)[..., None])
    cv = Canvas(h, col, 0.85)
    cv.r = r
    runs = sstep(0.6, 1.6, noise(2.2, seed + 30, sx=0.05, sy=1.0)) * 0.5
    cv.overlay(runs, (0.05, 0.025, 0.015), 0.7)
    return cv, dict(normal=1.4, ao=0.65, flatten=0.35)


def galv():
    """Galvanised steel sheet: dull zinc with crystal spangle, white zinc bloom, rust spots and dents"""
    seed = 3300
    rng = np.random.default_rng(seed)
    sp = norm01(blur(noise(0.4, seed), 2.5))                    # spangle cells
    base = 0.30 + 0.08 * norm01(_sm(seed + 1, 2.2, 8)) + 0.04 * sp
    col = np.dstack([base * 0.98, base, base * 0.98])
    h = 0.8 * _sm(seed + 2, 2.8, 20) + 0.15 * sp
    cv = Canvas(h, col, 0.5)
    cv.r = 0.45 + 0.15 * sp + 0.1 * norm01(_sm(seed + 3, 2.0, 6))
    bloom = sstep(0.7, 1.7, _sm(seed + 4, 2.3, 6)) * 0.6
    cv.overlay(bloom, (0.5, 0.5, 0.48), 0.85, 0.2)
    rc, rh, rr = _rust_layer(seed + 10)
    rs = sstep(1.5, 1.9, 0.7 * _sm(seed + 5, 2.4, 6) + 0.4 * noise(1.5, seed + 6)) + 0.8 * _spots(rng, 18, 4, 14)
    rs = np.clip(rs, 0, 1)
    cv.col = lerp(cv.col, rc, rs[..., None])
    cv.r = lerp(cv.r, rr, rs)
    cv.h += rs * 0.4 * rh
    sc = _scratches(rng, 50, seed + 20)
    cv.col = lerp(cv.col, cv.col * 1.25, (sc * 0.6)[..., None])
    cv.r = lerp(cv.r, 0.3, sc * 0.6)
    return cv, dict(normal=1.0, ao=0.4, flatten=0.4)


def rubber():
    """Old black rubber: fine grain, scuffs and small cuts, crazing cracks, grey dust in the low spots"""
    seed = 3400
    rng = np.random.default_rng(seed)
    base = 0.035 + 0.012 * norm01(_sm(seed, 2.2, 6))
    col = np.dstack([base, base, base * 1.05])
    h = 0.6 * noise(1.0, seed + 1) + 0.8 * _sm(seed + 2, 2.6, 10)
    cv = Canvas(h, col, 0.85)
    cv.r = 0.82 + 0.1 * norm01(noise(1.6, seed + 3))
    # crazing: fine cracks from ozone, cellular
    cell = np.abs(noise(1.9, seed + 4)) < 0.05
    craze = blur(cell.astype(np.float32), 0.7) * sstep(0.2, 1.2, _sm(seed + 5, 2.3, 8))
    cv.h -= craze * 2.5
    cv.col = lerp(cv.col, np.array([0.015, 0.015, 0.015], np.float32), np.clip(craze, 0, 1)[..., None])
    sc = _scratches(rng, 60, seed + 20, length=(30, 160), width=(1.0, 3.0))
    cv.col = lerp(cv.col, np.array([0.09, 0.088, 0.085], np.float32), (sc * 0.7)[..., None])
    cv.r = lerp(cv.r, 0.95, sc)
    cv.h -= sc * 1.0
    low = sstep(0.0, -1.5, blur(cv.h, 8) - cv.h.mean())
    dust = np.clip(low * 0.3 + sstep(1.2, 2.2, _sm(seed + 6, 2.2, 4)) * 0.2, 0, 1)
    cv.overlay(dust, (0.16, 0.145, 0.125), 0.95)
    return cv, dict(normal=1.0, ao=0.4, flatten=0.4)


def straw():
    """Dry hay/straw: hollow stalks 2-3 mm wide laid mostly along X in overlapping layers, gold to grey-brown,
    a few green and dark stalks, darker mouldy patches between"""
    seed = 3500
    rng = np.random.default_rng(seed)
    base = 1.5 * noise(2.2, seed + 1)
    cv = Canvas(base, np.broadcast_to(np.array([0.12, 0.09, 0.05], np.float32), (N, N, 3)), 0.92)
    flow = 0.35 * _sm(seed + 2, 3.0, 30)
    cols = [(0.40, 0.31, 0.15), (0.50, 0.41, 0.22), (0.33, 0.27, 0.16), (0.44, 0.38, 0.26), (0.28, 0.23, 0.14)]
    for i in range(14000):
        x, y = rng.uniform(0, N, 2)
        a = flow[int(y), int(x)] + rng.normal(0, 0.18)
        s = strand(rng.uniform(140, 620), rng.uniform(2.2, 5.0), a, rng.uniform(-0.08, 0.08), 0.25)
        c = shade(rng, *cols, spread=0.18)
        if rng.random() < 0.03:
            c = np.array([0.2, 0.22, 0.09], np.float32) * rng.uniform(0.8, 1.2)
        elif rng.random() < 0.06:
            c = np.array([0.11, 0.09, 0.06], np.float32)
        cv.stamp(x, y, s, c, rng.uniform(0.78, 0.9), sink=rng.uniform(0, 2.5))
    mould = sstep(0.9, 1.9, _sm(seed + 61, 2.5, 14)) * 0.5
    cv.overlay(mould, (0.10, 0.085, 0.06), 0.95)
    return cv, dict(normal=1.2, ao=0.75, flatten=0.4)


def stone():
    """Weathered limestone for gravestones: fine sandy grain, shells and pits, black soiling in a mottle,
    grey-green and orange lichen rosettes"""
    seed = 3600
    rng = np.random.default_rng(seed)
    grain = noise(0.8, seed)
    t = norm01(0.6 * _sm(seed + 1, 2.4, 10) + 0.4 * noise(1.6, seed + 2))
    col = mix_colors((0.30, 0.29, 0.26), (0.46, 0.44, 0.40), t)
    col *= (1 + 0.07 * grain)[..., None]
    h = 0.6 * grain + 1.5 * _sm(seed + 3, 2.4, 6) + 1.0 * noise(2.0, seed + 4)
    pits = sstep(1.8, 2.6, noise(1.0, seed + 5)) + 0.7 * _spots(rng, 60, 2, 7)
    pits = np.clip(pits, 0, 1)
    h -= pits * 3
    col = lerp(col, col * 0.45, pits[..., None])
    cv = Canvas(h, col, 0.9)
    cv.r = 0.84 + 0.1 * norm01(grain)
    soil = sstep(0.6, 1.8, 0.7 * _sm(seed + 6, 2.3, 6) + 0.3 * noise(1.4, seed + 7)) * 0.45
    cv.overlay(soil, (0.07, 0.07, 0.065), 0.92)
    # lichen rosettes: grey-green crusts and a few orange ones, slightly raised
    for k, (colr, n, amt) in enumerate((((0.27, 0.29, 0.23), 40, 0.75), ((0.38, 0.23, 0.08), 14, 0.7), ((0.5, 0.5, 0.44), 25, 0.6))):
        sp = _spots(rng, n, 6, 30) * sstep(-0.4, 0.8, noise(1.1, seed + 20 + k))
        cv.overlay(sp * amt, colr, 0.95, 0.6)
    return cv, dict(normal=1.2, ao=0.6, flatten=0.4)


def iron():
    """Black-painted cast iron: sandy casting skin, thick old paint gone matt and flaking off to rust"""
    seed = 3700
    rng = np.random.default_rng(seed)
    skin = noise(0.9, seed) * 0.8 + _sm(seed + 1, 2.4, 6) * 0.8
    base = 0.045 + 0.02 * norm01(_sm(seed + 2, 2.2, 8))
    col = np.dstack([base, base, base * 1.05])
    cv = Canvas(skin, col, 0.65)
    cv.r = 0.55 + 0.2 * norm01(_sm(seed + 3, 2.0, 6))
    field = 0.75 * _sm(seed + 4, 2.5, 8) + 0.35 * noise(1.5, seed + 5)
    flake = sstep(0.95, 1.05, field)
    rc, rh, rr = _rust_layer(seed + 10, light=(0.30, 0.13, 0.05))
    cv.col = lerp(cv.col, rc, flake[..., None])
    cv.r = lerp(cv.r, rr, flake)
    cv.h = cv.h - flake * 2.5 + flake * 0.4 * rh
    edge = sstep(0.75, 0.95, field) * (1 - flake)
    cv.col = lerp(cv.col, np.array([0.12, 0.06, 0.03], np.float32), (edge * 0.6)[..., None])
    runs = sstep(0.8, 1.8, noise(2.2, seed + 30, sx=0.05, sy=1.0)) * 0.45
    cv.overlay(runs, (0.17, 0.07, 0.025), 0.85)
    sc = _scratches(rng, 30, seed + 20)
    cv.col = lerp(cv.col, np.array([0.14, 0.13, 0.12], np.float32), (sc * 0.6)[..., None])
    return cv, dict(normal=1.1, ao=0.5, flatten=0.4)


def wood():
    """Weathered bare boards (same wood as the barn walls, at prop scale): silver grey, brown in the grooves"""
    cv, chk, late, rng = W._weathered_wood(3800, (0.10, 0.085, 0.07), (0.29, 0.275, 0.25))
    lich = sstep(1.5, 2.2, noise(1.6, 3810)) * 0.45
    cv.overlay(lich, (0.2, 0.22, 0.16), 0.95, 0.4)
    return cv, dict(normal=1.0, ao=0.6, flatten=0.3)


SURFACES = {"Paint": paint, "Rust": rust, "Galv": galv, "Rubber": rubber, "Straw": straw, "Stone": stone,
            "Iron": iron, "Wood": wood}


def finish(name, cv, normal=1.0, ao=0.6, flatten=0.35):
    """Even out tile-scale brightness, darken cavities, write the three maps"""
    lum = cv.col.mean(-1) + 1e-4
    cv.col *= (1 + flatten * (blur(lum, N / 12) ** -1 * lum.mean() - 1))[..., None]
    h = cv.h - cv.h.mean()
    cavity = np.clip(blur(h, 10) - h, 0, None)
    occl = 1 - ao * np.clip(cavity / (h.std() + 1e-3), 0, 1)
    os.makedirs(OUT, exist_ok=True)
    base = os.path.join(OUT, "T_Lib_" + name)
    write_png(base + "_BC.png", cv.col * occl[..., None], True)
    write_png(base + "_N.png", normal_map(h, normal), False)
    write_png(base + "_R.png", np.clip(cv.r, 0, 1), False)


def main(names):
    for name in names or SURFACES:
        t = time.time()
        cv, opts = SURFACES[name]()
        finish(name, cv, **opts)
        print("%s done in %.0fs" % (name, time.time() - t))


if __name__ == "__main__":
    main(sys.argv[1:])
