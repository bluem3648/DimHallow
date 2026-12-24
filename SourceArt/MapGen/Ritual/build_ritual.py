"""Builds the forest ritual site module meshes (S grade, 20 m slot), concept B "altar under the great dead oak".

Not a camp or a home: nobody lived here. A huge dead oak stands in a ring of knee-high stones. A rough stone altar
is wedged between its roots on the path side, candle wax has run over the roots and the altar ends, and the oak's
limbs are hung with crude wooden dolls (some hanged by the neck, some bundled from twigs) and strings of bones.
A sigil is cut into the bark above the altar, more dolls are nailed to the trunk, and an iron-banded chest sits half
sunk between two roots behind it. All candles are cold (no light).

Module space: origin = slot centre on the ground, the path comes in from +X.
SM_Ritual_Oak, SM_Ritual_Hangings, SM_Ritual_Stones and SM_Ritual_Clutter share the module origin: place them at
(0, 0, 0), yaw 0 (the hangings are fitted to the oak's limbs, the clutter to its roots). The altar and the chest are
placed by LAYOUT (UE cm, yaw deg).
    SM_Ritual_Oak       9 m dead oak: buttressed trunk (2.6 m across at the ground), broken leader, gnarled bare
                        limbs, roots running over the ground, a sigil cut into the bark above the altar
    SM_Ritual_Hangings  wooden peg dolls hanged by the neck, twig dolls, bone chimes, all on ropes from the limbs.
                        No collision
    SM_Ritual_Stones    13 knee-high standing stones in a ring (gap toward +X)
    SM_Ritual_Altar     rough stone slab on two blocks, flat top at 80 cm (item surface in the middle), candle stubs
                        and wax at both ends and along the back, old stain run down the front. Pivot = bottom centre,
                        front +X, long side on Y
    SM_Ritual_Chest     iron-banded wooden chest, flat lid at 50 cm (item surface), bone charm on the front.
                        Pivot = bottom centre, front +Y. Placed sunk 14 cm between two roots
    SM_Ritual_Clutter   candles and wax on the roots, wax pools on the ground, bones, dolls nailed to the trunk,
                        fallen dolls, two small cairns at the ring opening. No collision

Item areas (UE): on the altar top and on the chest lid. See ITEM_SPOTS. Nothing hangs above them.

    blender -b --python SourceArt/MapGen/Ritual/run_ritual.py
All sizes are UE cm (UE +Y), converted by Builder.finish().

Material slots (UE instances):
    M_Bark -> MI_Forest_Bark       M_EndGrain -> MI_Forest_EndGrain   M_Carve -> MI_Lib_Wood
    M_Rock -> MI_Forest_Rock       M_Stone -> MI_Lib_StoneDark        M_Wood -> MI_Lib_WoodDark
    M_Twig -> MI_Lib_WoodDark      M_Rope -> MI_Lib_Rope              M_Iron -> MI_Lib_Iron      M_Rust -> MI_Lib_Rust
    M_Cloth -> MI_Camp_Cloth       M_Bone -> MI_Hunter_Bone           M_Stain -> MI_Hunter_Smoked
    M_Char -> MI_Hunter_Soot
    new: M_Doll -> MI_Ritual_Doll (bleached pale wood)   M_Wax -> MI_Ritual_Wax (yellowed tallow)
"""
import math
import os
import random
from mathutils import Vector, Matrix
from mathutils import noise as mnoise
from mathutils.bvhtree import BVHTree

if "Builder" not in globals():
    import bpy
    _here = os.path.dirname(os.path.abspath(__file__))
    exec(open(os.path.join(_here, "..", "Tools", "mapgen_blender.py"), encoding="utf-8").read())
import bmesh

_REPOS = [r"C:\Users\USER\Documents\GitHub\project-temp", r"D:\Unreal_Project\project-temp"]
REPO = next((p for p in _REPOS if os.path.isdir(p)), _REPOS[0])
OUT = os.path.join(REPO, "SourceArt", "MapGen", "Ritual")

# ---------------------------------------------------------------- layout (module cm)
OAK_C = (-250, 0)
OAK_UCX_BANDS = ((0, 2), (2, 3), (3, 4), (4, 5), (5, 7), (7, 8))   # trunk ring ranges, one collision hull each
OAK_UCX_PAD = 3                                                    # cm the collision sits outside the bark
RING_C, RING_R, RING_N = (-150, 0), 600, 14        # ring slot 0 (+X) is the opening
ALTAR_C, ALTAR_TOP = (5, 0), 80                     # altar: long side on Y, front +X
ALTAR_W, ALTAR_D = 180, 100                        # along Y, along X
CHEST_C, CHEST_YAW, CHEST_SINK, CHEST_H = (-295, 235), 12, 14, 50
ALTAR_ITEM_L = (8, 0)                              # item spot on the altar, altar local
ITEM_SPOTS = [(ALTAR_C[0] + ALTAR_ITEM_L[0], ALTAR_C[1] + ALTAR_ITEM_L[1], ALTAR_TOP),
              (CHEST_C[0], CHEST_C[1], CHEST_H - CHEST_SINK)]
KEEP_CLEAR = [(ALTAR_C[0], ALTAR_C[1], 120), (CHEST_C[0], CHEST_C[1], 90)]   # no dolls hang over these (r cm)

NAMES = ["SM_Ritual_Oak", "SM_Ritual_Hangings", "SM_Ritual_Stones", "SM_Ritual_Altar", "SM_Ritual_Chest",
         "SM_Ritual_Clutter"]
COLORS = {"M_Bark": ((0.17, 0.15, 0.13), 0.95), "M_EndGrain": ((0.4, 0.33, 0.24), 0.9),
          "M_Carve": ((0.5, 0.45, 0.36), 0.9), "M_Rock": ((0.32, 0.32, 0.3), 0.9),
          "M_Stone": ((0.25, 0.24, 0.22), 0.95), "M_Wood": ((0.2, 0.14, 0.09), 0.85),
          "M_Twig": ((0.16, 0.12, 0.08), 0.9), "M_Rope": ((0.4, 0.32, 0.2), 0.95),
          "M_Iron": ((0.11, 0.11, 0.11), 0.6), "M_Rust": ((0.32, 0.15, 0.07), 0.85),
          "M_Cloth": ((0.3, 0.07, 0.06), 0.95), "M_Bone": ((0.78, 0.72, 0.6), 0.8),
          "M_Stain": ((0.07, 0.025, 0.02), 0.6), "M_Char": ((0.04, 0.035, 0.03), 0.95),
          "M_Doll": ((0.6, 0.55, 0.45), 0.9), "M_Wax": ((0.78, 0.72, 0.55), 0.5)}

OAK_BVH = None        # oak surface, for the sigil and the nailed dolls
LIMB_PTS = []         # (point, radius, direction, depth) along every limb, for hanging things
ROOT_TOPS = []        # (top point, radius, along) on the roots, for candles


def near_item(x, y, r=60):
    return any(math.hypot(x - ix, y - iy) < r for ix, iy, _ in ITEM_SPOTS)


# ---------------------------------------------------------------- small helpers
def frame_map(origin, u, v):
    o, u, v = Vector(origin), Vector(u).normalized(), Vector(v).normalized()
    w = u.cross(v).normalized()
    return lambda p: o + u * p[0] + v * p[1] + w * p[2]


def slab(b, pts2, th, mp, mat):
    """Flat plate with any outline: pts2 = [(u, v), ...] in order, placed by the point map mp"""
    n = len(pts2)
    top = [tuple(mp((u, v, th / 2))) for u, v in pts2]
    bot = [tuple(mp((u, v, -th / 2))) for u, v in pts2]
    faces = [tuple(range(n)), tuple(reversed(range(n, 2 * n)))]
    uvs = [[(u / 100, v / 100) for u, v in pts2], [(u / 100, v / 100) for u, v in reversed(pts2)]]
    for i in range(n):
        j = (i + 1) % n
        faces.append((i, j, n + j, n + i))
        uvs.append([(0, 0), (0.02, 0), (0.02, 0.01), (0, 0.01)])
    b._add(top + bot, faces, uvs, [mat] * len(faces), Matrix.Identity(4))


def ell_pts(c, rx, ry, rz, n=8, m=5):
    pts = []
    for i in range(m + 1):
        e = -math.pi / 2 + math.pi * i / m
        for k in range(n):
            a = 2 * math.pi * k / n
            pts.append((c[0] + rx * math.cos(e) * math.cos(a), c[1] + ry * math.cos(e) * math.sin(a),
                        c[2] + rz * math.sin(e)))
    return pts


def rope(b, pts, r=0.5, seg=5, mat="M_Rope"):
    b.tube([tuple(p) for p in pts], [r] * len(pts), mat, seg=seg)


def perp(d):
    up = Vector((0, 0, 1)) if abs(d.z) < 0.9 else Vector((1, 0, 0))
    return d.cross(up).normalized()


def _fbm(p, octaves, seed):
    off = Vector((seed * 17.31, seed * 5.77, seed * 11.13))
    s, amp, f, tot = 0.0, 1.0, 1.0, 0.0
    for _ in range(octaves):
        s += amp * mnoise.noise(p * f + off)
        tot += amp
        amp *= 0.5
        f *= 2.03
    return s / tot


def stroke(b, bvh, a, bb, origin_off, ray_dir, mat, w0=1.2, w1=2.6, n=6, lift=(0.2, 1.0)):
    """A carved stroke laid over a surface: a, bb = (u, v) ends on the projection plane; points are found by casting
    ray_dir from origin_off(u, v)"""
    hits = []
    for q in range(n + 1):
        t = q / n
        u, v = a[0] + (bb[0] - a[0]) * t, a[1] + (bb[1] - a[1]) * t
        loc, nrm, _, _ = bvh.ray_cast(origin_off(u, v), ray_dir, 2000)
        if loc is not None:
            if nrm.dot(ray_dir) > 0:
                nrm = -nrm
            hits.append((loc, nrm, math.sin(math.pi * (0.12 + 0.76 * t)) ** 0.5))
    for (h0, n0, s0), (h1, n1, s1) in zip(hits, hits[1:]):
        nn = (n0 + n1).normalized()
        side = (h1 - h0).cross(nn).normalized()
        b.hull([tuple(h + side * sd * (w0 + (w1 - w0) * s) + nn * lf) for h, s in ((h0, s0), (h1, s1))
                for sd in (-1, 1) for lf in lift], mat)


# ---------------------------------------------------------------- doll / chime pieces (local z down from the knot)
def peg_doll(b, rnd, top, yaw, s=1.0, tilt=(0, 0), cloth=False):
    """Carved peg doll hanged by the neck. top = the noose knot (UE cm). Head above it, body below."""
    R = _rot((tilt[0], yaw, tilt[1]))
    T = Vector(top)
    P = lambda x, y, z: tuple(T + R @ Vector((x * s, y * s, z * s)))
    rot = (tilt[0], yaw, tilt[1])
    b.lathe([(0, 0), (3.5, 0.6), (5.8, 3), (6.6, 6.5), (5.8, 10), (3.5, 12.4), (0, 13)], "M_Doll", c=P(0, 0, -1.5),
            seg=10, rot=rot)                                                             # head
    b.torus(P(0, 0, -0.5), 3.4 * s, 0.7, "M_Rope", seg=10, ring=4, rot=rot)             # noose
    b.lathe([(0, 0), (6, 0), (7, 4), (7.2, 12), (6, 20), (4, 23), (0, 23.5)], "M_Doll", c=P(0, 0, -27), seg=10, rot=rot)
    for sy in (-1, 1):                                                                   # legs
        b.tube([P(0, sy * 2.6, -26), P(0.5, sy * 3.4, -34), P(0.8, sy * 3.8, -42)], [2.0 * s, 1.8 * s, 1.6 * s], "M_Doll",
               seg=6)
    b.tube([P(0, -15, -7), P(0, 0, -6.5), P(0, 15, -7.5)], [1.4 * s, 1.5 * s, 1.3 * s], "M_Twig", seg=6, cap_start=True)
    b.torus(P(0, 0, -6.8), 7.4 * s, 0.6, "M_Rope", seg=10, ring=4, rot=(tilt[0] + 90, yaw, tilt[1] + 35))
    for sy in (-1, 1):                                                                   # burnt-in eyes
        b.box(P(6.0, sy * 2.1, 5.8), (1.6 * s, 1.3 * s, 1.1 * s), "M_Char", rot=rot)
    if cloth:   # rag dress tied under the arms
        b.lathe([(0, 0), (10.5, 0), (8.6, 9), (7.4, 17), (0, 17)], "M_Cloth", c=P(0, 0, -25), seg=9, rot=rot,
                ring_scale=lambda i, a: 1 + (0.22 if i == 1 else 0.06) * math.sin(5 * a + i * 2))
        b.torus(P(0, 0, -8.5), 7.9 * s, 0.6, "M_Rope", seg=10, ring=4, rot=rot)


def twig_doll(b, rnd, top, yaw, s=1.0):
    """Bundle of sticks bound into a figure with a twine-ball head, hung from the head."""
    R = _rot((0, yaw, rnd.uniform(-6, 6)))
    T = Vector(top)
    P = lambda x, y, z: tuple(T + R @ Vector((x * s, y * s, z * s)))
    b.lathe([(0, 0), (3, 0.5), (5, 3), (5.3, 5.5), (4.5, 8), (2.5, 9.6), (0, 10)], "M_Rope", c=P(0, 0, -10), seg=8,
            ring_scale=lambda i, a: 1 + 0.08 * math.sin(7 * a + i * 2))
    for k, (oy, ox) in enumerate(((-1.6, 0), (1.6, 0), (0, 1.4))):                      # body sticks, two split as legs
        leg = (-1 if oy < 0 else 1) * (4.5 if ox == 0 else 0)
        b.tube([P(ox, oy, -8), P(ox, oy, -22), P(ox * 0.6, oy + leg * 0.6, -34), P(ox * 0.4, oy + leg, -46)],
               [1.1 * s, 1.1 * s, 1.0 * s, 0.8 * s], "M_Twig", seg=5, cap_start=True)
    b.tube([P(0.5, -16, -16), P(0.5, 0, -14), P(0.5, 17, -15.5)], [0.9 * s, 1.0 * s, 0.8 * s], "M_Twig", seg=5,
           cap_start=True)
    for z in (-12, -15.5, -24):                                                          # bindings
        b.torus(P(0.3, 0, z), 3.0 * s, 0.55, "M_Rope", seg=8, ring=4, rot=(0, yaw, 0))


def bone(b, a, bb, r, mat="M_Bone"):
    """Long bone with knobbed ends between a and bb"""
    a, bb = Vector(a), Vector(bb)
    d = (bb - a)
    b.tube([tuple(a), tuple(a + d * 0.12), tuple(a + d * 0.5), tuple(bb - d * 0.12), tuple(bb)],
           [r * 1.5, r * 0.95, r * 0.75, r * 0.95, r * 1.4], mat, seg=6, cap_start=True)


def chime(b, rnd, top, yaw):
    """Bone chime: a short crossbar on a rope, four strings of small bones under it"""
    R = _rot((0, yaw, 0))
    T = Vector(top)
    P = lambda x, y, z: T + R @ Vector((x, y, z))
    b.tube([tuple(P(0, -22, 0)), tuple(P(0, 0, 0.8)), tuple(P(0, 22, -0.5))], [1.3, 1.4, 1.2], "M_Twig", seg=6,
           cap_start=True)
    for y in (-22, 22):
        rope(b, [P(0, y * 0.9, 0), P(0, 0, 9)], r=0.4)
    for k, y in enumerate((-18, -6, 6, 18)):
        L = rnd.uniform(14, 40)
        rope(b, [P(0, y, -1), P(0, y, -L)], r=0.35, seg=4)
        z = -L
        for q in range(rnd.choice((1, 2, 2))):
            bl = rnd.uniform(9, 15)
            g = rnd.uniform(-0.15, 0.15)
            bone(b, P(0, y, z), P(g * bl, y + g * bl, z - bl), rnd.uniform(0.9, 1.3))
            z -= bl + 2
    # small skull (fox/dog sized) tied over the crossbar
    sc = P(0, 0, 9)
    b.hull([(p[0] + rnd.uniform(-0.6, 0.6), p[1] + rnd.uniform(-0.6, 0.6), p[2]) for p in ell_pts(tuple(sc), 5.5, 4.5, 4, 8, 4)]
           + [tuple(sc + R @ Vector((9, 0, -2.5))), tuple(sc + R @ Vector((9, 1.5, -1))), tuple(sc + R @ Vector((9, -1.5, -1)))],
           "M_Bone")
    for sy in (-1, 1):
        b.box(tuple(sc + R @ Vector((3.2, sy * 2.6, 1.0))), (3, 2.2, 2.2), "M_Char", rot=(0, yaw, 0))


# ---------------------------------------------------------------- oak
def grow(b, rnd, P0, d, L, r0, depth, n=None, broken=False):
    """Gnarled limb from P0 along d; recurses into side limbs. Records LIMB_PTS."""
    n = n or (8 if depth >= 2 else 6 if depth == 1 else 4)
    d = Vector(d).normalized()
    s1, s2 = perp(d), d.cross(perp(d)).normalized()
    ph = [rnd.uniform(0, 6.28) for _ in range(4)]
    flat = 1 - abs(d.z)
    pts, radii = [], []
    r1 = r0 * 0.55 if broken else max(r0 * 0.1, 0.7)
    for k in range(n + 1):
        t = k / n
        g = L * 0.07 * math.sin(math.pi * t)
        p = (Vector(P0) + d * L * t + s1 * g * math.sin(3.1 * t * math.pi + ph[0]) + s2 * g * math.sin(2.3 * t * math.pi + ph[1])
             - Vector((0, 0, 1)) * L * 0.16 * flat * t * t)
        pts.append(p)
        radii.append(r0 + (r1 - r0) * t ** 0.85)
    if broken:
        radii[-1] = radii[-2] * 0.9
    seg = 14 if r0 > 30 else 10 if r0 > 12 else 7 if r0 > 4 else 5
    ridges = (lambda i, a: 1 + 0.05 * math.sin(9 * a + i)) if depth >= 1 else None
    b.tube([tuple(p) for p in pts], radii, "M_Bark", seg=seg, cap_mat="M_EndGrain" if broken else "M_Bark",
           ring_scale=ridges)
    if broken:   # splintered spikes on the break
        tip, td = pts[-1], (pts[-1] - pts[-2]).normalized()
        for q in range(4):
            a = rnd.uniform(0, 6.28)
            off = (perp(td) * math.cos(a) + td.cross(perp(td)) * math.sin(a)) * radii[-1] * 0.55
            b.hull([tuple(tip + off * 1.2 + perp(td) * 3), tuple(tip + off * 1.2 - perp(td) * 3), tuple(tip + off * 0.5),
                    tuple(tip + off * 0.9 + td * rnd.uniform(8, 22))], "M_EndGrain")
    for k in range(n + 1):
        dd = (pts[min(k + 1, n)] - pts[max(k - 1, 0)]).normalized()
        LIMB_PTS.append((pts[k], radii[k], dd, depth))
    if depth <= 0:
        return
    kids = 3 if depth >= 2 else rnd.choice((2, 2, 3))
    for c in range(kids):
        t = (0.32 + 0.55 * (c + rnd.uniform(0.1, 0.9)) / kids)
        k = min(int(t * n), n - 1)
        base = pts[k]
        dd = (pts[k + 1] - pts[k]).normalized()
        a = rnd.uniform(0, 2 * math.pi)
        side = perp(dd) * math.cos(a) + dd.cross(perp(dd)) * math.sin(a)
        nd = (dd * math.cos(math.radians(45)) + side * math.sin(math.radians(rnd.uniform(35, 60)))).normalized()
        nd.z = max(-0.25, min(0.75, nd.z + 0.15))
        grow(b, rnd, base, nd, L * rnd.uniform(0.45, 0.62), radii[k] * 0.62, depth - 1,
             broken=(depth == 1 and rnd.random() < 0.35))


def build_oak(rnd):
    global OAK_BVH
    LIMB_PTS.clear()
    ROOT_TOPS.clear()
    name = "SM_Ritual_Oak"
    b = Builder(name, ["M_Bark", "M_EndGrain", "M_Carve"])
    ox, oy = OAK_C
    zs = [-30, 0, 35, 90, 160, 240, 320, 390, 440]
    rs = [150, 132, 108, 92, 84, 80, 77, 72, 66]
    tp = [(ox + 6 * math.sin(z / 190), oy + 5 * math.sin(z / 140 + 1), z) for z in zs]

    def trunk_rs(i, a):
        but = max(0.0, (4 - i) / 4) ** 1.6
        return (1 + 0.24 * but * max(math.cos(5 * a + 0.6), -0.4) + 0.035 * math.sin(13 * a + i * 0.7)
                + 0.025 * math.sin(29 * a))
    v0 = len(b.bm.verts)
    b.tube(tp, rs, "M_Bark", seg=28, ring_scale=trunk_rs, cap_mat="M_Bark")
    b.bm.verts.ensure_lookup_table()
    trunk_rings = [[b.bm.verts[v0 + i * 28 + k].co.copy() for k in range(28)] for i in range(len(zs))]
    # limbs (azimuth deg, elevation deg, length, base radius, start z, broken)
    limbs = [(0, 78, 360, 52, 420, True), (12, 22, 500, 42, 405, False), (92, 18, 540, 40, 395, False),
             (168, 30, 500, 43, 410, False), (238, 16, 560, 40, 385, False), (304, 26, 500, 41, 400, False),
             (58, 8, 420, 28, 300, False), (205, 0, 120, 28, 255, True)]
    for az, el, L, r0, z0, brk in limbs:
        d = Vector((math.cos(math.radians(az)) * math.cos(math.radians(el)),
                    math.sin(math.radians(az)) * math.cos(math.radians(el)), math.sin(math.radians(el))))
        start = Vector((ox, oy, z0)) + Vector((d.x, d.y, 0)) * 25
        if brk:
            grow(b, rnd, start, d, L, r0, 0, n=5, broken=True)
        else:
            grow(b, rnd, start, d, L, r0, 2)
    # roots running out over the ground, sinking in
    for az in (-46, 46, 75, 125, 160, 198, 236, 272, 314):
        a = math.radians(az + rnd.uniform(-4, 4))
        L = rnd.uniform(290, 400)
        ph = rnd.uniform(0, 6.28)
        pts, radii = [], []
        for q in range(9):
            dd = 60 + (L - 60) * q / 8
            t = (dd - 60) / (L - 60)
            aa = a + 0.12 * math.sin(3 * t + ph) * t
            rr = 30 * (1 - t) ** 0.7 + 7
            zc = rr * (0.45 - 1.6 * t ** 1.1) + 5 * math.sin(7 * t + ph) * (1 - t)
            p = Vector((ox + math.cos(aa) * dd, oy + math.sin(aa) * dd, zc))
            m = rr + 10                                   # keep the roots beside the altar, not through it
            if abs(p.x - ALTAR_C[0]) < ALTAR_D / 2 + m and abs(p.y - ALTAR_C[1]) < ALTAR_W / 2 + m:
                p.y = ALTAR_C[1] + math.copysign(ALTAR_W / 2 + m, p.y - ALTAR_C[1])
            pts.append(p)
            radii.append(rr)
            top = p + Vector((0, 0, rr * 0.92))
            if 0.1 < t < 0.7 and top.z > 6:
                along = Vector((math.cos(aa), math.sin(aa), 0))
                ROOT_TOPS.append((top, rr, along))
        b.tube([tuple(p) for p in pts], radii, "M_Bark", seg=10,
               ring_scale=lambda i, aa_: 1 + 0.06 * math.sin(5 * aa_ + i))
    # bvh of the oak so far (UE cm), then the sigil cut into the +X face above the altar
    b.bm.verts.ensure_lookup_table()
    b.bm.normal_update()   # ray hits return face normals; without this they are zero
    OAK_BVH = BVHTree.FromBMesh(b.bm)
    org = lambda u, v: Vector((ox + 400, oy + u, v))
    dirx = Vector((-1, 0, 0))
    cy, cz, R = oy, 215, 34
    for q in range(12):   # circle
        a0, a1 = 2 * math.pi * q / 12, 2 * math.pi * (q + 1) / 12
        stroke(b, OAK_BVH, (cy + R * math.cos(a0), cz + R * math.sin(a0)), (cy + R * math.cos(a1), cz + R * math.sin(a1)),
               org, dirx, "M_Carve", w0=1.4, w1=1.8, n=2)
    stroke(b, OAK_BVH, (cy, cz + 62), (cy, cz - 70), org, dirx, "M_Carve", w0=1.4, w1=2.6, n=10)   # stave through it
    for sy in (-1, 1):
        stroke(b, OAK_BVH, (cy, cz + 8), (cy + sy * 30, cz + 44), org, dirx, "M_Carve", n=5)       # forked top
        stroke(b, OAK_BVH, (cy, cz - 20), (cy + sy * 26, cz - 48), org, dirx, "M_Carve", n=5)      # feet
        stroke(b, OAK_BVH, (cy + sy * 50, cz - 8), (cy + sy * 58, cz + 18), org, dirx, "M_Carve", n=3)  # ticks
    o = b.finish(smooth=80)
    # collision hugs the trunk: one convex hull per band of trunk rings, pushed out OAK_UCX_PAD. Boxes sized for the
    # buttresses stuck out up to a metre around the thinner trunk and left an invisible ledge at 1.5 m
    for idx, (i0, i1) in enumerate(OAK_UCX_BANDS):
        pts = []
        for i in range(i0, i1 + 1):
            ctr = Vector(tp[i])
            for p in trunk_rings[i]:
                d = Vector((p.x - ctr.x, p.y - ctr.y, 0))
                pts.append(tuple(p + d.normalized() * OAK_UCX_PAD))
        u = Builder("UCX_%s_%02d" % (name, idx), ["UCX"])
        u.hull(pts, "UCX")
        u.finish().display_type = "WIRE"
    return o


def hang_spots(rnd, count, min_gap=70):
    """Points under limbs where a rope can drop clear of everything below it"""
    cands = []
    for p, r, d, dep in LIMB_PTS:
        h = math.hypot(p.x - OAK_C[0], p.y - OAK_C[1])
        if dep >= 1 and 4.5 <= r <= 24 and 360 <= p.z <= 680 and 190 <= h and abs(d.z) < 0.55:
            if any(math.hypot(p.x - x, p.y - y) < rr for x, y, rr in KEEP_CLEAR):
                continue
            if abs(p.x) > 880 or abs(p.y) > 880:
                continue
            cands.append((p, r))
    rnd.shuffle(cands)
    out = []
    for p, r in cands:
        if any(math.hypot(p.x - q.x, p.y - q.y) < min_gap for q, _, _ in out):
            continue
        z_low = p.z - r
        blocked = False
        for q, qr, _, _ in LIMB_PTS:   # anything below this point the rope would pass through
            if q.z < z_low - 12 and q.z > 150 and math.hypot(q.x - p.x, q.y - p.y) < qr + 16:
                blocked = True
                break
        if blocked:
            continue
        out.append((p, r, z_low))
        if len(out) >= count:
            break
    return out


def build_hangings(rnd):
    name = "SM_Ritual_Hangings"
    b = Builder(name, ["M_Doll", "M_Twig", "M_Rope", "M_Cloth", "M_Bone", "M_Char"])
    spots = hang_spots(rnd, 19)
    for k, (p, r, z_low) in enumerate(spots):
        kind = "chime" if k % 5 == 4 else ("twig" if k % 3 == 1 else "peg")
        bottom = rnd.uniform(200, 330) if k % 4 else rnd.uniform(190, 215)   # every fourth one hangs head-low
        yaw = rnd.uniform(0, 360)
        if kind == "peg":
            s = rnd.uniform(0.85, 1.35)
            knot = bottom + 42 * s
        elif kind == "twig":
            s = rnd.uniform(0.9, 1.4)
            knot = bottom + 46 * s
        else:
            knot = bottom + 55
        knot = min(knot, z_low - 25)
        # rope: two wraps round the limb, then straight down with a little sway
        top = Vector((p.x, p.y, z_low + 1))
        b.torus((p.x, p.y, p.z), r + 0.8, 0.6, "M_Rope", seg=10, ring=4, rot=(90, math.degrees(math.atan2(p.y, p.x)) + 90, 0))
        sway = Vector((rnd.uniform(-3, 3), rnd.uniform(-3, 3), 0))
        rope(b, [top, top.lerp(Vector((p.x, p.y, knot)), 0.5) + sway * 0.5, Vector((p.x, p.y, knot)) + sway], r=0.5)
        kt = (p.x + sway.x, p.y + sway.y, knot)
        if kind == "peg":
            peg_doll(b, rnd, kt, yaw, s, tilt=(rnd.uniform(-7, 7), rnd.uniform(-9, 9)), cloth=rnd.random() < 0.35)
        elif kind == "twig":
            twig_doll(b, rnd, kt, yaw, s)
        else:
            chime(b, rnd, kt, yaw)
    return b.finish(smooth=60), len(spots)


# ---------------------------------------------------------------- standing stones
def build_stones(rnd):
    name = "SM_Ritual_Stones"
    b = Builder(name, ["M_Rock"])
    cols = []
    for i in range(1, RING_N):
        a = 2 * math.pi * i / RING_N + rnd.uniform(-0.05, 0.05)
        r = RING_R + rnd.uniform(-25, 25)
        cx, cy = RING_C[0] + r * math.cos(a), RING_C[1] + r * math.sin(a)
        w, d, h = rnd.uniform(36, 54), rnd.uniform(20, 30), rnd.uniform(62, 95)
        tilt = rnd.uniform(-7, 7) if i != 9 else 22
        yaw = math.degrees(a) + 90 + rnd.uniform(-12, 12)
        tmp = bmesh.new()
        bmesh.ops.create_icosphere(tmp, subdivisions=3, radius=1.0)
        seed = 300 + i
        for v in tmp.verts:
            dv = v.co.normalized()
            k = 1.0 + 0.1 * _fbm(dv * 1.6, 3, seed) + 0.04 * _fbm(dv * 5.0, 2, seed + 3)
            z = dv.z * k
            top = 0.78 if z > 0 else 1.0           # flattened, slightly squared top
            v.co = Vector((dv.x * k * w / 2 * (1.08 - 0.15 * max(z, 0)), dv.y * k * d / 2, (z * top + 1) * h / 2 - 12))
        planes = [Vector((sx, rnd.uniform(-0.15, 0.15), rnd.uniform(0.0, 0.2))) for sx in (-1, 1)]
        planes += [Vector((rnd.uniform(-0.15, 0.15), sy, rnd.uniform(0.0, 0.15))) for sy in (-1, 1)]
        planes += [Vector((rnd.uniform(-1, 1), rnd.uniform(-0.5, 0.5), rnd.uniform(0.5, 1.2))) for _ in range(2)]
        for q, n in enumerate(planes):   # dressed faces: two broad sides, two narrow edges, a sloped top
            n = n.normalized()
            k_ = (0.82 if q < 2 else 0.78 if q < 4 else 0.8)
            co = Vector((n.x * w / 2 * k_, n.y * d / 2 * k_, h / 2 - 12 + n.z * h / 2 * k_))
            res = bmesh.ops.bisect_plane(tmp, geom=tmp.verts[:] + tmp.edges[:] + tmp.faces[:], plane_co=co, plane_no=n,
                                         clear_outer=True, dist=1e-4)
            ce = [e for e in res["geom_cut"] if isinstance(e, bmesh.types.BMEdge) and e.is_boundary]
            if ce:
                bmesh.ops.holes_fill(tmp, edges=ce, sides=0)
        bmesh.ops.triangulate(tmp, faces=tmp.faces[:])
        M = Matrix.Translation(Vector((cx, cy, 0))) @ _rot((0, yaw, tilt))
        verts = [tuple(M @ v.co) for v in tmp.verts]
        tmp.verts.index_update()
        faces, uvs = [], []
        for f in tmp.faces:
            nn = f.normal
            ax = max(range(3), key=lambda j: abs(nn[j]))
            p, q = [(1, 2), (0, 2), (0, 1)][ax]
            faces.append(tuple(v.index for v in f.verts))
            uvs.append([(verts[v.index][p] / 100, verts[v.index][q] / 100) for v in f.verts])
        tmp.free()
        b._add(verts, faces, uvs, ["M_Rock"] * len(faces), Matrix.Identity(4))
        cols.append(((cx, cy, h / 2 - 8), (w + 6, d + 6, h + 8), (0, yaw, tilt)))
    o = b.finish(smooth=30)
    for i, c in enumerate(cols):
        ucx(name, i, *c)
    return o


# ---------------------------------------------------------------- candles and wax
def candle(b, rnd, base, nrm=Vector((0, 0, 1)), r=None, h=None, puddle=True):
    r = r or rnd.uniform(1.8, 3.6)
    h = h or rnd.uniform(3, 15)
    base = Vector(base)
    rot = None
    if nrm.z < 0.98:
        q = Vector((0, 0, 1)).rotation_difference(nrm).to_euler()
        rot = (math.degrees(-q.y), math.degrees(q.z), math.degrees(q.x))
    melt = rnd.uniform(0.6, 1.4)
    b.lathe([(0, 0), (r * 1.25, 0), (r * 1.1, 1.2), (r, h * 0.35), (r * 0.98, h - 1.2), (r * 0.7, h - 0.4 * melt),
             (r * 0.35, h - 0.9), (0, h - 0.6)], "M_Wax", c=tuple(base), seg=9, rot=rot,
            ring_scale=lambda i, a: 1 + (0.12 if i >= 4 else 0.04) * math.sin(3 * a + i))
    b.tube([tuple(base + nrm * (h - 0.6)), tuple(base + nrm * (h + 0.6))], [0.25, 0.2], "M_Char", seg=4)   # wick
    if puddle:
        pr = r * rnd.uniform(1.8, 3.0)
        b.lathe([(0, 0), (pr, 0), (pr * 0.92, 0.5), (pr * 0.5, 0.9), (0, 1.0)], "M_Wax", c=tuple(base - nrm * 0.3),
                seg=11, rot=rot, ring_scale=lambda i, a: 1 + 0.25 * math.sin(3 * a + i) + 0.12 * math.sin(7 * a))
    return h


def drip_over(b, rnd, top, axis, r_obj, ang=110, rr=1.1):
    """Wax run from the top of a round thing (root, limb) down its side. axis = along the root."""
    axis = Vector(axis).normalized()
    side = axis.cross(Vector((0, 0, 1))).normalized() * rnd.choice((-1, 1))
    c = Vector(top) - Vector((0, 0, r_obj))
    pts = []
    for q in range(6):
        t = math.radians(ang) * q / 5
        pts.append(c + (Vector((0, 0, 1)) * math.cos(t) + side * math.sin(t)) * (r_obj + 0.5))
    b.tube([tuple(p) for p in pts], [rr * 1.4, rr * 1.2, rr, rr * 0.9, rr * 0.8, rr * 1.2], "M_Wax", seg=5)


# ---------------------------------------------------------------- altar (local: long side on Y, front +X)
def build_altar(rnd):
    name = "SM_Ritual_Altar"
    b = Builder(name, ["M_Stone", "M_Wax", "M_Char", "M_Stain", "M_Bone"])
    W, D, T = ALTAR_W, ALTAR_D, ALTAR_TOP
    for sy in (-1, 1):   # two rough support blocks
        cy = sy * 52
        pts = []
        for z in (-10, 30, 63):
            for k in range(7):
                a = 2 * math.pi * k / 7 + rnd.uniform(-0.2, 0.2)
                sc = 1.0 if z < 60 else 0.92
                pts.append((math.cos(a) * 36 * sc + rnd.uniform(-3, 3), cy + math.sin(a) * 24 * sc + rnd.uniform(-3, 3),
                            z + rnd.uniform(-2, 2)))
        b.hull(pts, "M_Stone")
    # top slab: irregular outline, exactly flat top at T
    outline = []
    for k in range(20):
        a = 2 * math.pi * k / 20
        ex, ey = math.cos(a), math.sin(a)
        sq = 1 / max(abs(ex) / (D / 2), abs(ey) / (W / 2))   # rectangle radius
        rr = sq * (0.93 + 0.07 * (1 - abs(math.sin(2 * a)))) + rnd.uniform(-3, 2.5)
        outline.append((ex * rr, ey * rr))
    pts = [(x, y, T) for x, y in outline]
    pts += [(x * 0.95 + rnd.uniform(-2, 2), y * 0.96 + rnd.uniform(-2, 2), T - 9 + rnd.uniform(-1.5, 1.5)) for x, y in outline]
    pts += [(x * 0.88, y * 0.9, T - 19 + rnd.uniform(-2, 1)) for x, y in outline]
    b.hull(pts, "M_Stone")
    # candles: both ends and the back edge, never in the middle (item area x -17..33, y -40..40)
    spots = []
    for sy in (-1, 1):
        for q in range(rnd.randint(6, 8)):
            spots.append((rnd.uniform(-38, 36), sy * rnd.uniform(56, 82)))
    for q in range(5):
        spots.append((rnd.uniform(-44, -32), rnd.uniform(-46, 46)))
    used = []
    for x, y in spots:
        if any(math.hypot(x - u, y - v) < 7 for u, v in used):
            continue
        used.append((x, y))
        candle(b, rnd, (x, y, T), puddle=rnd.random() < 0.6)
    for sy in (-1, 1):   # wax sheets run over the ends, drips down the sides
        mp = frame_map((0, sy * (W / 2 - 6), T + 0.4), (1, 0, 0), (0, 1, 0))
        slab(b, [(-40, -10 * sy), (-10, -14 * sy), (25, -8 * sy), (36, 2 * sy), (10, 8 * sy), (-30, 7 * sy)], 0.8, mp, "M_Wax")
        for q in range(4):
            x = rnd.uniform(-35, 30)
            y = sy * (W / 2 - 3)
            L = rnd.uniform(8, 30)
            b.tube([(x, y - sy * 4, T + 0.4), (x, y + sy * 2.5, T - 1.5), (x, y + sy * 3.2, T - 6), (x, y + sy * 3.0, T - L)],
                   [1.4, 1.3, 1.1, 1.5], "M_Wax", seg=5)
    for q in range(5):    # drips down the back edge
        y = rnd.uniform(-60, 60)
        L = rnd.uniform(6, 22)
        b.tube([(-D / 2 + 6, y, T + 0.3), (-D / 2 - 2.5, y, T - 1.5), (-D / 2 - 3.2, y, T - 6), (-D / 2 - 2.8, y, T - L)],
               [1.3, 1.2, 1.0, 1.4], "M_Wax", seg=5)
    # old stain: runs down the front face from the lip (none on the top)
    for q, (y, L, w) in enumerate(((-16, 24, 14), (4, 34, 20), (22, 16, 10), (-36, 12, 9))):
        top_x = max(x for x, yy in outline if abs(yy - y) < 25) + 0.6
        mp = frame_map((top_x - 1.5, y, T - 1), (0.18, 0, -1), (0, 1, 0))
        slab(b, [(0, -w / 2), (L * 0.45, -w * 0.48), (L * 0.8, -w * 0.38), (L, -w * 0.12), (L * 1.04, w * 0.05),
                 (L * 0.9, w * 0.3), (L * 0.5, w * 0.46), (0, w / 2)], 0.6, mp, "M_Stain")
    # a jaw bone and a couple of finger-sized bones laid at one end
    bone(b, (-20, -70, T + 1.6), (6, -62, T + 1.6), 1.3)
    bone(b, (14, 66, T + 1.2), (24, 72, T + 1.2), 0.9)
    o = b.finish(smooth=30)
    ucx(name, 0, (0, 0, T / 2), (D + 4, W + 4, T))
    return o


# ---------------------------------------------------------------- chest (front +Y, pivot bottom centre)
def build_chest(rnd):
    name = "SM_Ritual_Chest"
    b = Builder(name, ["M_Wood", "M_Iron", "M_Rust", "M_Rope", "M_Bone", "M_Twig"])
    W, D, H = 90, 52, CHEST_H
    LID = 12
    for k in range(4):   # body planks (front/back), slightly uneven
        z0 = (H - LID) / 4 * k
        h = (H - LID) / 4 - 0.8
        for sy in (-1, 1):
            b.chamfer_box((rnd.uniform(-0.6, 0.6), sy * (D / 2 - 1.5), z0 + h / 2 + 0.4), (W - 1, 3, h), "M_Wood", bev=0.6)
    for sx in (-1, 1):
        b.chamfer_box((sx * (W / 2 - 1.5), 0, (H - LID) / 2), (3, D - 4, H - LID - 0.6), "M_Wood", bev=0.6)
    b.box((0, 0, 1.5), (W - 4, D - 4, 3), "M_Wood")
    b.chamfer_box((0, 0, H - LID / 2), (W + 2, D + 2, LID), "M_Wood", bev=0.8)       # lid, flat top = item surface
    for x in (-W / 2 + 16, W / 2 - 16):   # iron bands round the front, back and down the lid edge (not on top)
        for sy in (-1, 1):
            b.box((x, sy * (D / 2 + 1.5), H / 2), (6, 0.8, H - 1), "M_Rust")
        b.box((x, 0, -0.2), (6, D + 3, 0.8), "M_Rust")
    for sx in (-1, 1):
        for sy in (-1, 1):
            b.box((sx * (W / 2 + 0.5), sy * (D / 2 + 0.5), H / 2), (3, 3, H), "M_Iron")
        b.tube([(sx * (W / 2 + 1.5), -7, H * 0.6), (sx * (W / 2 + 5), -5, H * 0.55), (sx * (W / 2 + 5), 5, H * 0.55),
                (sx * (W / 2 + 1.5), 7, H * 0.6)], [0.9] * 4, "M_Iron", seg=5)
    b.box((0, D / 2 + 2.2, H - LID - 3), (9, 1.6, 14), "M_Rust")                     # hasp
    b.lathe([(0, 0), (4, 0), (4.5, 2), (4, 6), (0, 6)], "M_Iron", c=(0, D / 2 + 3.2, H - LID - 14), seg=8, rot=(90, 0, 0))
    # rope lashed round the chest and a twig-and-bone charm hung on the hasp
    for z in (13, 17):   # rope wound round the body under the lid (nothing on the lid top)
        hw, hd = W / 2 + 2.2, D / 2 + 2.4
        b.tube([(-hw, -hd, z), (hw, -hd, z + 0.5), (hw, hd, z), (-hw, hd, z + 0.4), (-hw, -hd, z)], [0.9] * 5, "M_Rope",
               seg=5)
    cx, cy, cz = 0, D / 2 + 4.5, H - LID - 12
    b.tube([(cx, cy - 1, cz + 9), (cx, cy, cz - 6)], [0.45, 0.45], "M_Rope", seg=4)
    b.tube([(cx - 7, cy, cz - 6), (cx + 7, cy, cz - 6)], [0.8, 0.8], "M_Twig", seg=5, cap_start=True)
    b.tube([(cx, cy, cz - 1), (cx, cy, cz - 16)], [0.8, 0.7], "M_Twig", seg=5, cap_start=True)
    bone(b, (cx - 5, cy + 0.6, cz - 9), (cx - 3.5, cy + 0.6, cz - 19), 0.8)
    bone(b, (cx + 5, cy + 0.6, cz - 9), (cx + 3.5, cy + 0.6, cz - 18), 0.8)
    o = b.finish(smooth=35)
    ucx(name, 0, (0, 0, H / 2), (W + 6, D + 6, H))
    return o


# ---------------------------------------------------------------- clutter (module space, no collision)
def build_clutter(rnd):
    name = "SM_Ritual_Clutter"
    b = Builder(name, ["M_Wax", "M_Char", "M_Bone", "M_Doll", "M_Twig", "M_Rope", "M_Cloth", "M_Iron", "M_Rust",
                       "M_Rock", "M_Wood"])
    ox, oy = OAK_C
    # candles on the root tops near the trunk, with runs of wax down the root sides
    tops = [t for t in ROOT_TOPS if 130 < math.hypot(t[0].x - ox, t[0].y - oy) < 300]
    rnd.shuffle(tops)
    used = []
    for top, rr, along in tops:
        if near_item(top.x, top.y, 75) or any((top - u).length < 9 for u in used):
            continue
        if abs(top.x - ALTAR_C[0]) < ALTAR_D / 2 + 12 and abs(top.y - ALTAR_C[1]) < ALTAR_W / 2 + 12:
            continue
        used.append(top)
        candle(b, rnd, top - Vector((0, 0, 0.6)), r=rnd.uniform(1.8, 3.2), puddle=False)
        if rnd.random() < 0.7:
            drip_over(b, rnd, top, along, rr, ang=rnd.uniform(60, 110))
        if len(used) >= 26:
            break
    # wax pools on the ground at the trunk foot and the altar foot, each with a few stubs
    for (x, y, rx, ry) in ((ALTAR_C[0] + 66, ALTAR_C[1] - 40, 22, 16), (ALTAR_C[0] + 62, ALTAR_C[1] + 58, 18, 14),
                           (ox + 150, oy - 120, 26, 18), (ox - 60, oy - 170, 20, 16), (ox + 40, oy + 175, 18, 14)):
        if near_item(x, y, 50):
            continue
        hgt = b.mound((x, y, 0), rx, ry, 2.2, "M_Wax", rnd, seg=18, rings=3, rough=0.2, edge=0.3)
        for q in range(rnd.randint(2, 4)):
            a = rnd.uniform(0, 6.28)
            px, py = x + math.cos(a) * rx * 0.5, y + math.sin(a) * ry * 0.5
            candle(b, rnd, (px, py, hgt(px, py) - 0.5), puddle=False)
    # dolls nailed to the trunk around the sigil
    for az, z, yaw_off in ((-48, 175, 0), (52, 205, 0), (-80, 245, 0), (115, 160, 0)):
        a = math.radians(az)
        o = Vector((ox + math.cos(a) * 400, oy + math.sin(a) * 400, z))
        loc, nrm, _, _ = OAK_BVH.ray_cast(o, Vector((-math.cos(a), -math.sin(a), 0)), 800)
        if loc is None:
            continue
        nrm = Vector((nrm.x, nrm.y, 0)).normalized()
        if nrm.dot(Vector((math.cos(a), math.sin(a), 0))) < 0:
            nrm = -nrm
        yaw = math.degrees(math.atan2(nrm.y, nrm.x))
        c = loc + nrm * 5
        peg_doll(b, rnd, tuple(c + Vector((0, 0, 4))), yaw, rnd.uniform(0.8, 1.0), tilt=(0, rnd.uniform(-14, 14)))
        b.tube([tuple(c - nrm * 8 + Vector((0, 0, -12))), tuple(c + nrm * 4 + Vector((0, 0, -12)))], [0.5, 0.5], "M_Rust",
               seg=4)                                                                                    # nail
        b.cyl(tuple(c + nrm * 4.2 + Vector((0, 0, -12))), 1.2, 0.6, "Z", "M_Rust", seg=6,
              rot=(90 if abs(nrm.z) < 0.9 else 0, yaw, 0))
    # two fallen dolls in the grass
    peg_doll(b, rnd, (ox + 330, oy - 210, 7), 30, 1.0, tilt=(88, 0))
    twig_doll(b, rnd, (ox + 520, oy + 140, 5), 120, 1.1)
    # bones: a heap at the back of the trunk and scattered ones in the ring
    for q in range(22):
        a = rnd.uniform(math.radians(150), math.radians(220))
        r = rnd.uniform(140, 230)
        x, y = ox + math.cos(a) * r, oy + math.sin(a) * r
        L = rnd.uniform(14, 40)
        g = rnd.uniform(0, 6.28)
        z = rnd.uniform(1.5, 9)
        bone(b, (x, y, z), (x + math.cos(g) * L, y + math.sin(g) * L, max(1.5, z + rnd.uniform(-5, 5))), rnd.uniform(1.2, 2.4))
    for q in range(5):   # ribs
        x, y = ox + rnd.uniform(-300, -180), oy + rnd.uniform(-60, 80)
        g = rnd.uniform(0, 6.28)
        pts = [(x + math.cos(g) * 30 * t + math.sin(g) * 9 * math.sin(math.pi * t), y + math.sin(g) * 30 * t
                - math.cos(g) * 9 * math.sin(math.pi * t), 1.5 + 6 * math.sin(math.pi * t)) for t in (0, 0.25, 0.5, 0.75, 1)]
        b.tube(pts, [1.3, 1.2, 1.1, 1.0, 0.8], "M_Bone", seg=5, cap_start=True)
    # deer skull at the trunk foot facing the path
    sk = Vector((ox + 115, oy + 120, 12))
    b.hull([(p[0], p[1], max(p[2], 1)) for p in ell_pts(tuple(sk), 11, 9, 9, 10, 5)]
           + [(sk.x + 26, sk.y + d, 3 + abs(d) * 0.2) for d in (-4, 4)] + [(sk.x + 26, sk.y, 8)], "M_Bone")
    for sy in (-1, 1):
        b.box((sk.x + 7, sk.y + sy * 7, sk.z + 3), (4, 3, 3.5), "M_Char", rot=(0, 0, 0))
        b.tube([(sk.x - 2, sk.y + sy * 5, sk.z + 7), (sk.x - 6, sk.y + sy * 18, sk.z + 22), (sk.x - 2, sk.y + sy * 28, sk.z + 38),
                (sk.x - 10, sk.y + sy * 32, sk.z + 50)], [2.2, 1.8, 1.3, 0.7], "M_Bone", seg=6)
    for q in range(14):   # scattered small bones in the ring
        a = rnd.uniform(0, 2 * math.pi)
        r = rnd.uniform(250, 520)
        x, y = RING_C[0] + math.cos(a) * r, RING_C[1] + math.sin(a) * r
        if near_item(x, y, 80) or math.hypot(x - ox, y - oy) < 330:
            continue
        g = rnd.uniform(0, 6.28)
        L = rnd.uniform(10, 26)
        bone(b, (x, y, 1.4), (x + math.cos(g) * L, y + math.sin(g) * L, 1.4), rnd.uniform(1.0, 1.8))
    # two small cairns flanking the ring opening, a candle on each
    for sy in (-1, 1):
        a = math.radians(sy * 20)
        x, y = RING_C[0] + math.cos(a) * (RING_R + 20), RING_C[1] + math.sin(a) * (RING_R + 20)
        z = 0
        for q, (w, h) in enumerate(((34, 12), (26, 10), (20, 9), (14, 7))):
            g = rnd.uniform(0, 6.28)
            b.hull([(p[0] + rnd.uniform(-1.5, 1.5), p[1] + rnd.uniform(-1.5, 1.5), p[2]) for p in
                    ell_pts((x + rnd.uniform(-3, 3), y + rnd.uniform(-3, 3), z + h / 2), w / 2, w * 0.4, h / 2, 8, 3)], "M_Rock")
            z += h * 0.92
        candle(b, rnd, (x, y, z - 0.5), r=2.4, h=6, puddle=True)
    return b.finish(smooth=35)


# ---------------------------------------------------------------- build / layout / export
def ensure_mats():
    for n, (c, r) in COLORS.items():
        m = ensure_material(n, c, r)
        m.diffuse_color = (*c, 1.0)


HANG_COUNT = 0


def build_all():
    global OAK_BVH, HANG_COUNT
    OAK_BVH = None
    for o in [o for o in bpy.data.objects if o.name.startswith(tuple(NAMES)) or o.name.startswith(tuple("UCX_" + n for n in NAMES))]:
        bpy.data.objects.remove(o, do_unlink=True)
    ensure_mats()
    out = []
    for fn, seed in ((build_oak, 5101), (build_hangings, 5102), (build_stones, 5103), (build_altar, 5104),
                     (build_chest, 5105), (build_clutter, 5106)):
        random.seed(seed)
        r = fn(random.Random(seed))
        if isinstance(r, tuple):
            r, HANG_COUNT = r
        out.append(r)
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_set(True)
            o.hide_render = True
    return out


LAYOUT = {   # module placement (UE cm, yaw deg): mesh -> list of placements
    "SM_Ritual_Oak": [((0, 0, 0), 0)],
    "SM_Ritual_Hangings": [((0, 0, 0), 0)],
    "SM_Ritual_Stones": [((0, 0, 0), 0)],
    "SM_Ritual_Clutter": [((0, 0, 0), 0)],
    "SM_Ritual_Altar": [((ALTAR_C[0], ALTAR_C[1], 0), 0)],
    "SM_Ritual_Chest": [((CHEST_C[0], CHEST_C[1], -CHEST_SINK), CHEST_YAW)],
}


def preview_layout():
    col = bpy.data.collections.get("Ritual_Preview")
    if not col:
        col = bpy.data.collections.new("Ritual_Preview")
        bpy.context.scene.collection.children.link(col)
    for o in list(col.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    for n, places in LAYOUT.items():
        src = bpy.data.objects[n]
        for i, (loc, yaw) in enumerate(places):
            o = src
            o.location = (loc[0] / 100, -loc[1] / 100, loc[2] / 100)
            o.rotation_euler = (0, 0, math.radians(-yaw))
    g = ensure_material("Preview_Ground", (0.06, 0.06, 0.045), 1.0)
    e = ensure_material("Preview_SlotEdge", (0.9, 0.7, 0.1), 0.6)
    it = ensure_material("Preview_Item", (1.0, 0.45, 0.05), 0.5)
    for m in (g, e, it):
        m.diffuse_color = (*next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED").inputs["Base Color"].default_value[:3], 1)
    bpy.ops.mesh.primitive_plane_add(size=28, location=(0, 0, -0.01))
    p = bpy.context.active_object
    p.name = "Preview_Ground"
    p.data.materials.append(g)
    for (x, y, sx, sy) in ((0, 10, 10, 0.05), (0, -10, 10, 0.05), (10, 0, 0.05, 10), (-10, 0, 0.05, 10)):
        bpy.ops.mesh.primitive_cube_add(location=(x, y, 0.02))
        c = bpy.context.active_object
        c.scale = (sx, sy, 0.02)
        c.name = "Preview_SlotEdge"
        c.data.materials.append(e)
    for x, y, z in ITEM_SPOTS:
        bpy.ops.mesh.primitive_cube_add(location=(x / 100, -y / 100, (z + 6) / 100))
        c = bpy.context.active_object
        c.scale = (0.12, 0.12, 0.06)
        c.name = "Preview_ItemSpot"
        c.data.materials.append(it)
        c.hide_render = True
    for o in list(bpy.context.scene.collection.objects):
        if o.name.startswith("Preview_"):
            bpy.context.scene.collection.objects.unlink(o)
            col.objects.link(o)


def check_item_spots():
    """Cast down from 45 cm above each item spot (centre and four points around it) against the placed meshes.
    Returns [(spot, [hit z ...])]; every hit should be the spot's own surface."""
    dg = bpy.context.evaluated_depsgraph_get()
    hide = [o for o in bpy.data.objects if o.name.startswith("Preview_")]
    for o in hide:
        o.hide_set(True)
    res = []
    for x, y, z in ITEM_SPOTS:
        zs = []
        for dx, dy in ((0, 0), (18, 14), (-18, 14), (18, -14), (-18, -14)):
            o = Vector(((x + dx) / 100, -(y + dy) / 100, (z + 45) / 100))
            hit, loc, nrm, _, ob, _ = bpy.context.scene.ray_cast(dg, o, Vector((0, 0, -1)), distance=2.0)
            zs.append((round(loc.z * 100, 1), round(nrm.z, 2), ob.name if ob else None) if hit else None)
        res.append(((x, y, z), zs))
    for o in hide:
        o.hide_set(False)
    return res


VIEWS = [   # name, eye, target (UE cm), lens (0 = ortho plan)
    ("rt_entry", (1250, 180, 230), (-200, 0, 330), 22),
    ("rt_altar", (330, -60, 175), (-60, 0, 120), 22),
    ("rt_sigil", (150, 40, 200), (-150, 0, 200), 30),
    ("rt_crown", (450, -450, 160), (-250, 0, 450), 18),
    ("rt_dolls", (-100, -500, 210), (-300, -200, 300), 22),
    ("rt_chest", (-120, 520, 160), (-295, 235, 30), 26),
    ("rt_back", (-1100, -700, 500), (-200, 0, 250), 22),
    ("rt_side", (-250, 1400, 400), (-250, 0, 400), 20),
    ("rt_plan", (0, 0, 3000), (0, 0, 0), 0),
]


def render_previews(out_dir, names=None, size=(1400, 900)):
    sc = bpy.context.scene
    for eng in ("BLENDER_WORKBENCH", "WORKBENCH"):
        try:
            sc.render.engine = eng
            break
        except TypeError:
            pass
    sh = sc.display.shading
    sh.light = "STUDIO"
    sh.color_type = "MATERIAL"
    sh.show_shadows = True
    sh.show_cavity = True
    sh.cavity_type = "BOTH"
    sh.show_backface_culling = True       # flipped faces show up as holes
    sc.display.shadow_focus = 0.6
    sc.render.film_transparent = False
    world = bpy.data.worlds.get("World") or bpy.data.worlds.new("World")
    sc.world = world
    world.color = (0.03, 0.035, 0.04)
    cam_data = bpy.data.cameras.get("PreviewCam") or bpy.data.cameras.new("PreviewCam")
    cam = bpy.data.objects.get("PreviewCam") or bpy.data.objects.new("PreviewCam", cam_data)
    if cam.name not in sc.collection.objects:
        sc.collection.objects.link(cam)
    sc.camera = cam

    def ue(p):
        return Vector((p[0] / 100, -p[1] / 100, p[2] / 100))
    paths = []
    for name, eye, tgt, lens in VIEWS:
        if names and name not in names:
            continue
        ortho = lens == 0
        sc.render.resolution_x, sc.render.resolution_y = (size[1], size[1]) if ortho else size
        cam.location = ue(eye)
        d = ue(tgt) - ue(eye)
        cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
        cam_data.type = "ORTHO" if ortho else "PERSP"
        if ortho:
            cam_data.ortho_scale = 21.5
            cam.rotation_euler = (0, 0, 0)
        else:
            cam_data.lens = lens
        cam_data.clip_start = 0.05
        cam_data.clip_end = 500
        sc.render.filepath = os.path.join(out_dir, name + ".png")
        bpy.ops.render.render(write_still=True)
        paths.append(sc.render.filepath)
    return paths


def export_all():
    for n in NAMES:
        export_fbx(n, OUT)
