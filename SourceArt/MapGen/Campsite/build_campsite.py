"""Builds the abandoned campsite module meshes (S grade, 20 m slot), concept E "hideout under the boulder".

Someone camped alone against a big boulder: a tarp lean-to lashed to poles in front of the rock face (bough bed,
sleeping bag, crate, hanging lantern), a bell tent with one side sagged in and three slashes through the back, a cold
fire pit with a spit and pot, and a bear-hang line between two dead young trees with a stained sack. Fresh claw
gashes are scraped into the boulder's +X face.

Module space: origin = slot centre on the ground, the path comes in from +X.
SM_Camp_Boulder, SM_Camp_Shelter and SM_Camp_Clutter share the module origin: place them at (0, 0, 0), yaw 0
(the shelter's back poles are fitted to the rock face). The other meshes are placed by LAYOUT (UE cm, yaw deg);
reused shared props by LAYOUT_PROPS.
    SM_Camp_Boulder     4.5 m granite boulder leaning toward +Y over the shelter, claw gashes on its +X face
    SM_Camp_Shelter     tarp lean-to: ridge pole on two posts at the rock, front pole on two forked posts, tarp
                        draping past the front, -X side flap, tie-out ropes, bough bed with sleeping bag, lantern
    SM_Camp_BellTent    5.5 m bell tent (wall 1.5 m, apex 3.4 m, door gable 2.45 m on local +X), centre pole,
                        guy ropes (three snapped on the sagged -X side), groundsheet, cot, clothes, lantern.
                        Origin = tent centre on the ground, door on local +X
    SM_Camp_Firepit     stone ring, ash, charred ends, forked-stick spit with a pot, sitting log
    SM_Camp_BearHang    two dead young trees 9 m apart, sagging line, hanging stained sack, torn sack on the ground.
                        Origin = midpoint on the ground, trees on local X
    SM_Camp_Footlocker  olive army footlocker, flat lid at 44 cm (item surface). Pivot = bottom centre, front +Y
    SM_Camp_Clutter     coffee pot, cups, tins, pan, backpack, boots, knocked-over lantern. No collision

Item areas (UE): on SM_Camp_Footlocker and SM_Prop_BarrelWood inside the bell tent, on SM_Prop_Crate_A under the
tarp. See ITEM_SPOTS. Nothing hangs above them.

    blender -b --python SourceArt/MapGen/Campsite/run_campsite.py
All sizes are UE cm (UE +Y), converted by Builder.finish().

Material slots (UE instances):
    M_Rock -> MI_Forest_Rock       M_Scratch -> MI_Lib_Stone     M_Wood -> MI_Lib_Wood       M_Trim -> MI_Lib_WoodDark
    M_Bark -> MI_Forest_BarkV3     M_EndGrain -> MI_Forest_EndGrain                          M_Rope -> MI_Lib_Rope
    M_Iron -> MI_Lib_Iron          M_Rust -> MI_Lib_Rust         M_Galv -> MI_Lib_Galv       M_Paint -> MI_Lib_PaintGreen
    M_Stone -> MI_Lib_StoneDark    M_Ash -> MI_Hunter_Ash        M_Char -> MI_Hunter_Soot    M_Stain -> MI_Hunter_Smoked
    M_Bough -> MI_Greenhouse_DeadPlant                           M_Glass -> MI_Greenhouse_Glass
    M_Paper -> MI_Lib_PaintCream
    new: M_Canvas -> MI_Camp_Canvas   M_CanvasDirty -> MI_Camp_CanvasDirty   M_Tarp -> MI_Camp_Tarp
         M_Cloth -> MI_Camp_Cloth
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
OUT = os.path.join(REPO, "SourceArt", "MapGen", "Campsite")

# ---------------------------------------------------------------- layout (module cm)
ROCK_C, ROCK_HALF, ROCK_YAW, ROCK_LEAN = (-580, -560), (350, 270, 255), -10, 0.14
SX0, SX1, YF = -660, -210, -20          # shelter x range and front pole line
TENT_C, TENT_YAW = (400, -300), 115     # bell tent centre, door (local +X) turned toward the fire
TR, WALL, APEX, DOOR_TOP = 275, 150, 340, 245
FIRE_C = (100, 350)
HANG_C, HANG_YAW, HANG_HALF = (0, 700), -5, 450
FOOT_L, BARREL_L, COT_L = (-40, -170), (95, -160), (-10, 150)   # in tent space


def tent_w(lx, ly):
    a = math.radians(TENT_YAW)
    return (TENT_C[0] + lx * math.cos(a) - ly * math.sin(a), TENT_C[1] + lx * math.sin(a) + ly * math.cos(a))


CRATE = (-300, -140)
GSHEET = 1.2                            # groundsheet top; props in the tent stand on it
ITEM_SPOTS = [(*tent_w(*FOOT_L), GSHEET + 44), (*tent_w(*BARREL_L), GSHEET + 86), (CRATE[0], CRATE[1], 62)]

NAMES = ["SM_Camp_Boulder", "SM_Camp_Shelter", "SM_Camp_BellTent", "SM_Camp_Firepit", "SM_Camp_BearHang",
         "SM_Camp_Footlocker", "SM_Camp_Clutter"]
COLORS = {"M_Rock": ((0.3, 0.3, 0.29), 0.9), "M_Scratch": ((0.62, 0.6, 0.55), 0.9),
          "M_Wood": ((0.33, 0.25, 0.16), 0.9), "M_Trim": ((0.17, 0.12, 0.08), 0.85),
          "M_Bark": ((0.2, 0.17, 0.14), 0.95), "M_EndGrain": ((0.42, 0.33, 0.22), 0.9),
          "M_Rope": ((0.4, 0.32, 0.2), 0.95), "M_Iron": ((0.11, 0.11, 0.11), 0.6),
          "M_Rust": ((0.32, 0.15, 0.07), 0.85), "M_Galv": ((0.45, 0.46, 0.45), 0.6),
          "M_Paint": ((0.2, 0.24, 0.13), 0.8), "M_Stone": ((0.25, 0.24, 0.22), 0.95),
          "M_Ash": ((0.16, 0.15, 0.14), 1.0), "M_Char": ((0.06, 0.05, 0.045), 0.95),
          "M_Stain": ((0.15, 0.05, 0.03), 0.6), "M_Bough": ((0.28, 0.22, 0.14), 0.95),
          "M_Glass": ((0.55, 0.68, 0.66), 0.1), "M_Paper": ((0.62, 0.57, 0.45), 0.9),
          "M_Canvas": ((0.52, 0.47, 0.36), 0.95), "M_CanvasDirty": ((0.3, 0.26, 0.2), 0.95),
          "M_Tarp": ((0.2, 0.22, 0.15), 0.8), "M_Cloth": ((0.3, 0.07, 0.06), 0.95)}

ROCK_BVH = None   # set by build_boulder, used to fit the shelter to the rock face


def near_item(x, y, r=60):
    return any(math.hypot(x - ix, y - iy) < r for ix, iy, _ in ITEM_SPOTS)


# ---------------------------------------------------------------- small helpers (same as the hunter module)
def beam(b, A, B, w, h, mat):
    A, B = Vector(A), Vector(B)
    d = (B - A).normalized()
    up = Vector((0, 0, 1)) if abs(d.z) < 0.95 else Vector((1, 0, 0))
    s = d.cross(up).normalized()
    t = s.cross(d).normalized()
    b.hull([tuple(P + s * sx * w / 2 + t * sz * h / 2) for P in (A, B) for sx in (-1, 1) for sz in (-1, 1)], mat)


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


def sheet(b, pt, nu, nv, matf, th=0.8, skip=frozenset(), wrap=False):
    """Thin closed cloth sheet over a (nu x nv) cell grid. pt(i, j) -> UE point for i in 0..nu, j in 0..nv.
    matf(i, j) -> material per cell. skip: cells left out (tears, door openings). wrap: i = nu joins i = 0."""
    cols = nu if wrap else nu + 1
    P = [[Vector(pt(i, j)) for j in range(nv + 1)] for i in range(cols)]

    def g(i, j):
        i = i % cols if wrap else max(0, min(cols - 1, i))
        return P[i][max(0, min(nv, j))]
    top, bot = [], []
    for i in range(cols):
        for j in range(nv + 1):
            n = (g(i + 1, j) - g(i - 1, j)).cross(g(i, j + 1) - g(i, j - 1))
            n = n.normalized() if n.length > 1e-6 else Vector((0, 0, 1))
            top.append(tuple(P[i][j] + n * th / 2))
            bot.append(tuple(P[i][j] - n * th / 2))
    off = len(top)
    T = lambda i, j: (i % cols if wrap else i) * (nv + 1) + j
    B = lambda i, j: T(i, j) + off

    def has(i, j):
        if j < 0 or j >= nv:
            return False
        if wrap:
            i %= nu
        elif i < 0 or i >= nu:
            return False
        return (i, j) not in skip
    Lu = sum((g(i + 1, nv // 2) - g(i, nv // 2)).length for i in range(nu)) / 100
    Lv = sum((g(nu // 2, j + 1) - g(nu // 2, j)).length for j in range(nv)) / 100
    faces, uvs, mats = [], [], []
    tiny = [(0, 0), (0.01, 0), (0.01, 0.01), (0, 0.01)]
    for i in range(nu):
        for j in range(nv):
            if not has(i, j):
                continue
            m = matf(i, j)
            uq = [(i / nu * Lu, j / nv * Lv), ((i + 1) / nu * Lu, j / nv * Lv),
                  ((i + 1) / nu * Lu, (j + 1) / nv * Lv), (i / nu * Lu, (j + 1) / nv * Lv)]
            faces.append((T(i, j), T(i + 1, j), T(i + 1, j + 1), T(i, j + 1)))
            uvs.append(uq)
            faces.append((B(i, j + 1), B(i + 1, j + 1), B(i + 1, j), B(i, j)))
            uvs.append(list(reversed(uq)))
            mats += [m, m]
            for di, dj, a, c in ((0, -1, (i, j), (i + 1, j)), (1, 0, (i + 1, j), (i + 1, j + 1)),
                                 (0, 1, (i + 1, j + 1), (i, j + 1)), (-1, 0, (i, j + 1), (i, j))):
                if not has(i + di, j + dj):
                    faces.append((T(*a), T(*c), B(*c), B(*a)))
                    uvs.append(tiny)
                    mats.append(m)
    b._add(top + bot, faces, uvs, mats, Matrix.Identity(4))


def rope(b, pts, r=0.6, seg=5, mat="M_Rope"):
    b.tube([tuple(p) for p in pts], [r] * len(pts), mat, seg=seg)


def sag_line(A, B, sag, n=10):
    A, B = Vector(A), Vector(B)
    return [A.lerp(B, k / n) - Vector((0, 0, sag * 4 * (k / n) * (1 - k / n))) for k in range(n + 1)]


def lashing(b, c, r, axis_rot=None):
    for k in range(3):
        b.torus((c[0], c[1], c[2] + (k - 1) * 1.6), r, 0.55, "M_Rope", seg=12, ring=4, rot=axis_rot)


def pole(b, rnd, A, B, r0, r1, mat="M_Wood", bend=2.0):
    A, B = Vector(A), Vector(B)
    mid = A.lerp(B, 0.5) + Vector((rnd.uniform(-bend, bend), rnd.uniform(-bend, bend), 0))
    b.tube([tuple(A), tuple(A.lerp(mid, 0.5)), tuple(mid), tuple(mid.lerp(B, 0.5)), tuple(B)],
           [r0, r0 * 0.95 + r1 * 0.05, (r0 + r1) / 2, r1 * 1.05, r1], mat, seg=8, cap_start=True)


def lantern(b, c, rot=None, s=1.0):
    """Hurricane lantern standing on c (local +Z up, turned by rot)"""
    R = _rot(rot)
    C = Vector(c)
    P = lambda x, y, z: tuple(C + R @ Vector((x * s, y * s, z * s)))
    b.cyl(P(0, 0, 3), 9 * s, 6 * s, "Z", "M_Rust", seg=12, rot=rot, jitter=0)
    b.lathe([(0, 0), (5, 0), (7.5, 5), (7.5, 10), (5, 15), (0, 15)], "M_Glass", c=P(0, 0, 6), seg=12, rot=rot)
    b.lathe([(0, 0), (8, 0), (4, 6), (2, 8), (0, 8)], "M_Rust", c=P(0, 0, 21), seg=12, rot=rot)
    for sx in (-1, 1):
        b.tube([P(sx * 8.5, 0, 5), P(sx * 8.5, 0, 22)], [0.6, 0.6], "M_Iron", seg=4)
    b.tube([P(-8.5, 0, 22), P(-6, 0, 31), P(0, 0, 34), P(6, 0, 31), P(8.5, 0, 22)], [0.5] * 5, "M_Iron", seg=4)


def stake(b, x, y, yaw, out=False):
    if out:   # pulled out, lying on the ground
        b.box((x, y, 2), (30, 4, 3), "M_Wood", rot=(0, yaw, 0))
    else:
        b.box((x, y, 8), (4, 4, 24), "M_Wood", rot=(20, yaw + 180, 0))


# ---------------------------------------------------------------- boulder
def _fbm(p, octaves, seed):
    off = Vector((seed * 17.31, seed * 5.77, seed * 11.13))
    s, amp, f, tot = 0.0, 1.0, 1.0, 0.0
    for _ in range(octaves):
        s += amp * mnoise.noise(p * f + off)
        tot += amp
        amp *= 0.5
        f *= 2.03
    return s / tot


def build_boulder(rnd):
    global ROCK_BVH
    name = "SM_Camp_Boulder"
    b = Builder(name, ["M_Rock", "M_Scratch"])
    hx, hy, hz = ROCK_HALF
    tmp = bmesh.new()
    bmesh.ops.create_icosphere(tmp, subdivisions=5, radius=1.0)
    seed = 41
    for v in tmp.verts:
        d = v.co.normalized()
        r = 1.0 + 0.17 * _fbm(d * 1.4, 3, seed) + 0.045 * _fbm(d * 6.0, 3, seed + 7)
        v.co = Vector((d.x * r * hx, d.y * r * hy, d.z * r * hz))
    for k in range(10):  # fractured faces (split granite)
        n = Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), rnd.uniform(-0.35, 1.0))).normalized()
        k_ = rnd.uniform(0.66, 0.9)
        co = Vector((n.x * hx * k_, n.y * hy * k_, n.z * hz * k_))
        no = Vector((n.x / hx, n.y / hy, n.z / hz)).normalized()
        res = bmesh.ops.bisect_plane(tmp, geom=tmp.verts[:] + tmp.edges[:] + tmp.faces[:], plane_co=co,
                                     plane_no=no, clear_outer=True, dist=1e-4)
        ce = [e for e in res["geom_cut"] if isinstance(e, bmesh.types.BMEdge) and e.is_boundary]
        if ce:
            bmesh.ops.holes_fill(tmp, edges=ce, sides=0)
    bmesh.ops.triangulate(tmp, faces=tmp.faces[:], quad_method="BEAUTY", ngon_method="BEAUTY")
    # lean toward +Y (overhangs the shelter), turn, sit it 30 cm into the ground
    zmin = min(v.co.z for v in tmp.verts)
    ca, sa = math.cos(math.radians(ROCK_YAW)), math.sin(math.radians(ROCK_YAW))
    for v in tmp.verts:
        x, y, z = v.co.x, v.co.y, v.co.z - zmin - 30
        y += ROCK_LEAN * max(z, 0)
        v.co = Vector((ROCK_C[0] + x * ca - y * sa, ROCK_C[1] + x * sa + y * ca, z))
    bmesh.ops.bisect_plane(tmp, geom=tmp.verts[:] + tmp.edges[:] + tmp.faces[:], plane_co=(0, 0, -30),
                           plane_no=(0, 0, -1), clear_outer=True, dist=1e-4)
    ce = [e for e in tmp.edges if e.is_boundary]
    if ce:
        bmesh.ops.holes_fill(tmp, edges=ce, sides=0)
    tmp.verts.ensure_lookup_table()
    ROCK_BVH = BVHTree.FromBMesh(tmp)
    verts = [tuple(v.co) for v in tmp.verts]
    faces, uvs = [], []
    for f in tmp.faces:
        n = f.normal
        ax = max(range(3), key=lambda i: abs(n[i]))
        a, c = [(1, 2), (0, 2), (0, 1)][ax]
        faces.append(tuple(v.index for v in f.verts))
        uvs.append([(v.co[a] / 100, v.co[c] / 100) for v in f.verts])
    b._add(verts, faces, uvs, ["M_Rock"] * len(faces), Matrix.Identity(4))
    # collision: convex hulls of three height bands (the overhang stays open underneath)
    bands = [(-40, 160), (140, 320), (300, 1000)]
    hulls = [[v.co.copy() for v in tmp.verts if z0 <= v.co.z <= z1] for z0, z1 in bands]
    tmp.free()
    # claw gashes: four parallel strokes on the +X face, each laid over the surface in short raycast pieces
    for k in range(4):
        y0, z0 = -472 + k * 14, 252 + (6, 0, 9, -4)[k]
        y1, z1 = -392 + k * 14 + (0, 6, -4, 8)[k], 152 + (0, -12, 6, 14)[k]
        hits = []
        for t in [i / 6 for i in range(7)]:
            o = Vector((-60, y0 + (y1 - y0) * t, z0 + (z1 - z0) * t))
            loc, nrm, _, _ = ROCK_BVH.ray_cast(o, Vector((-1, 0, 0)), 600)
            if loc is not None:
                hits.append((loc, nrm, math.sin(math.pi * (0.1 + 0.8 * t))))
        for (h0, n0, w0), (h1, n1, w1) in zip(hits, hits[1:]):
            d = (h1 - h0)
            n = (n0 + n1).normalized()
            side = d.cross(n).normalized()
            pts = []
            for h, w in ((h0, w0), (h1, w1)):
                for sd in (-1, 1):
                    for lift in (0.3, 1.1):
                        pts.append(tuple(h + side * sd * (0.6 + 1.8 * w) + n * lift))
            b.hull(pts, "M_Scratch")
    o = b.finish(smooth=28)
    for i, pts in enumerate(hulls):
        hb = Builder("UCX_%s_%02d" % (name, i), ["UCX"])
        hb.hull([tuple(p) for p in pts], "UCX")
        hb.finish().display_type = "WIRE"
    return o


def rock_face_y(x, z, default=-270):
    """+Y face of the boulder at (x, z), found by casting toward -Y"""
    if ROCK_BVH is None:
        return default
    loc, _, _, _ = ROCK_BVH.ray_cast(Vector((x, 400, z)), Vector((0, -1, 0)), 1200)
    return loc.y if loc is not None else default


# ---------------------------------------------------------------- shelter
def build_shelter(rnd):
    name = "SM_Camp_Shelter"
    b = Builder(name, ["M_Tarp", "M_Wood", "M_Trim", "M_Rope", "M_Bough", "M_Cloth", "M_Canvas", "M_Rust", "M_Iron",
                       "M_Glass"])
    cols = []
    xs = (SX0 + 25, SX1 - 25)
    yb = max(rock_face_y(x, 275) for x in xs) + 24          # back pole line just clear of the rock face
    ZB, ZF = 272, 224
    for x in xs:   # back posts (lean on the rock), front forked posts
        pole(b, rnd, (x, yb, -10), (x + rnd.uniform(-4, 4), yb - 6, ZB + 6), 6, 5)
        lashing(b, (x, yb - 5, ZB - 2), 7.5)
        cols.append(((x, yb - 3, ZB / 2), (14, 14, ZB + 6)))
        pole(b, rnd, (x, YF, -10), (x, YF, ZF - 2), 5.5, 4.5)
        for s in (-1, 1):
            b.tube([(x, YF, ZF - 6), (x + s * 5, YF, ZF + 4), (x + s * 8, YF, ZF + 12)], [3.2, 2.6, 1.8], "M_Wood",
                   seg=6)
        cols.append(((x, YF, ZF / 2), (12, 12, ZF)))
    pole(b, rnd, (SX0 - 40, yb - 3, ZB + 4), (SX1 + 40, yb - 3, ZB + 5), 5.5, 4.5, bend=3)
    pole(b, rnd, (SX0 - 45, YF, ZF + 3), (SX1 + 45, YF, ZF + 3), 5, 4, bend=3)
    # tarp: back edge over the ridge pole, sags to the front pole, then drapes past it
    U0, U1 = SX0 - 48, SX1 + 48
    V0, V1 = yb - 10, YF + 60
    vf = (YF - V0) / (V1 - V0)
    nu, nv = 18, 14

    def tz(u, v):
        y = V0 + (V1 - V0) * v
        if v <= vf:
            t = v / vf
            return ZB + 9 + (ZF + 8 - ZB - 9) * t - 15 * math.sin(math.pi * t) * (0.55 + 0.45 * math.sin(math.pi * u))
        return ZF + 8 - (y - YF) * 0.95 - 3 * math.sin(math.pi * u)

    def tp(i, j):
        u, v = i / nu, j / nv
        x = U0 + (U1 - U0) * u
        y = V0 + (V1 - V0) * v
        return (x + (rnd.uniform(-1, 1) if 0 < i < nu else 0), y, tz(u, v))
    torn = {(nu - 1, nv - 1), (nu - 1, nv - 2), (nu - 2, nv - 1)}   # front +X corner torn away
    sheet(b, tp, nu, nv, lambda i, j: "M_Tarp", th=0.7, skip=torn)
    # -X side flap hanging off the tarp edge, billowed out, ragged bottom
    nfu, nfv = 10, 6
    jf = int(vf * nv)
    bottoms = [rnd.uniform(14, 45) for _ in range(nfu + 1)]

    def fp(i, j):
        v = (i / nfu) * (jf / nv)
        y = V0 + (V1 - V0) * v
        ztop = tz(0, v) - 1
        w = j / nfv
        z = ztop + (bottoms[i] - ztop) * w
        return (U0 - 1 - 9 * math.sin(math.pi * w) * math.sin(math.pi * i / nfu), y, z)
    sheet(b, fp, nfu, nfv, lambda i, j: "M_Tarp", th=0.7, skip={(nfu - 1, nfv - 1)})
    # tie-outs from the front corners to stakes
    for x, px in ((U0 + 4, U0 - 50), (U1 - 30, U1 + 40)):
        y = V1 - 4
        z = tz(0, 1) + 1
        rope(b, sag_line((x, y, z), (px, y + 110, 6), 6))
        stake(b, px, y + 112, 90)
    # bough bed and sleeping bag (x -620..-430)
    bx, by = -525, -165
    hgt = b.mound((bx, by, 0), 100, 46, 16, "M_Bough", rnd, rough=0.25)
    for k in range(40):   # spruce sprigs lying on and around the bed, pointing every way
        a = rnd.uniform(0, 2 * math.pi)
        t = rnd.uniform(0.3, 1.08)
        x, y = bx + math.cos(a) * 100 * t, by + math.sin(a) * 46 * t
        g = rnd.uniform(0, 2 * math.pi)
        mp = frame_map((x, y, hgt(x, y) + 1.2), (math.cos(g), math.sin(g), rnd.uniform(-0.15, 0.1)),
                       (-math.sin(g), math.cos(g), 0))
        L = rnd.uniform(18, 32)
        slab(b, [(0, -0.8), (L * 0.3, -5), (L * 0.75, -4), (L, 0), (L * 0.75, 4), (L * 0.3, 5), (0, 0.8)], 1.0, mp,
             "M_Bough")
    sq = lambda x, y, z: (x, y, z * (1 + 0.25 * math.cos(x / 95 * math.pi / 2)))
    b.round_box((bx + 8, by, 24), (176, 62, 12), "M_Cloth", r=5, rot=(0, 2, 0), squash=sq)
    b.round_box((bx + 55, by + 10, 31), (70, 60, 6), "M_Cloth", r=3, rot=(-4, 14, 3))         # flap thrown back
    b.round_box((bx - 70, by, 31), (30, 48, 14), "M_Canvas", r=6)                              # rolled jacket pillow
    # lantern hanging from the front pole above the bed's foot
    lx = -560
    b.tube([(lx, YF, ZF + 3), (lx, YF, ZF - 22)], [0.4, 0.4], "M_Iron", seg=4)
    lantern(b, (lx, YF, ZF - 56), s=1.0)
    o = b.finish(smooth=40)
    for i, c in enumerate(cols):
        ucx(name, i, c[0], c[1])
    return o


# ---------------------------------------------------------------- bell tent (tent space, door on +X)
def _sag_w(th):
    d = abs((th - math.pi + math.pi) % (2 * math.pi) - math.pi)
    return 0.5 * (1 + math.cos(math.pi * d / math.radians(50))) if d < math.radians(50) else 0.0


def tent_z(t, th):
    """Tent surface height: t = 0 at the wall top, 1 at the pole. Includes the door gable, scallops and sag."""
    w = _sag_w(th)
    rtop = TR - 45 * w
    r = rtop + (12 - rtop) * t
    wt0 = WALL - 65 * w
    z = wt0 + (APEX - wt0) * t
    x, y = r * math.cos(th), r * math.sin(th)
    if x > 0:   # A-shaped door gable, blended into the cone (smooth max) so it doesn't leave a crease
        d = DOOR_TOP - 1.0 * abs(y) - (TR - r) * 0.25
        k = 45.0
        h = max(k - abs(z - d), 0.0) / k
        z = max(z, d) + h * h * k * 0.25
    z -= 6 * (1 - math.cos(12 * (th - math.radians(15)))) / 2 * (1 - t) ** 2    # scallops between the guy points
    z -= w * 95 * math.sin(math.pi * t) * (1 - t * 0.4)
    return r, z


def build_belltent(rnd):
    name = "SM_Camp_BellTent"
    b = Builder(name, ["M_Canvas", "M_CanvasDirty", "M_Tarp", "M_Wood", "M_Trim", "M_Rope", "M_Iron", "M_Rust",
                       "M_Glass", "M_Paint", "M_Cloth", "M_Paper", "M_Char"])
    cols = []
    nu, nw, nr = 72, 4, 14
    nv = nw + nr
    th_of = lambda i: 2 * math.pi * i / nu

    def tp(i, j):
        th = th_of(i)
        w = _sag_w(th)
        if j <= nw:   # wall: from the pegged hem up to the wall top, leaning in on the sagged side
            r_top, z_top = tent_z(0, th)
            f = j / nw
            r = TR + (r_top - TR) * f ** 1.5
            z = -3 + (z_top + 3) * f
            r += 4 * math.sin(math.pi * f) * (1 - w)                                   # canvas bellies out a bit
        else:
            r, z = tent_z((j - nw) / nr, th)
        return (r * math.cos(th), r * math.sin(th), z)
    skip = set()
    for i in (nu - 2, nu - 1, 0, 1):               # door: the whole wall within +-10 deg (96 cm wide)
        for j in range(nw):
            skip.add((i, j))
    dirty = lambda i, j: "M_CanvasDirty" if j < 1 else "M_Canvas"
    sheet(b, tp, nu, nv, dirty, th=2.0, skip=frozenset(skip), wrap=True)   # thinner layers poke through at the gable crease
    # three claw slashes through the wall on the right of the door side (-70 deg): dark gaps with curled lips
    for k in range(3):
        th0, th1 = math.radians(-74 + k * 3.6), math.radians(-62 + k * 3.6 + k * 0.6)
        z0, z1 = 138 - k * 6, 30 + k * 8
        n_s = 9
        pts = []
        for q in range(n_s + 1):
            t = q / n_s
            th = th0 + (th1 - th0) * t
            z = z0 + (z1 - z0) * t
            f = (z + 3) / (tent_z(0, th)[1] + 3)
            r = TR + 4 * math.sin(math.pi * f) + 1.3        # just outside the 2 cm canvas
            pts.append((Vector((r * math.cos(th), r * math.sin(th), z)), Vector((math.cos(th), math.sin(th), 0)),
                        math.sin(math.pi * (0.05 + 0.9 * t)) ** 0.7))
        for (h0, n0, w0), (h1, n1, w1) in zip(pts, pts[1:]):
            side = (h1 - h0).cross(n0).normalized()
            b.hull([tuple(h + side * sd * (0.5 + 3.5 * w) + n0 * lift) for h, w in ((h0, w0), (h1, w1))
                    for sd in (-1, 1) for lift in (-0.6, 0.9)], "M_Char")
        for q in (2, 5, 7):   # canvas lips curled out of the tear
            h, n0, w = pts[q]
            h2 = pts[q + 1][0]
            side = (h2 - h).cross(n0).normalized()
            for sd in (-1, 1):
                a = h + side * sd * (3.5 * w + 0.5)
                tip = (a + h2) / 2 + n0 * rnd.uniform(5, 9) + side * sd * rnd.uniform(3, 6) - Vector((0, 0, 4))
                b.hull([tuple(a + n0 * 0.4), tuple(h2 + side * sd * (3.5 * w + 0.5) + n0 * 0.4), tuple(tip),
                        tuple(tip + n0 * 0.6)], "M_Canvas")
    # door: rolled flaps tied at each side, hem over the opening
    for s in (-1, 1):
        th = s * math.radians(10.5)
        r = TR + 4
        b.cyl((r * math.cos(th), r * math.sin(th), 105), 7, 190, "Z", "M_Canvas", seg=8, jitter=0.12)
        for z in (60, 160):
            b.torus((r * math.cos(th), r * math.sin(th), z), 7.6, 0.6, "M_Rope", seg=10, ring=4)
    # centre pole, spike, lantern hook
    b.cyl((0, 0, APEX / 2), 5, APEX + 10, "Z", "M_Wood", seg=10, jitter=0)
    b.cyl((0, 0, APEX + 14), 1.4, 12, "Z", "M_Iron", seg=6, jitter=0)
    b.tube([(5, 0, 196), (12, 0, 196), (12, 0, 190)], [0.6] * 3, "M_Iron", seg=4)
    lantern(b, (12, 0, 154), s=0.95)
    cols.append(((0, 0, APEX / 2), (12, 12, APEX)))
    # groundsheet
    b.lathe([(0, 0), (TR - 12, 0), (TR - 12, 1.2), (0, 1.2)], "M_Tarp", seg=36)
    # guy ropes; the three on the sagged side snapped or pulled their stakes
    for k in range(12):
        th = math.radians(15 + 30 * k)
        w = _sag_w(th)
        r_top, z_top = tent_z(0, th)
        A = Vector((r_top * math.cos(th), r_top * math.sin(th), z_top - 4))
        Pk = Vector(((TR + 105) * math.cos(th), (TR + 105) * math.sin(th), 3))
        yaw = math.degrees(th)
        if w > 0.4:
            lie = Vector(((TR + 30 + 40 * rnd.random()) * math.cos(th + 0.08), (TR + 30) * math.sin(th + 0.08), 1.5))
            rope(b, [A, A.lerp(Vector((A.x * 1.03, A.y * 1.03, 40)), 0.6), Vector((A.x * 1.05, A.y * 1.05, 3)), lie])
            if k % 2:
                stake(b, lie.x + 10 * math.cos(th), lie.y + 10 * math.sin(th), yaw, out=True)
            else:
                stake(b, Pk.x, Pk.y, yaw)
        else:
            rope(b, sag_line(A, Pk + Vector((0, 0, 14)), 4, 6))
            b.box(tuple(A.lerp(Pk, 0.75) + Vector((0, 0, 4))), (7, 2, 1.2), "M_Trim", rot=(0, yaw, 0))   # slider
            stake(b, Pk.x, Pk.y, yaw)
    # cot along +Y wall
    cx, cy = COT_L
    for s in (-1, 1):
        b.cyl((cx, cy + s * 32, 40), 2.4, 192, "X", "M_Trim", seg=8, jitter=0)
    for x in (-82, 0, 82):
        for s in (-1, 1):
            b.tube([(cx + x, cy + s * 32, 40), (cx + x, cy - s * 30, 0)], [1.8, 1.8], "M_Trim", seg=6, cap_start=True)
    sheet(b, lambda i, j: (cx - 95 + 190 * i / 10, cy - 31 + 62 * j / 4, 42 - 6 * math.sin(math.pi * j / 4)), 10, 4,
          lambda i, j: "M_Paint", th=0.8)
    sqb = lambda x, y, z: (x, y, z + 3 * math.sin(x / 20) + 2 * math.cos(y / 9))
    b.round_box((cx - 15, cy - 4, 48), (120, 70, 6), "M_Cloth", r=3, rot=(0, 8, -6), squash=sqb)
    slab(b, [(0, 0), (50, -4), (56, 30), (8, 34)], 1.5,
         frame_map((cx - 50, cy + 36, 44), (1, 0, 0), (0, 0.15, -1)), "M_Cloth")                # blanket hanging off
    cols.append(((cx, cy, 22), (194, 70, 44)))
    # clothes and a book on the groundsheet (clear of the item spots)
    for (x, y, yaw, L, W) in ((-120, 20, 30, 60, 45), (40, 80, -20, 45, 38), (-90, -60, 70, 55, 30)):
        mp = frame_map((x, y, 2.2 + rnd.uniform(0, 1)), (math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), 0),
                       (-math.sin(math.radians(yaw)), math.cos(math.radians(yaw)), 0))
        slab(b, [(-L / 2, -W / 2), (-L / 3, -W / 2 - 12), (0, -W / 2), (L / 2, -W / 2 + 4), (L / 2 + 3, W / 2),
                 (-L / 2, W / 2 - 3)], 2.2, mp, rnd.choice(("M_Cloth", "M_Canvas", "M_Paint")))
    b.box((60, 20, 3.5), (22, 15, 3), "M_Paper", rot=(0, 25, 0))
    b.box((60, 20, 5.2), (22.6, 15.6, 0.4), "M_Trim", rot=(0, 25, 0))
    o = b.finish(smooth=35)
    # wall collision ring: 18 boxes of 20 deg at r 230 (door gap at 0 deg); under the sag they sit further in
    for k in range(1, 18):
        th = math.radians(20 * k)
        w = _sag_w(th)
        r, depth = (195, 70) if w > 0.3 else (230, 10)
        wid = 2 * (r + depth / 2) * math.tan(math.radians(10)) + 4
        cols.append(((r * math.cos(th), r * math.sin(th), 110), (depth, wid, 220), (0, math.degrees(th), 0)))
    for i, c in enumerate(cols):
        ucx(name, i, c[0], c[1], rot=c[2] if len(c) > 2 else None)
    return o


# ---------------------------------------------------------------- fire pit
def build_firepit(rnd):
    name = "SM_Camp_Firepit"
    b = Builder(name, ["M_Stone", "M_Ash", "M_Char", "M_Wood", "M_Trim", "M_Iron", "M_Rust", "M_Bark", "M_EndGrain"])
    for k in range(12):
        a = 2 * math.pi * k / 12 + rnd.uniform(-0.08, 0.08)
        c = (58 * math.cos(a), 58 * math.sin(a), 5)
        b.hull([(p[0] + rnd.uniform(-2, 2), p[1] + rnd.uniform(-2, 2), max(-3.0, p[2]))
                for p in ell_pts(c, rnd.uniform(11, 15), rnd.uniform(8, 11), rnd.uniform(8, 12), 7, 3)], "M_Stone")
    b.mound((0, 0, 0), 48, 45, 7, "M_Ash", rnd)
    for k in range(6):   # charred ends, pointing in like a star fire
        a = 2 * math.pi * k / 6 + rnd.uniform(-0.3, 0.3)
        p0 = Vector((math.cos(a) * 8, math.sin(a) * 8, 7))
        p1 = p0 + Vector((math.cos(a), math.sin(a), 0.05)) * rnd.uniform(35, 60)
        b.tube([tuple(p0), tuple(p1)], [3.5, 4.5], "M_Char", seg=6, cap_start=True)
    # spit: forked sticks either side, crossbar, blackened pot on a wire bail
    for s in (-1, 1):
        x = s * 82
        b.tube([(x, 0, -10), (x, 0, 78)], [2.6, 2.2], "M_Wood", seg=6, cap_start=True)
        for f in (-1, 1):
            b.tube([(x, 0, 72), (x, f * 6, 86)], [1.8, 1.2], "M_Wood", seg=5)
    b.tube([(-100, 0, 80), (100, 2, 81)], [1.8, 1.6], "M_Char", seg=6, cap_start=True)
    b.tube([(10, 1, 80), (10, 1, 74)], [0.4, 0.4], "M_Iron", seg=4)
    b.lathe([(0, 0), (11, 0), (13, 4), (13, 16), (12, 17), (0, 17)], "M_Iron", c=(10, 1, 41), seg=14)
    b.tube([(-3, 1, 58), (0, 1, 68), (10, 1, 74), (20, 1, 68), (23, 1, 58)], [0.4] * 5, "M_Iron", seg=4)
    # sitting log on the -X side
    b.tube([(-150, -60, 20), (-130, 90, 21)], [20, 19], "M_Bark", seg=12, cap_start=True, cap_mat="M_EndGrain",
           ring_scale=lambda i, a: 1 + 0.05 * math.sin(7 * a))
    o = b.finish(smooth=35)
    ucx(name, 0, (0, 0, 9), (140, 140, 18))
    ucx(name, 1, (-140, 15, 20), (40, 152, 40), rot=(0, 7.6, 0))
    return o


# ---------------------------------------------------------------- bear hang (local: trees on X)
def build_bearhang(rnd):
    name = "SM_Camp_BearHang"
    b = Builder(name, ["M_Bark", "M_EndGrain", "M_Rope", "M_Canvas", "M_Stain", "M_Galv", "M_Iron", "M_Paper"])
    tops = []
    for s, H in ((-1, 640), (1, 590)):
        x0 = s * HANG_HALF
        pts = [(x0 + rnd.uniform(-3, 3), rnd.uniform(-3, 3), -25 + (H + 25) * k / 6) for k in range(7)]
        pts = [(p[0] + 12 * math.sin(k * 0.9) * (k / 6), p[1] + 8 * math.cos(k * 1.3) * (k / 6), p[2]) for k, p in enumerate(pts)]
        b.tube(pts, [19, 16, 14, 12, 10, 8, 7], "M_Bark", seg=10, cap_start=True, cap_mat="M_EndGrain",
               ring_scale=lambda i, a: 1 + (0.25 if i == 0 else 0) * (1 + 0.5 * math.sin(4 * a)) + 0.04 * math.sin(9 * a))
        for k in range(6):   # dead branch stubs
            z = rnd.uniform(160, H - 40)
            a = rnd.uniform(0, 2 * math.pi)
            p0 = Vector((x0, 0, z))
            p1 = p0 + Vector((math.cos(a), math.sin(a), rnd.uniform(-0.2, 0.4))) * rnd.uniform(25, 70)
            b.tube([tuple(p0), tuple(p1)], [rnd.uniform(3.5, 5.5), 1.5], "M_Bark", seg=6)
        tops.append(Vector((x0, 0, 470 if s < 0 else 455)))
    A, B_ = tops[0] + Vector((10, 0, 0)), tops[1] - Vector((10, 0, 0))
    for T_, d in ((tops[0], 1), (tops[1], -1)):
        b.torus(tuple(T_), 13, 0.8, "M_Rope", seg=12, ring=4)
    line = sag_line(A, B_, 48, 14)
    rope(b, line, r=0.7)
    mid = line[7] + Vector((0, 0, -1))
    b.torus(tuple(mid + Vector((0, 0, -3))), 3, 0.7, "M_Galv", seg=10, ring=4, rot=(90, 90, 0))   # carabiner
    # drop line to the sack, and the tail running back down to a tie on the +X tree
    sack_top = Vector((mid.x + 2, 0, 330))
    rope(b, [mid + Vector((0, 0, -6)), sack_top + Vector((0, 0, 4))])
    rope(b, [mid + Vector((0, 0, -6)), mid.lerp(Vector((HANG_HALF - 16, 0, 140)), 0.5) + Vector((0, 4, -10)),
             Vector((HANG_HALF - 16, 0, 140))])
    b.torus((HANG_HALF, 0, 140), 13, 0.8, "M_Rope", seg=12, ring=4)
    b.torus((HANG_HALF, 0, 136), 13, 0.8, "M_Rope", seg=12, ring=4)
    # swollen sack, stained down one side; drips on the ground under it
    sc = Vector((sack_top.x, 0, 288))
    b.hull([(p[0] + rnd.uniform(-2, 2), p[1] + rnd.uniform(-2, 2), p[2] + rnd.uniform(-2, 2))
            for p in ell_pts(tuple(sc), 25, 22, 38, 10, 6)], "M_Canvas")
    b.lathe([(0, 0), (9, 0), (5, 10), (7, 16), (0, 16)], "M_Canvas", c=tuple(sack_top - Vector((0, 0, 14))), seg=10)
    b.torus(tuple(sack_top - Vector((0, 0, 6))), 6, 1, "M_Rope", seg=10, ring=4)
    # soaked bottom: a slightly larger shell over the lower part of the sack, plus one drip
    soak = [p for p in ell_pts(tuple(sc), 28, 25, 40.5, 14, 10) if p[2] < sc.z - 16]
    b.hull(soak + [(sc.x + 25.5 * math.cos(a), sc.y + 22.5 * math.sin(a), sc.z - 16) for a in [q * 0.5 for q in range(13)]],
           "M_Stain")
    b.tube([(sc.x + 3, sc.y, sc.z - 37), (sc.x + 3.5, sc.y, sc.z - 44), (sc.x + 3.5, sc.y, sc.z - 47)], [2.2, 1.2, 0.4],
           "M_Stain", seg=6)
    for k in range(5):
        x, y = sc.x + rnd.uniform(-25, 25), rnd.uniform(-20, 20)
        r = rnd.uniform(4, 12)
        slab(b, [(r * math.cos(a), r * 0.7 * math.sin(a)) for a in [2 * math.pi * q / 8 for q in range(8)]], 0.6,
             frame_map((x, y, 0.8), (1, 0, 0), (0, 1, 0)), "M_Stain")
    # torn sack on the ground below, tins spilled from it
    mp = frame_map((70, 45, 3), (math.cos(0.4), math.sin(0.4), 0), (-math.sin(0.4), math.cos(0.4), 0))
    slab(b, [(-35, -20), (-10, -28), (20, -18), (38, -6), (30, 8), (36, 20), (8, 26), (-12, 16), (-30, 24), (-40, 4)],
         3, mp, "M_Canvas")
    for k in range(6):
        x, y = 70 + rnd.uniform(30, 90), 45 + rnd.uniform(-40, 50)
        if rnd.random() < 0.5:
            b.cyl((x, y, 4.2), 4.2, 11, "X", "M_Galv", seg=10, rot=(0, rnd.uniform(0, 180), 0))
        else:
            b.box((x, y, 2), (12, 9, 4), "M_Galv", rot=(rnd.uniform(-10, 10), rnd.uniform(0, 180), 0))
    b.box((40, 90, 0.5), (14, 9, 0.6), "M_Paper", rot=(0, 30, 0))
    o = b.finish(smooth=35)
    for i, s in enumerate((-1, 1)):
        ucx(name, i, (s * HANG_HALF, 0, 300), (36, 36, 640))
    return o


# ---------------------------------------------------------------- item furniture
def build_footlocker(rnd):
    """Pivot = bottom centre, front faces +Y, flat lid top at 44 cm"""
    name = "SM_Camp_Footlocker"
    b = Builder(name, ["M_Paint", "M_Iron", "M_Rust", "M_Paper"])
    W, D, H = 90, 48, 44
    b.chamfer_box((0, 0, (H - 9) / 2), (W, D, H - 9), "M_Paint", bev=0.8)
    b.chamfer_box((0, 0, H - 4.5), (W + 1.5, D + 1.5, 9), "M_Paint", bev=0.8)      # lid, flat top = item surface
    for sx in (-1, 1):
        for sy in (-1, 1):
            for z in (0, H - 9):
                b.box((sx * (W / 2 - 3), sy * (D / 2 - 3), z + 4.5), (7.5, 7.5, 9.5), "M_Rust")
        b.box((sx * (W / 2 + 0.6), 0, H * 0.55), (1.5, 14, 4), "M_Iron")             # side handles
        b.tube([(sx * (W / 2 + 1.5), -7, H * 0.55), (sx * (W / 2 + 5), -5, H * 0.5), (sx * (W / 2 + 5), 5, H * 0.5),
                (sx * (W / 2 + 1.5), 7, H * 0.55)], [0.8] * 4, "M_Iron", seg=5)
    for x in (-W / 2 + 22, W / 2 - 22):                                               # hasps
        b.box((x, D / 2 + 1.2, H - 9), (7, 1.4, 12), "M_Rust")
    b.box((0, D / 2 + 0.4, H * 0.4), (34, 0.6, 9), "M_Paper")                        # stencilled name plate
    o = b.finish(smooth=35)
    ucx(name, 0, (0, 0, H / 2), (W + 4, D + 4, H))
    return o


# ---------------------------------------------------------------- clutter (module space, no collision)
def build_clutter(rnd):
    name = "SM_Camp_Clutter"
    b = Builder(name, ["M_Galv", "M_Iron", "M_Rust", "M_Paint", "M_Trim", "M_Canvas", "M_Cloth", "M_Glass", "M_Paper"])
    fx, fy = FIRE_C
    # coffee pot and cups by the fire
    px, py = fx + 75, fy - 40
    b.lathe([(0, 0), (9, 0), (10, 2), (7.5, 15), (5, 19), (3, 20), (0, 21)], "M_Galv", c=(px, py, 0), seg=14)
    b.tube([(px + 7, py, 9), (px + 13, py, 15), (px + 15, py, 19)], [1.4, 1.0, 0.9], "M_Galv", seg=6)
    b.tube([(px - 7, py, 15), (px - 13, py, 13), (px - 12, py, 5), (px - 8, py, 3)], [0.8] * 4, "M_Iron", seg=5)
    for k, (x, y, fallen) in enumerate(((fx + 95, fy + 10, False), (fx - 40, fy + 85, True), (fx + 40, fy + 95, False))):
        rot = (90, rnd.uniform(0, 360), 0) if fallen else (0, rnd.uniform(0, 360), 0)
        b.lathe([(0, 0), (4.2, 0), (4.6, 9), (4.2, 9), (3.8, 0.8), (0, 0.8)], "M_Paint", c=(x, y, 4.6 if fallen else 0),
                seg=12, rot=rot)
    for k in range(7):
        a = rnd.uniform(0, 2 * math.pi)
        r = rnd.uniform(90, 150)
        x, y = fx + math.cos(a) * r, fy + math.sin(a) * r
        if near_item(x, y):
            continue
        if rnd.random() < 0.6:
            b.cyl((x, y, 4.2), 4.2, 11, "X", "M_Galv", seg=10, rot=(0, rnd.uniform(0, 180), 0))
        else:
            b.box((x, y, 2), (12, 9, 4), "M_Galv", rot=(rnd.uniform(-10, 10), rnd.uniform(0, 180), 0))
    # frying pan upside down
    b.lathe([(0, 0), (12, 0), (14, 4.5), (13, 4.7), (11, 1), (0, 1)], "M_Iron", c=(fx - 20, fy - 95, 5), seg=16,
            rot=(180, 0, 0))
    b.box((fx + 2, fy - 105, 2), (22, 3, 1.6), "M_Iron", rot=(0, -25, 0))
    # backpack slumped by the sitting log
    bpx, bpy = fx - 175, fy + 120
    sq = lambda x, y, z: (x * (1 - 0.15 * z / 30), y, z)
    b.round_box((bpx, bpy, 22), (38, 26, 50), "M_Paint", r=9, rot=(-25, 30, 0), squash=sq)
    b.round_box((bpx - 6, bpy + 4, 40), (36, 22, 10), "M_Paint", r=4, rot=(-25, 30, 0))
    b.round_box((bpx + 9, bpy + 4, 14), (24, 10, 18), "M_Paint", r=4, rot=(-25, 30, 0))
    b.cyl((bpx - 2, bpy - 2, 54), 7, 40, "Y", "M_Cloth", seg=10, rot=(0, 30, 0))                 # bedroll on top
    # boots by the tent door, one fallen over
    dx, dy = tent_w(TR + 45, 25)
    for k, (ox, oy, roll) in enumerate(((0, 0, 0), (22, 30, 85))):
        yaw = TENT_YAW + 180 + rnd.uniform(-20, 20)
        R = _rot((0, yaw, roll))
        C = Vector((dx + ox, dy + oy, 0 if not roll else 6))
        for lc, d in (((4, 0, 2.5), (29, 11, 5)), ((2, 0, 9), (24, 10, 10)), ((-6, 0, 22), (12, 10.5, 20))):
            p = C + R @ Vector(lc)
            b.chamfer_box(tuple(p), d, "M_Trim", bev=2, rot=(0, yaw, roll))
    # knocked-over lantern in front of the shelter
    lantern(b, (-170, 70, 9), rot=(85, 200, 0))
    o = b.finish(smooth=35)
    return o


# ---------------------------------------------------------------- build / layout / export
def ensure_mats():
    for n, (c, r) in COLORS.items():
        m = ensure_material(n, c, r)
        m.diffuse_color = (*c, 0.28 if n == "M_Glass" else 1.0)


def build_all():
    global ROCK_BVH
    ROCK_BVH = None
    for o in [o for o in bpy.data.objects if o.name.startswith(tuple(NAMES)) or o.name.startswith(tuple("UCX_" + n for n in NAMES))]:
        bpy.data.objects.remove(o, do_unlink=True)
    ensure_mats()
    jobs = [(build_boulder, 4101), (build_shelter, 4102), (build_belltent, 4103), (build_firepit, 4104),
            (build_bearhang, 4105), (build_footlocker, 4106), (build_clutter, 4107)]
    out = []
    for fn, seed in jobs:
        random.seed(seed)
        out.append(fn(random.Random(seed)))
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_set(True)
            o.hide_render = True
    return out


LAYOUT = {   # module placement (UE cm, yaw deg): mesh -> list of placements
    "SM_Camp_Boulder": [((0, 0, 0), 0)],
    "SM_Camp_Shelter": [((0, 0, 0), 0)],
    "SM_Camp_Clutter": [((0, 0, 0), 0)],
    "SM_Camp_BellTent": [((TENT_C[0], TENT_C[1], 0), TENT_YAW)],
    "SM_Camp_Firepit": [((FIRE_C[0], FIRE_C[1], 0), 0)],
    "SM_Camp_BearHang": [((HANG_C[0], HANG_C[1], 0), HANG_YAW)],
    "SM_Camp_Footlocker": [((*tent_w(*FOOT_L), GSHEET), TENT_YAW)],
}
LAYOUT_PROPS = {   # existing shared props placed in the UE level (preview shows stand-in boxes)
    "SM_Prop_Crate_A": ((CRATE[0], CRATE[1], 0), 8, (80, 60, 62)),                      # item area 03 (62)
    "SM_Prop_BarrelWood": ((*tent_w(*BARREL_L), GSHEET), 0, (58, 58, 86)),                 # in the tent, item area 02
    "SM_Forest_Rock_D": ((FIRE_C[0] + 130, FIRE_C[1] + 95, 0), 20, (60, 50, 45)),       # seat by the fire
}


def preview_layout():
    col = bpy.data.collections.get("Camp_Preview")
    if not col:
        col = bpy.data.collections.new("Camp_Preview")
        bpy.context.scene.collection.children.link(col)
    for o in list(col.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    for n, places in LAYOUT.items():
        src = bpy.data.objects[n]
        for i, (loc, yaw) in enumerate(places):
            o = src if i == 0 else src.copy()
            if i:
                o.name = "Preview_%s_%d" % (n, i)
                col.objects.link(o)
            o.location = (loc[0] / 100, -loc[1] / 100, loc[2] / 100)
            o.rotation_euler = (0, 0, math.radians(-yaw))
    g = ensure_material("Preview_Ground", (0.06, 0.06, 0.045), 1.0)
    e = ensure_material("Preview_SlotEdge", (0.9, 0.7, 0.1), 0.6)
    p_mat = ensure_material("Preview_Prop", (0.3, 0.24, 0.16), 0.9)
    it = ensure_material("Preview_Item", (1.0, 0.45, 0.05), 0.5)
    for m in (g, e, p_mat, it):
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
    for n, (loc, yaw, d) in LAYOUT_PROPS.items():
        bpy.ops.mesh.primitive_cube_add(location=(loc[0] / 100, -loc[1] / 100, (loc[2] + d[2] / 2) / 100))
        c = bpy.context.active_object
        c.scale = (d[0] / 200, d[1] / 200, d[2] / 200)
        c.rotation_euler = (0, 0, math.radians(-yaw))
        c.name = "Preview_" + n
        c.data.materials.append(p_mat)
    for x, y, z in ITEM_SPOTS:
        bpy.ops.mesh.primitive_cube_add(location=(x / 100, -y / 100, (z + 6) / 100))
        c = bpy.context.active_object
        c.scale = (0.12, 0.12, 0.06)
        c.name = "Preview_ItemSpot"
        c.data.materials.append(it)
    for o in list(bpy.context.scene.collection.objects):
        if o.name.startswith("Preview_"):
            bpy.context.scene.collection.objects.unlink(o)
            col.objects.link(o)


VIEWS = [   # name, eye, target (UE cm), lens (0 = ortho plan)
    ("cs_entry", (1500, 300, 320), (-100, -150, 150), 24),
    ("cs_shelter", (120, 330, 170), (-450, -190, 120), 18),
    ("cs_shelter_in", (-260, -40, 165), (-600, -220, 50), 15),
    ("cs_scratch", (-20, -330, 200), (-250, -410, 195), 28),
    ("cs_tent", (900, 150, 260), (400, -300, 150), 22),
    ("cs_slash", (*tent_w(560 * math.cos(math.radians(-60)), 560 * math.sin(math.radians(-60))), 130),
     (*tent_w(275 * math.cos(math.radians(-67)), 275 * math.sin(math.radians(-67))), 90), 30),
    ("cs_gable", (*tent_w(500 * math.cos(math.radians(-35)), 500 * math.sin(math.radians(-35))), 330),
     (*tent_w(240 * math.cos(math.radians(-15)), 240 * math.sin(math.radians(-15))), 200), 30),
    ("cs_door",(*tent_w(TR + 420, 120), 190), (*tent_w(0, 0), 170), 22),
    ("cs_tent_in", (*tent_w(TR + 40, 0), 165), (*tent_w(-150, -40), 70), 14),
    ("cs_bear", (350, 250, 230), (0, 700, 330), 20),
    ("cs_back", (-1300, 700, 750), (-300, -250, 150), 24),
    ("cs_plan", (0, 0, 3000), (0, 0, 0), 0),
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
