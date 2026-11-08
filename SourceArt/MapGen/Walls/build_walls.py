"""Tileable exterior wall textures for buildings (material M_MapGen_Wall, parallax occlusion mapping).

Run with plain Python (numpy only), reusing the helpers of ../Ground/build_ground.py:
    python build_walls.py                 # every wall
    python build_walls.py Brick Rubble    # only some

Each texture is a 2 m tile at 2048 px (1 px = about 1 mm) and writes
Textures/T_Wall_<Name>_{BC,N,R,H}.png
  BC  base colour (sRGB) with the cavity shading baked in
  N   normal map, DirectX green like UE expects
  R   roughness (linear)
  H   height, normalised 0..1 (linear). M_MapGen_Wall marches it for the parallax depth.
The script prints the real depth range of every height map in cm; use it for the instance's HeightDepth.

Image X runs along the wall, image Y runs down the wall (UV V down, like UE).
Walls are built like real ones: courses of units with joints, chipped edges, mortar set back from the face,
then weathering layers (soot, rain streaks, salt, moss in the joints). Heights are in pixels (mm).
"""

import os
import sys
import time

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "Ground"))
from build_ground import (N, noise, blur, norm01, sstep, lerp, mix_colors, normal_map, write_png, Canvas,  # noqa: E402
                          stone, scatter)

OUT = os.path.join(HERE, "Textures")
XX = np.broadcast_to(np.arange(N, dtype=np.float32)[None, :], (N, N))
YY = np.broadcast_to(np.arange(N, dtype=np.float32)[:, None], (N, N))


# ---------------------------------------------------------------- layout helpers

def split_rows(rows):
    """Integer row heights that add up to N"""
    base, rem = divmod(N, rows)
    return [base + (1 if i < rem else 0) for i in range(rows)]


def bond(heights, row_cuts):
    """Courses of units. heights: row heights (px, sum N). row_cuts(r) -> (cuts from 0 to N, x offset).
    Returns unit id, distance to the nearest head joint (du) and bed joint (dv) in px, unit count, row index"""
    pid = np.zeros((N, N), np.int32)
    du = np.zeros((N, N), np.float32)
    dv = np.zeros((N, N), np.float32)
    row = np.zeros((N, N), np.int32)
    xx = np.arange(N, dtype=np.float32)
    y0 = nid = 0
    for r, hgt in enumerate(heights):
        y1 = y0 + hgt
        cuts, off = row_cuts(r)
        p = (xx - off) % N
        i = np.clip(np.searchsorted(cuts, p, side="right") - 1, 0, len(cuts) - 2)
        d = np.minimum(p - cuts[i], cuts[i + 1] - p)
        ys = np.arange(y0, y1)
        pid[y0:y1] = nid + i[None, :]
        du[y0:y1] = d[None, :]
        dv[y0:y1] = np.minimum(ys - y0 + 0.5, y1 - ys - 0.5)[:, None]
        row[y0:y1] = r
        nid += len(cuts) - 1
        y0 = y1
    return pid, du, dv, nid, row


def regular(per_row, half=True, jitter=0.0, rng=None):
    """Same-length units, every other course shifted half a unit (running bond)"""
    L = N / per_row
    cuts = np.linspace(0, N, per_row + 1)

    def f(r):
        off = (r % 2) * L / 2 if half else 0.0
        return cuts, off + (rng.uniform(-jitter, jitter) if rng is not None else 0.0)
    return f


def random_lengths(rng, lo, hi):
    """Courses of units in random lengths, each course shifted at random"""
    def f(r):
        cuts = [0.0]
        while cuts[-1] < N - lo:
            cuts.append(cuts[-1] + rng.uniform(lo, hi))
        cuts[-1] = float(N)
        return np.array(cuts), rng.uniform(0, N)
    return f


def unit_face(pid, du, dv, nunits, rng, seed, mortar, recess, bevel, chip_amp, chip_deep):
    """Common block face: chipped edges, rounded arrises, joints set back from the face.
    Returns height, joint mask (1 in the mortar), edge distance and per-unit random values"""
    per = rng.random((nunits, 6)).astype(np.float32)
    chip = chip_amp * (0.7 * noise(1.9, seed) + 0.3 * noise(1.2, seed + 1))
    edge = np.minimum(du, dv) + chip
    joint = sstep(mortar + 1.5, mortar - 1.5, edge)
    arris = sstep(mortar, mortar + bevel, edge)
    # deep spalls where the edge broke off
    spall = sstep(0.9, 1.7, noise(1.7, seed + 2)) * sstep(mortar + 45, mortar + 5, edge)
    face = arris * bevel * 0.35 + (per[pid, 0] - 0.5) * 3 - spall * chip_deep
    mortar_h = -recess + 1.2 * noise(0.9, seed + 3) - 2.0 * sstep(mortar, 0, edge) * 0.5
    h = lerp(face, mortar_h, joint)
    return h, joint, edge, per, spall


def weather(cv, seed, soot=0.35, streaks=0.4, salt=0.0, moss_joint=None, moss=0.0):
    """Dirt that every old outside wall gets: soot patches, rain streaks running down, salt bloom, moss in joints"""
    s = sstep(0.2, 1.8, noise(2.4, seed))
    cv.col *= (1 - soot * s)[..., None]
    rain = sstep(0.4, 1.6, noise(1.6, seed + 1, sx=0.06, sy=1.0)) * sstep(-0.5, 1.0, noise(2.4, seed + 2))
    cv.col *= (1 - streaks * rain)[..., None]
    cv.r = lerp(cv.r, np.minimum(cv.r, 0.7), rain * 0.5)
    if salt:
        bloom = sstep(1.0, 2.0, noise(2.0, seed + 3)) * sstep(0.0, 1.2, noise(0.8, seed + 4))
        cv.overlay(bloom * salt, (0.42, 0.41, 0.38), 0.95)
    if moss_joint is not None and moss:
        m = moss_joint * sstep(0.5, 1.5, noise(1.8, seed + 5))
        cv.overlay(m * moss, (0.03, 0.045, 0.014), 0.95, 1.5)


# ---------------------------------------------------------------- walls

BRICK_REDS = [(0.30, 0.085, 0.045), (0.36, 0.12, 0.065), (0.22, 0.068, 0.042), (0.40, 0.17, 0.09),
              (0.17, 0.06, 0.04), (0.33, 0.15, 0.09)]


def _brick_canvas(seed, dark=1.0):
    """Red brick in running bond: 26 courses of about 7.7 cm, 9 bricks per 2 m (22 cm with the joint)"""
    rng = np.random.default_rng(seed)
    pid, du, dv, n, row = bond(split_rows(26), regular(9, rng=rng, jitter=6))
    h, joint, edge, per, spall = unit_face(pid, du, dv, n, rng, seed + 10, mortar=5.0, recess=11.0, bevel=10.0,
                                           chip_amp=4.0, chip_deep=7.0)
    pal = np.array(BRICK_REDS, np.float32) * dark
    col = pal[(per[:, 1] * len(pal)).astype(np.int32)][pid]
    col *= (0.82 + 0.3 * per[pid, 2])[..., None]
    # fired surface: speckles, a darker burnt end on some bricks
    sp = noise(0.4, seed + 11)
    col *= (1 + 0.12 * sp)[..., None]
    burnt = (per[pid, 3] > 0.7) * sstep(60, 0, du) * 0.5
    col *= (1 - burnt)[..., None]
    h += 0.6 * noise(0.6, seed + 12) + 1.4 * noise(1.5, seed + 13)
    # a few bricks gone or set back
    missing = (per[pid, 4] < 0.012).astype(np.float32) * (1 - joint)
    h -= missing * 28
    col = lerp(col, np.array([0.03, 0.025, 0.02], np.float32), missing[..., None] * 0.8)
    # spalled spots show the paler inside of the brick
    col = lerp(col, col * np.array([1.35, 1.25, 1.2], np.float32), spall[..., None] * 0.6)
    mcol = mix_colors((0.13, 0.12, 0.105), (0.22, 0.205, 0.18), norm01(noise(1.4, seed + 14)))
    col = lerp(col, mcol, joint[..., None])
    cv = Canvas(h, col, 0.86)
    cv.r = lerp(cv.r, 0.95, joint)
    return cv, joint


def brick():
    """Old red brick wall: uneven colours, chipped edges, deep raked joints, soot and salt bloom"""
    cv, joint = _brick_canvas(2100)
    weather(cv, 2150, soot=0.35, streaks=0.35, salt=0.5, moss_joint=joint, moss=0.4)
    return cv, dict(normal=1.0, ao=0.6, flatten=0.35)


def cmu():
    """Concrete block (CMU) wall: 40x20 cm blocks, porous face, tooled joints, stains and a few cracked blocks"""
    seed = 2200
    rng = np.random.default_rng(seed)
    pid, du, dv, n, row = bond(split_rows(10), regular(5, rng=rng, jitter=3))
    h, joint, edge, per, spall = unit_face(pid, du, dv, n, rng, seed + 10, mortar=5.0, recess=5.0, bevel=5.0,
                                           chip_amp=2.0, chip_deep=4.0)
    tone = np.clip(0.35 + 0.4 * per[pid, 1] + 0.12 * noise(1.8, seed + 11), 0, 1)
    col = lerp(np.array([0.15, 0.15, 0.145], np.float32), np.array([0.29, 0.285, 0.27], np.float32), tone[..., None])
    # open, sandy texture with small holes
    h += 0.5 * noise(0.3, seed + 12) + 0.8 * noise(1.2, seed + 13)
    pores = sstep(2.0, 2.6, noise(0.05, seed + 14))
    h -= pores * 2.5
    col *= (1 - 0.45 * pores)[..., None]
    # concave tooled joint
    conc = sstep(5, 0, edge)
    h -= conc * 2
    col = lerp(col, np.array([0.17, 0.165, 0.155], np.float32), joint[..., None] * 0.7)
    # a crack running through some blocks
    cracked = (per[pid, 2] > 0.8) * (1 - joint)
    cr = sstep(0.05, 0.0, np.abs(noise(2.1, seed + 15))) * cracked
    h -= cr * 5
    col *= (1 - 0.65 * cr)[..., None]
    cv = Canvas(h, col, 0.9)
    cv.r = lerp(cv.r, 0.95, joint)
    # rust running down from a bolt line and general damp
    weather(cv, seed + 50, soot=0.3, streaks=0.5, salt=0.25, moss_joint=joint, moss=0.3)
    return cv, dict(normal=1.0, ao=0.55, flatten=0.35)


def ashlar():
    """Dressed stone blocks (church tower, corners): courses of 25-40 cm, blocks 40-100 cm, thin joints,
    tooled faces that bulge a little, worn and chipped edges, lichen"""
    seed = 2300
    rng = np.random.default_rng(seed)
    hs = []
    while sum(hs) < N - 250:
        hs.append(int(rng.uniform(250, 400)))
    hs[-1] += N - sum(hs)
    pid, du, dv, n, row = bond(hs, random_lengths(rng, 400, 1000))
    h, joint, edge, per, spall = unit_face(pid, du, dv, n, rng, seed + 10, mortar=4.0, recess=14.0, bevel=30.0,
                                           chip_amp=9.0, chip_deep=9.0)
    pillow = np.sqrt(sstep(4, 160, edge)) * 7
    tool = 0.8 * noise(0.9, seed + 11, sx=0.25, sy=1.0)          # fine claw-chisel marks
    h += pillow + tool + 1.5 * noise(1.6, seed + 12) + 0.4 * noise(0.5, seed + 13)
    tone = np.clip(0.3 + 0.5 * per[pid, 1] + 0.15 * noise(1.8, seed + 14), 0, 1)
    col = lerp(np.array([0.15, 0.14, 0.125], np.float32), np.array([0.33, 0.31, 0.275], np.float32), tone[..., None])
    col *= (1 + 0.1 * noise(0.6, seed + 15))[..., None]
    col = lerp(col, col * 1.25, spall[..., None] * 0.6)
    col = lerp(col, np.array([0.09, 0.085, 0.075], np.float32), joint[..., None])
    cv = Canvas(h, col, 0.85)
    cv.r = lerp(cv.r, 0.95, joint)
    # lichen: pale grey-green crusty spots, mostly on block faces
    lich = sstep(1.2, 1.9, noise(1.4, seed + 16)) * sstep(0.0, 1.0, noise(0.6, seed + 17)) * (1 - joint)
    cv.overlay(lich * 0.7, (0.24, 0.25, 0.18), 0.95, 0.6)
    weather(cv, seed + 50, soot=0.4, streaks=0.45, moss_joint=joint, moss=0.6)
    return cv, dict(normal=1.0, ao=0.6, flatten=0.35)


def _voronoi(points, ax, warp):
    """Tileable Voronoi on warped coordinates. Returns nearest point id and the distance to the cell border (px)"""
    wx, wy = warp
    X, Y = XX + wx, YY + wy
    d1 = np.full((N, N), 1e9, np.float32)
    d2 = np.full((N, N), 1e9, np.float32)
    idx = np.zeros((N, N), np.int32)
    for i, (px, py) in enumerate(points):
        dx = (X - px + N / 2) % N - N / 2
        dy = (Y - py + N / 2) % N - N / 2
        d = np.sqrt((dx * ax) ** 2 + dy * dy)
        closer = d < d1
        d2 = np.where(closer, d1, np.minimum(d2, d))
        idx = np.where(closer, i, idx)
        d1 = np.where(closer, d, d1)
    return idx, (d2 - d1) * 0.5


def rubble():
    """Rubble stone wall (church nave): rough fieldstones in loose courses, thick lime mortar pointed back,
    stones bulging out of it, moss and soot"""
    seed = 2400
    rng = np.random.default_rng(seed)
    # stone centres in 9 loose courses: 17-38 cm apart along a course, wandering up and down a little
    pts = []
    rows = 9
    for r in range(rows):
        y = (r + 0.5) * N / rows
        start = rng.uniform(0, N)
        x = 0.0
        while x < N - 170:
            pts.append(((start + x) % N, (y + rng.uniform(-45, 45)) % N))
            x += rng.uniform(170, 380)
    pts = _thin(pts, 150)
    # smooth warp: 1/f noise keeps fine grain, which frays the stone outlines, so blur it first
    sm = lambda k: norm01(blur(noise(2.6, k), 14)) * 2 - 1
    warp = (40 * sm(seed + 1), 40 * sm(seed + 2))
    idx, edge = _voronoi(pts, 0.75, warp)
    edge = edge + 5 * sm(seed + 3) + 1.6 * blur(noise(1.6, seed + 11), 2)   # broad wobble, a little grit
    per = rng.random((len(pts), 5)).astype(np.float32)
    mortar = 13 + 4 * per[idx, 0]
    joint = sstep(mortar + 1, mortar - 1, edge)
    dome = np.sqrt(sstep(mortar, mortar + 130 + 80 * per[idx, 1], edge))
    h = dome * (18 + 14 * per[idx, 2]) + 2.5 * noise(1.5, seed + 4) + 0.7 * noise(0.6, seed + 5)
    # flat broken faces on some stones
    facet = (per[idx, 3] > 0.5) * sstep(0.0, 0.8, noise(2.2, seed + 6))
    h = lerp(h, np.minimum(h, 20), facet * 0.6)
    mort_h = -6 + 1.5 * noise(1.0, seed + 7)
    h = lerp(h, mort_h, joint)
    pal = np.array([(0.20, 0.19, 0.17), (0.11, 0.105, 0.10), (0.27, 0.22, 0.16), (0.08, 0.08, 0.075),
                    (0.23, 0.17, 0.11), (0.16, 0.15, 0.14)], np.float32)
    col = pal[(per[:, 4] * len(pal)).astype(np.int32)][idx]
    col *= (0.8 + 0.4 * per[idx, 1])[..., None]
    col *= (0.6 + 0.45 * dome)[..., None]                       # stones darken towards their sunk edges
    col *= (1 + 0.14 * noise(0.7, seed + 8))[..., None]
    mcol = mix_colors((0.24, 0.23, 0.20), (0.34, 0.325, 0.29), norm01(noise(1.3, seed + 9)))
    col = lerp(col, mcol, joint[..., None])
    cv = Canvas(h, col, 0.88)
    cv.r = lerp(cv.r, 0.95, joint)
    # small packing stones (pinnings) pushed into the wide joints
    dens = joint.copy()
    scatter(cv, rng, 260, lambda r: stone(r.uniform(6, 16), r.uniform(0, np.pi), r, sides=r.integers(4, 7), flat=0.6),
            [(0.17, 0.16, 0.15), (0.24, 0.22, 0.19)], 0.88, density=dens, sink=4)
    lich = sstep(1.3, 2.0, noise(1.4, seed + 10)) * (1 - joint)
    cv.overlay(lich * 0.6, (0.22, 0.23, 0.17), 0.95, 0.4)
    weather(cv, seed + 50, soot=0.35, streaks=0.4, moss_joint=joint, moss=0.45)
    return cv, dict(normal=1.0, ao=0.7, flatten=0.35)


def _thin(pts, mind):
    """Drop points closer than mind px to one already kept (wrap-around), so cells stay stone-sized"""
    keep = []
    for p in pts:
        ok = True
        for q in keep:
            dx = abs(p[0] - q[0]); dx = min(dx, N - dx)
            dy = abs(p[1] - q[1]); dy = min(dy, N - dy)
            if (dx * 0.75) ** 2 + dy ** 2 < (mind * 0.75) ** 2:
                ok = False
                break
        if ok:
            keep.append(p)
    return keep


def plaster():
    """Lime plaster over brick, peeled off in big ragged patches: the render stands about 1.8 cm proud of the
    darker brick behind it, with broken edges, hairline cracks and dirty streaks running down"""
    seed = 2500
    cv, joint = _brick_canvas(2510, dark=0.8)
    weather(cv, seed + 1, soot=0.3, streaks=0.2)
    brick_top = np.percentile(cv.h, 90)
    p = 0.75 * noise(2.5, seed + 2) + 0.25 * noise(1.6, seed + 3) + 0.12 * noise(0.9, seed + 4)
    cover = sstep(-0.35, -0.3, p)                                  # sharp, ragged edge
    near = sstep(-0.1, -0.35, p)                                   # edge band, where render cracks loose
    surface = brick_top + 18 + 1.2 * noise(1.3, seed + 5) + 0.4 * noise(0.5, seed + 6) - 3 * near
    h = lerp(cv.h, surface, cover)
    pc = mix_colors((0.33, 0.315, 0.28), (0.47, 0.45, 0.41), norm01(noise(1.9, seed + 7)))
    pc *= (1 + 0.06 * noise(0.5, seed + 8))[..., None]
    crack = sstep(0.04, 0.0, np.abs(noise(2.0, seed + 9))) * sstep(0.3, 1.2, noise(2.2, seed + 10)) * cover
    h -= crack * 3
    pc *= (1 - 0.55 * crack)[..., None]
    # the broken edge shows the coarse base coat as a lighter, rougher rim
    rim = cover * sstep(-0.22, -0.3, p)
    pc = lerp(pc, np.array([0.26, 0.24, 0.2], np.float32), rim[..., None] * 0.7)
    cv.h = h
    cv.col = lerp(cv.col, pc, cover[..., None])
    cv.r = lerp(cv.r, 0.92, cover)
    # damp and grime run down over everything afterwards
    rain = sstep(0.2, 1.6, noise(1.6, seed + 11, sx=0.05, sy=1.0)) * sstep(-0.6, 1.0, noise(2.3, seed + 12))
    cv.col *= (1 - 0.5 * rain)[..., None]
    cv.overlay(sstep(1.2, 2.2, noise(2.1, seed + 13)) * 0.6 * cover, (0.06, 0.07, 0.04), 0.9)
    return cv, dict(normal=1.0, ao=0.65, flatten=0.3)


# ---------------------------------------------------------------- surfaces for modelled boards and logs
# The barn planks and cabin logs are modelled one by one, so these are plain surfaces with no seams.
# The grain runs along image X (U), which the mesh builder lays along the longest side of every board or log.

def _grain(seed, period=11.0, wander=22.0):
    """Annual rings of a flat-sawn board seen from the face: long wavy lines along X. Returns ring phase 0..1,
    a fine fibre noise and the slow wander field (for knots to bend the lines)"""
    # sy < 1 keeps the fields smooth along X and quick across it, so the lines run along the board
    def smooth(k, sy):
        f = blur(noise(3.2, k, sx=1.0 / sy, sy=1.0), 40)        # long along X, slow across
        return (f - f.mean()) / (f.std() + 1e-6)
    wand = wander * smooth(seed, 0.5) + 0.25 * wander * smooth(seed + 1, 0.35)
    period = N / round(N / period)                      # whole rings per tile so it tiles
    t = (YY + wand) / period
    phase = t - np.floor(t)
    fibre = blur(noise(1.6, seed + 2, sx=1.0, sy=0.03), 0.8)
    return phase, fibre, wand


def _knots(rng, count, rad=(14, 34)):
    """Elliptical knots stretched along the grain: (cx, cy, rx, ry)"""
    return [(rng.uniform(0, N), rng.uniform(0, N), r * rng.uniform(1.6, 2.4), r) for r in rng.uniform(*rad, count)]


def _knot_field(knots):
    """Distance-like field: 0 at a knot centre, 1 at its edge (tileable)"""
    d = np.full((N, N), 9.0, np.float32)
    for cx, cy, rx, ry in knots:
        dx = (XX - cx + N / 2) % N - N / 2
        dy = (YY - cy + N / 2) % N - N / 2
        d = np.minimum(d, np.sqrt((dx / rx) ** 2 + (dy / ry) ** 2))
    return d


def _weathered_wood(seed, base_dark, base_light):
    """Bare boards left out for decades: the soft early wood erodes so the hard rings stand up, long checks
    along the grain, dark knots, nail holes with rust stains. Silver grey on top, brown in the grooves."""
    rng = np.random.default_rng(seed)
    phase, fibre, wand = _grain(seed, period=14.0)
    knots = _knots(rng, 6)
    kd = _knot_field(knots)
    # rings swirl around the knots
    swirl = sstep(3.0, 0.8, kd) * 9 * np.sin(kd * 6.0)
    t = (YY + wand + swirl) / (N / 146)
    phase = t - np.floor(t)
    late = sstep(0.55, 0.8, phase) * sstep(1.0, 0.85, phase)          # thin hard late-wood band
    h = 2.2 * late + 0.6 * fibre + 1.5 * noise(2.4, seed + 3)
    # checks: long thin cracks along the grain
    chk_line = sstep(0.035, 0.0, np.abs(noise(2.2, seed + 4, sx=1.0, sy=0.02)))
    chk = chk_line * sstep(0.5, 1.4, noise(2.3, seed + 5, sx=1.0, sy=0.15))
    h -= chk * 7
    # knots: raised hard centre, dark ring, a crack round it
    kn = sstep(1.0, 0.6, kd)
    h += kn * 1.5 - sstep(1.15, 1.0, kd) * sstep(0.85, 1.0, kd) * 3
    tone = norm01(noise(2.0, seed + 6, sx=1.0, sy=0.3))
    col = mix_colors(base_dark, base_light, np.clip(0.15 + 0.7 * late + 0.3 * tone, 0, 1))
    col *= (1 + 0.08 * fibre)[..., None]
    col = lerp(col, np.array([0.05, 0.035, 0.025], np.float32), (kn * 0.8 + chk * 0.9)[..., None])
    cv = Canvas(h, col, 0.9)
    cv.r = lerp(cv.r, 0.97, chk)
    # nail holes with a rust halo bleeding down the board
    for _ in range(14):
        cx, cy = rng.uniform(0, N, 2)
        dx = (XX - cx + N / 2) % N - N / 2
        dy = (YY - cy + N / 2) % N - N / 2
        r = np.sqrt(dx * dx + dy * dy)
        hole = sstep(3.5, 2.0, r)
        stain = np.exp(-(dx / 7) ** 2) * sstep(-4, 4, dy) * np.exp(-np.clip(dy, 0, None) / rng.uniform(40, 120))
        stain = np.maximum(stain, sstep(16, 4, r) * 0.7)
        cv.h -= hole * 5
        cv.overlay(np.clip(stain * 0.55, 0, 1), (0.13, 0.055, 0.025), 0.9)
        cv.overlay(hole, (0.02, 0.015, 0.01), 0.95)
    return cv, chk, late, rng


def wood_grey():
    """Unpainted weathered barn/shed boards, silver grey"""
    cv, chk, late, rng = _weathered_wood(2600, (0.11, 0.095, 0.08), (0.30, 0.29, 0.27))
    lich = sstep(1.4, 2.1, noise(1.6, 2610)) * 0.5
    cv.overlay(lich, (0.2, 0.22, 0.16), 0.95, 0.4)
    weather(cv, 2650, soot=0.25, streaks=0.3, moss_joint=chk, moss=0.5)
    return cv, dict(normal=1.0, ao=0.6, flatten=0.3)


def barn_red():
    """Barn red paint over weathered boards: the paint is faded and chalky, worn through along the raised
    grain and flaking off in patches whose edges lift, so grey wood shows through"""
    seed = 2700
    cv, chk, late, rng = _weathered_wood(seed, (0.10, 0.085, 0.07), (0.27, 0.26, 0.24))
    wood_h = cv.h.copy()
    p = 0.7 * noise(2.7, seed + 1, sx=1.0, sy=0.35) + 0.25 * noise(1.9, seed + 2, sx=1.0, sy=0.15) - 0.35 * late - 0.6 * chk
    cover = sstep(-0.45, -0.38, p)                         # where the paint still holds
    edge = cover * sstep(-0.25, -0.4, p)                   # flaking rim lifts a little
    paint_top = np.maximum(wood_h, blur(wood_h, 3)) + 0.6 + 1.2 * edge + 0.2 * noise(0.6, seed + 3)
    cv.h = lerp(wood_h, paint_top, cover)
    fade = norm01(noise(2.4, seed + 4, sx=1.0, sy=0.5))
    pc = mix_colors((0.20, 0.035, 0.025), (0.36, 0.11, 0.075), fade)
    pc = lerp(pc, np.array([0.40, 0.25, 0.21], np.float32), (sstep(0.6, 1.0, fade) * 0.35)[..., None])   # chalking
    pc *= (1 + 0.06 * noise(0.5, seed + 5))[..., None]
    pc = lerp(pc, pc * 0.55, edge[..., None] * 0.6)
    cv.col = lerp(cv.col, pc, cover[..., None])
    cv.r = lerp(cv.r, 0.82, cover)
    weather(cv, seed + 50, soot=0.25, streaks=0.4, moss_joint=chk, moss=0.3)
    return cv, dict(normal=1.0, ao=0.55, flatten=0.3)


def corrugated():
    """Galvanised corrugated sheet, ridges running down the wall (76 mm pitch, 18 mm deep): sheet laps every
    ~1 m, screw rows, white zinc bloom and rust that runs down from the screws and the bottom edge"""
    seed = 2800
    rng = np.random.default_rng(seed)
    pitch = N / 27                                          # 27 waves per 2 m tile, tileable
    wave = np.cos(2 * np.pi * XX / pitch)
    dent = 4 * blur(noise(2.4, seed + 1), 30) * sstep(1.0, 2.0, noise(2.6, seed + 2))
    h = 9 * wave + dent + 0.25 * noise(0.8, seed + 3)
    # sheet laps: a step every 7 or 8 waves
    laps = [0, 7, 14, 21]
    step = np.zeros((N, N), np.float32)
    for i, l in enumerate(laps):
        x0 = l * pitch + pitch / 2
        step += (((XX - x0) % N) < 7.5 * pitch) * (i % 2) * 1.5
    h += step
    galv = mix_colors((0.24, 0.245, 0.24), (0.38, 0.385, 0.375), norm01(noise(2.2, seed + 4) + 0.3 * noise(1.2, seed + 5)))
    spangle = sstep(0.4, 1.2, noise(0.9, seed + 6))
    col = galv * (1 + 0.08 * spangle)[..., None]
    cv = Canvas(h, col, 0.55)
    # general rust: patches that grow in the valleys, plus rust bleeding down
    valley = sstep(0.3, -0.8, wave)
    rp = 0.7 * noise(2.3, seed + 7) + 0.3 * noise(1.4, seed + 8) + 0.5 * valley
    rust = sstep(0.6, 1.4, rp)
    rcol = mix_colors((0.11, 0.045, 0.02), (0.30, 0.12, 0.045), norm01(noise(1.6, seed + 9)))
    cv.col = lerp(cv.col, rcol, rust[..., None])
    cv.r = lerp(cv.r, 0.9, rust)
    cv.h += rust * 0.6 * norm01(noise(1.0, seed + 10))
    # screw rows on the ridge tops, every 60 cm, with a rust run down from each screw
    runs = np.zeros((N, N), np.float32)
    for row in (150, 750, 1350, 1950):
        y0 = row + rng.uniform(-8, 8)
        for k in range(27):
            if rng.random() < 0.35:
                continue
            x0 = k * pitch
            dx = (XX - x0 + N / 2) % N - N / 2
            dy = (YY - y0 + N / 2) % N - N / 2
            r = np.sqrt(dx * dx + dy * dy)
            cv.h += sstep(7, 4, r) * 2
            cv.col = lerp(cv.col, np.array([0.12, 0.11, 0.1], np.float32), sstep(7, 4, r)[..., None])
            L = rng.uniform(60, 420)
            runs = np.maximum(runs, np.exp(-(dx / rng.uniform(5, 11)) ** 2) * sstep(-3, 6, dy) * np.exp(-np.clip(dy, 0, None) / L))
    runs *= sstep(-0.5, 1.0, noise(1.6, seed + 11, sx=0.05, sy=1.0)) * 0.6 + 0.4
    cv.overlay(np.clip(runs * 0.8, 0, 1), (0.16, 0.06, 0.022), 0.85)
    bloom = sstep(1.1, 1.9, noise(2.0, seed + 12)) * (1 - rust) * 0.5
    cv.overlay(bloom, (0.47, 0.47, 0.45), 0.8)
    weather(cv, seed + 50, soot=0.2, streaks=0.45)
    return cv, dict(normal=1.0, ao=0.5, flatten=0.2)


def hewn_log():
    """Cabin log, bark stripped and the face hewn with an axe: shallow scalloped axe cuts across the grain,
    deep drying checks along it, grey weathered top with brown wood in the cuts, moss in the cracks"""
    seed = 2900
    rng = np.random.default_rng(seed)
    phase, fibre, wand = _grain(seed, period=8.0, wander=16.0)
    # axe scallops: shallow scoops every 9-15 cm along the log, their edges wander
    cuts = [0.0]
    while cuts[-1] < N - 90:
        cuts.append(cuts[-1] + rng.uniform(90, 150))
    cuts[-1] = float(N)
    wob = blur(noise(3.0, seed + 1), 40)
    xw = (XX + 30 * wob / (wob.std() + 1e-6)) % N                 # cut edges wander slowly, wrap for tiling
    sc = np.zeros((N, N), np.float32)
    for a, b in zip(cuts[:-1], cuts[1:]):
        u = np.clip((xw - a) / (b - a), 0, 1) * ((xw >= a) & (xw < b))
        sc += np.where((xw >= a) & (xw < b), (u - 0.5) ** 2 * 4, 0)
    sc = np.clip(sc, 0, 1)
    edge_ridge = sstep(0.8, 1.0, sc)
    h = 6 * sc + 1.2 * edge_ridge + 0.8 * fibre + 1.0 * (sstep(0.6, 0.85, phase) * sstep(1.0, 0.9, phase))
    h += 2.0 * noise(2.5, seed + 2)
    chk = sstep(0.03, 0.0, np.abs(noise(2.3, seed + 3, sx=1.0, sy=0.015))) * sstep(0.2, 1.0, noise(2.4, seed + 4, sx=1.0, sy=0.15))
    chk2 = sstep(0.02, 0.0, np.abs(noise(2.1, seed + 5, sx=1.0, sy=0.02))) * sstep(0.8, 1.6, noise(2.2, seed + 6, sx=1.0, sy=0.2))
    crack = np.maximum(chk, chk2 * 0.7)
    h -= crack * 12
    grey = mix_colors((0.13, 0.115, 0.10), (0.27, 0.255, 0.235), norm01(noise(2.0, seed + 7, sx=1.0, sy=0.3)))
    brown = mix_colors((0.10, 0.065, 0.04), (0.20, 0.13, 0.08), norm01(noise(1.5, seed + 8, sx=1.0, sy=0.3)))
    fresh = sstep(0.55, 0.15, sc) * 0.55                    # bottoms of the cuts stay browner
    col = lerp(grey, brown, fresh[..., None])
    col *= (1 + 0.1 * fibre)[..., None]
    col = lerp(col, np.array([0.03, 0.022, 0.016], np.float32), crack[..., None] * 0.9)
    cv = Canvas(h, col, 0.88)
    cv.r = lerp(cv.r, 0.97, crack)
    lich = sstep(1.3, 2.0, noise(1.5, seed + 9)) * 0.55
    cv.overlay(lich, (0.21, 0.23, 0.17), 0.95, 0.3)
    weather(cv, seed + 50, soot=0.3, streaks=0.25, moss_joint=np.clip(blur(crack, 3) * 3, 0, 1), moss=0.8)
    return cv, dict(normal=1.0, ao=0.6, flatten=0.3)


WALLS = {"Brick": brick, "CMU": cmu, "Ashlar": ashlar, "Rubble": rubble, "Plaster": plaster,
         "WoodGrey": wood_grey, "BarnRed": barn_red, "Corrugated": corrugated, "HewnLog": hewn_log}


def finish(name, cv, normal=1.0, ao=0.6, flatten=0.35):
    """Same baking as the ground textures: even out tile-scale brightness, darken cavities, write the four maps"""
    lum = cv.col.mean(-1) + 1e-4
    cv.col *= (1 + flatten * (blur(lum, N / 12) ** -1 * lum.mean() - 1))[..., None]
    h = cv.h - cv.h.mean()
    cavity = np.clip(blur(h, 12) - h, 0, None)
    occl = 1 - ao * np.clip(cavity / (h.std() + 1e-3), 0, 1)
    col = cv.col * occl[..., None]
    lo, hi = np.percentile(h, 0.3), np.percentile(h, 99.7)
    os.makedirs(OUT, exist_ok=True)
    base = os.path.join(OUT, "T_Wall_" + name)
    write_png(base + "_BC.png", col, True)
    write_png(base + "_N.png", normal_map(h, normal), False)
    write_png(base + "_R.png", cv.r, False)
    write_png(base + "_H.png", np.clip((h - lo) / (hi - lo), 0, 1), False)
    return (hi - lo) / 10.0


def main(names):
    for name in names or WALLS:
        t = time.time()
        cv, opts = WALLS[name]()
        depth = finish(name, cv, **opts)
        print("%s done in %.0fs, height range %.1f cm" % (name, time.time() - t, depth))


if __name__ == "__main__":
    main(sys.argv[1:])
