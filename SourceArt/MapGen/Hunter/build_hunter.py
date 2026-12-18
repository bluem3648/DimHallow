"""Builds the abandoned hunter's workshop module meshes (S grade, 20 m slot), concept A "workshop + smokehouse".

A board-and-batten workshop shack (8 x 6 m, eaves 2.5 m, ridge 3.85 m, rusty corrugated roof with one sheet gone)
with a lean-to porch on the +X front. Three deer hang head-down from gambrels under the porch beam. Inside: skinning
table under a hook rail, reloading bench, trunk, gun rack (empty), antler mounts, pelts nailed to the walls. A small
blackened smokehouse stands in the +X+Y corner, hide stretching frames, a woodpile and a chopping block fill the yard.

Module space: origin = slot centre on the ground, front door faces +X, ridge runs along X.
SM_Hunter_Workshop and SM_Hunter_Clutter share the module origin: place them at (0, 0, 0), yaw 0. The other meshes
are placed by LAYOUT (UE cm, yaw deg); reused shared props by LAYOUT_PROPS.
    SM_Hunter_Workshop      floor, board walls, studs, roof, porch deck/posts/roof/beam with gambrel hooks, doors,
                            windows (broken / boarded), skinning table, hook rail, gun rack, shelf
    SM_Hunter_Clutter       antler mounts (inside and on the +X gable), wall pelts, hanging traps, jars and cartridge
                            boxes, lantern, buckets, knives and saw on the skinning table, bone pile. No collision
    SM_Hunter_Smokehouse    3 x 3 m blackened board hut, plank + torn tar-paper roof, vent, fire pit, smoked meat
                            on two rails. Origin = hut centre on the ground, door on -X
    SM_Hunter_Carcass_A     buck hung head-down from a gambrel, hide on. Origin = hook point
    SM_Hunter_Carcass_B     skinned doe (hide left on the head and lower legs), belly opened. Origin = hook point
    SM_Hunter_HideFrame_A   pole stretching frame with a laced deer hide, propped back. Origin = centre on ground,
                            hide faces +X
    SM_Hunter_HideFrame_B   the same frame with one upright snapped, a dark pelt half torn off its lacing
    SM_Hunter_Woodpile      split firewood stacked between stakes, a few logs rolled off. Origin = centre on ground
    SM_Hunter_ChoppingBlock stump block with an axe sunk in it, split wedges around
    SM_Hunter_ReloadBench   reloading bench, top 90 cm (item surface, left part), press on the right end, riser
                            shelf at the back. Pivot = bottom centre, front faces +Y
    SM_Hunter_Trunk         wooden trunk with iron straps, flat lid at 55 cm (item surface). Front faces +Y

Item areas (UE): on SM_Prop_Workbench and SM_Hunter_ReloadBench (on the -Y wall), on SM_Hunter_Trunk (-X wall) and
on SM_Prop_BarrelWood inside the smokehouse. See ITEM_SPOTS. Nothing hangs above them.

Run inside Blender after loading mapgen_blender.py, or headless:
    blender -b --python SourceArt/MapGen/Hunter/run_hunter.py
All sizes are UE cm (UE +Y), converted by Builder.finish().

Material slots (UE instances):
    M_Board -> MI_Wall_WoodGrey    M_Trim -> MI_Lib_WoodDark    M_Wood -> MI_Lib_Wood    M_Floor -> MI_Floor_Planks
    M_Rust -> MI_Lib_Rust          M_Iron -> MI_Lib_Iron        M_Galv -> MI_Lib_Galv    M_Rope -> MI_Lib_Rope
    M_Glass -> MI_Greenhouse_Glass M_Tar -> MI_Lib_Rubber       M_Stone -> MI_Lib_StoneDark
    M_Paper -> MI_Lib_PaintCream   M_Brass -> MI_Prop_Brass
    new: M_Soot -> MI_Hunter_Soot  M_Hide -> MI_Hunter_Hide     M_HideDark -> MI_Hunter_HideDark
         M_Meat -> MI_Hunter_Meat  M_Smoked -> MI_Hunter_Smoked  M_Bone -> MI_Hunter_Bone   M_Ash -> MI_Hunter_Ash
"""
import math
import os
import random
from mathutils import Vector, Matrix

if "Builder" not in globals():
    import bpy
    _here = os.path.dirname(os.path.abspath(__file__))
    exec(open(os.path.join(_here, "..", "Tools", "mapgen_blender.py"), encoding="utf-8").read())
import bmesh

_REPOS = [r"C:\Users\USER\Documents\GitHub\project-temp", r"D:\Unreal_Project\project-temp"]
REPO = next((p for p in _REPOS if os.path.isdir(p)), _REPOS[0])
OUT = os.path.join(REPO, "SourceArt", "MapGen", "Hunter")

# ---------------------------------------------------------------- workshop layout (outer stud faces)
X0, X1, Y0, Y1 = -700, 100, -600, 0
YR = (Y0 + Y1) / 2              # ridge line
FLOOR = 20                      # floor top
E, R = 250, 385                 # eaves (wall top) and ridge
STUD = 10                       # stud depth, the wall's inside face is 10 cm in from the outer face
DOOR_H = 205
FRONT_DOOR = (-210, -100)       # +X wall, y range
SIDE_DOOR = (-560, -450)        # +Y wall, x range
WIN = {                         # wall -> (u0, u1, z0, z1)
    "-Y": (-620, -500, 125, 205),
    "-X": (-330, -210, 115, 200),
    "+Y": (-260, -160, 115, 200),
    "+X": (-500, -400, 115, 200),
}
PX_DECK, PX_POST = 385, 365     # porch deck edge and post line
PORCH_BEAM_Z = 222              # porch beam underside; gambrel hooks hang from it
HOOKS_Y = (-530, -457, -385)   # clear of the knee braces either side of the posts
HOOK_Z = PORCH_BEAM_Z - 4      # S-hook top, hung from an eye bolt; the carcass origin is 16 cm lower
CARCASS_Z = HOOK_Z - 16
RAFTERS = [X0 + 6 + k * (X1 - X0 - 12) / 7 for k in range(8)]
TABLE = (-230, -300, 200, 90, 95)   # skinning table centre x, y, length, depth, height above floor
SMOKE_C, SMOKE_H = (450, 450), 150  # smokehouse centre and half size
ITEM_SPOTS = [(-560, -524, 110), (-355, -555, 110), (-662, -260, 75), (540, 540, 86)]

NAMES = ["SM_Hunter_Workshop", "SM_Hunter_Clutter", "SM_Hunter_Smokehouse", "SM_Hunter_Carcass_A",
         "SM_Hunter_Carcass_B", "SM_Hunter_HideFrame_A", "SM_Hunter_HideFrame_B", "SM_Hunter_Woodpile",
         "SM_Hunter_ChoppingBlock", "SM_Hunter_ReloadBench", "SM_Hunter_Trunk",
         "SM_Hunter_DoorFront", "SM_Hunter_DoorSide", "SM_Hunter_DoorSmoke"]
COLORS = {"M_Board": ((0.36, 0.34, 0.3), 0.9), "M_Trim": ((0.17, 0.12, 0.08), 0.85),
          "M_Wood": ((0.33, 0.25, 0.16), 0.9), "M_Floor": ((0.3, 0.23, 0.15), 0.85),
          "M_Rust": ((0.32, 0.15, 0.07), 0.85), "M_Iron": ((0.11, 0.11, 0.11), 0.6),
          "M_Galv": ((0.45, 0.46, 0.45), 0.6), "M_Rope": ((0.4, 0.32, 0.2), 0.95),
          "M_Glass": ((0.55, 0.68, 0.66), 0.1), "M_Tar": ((0.05, 0.05, 0.05), 0.8),
          "M_Stone": ((0.25, 0.24, 0.22), 0.95), "M_Paper": ((0.62, 0.57, 0.45), 0.9),
          "M_Brass": ((0.55, 0.42, 0.18), 0.5), "M_Soot": ((0.07, 0.06, 0.05), 0.95),
          "M_Hide": ((0.36, 0.24, 0.14), 0.95), "M_HideDark": ((0.12, 0.1, 0.08), 0.95),
          "M_Meat": ((0.33, 0.06, 0.05), 0.5), "M_Smoked": ((0.13, 0.05, 0.03), 0.6),
          "M_Bone": ((0.68, 0.63, 0.52), 0.8), "M_Ash": ((0.16, 0.15, 0.14), 1.0)}


def near_item(x, y, r=60):
    return any(math.hypot(x - ix, y - iy) < r for ix, iy, _ in ITEM_SPOTS)


# ---------------------------------------------------------------- small helpers
def beam(b, A, B, w, h, mat):
    """Rectangular member from A to B: w across (horizontal), h the other way"""
    A, B = Vector(A), Vector(B)
    d = (B - A).normalized()
    up = Vector((0, 0, 1)) if abs(d.z) < 0.95 else Vector((1, 0, 0))
    s = d.cross(up).normalized()
    t = s.cross(d).normalized()
    b.hull([tuple(P + s * sx * w / 2 + t * sz * h / 2) for P in (A, B) for sx in (-1, 1) for sz in (-1, 1)], mat)


def pane(b, corners, mat="M_Glass", th=0.6, n=None):
    """Flat plate through a planar polygon (glass pane). n: plate normal, if the first corners may be in line"""
    cs = [Vector(c) for c in corners]
    if n is None:
        n = (cs[1] - cs[0]).cross(cs[-1] - cs[0]).normalized()
    b.hull([tuple(c + n * s * th / 2) for c in cs for s in (-1, 1)], mat, uv_off=False)


def mapped_box(b, mp, c, d, mat):
    """Box given in a local frame (c, d), placed by the point map mp"""
    pts = [mp((c[0] + sx * d[0] / 2, c[1] + sy * d[1] / 2, c[2] + sz * d[2] / 2))
           for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)]
    b.hull([tuple(p) for p in pts], mat)


def frame_map(origin, u, v):
    """Point map for a flat part: local x along u, y along v, z along u x v"""
    o, u, v = Vector(origin), Vector(u).normalized(), Vector(v).normalized()
    w = u.cross(v).normalized()
    return lambda p: o + u * p[0] + v * p[1] + w * p[2]


def slab(b, pts2, th, mp, mat):
    """Flat plate with any (also concave) outline: pts2 = [(u, v), ...] in order, placed by the point map mp"""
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
    """Points on an ellipsoid (for hull: skulls, heads)"""
    pts = []
    for i in range(m + 1):
        e = -math.pi / 2 + math.pi * i / m
        for k in range(n):
            a = 2 * math.pi * k / n
            pts.append((c[0] + rx * math.cos(e) * math.cos(a), c[1] + ry * math.cos(e) * math.sin(a),
                        c[2] + rz * math.sin(e)))
    return pts


def chain_v(b, x, y, z_top, length, mat="M_Iron"):
    """Vertical chain hanging down from z_top"""
    n = max(1, int(length / 4.4))
    for i in range(n):
        b.torus((x, y, z_top - 2.6 - i * 4.4), 2.4, 0.55, mat, seg=8, ring=4, rot=(90, 90 * (i % 2), 0))


def s_hook(b, x, y, z, mat="M_Rust", flip=1):
    """S-hook hanging from (x, y, z)"""
    pts = [(x, y, z + 3), (x + 2.5 * flip, y, z + 1), (x + 2 * flip, y, z - 3), (x, y, z - 6), (x, y, z - 12),
           (x - 2 * flip, y, z - 16), (x - 5 * flip, y, z - 15), (x - 6 * flip, y, z - 11)]
    b.tube(pts, [0.6] * len(pts), mat, seg=6)


def antler(b, base, up, fwd, lat, size, mat="M_Bone", points=3):
    """One antler: main beam sweeping out, back and forward, tines rising off it"""
    up, fwd, lat = Vector(up).normalized(), Vector(fwd).normalized(), Vector(lat).normalized()
    B = Vector(base)
    s = size
    beam_pts = [B, B + up * 9 * s + lat * 6 * s - fwd * 2 * s, B + up * 20 * s + lat * 13 * s - fwd * 5 * s,
                B + up * 31 * s + lat * 15 * s + fwd * 3 * s, B + up * 37 * s + lat * 10 * s + fwd * 14 * s]
    b.tube([tuple(p) for p in beam_pts], [2.3 * s, 2.0 * s, 1.7 * s, 1.2 * s, 0.4 * s], mat, seg=6)
    brow = B + up * 4 * s + lat * 3 * s
    b.tube([tuple(brow), tuple(brow + fwd * 7 * s + up * 3 * s), tuple(brow + fwd * 11 * s + up * 7 * s)],
           [1.3 * s, 1.0 * s, 0.3 * s], mat, seg=5)
    for k in range(points):
        tf = 1 + 2.6 * (k + 0.5) / points
        i = int(tf)
        p = beam_pts[i].lerp(beam_pts[i + 1], tf - i)
        L = (12 - k * 2) * s
        b.tube([tuple(p), tuple(p + up * L * 0.55 + fwd * L * 0.25), tuple(p + up * L + fwd * L * 0.2)],
               [1.2 * s, 0.9 * s, 0.25 * s], mat, seg=5)


def skull(b, c, up, fwd, s=1.0, mat="M_Bone"):
    """Bleached deer skull, snout along fwd"""
    up, fwd = Vector(up).normalized(), Vector(fwd).normalized()
    lat = fwd.cross(up).normalized()
    C = Vector(c)
    pts = []
    for (o, rf, rl, ru) in (((0, 0, 0), 7, 6.5, 6), ((10, 0, -1), 5, 4, 4), ((19, 0, -2.5), 3, 2.6, 2.6)):
        cc = C + fwd * o[0] * s + up * o[2] * s
        for p in ell_pts((0, 0, 0), rf * s, rl * s, ru * s, 8, 4):
            pts.append(tuple(cc + fwd * p[0] + lat * p[1] + up * p[2]))
    b.hull(pts, mat)
    for side in (-1, 1):   # eye sockets as dark dents are not possible in a hull; add brow ridges
        q = C + fwd * 6 * s + lat * side * 5 * s + up * 3 * s
        b.hull(ell_pts(tuple(q), 2.2 * s, 1.5 * s, 1.2 * s, 6, 3), mat)
    return C + up * 5 * s - fwd * 2 * s, lat


def antler_mount(b, pos, nrm, s=1.0, points=3):
    """Skull and antlers on a plaque on a wall; nrm points away from the wall"""
    n = Vector(nrm).normalized()
    up = Vector((0, 0, 1))
    lat = up.cross(n).normalized()
    P = Vector(pos)
    mp = frame_map(P, lat, up)
    mapped_box(b, mp, (0, 0, 1.5), (26 * s, 34 * s, 3), "M_Trim")
    mapped_box(b, mp, (0, 0, 3.6), (22 * s, 30 * s, 1.2), "M_Trim")
    # skull hangs snout-down in front of the plaque
    top, _ = skull(b, P + n * 9 * s + up * 6 * s, n * 0.35 + up * 0.94, -up * 0.9 + n * 0.45, s * 0.9)
    for side in (-1, 1):
        antler(b, top + lat * side * 4.5 * s, up * 0.8 + n * 0.25, n, lat * side, s, points=points)


def hide_outline(L, W, rnd, jitter=0.05):
    """Flat deer-hide outline (u across, v along the spine, centred), neck at +v"""
    half = [(0, 0.5), (0.1, 0.49), (0.15, 0.4), (0.38, 0.39), (0.5, 0.31), (0.31, 0.25), (0.33, 0.02),
            (0.36, -0.2), (0.52, -0.29), (0.48, -0.37), (0.28, -0.33), (0.12, -0.44), (0.04, -0.5)]
    pts = []
    for u, v in half:
        pts.append((u * W * (1 + rnd.uniform(-jitter, jitter)), v * L * (1 + rnd.uniform(-jitter, jitter) * 0.5)))
    left = [(-u * W * (1 + rnd.uniform(-jitter, jitter)), v * L) for u, v in reversed(half[1:-1])]
    return pts + left


def bear_trap(b, c, rot, s=1.0):
    """Closed leg-hold trap: two jaws (ring), base plate, springs, chain stub. Lies in its local XY plane"""
    R_ = _rot(rot)
    C = Vector(c)

    def P(p):
        return tuple(C + R_ @ Vector((p[0] * s, p[1] * s, p[2] * s)))
    b.torus(c, 14 * s, 1.0 * s, "M_Rust", seg=16, ring=5, rot=rot)
    pts = [Vector(P((x, y, z))) for x in (-20, 20) for y in (-3, 3) for z in (-1, 1)]
    b.hull([tuple(p) for p in pts], "M_Rust")
    for side in (-1, 1):
        a = Vector(P((side * 17, 0, 0)))
        bb = Vector(P((side * 34, 0, 0)))
        beam(b, a, bb, 4 * s, 2 * s, "M_Rust")
    b.tube([P((0, -14, 0)), P((0, -20, -2)), P((1, -26, -1))], [0.6 * s] * 3, "M_Iron", seg=5)


# ---------------------------------------------------------------- board walls
def wmap(axis, fixed, s):
    """(u along the wall, n outward from the outer stud face, z) -> world point, and size swizzle"""
    if axis == "X":
        return (lambda u, n, z: (u, fixed + s * n, z)), (lambda du, dn, dz: (du, dn, dz))
    return (lambda u, n, z: (fixed + s * n, u, z)), (lambda du, dn, dz: (dn, du, dz))


def cut_ranges(u, z0, zt, openings):
    """Vertical board ranges at position u with the openings cut out"""
    ranges = [(z0, zt)]
    for (o0, o1, oz0, oz1) in openings:
        if o0 < u < o1:
            new = []
            for za, zb in ranges:
                if za < oz0:
                    new.append((za, min(zb, oz0)))
                if zb > oz1:
                    new.append((max(za, oz1), zb))
            ranges = new
    return [(a, b_) for a, b_ in ranges if b_ - a > 2]


def board_wall(b, rnd, axis, fixed, s, a0, a1, top, openings, mat="M_Board", z0=-4, dmg=0.12, studs=True,
               plate=True):
    """Board-and-batten wall on a stud frame. Boards (24 cm) on the outer face, battens over the joints, studs
    inside. Openings (u0, u1, z0, z1) are cut exactly: boards that straddle an edge are split there.
    top: fn(u) -> wall top (eaves or gable line). Damaged boards: bottom kicked out, top split off."""
    P, D = wmap(axis, fixed, s)
    BW = 24
    n = max(1, round((a1 - a0) / BW))
    bw = (a1 - a0) / n
    edges = sorted({e for o in openings for e in (o[0], o[1]) if a0 < e < a1})
    for i in range(n):
        ua, ub = a0 + i * bw, a0 + (i + 1) * bw
        cuts = [ua] + [e for e in edges if ua < e < ub] + [ub]
        for pa, pb in zip(cuts, cuts[1:]):
            u = (pa + pb) / 2
            w = pb - pa
            rs = cut_ranges(u, z0, top(u) - 1, openings)
            jit = rnd.uniform(0, 0.5)
            for k, (za, zb) in enumerate(rs):
                r = rnd.random()
                tooth = None
                if r < dmg * 0.6 and k == 0 and zb - za > 90 and w > 15:
                    cut = rnd.uniform(25, 70)
                    za += cut
                    tooth = (za, -1)
                elif r < dmg and k == len(rs) - 1 and zb - za > 90 and w > 15 and top(u) <= E + 1:
                    zb -= rnd.uniform(15, 45)
                    tooth = (zb, 1)
                b.box(P(u, 1.25 + jit, (za + zb) / 2), D(w - 0.6, 2.5, zb - za), mat)
                if tooth:   # jagged splinter left at the broken end
                    zz, sg = tooth
                    tu = u + rnd.uniform(-w / 4, w / 4)
                    b.hull([P(pa + 0.3, 0.2 + jit, zz), P(pb - 0.3, 0.2 + jit, zz), P(pa + 0.3, 2.3 + jit, zz),
                            P(pb - 0.3, 2.3 + jit, zz), P(tu, 1.25 + jit, zz + sg * rnd.uniform(8, 18))], mat)
        if i > 0 and rnd.random() > 0.08:   # batten over the joint
            for za, zb in cut_ranges(ua, z0 + 2, top(ua) - 3, openings):
                b.box(P(ua, 3.5, (za + zb) / 2), D(5, 2, zb - za), mat)
    if not studs:
        return
    # frame: corner studs, studs about every 60 cm outside openings, jambs, headers, sills, plates
    us = [a0 + 5, a1 - 5]
    u = a0 + 60
    while u < a1 - 30:
        if all(not (o[0] - 8 < u < o[1] + 8) for o in openings):
            us.append(u)
        u += 60
    for o in openings:
        us += [o[0] - 5, o[1] + 5]
    for u in us:
        zt = top(u) - (10 if plate else 2)
        b.box(P(u, -5, (FLOOR + zt) / 2), D(9, 10, zt - FLOOR), "M_Trim")
    for (o0, o1, oz0, oz1) in openings:
        b.box(P((o0 + o1) / 2, -5, oz1 + 5), D(o1 - o0 + 20, 10, 10), "M_Trim")
        if oz0 > FLOOR + 10:
            b.box(P((o0 + o1) / 2, -5, oz0 - 4), D(o1 - o0, 10, 8), "M_Trim")
        # outside casing
        b.box(P(o0 - 5, 4, (max(oz0, z0) + oz1) / 2), D(10, 3, oz1 - max(oz0, FLOOR - 2)), "M_Trim")
        b.box(P(o1 + 5, 4, (max(oz0, z0) + oz1) / 2), D(10, 3, oz1 - max(oz0, FLOOR - 2)), "M_Trim")
        b.box(P((o0 + o1) / 2, 4, oz1 + 5), D(o1 - o0 + 24, 3, 10), "M_Trim")
        if oz0 > FLOOR + 10:
            b.box(P((o0 + o1) / 2, 5, oz0 - 2), D(o1 - o0 + 20, 8, 4), "M_Trim")
    doors = [o for o in openings if o[2] <= FLOOR + 5]
    pe = sorted({a0, a1} | {e for o in doors for e in (o[0], o[1])})
    for pa, pb in zip(pe, pe[1:]):                                              # bottom plate, not across doors
        if not any(o[0] <= (pa + pb) / 2 <= o[1] for o in doors):
            b.box(P((pa + pb) / 2, -5, FLOOR + 4), D(pb - pa, 10, 8), "M_Trim")
    if plate:
        b.box(P((a0 + a1) / 2, -5, top(a0) - 5), D(a1 - a0, 10, 10), "M_Trim")   # top plate


def wall_ucx(cols, axis, fixed, s, a0, a1, openings, height):
    """Collision boxes for one wall: full height between openings, below/above each opening"""
    P, D = wmap(axis, fixed, s)
    edges = sorted({a0, a1} | {e for o in openings for e in (o[0], o[1])})
    for pa, pb in zip(edges, edges[1:]):
        u = (pa + pb) / 2
        op = next((o for o in openings if o[0] < u < o[1]), None)
        if op is None:
            cols.append((P(u, -2.75, height / 2), D(pb - pa, 14.5, height)))
            continue
        if op[2] > 25:
            cols.append((P(u, -2.75, op[2] / 2), D(pb - pa, 14.5, op[2])))
        cols.append((P(u, -2.75, (op[3] + height) / 2), D(pb - pa, 14.5, height - op[3])))


def leaf_ucx(cols, hinge, u, W, H, z0):
    """Collision box for an open door leaf running W from the hinge along u (horizontal)"""
    yaw = math.degrees(math.atan2(u[1], u[0]))
    cols.append(((hinge[0] + u[0] * W / 2, hinge[1] + u[1] * W / 2, z0 + H / 2), (W, 6, H), (0, yaw, 0)))


def door_leaf(b, rnd, mp, W, H, broken=None, mat="M_Board"):
    """Ledged and braced plank door. Local x across from the hinge, y up, z thickness"""
    n = max(4, round(W / 15))
    pw = W / n
    for k in range(n):
        h = H if k != broken else H * 0.62
        mapped_box(b, mp, (k * pw + pw / 2, h / 2, 0), (pw - 0.8, h, 2.5), mat)
    for yy in (22, H / 2, H - 22):
        mapped_box(b, mp, (W / 2, yy, -2.8), (W - 6, 12, 3), "M_Trim")
    for ya, yb in ((22, H / 2), (H / 2, H - 22)):
        beam(b, mp((8, ya + 6, -2.8)), mp((W - 8, yb - 6, -2.8)), 10, 3, "M_Trim")
    for yy in (22, H - 22):
        mapped_box(b, mp, (16, yy, -4.6), (32, 4, 1), "M_Iron")
    mapped_box(b, mp, (W - 10, H * 0.5, 2.4), (3, 12, 2.5), "M_Iron")      # latch


def build_door(name, W, H, broken=None, mat="M_Board"):
    """One door leaf as its own mesh (the game opens and closes it, ADoorActor). Origin on the hinge at the bottom,
    width along +Y, thickness along X"""
    b = Builder(name, [mat, "M_Trim", "M_Iron"])
    door_leaf(b, None, frame_map((0, 0, 0), (0, 1, 0), (0, 0, 1)), W, H, broken=broken, mat=mat)
    o = b.finish(smooth=35)
    ucx(name, 0, (0, W / 2, H / 2), (6, W, H))
    return o


def window(b, rnd, axis, fixed, s, o, state):
    """Window frame in an opening: casing is in board_wall; here the sash, mullions and glass.
    state: 'broken', 'cracked', 'boarded', 'empty'"""
    P, D = wmap(axis, fixed, s)
    u0, u1, z0, z1 = o
    um, zm = (u0 + u1) / 2, (z0 + z1) / 2
    for u in (u0 + 2.5, u1 - 2.5):
        b.box(P(u, 0, zm), D(5, 6, z1 - z0), "M_Trim")
    for z in (z0 + 2.5, z1 - 2.5):
        b.box(P(um, 0, z), D(u1 - u0, 6, 5), "M_Trim")
    if state != "empty":
        b.box(P(um, 0, zm), D(3, 4, z1 - z0 - 5), "M_Trim")
        b.box(P(um, 0, zm), D(u1 - u0 - 5, 4, 3), "M_Trim")
    q = [(u0 + 5, um - 1.5, z0 + 5, zm - 1.5), (um + 1.5, u1 - 5, z0 + 5, zm - 1.5),
         (u0 + 5, um - 1.5, zm + 1.5, z1 - 5), (um + 1.5, u1 - 5, zm + 1.5, z1 - 5)]
    for i, (a, bb, za, zb) in enumerate(q):
        cs = [Vector(P(a, 0, za)), Vector(P(bb, 0, za)), Vector(P(bb, 0, zb)), Vector(P(a, 0, zb))]
        if state == "cracked":
            pane(b, cs) if i != 2 else pane(b, [cs[0], cs[1], cs[1].lerp(cs[2], 0.5), cs[0].lerp(cs[2], 0.3)])
        elif state in ("broken", "boarded"):
            if rnd.random() < 0.55:   # a jagged piece left in the lower bar
                m = rnd.uniform(0.3, 0.7)
                pane(b, [cs[0], cs[1], cs[1].lerp(cs[2], rnd.uniform(0.2, 0.6)), cs[0].lerp(cs[1], m).lerp(
                    cs[3].lerp(cs[2], m), rnd.uniform(0.3, 0.8)), cs[0].lerp(cs[3], rnd.uniform(0.15, 0.5))])
    if state == "boarded":   # planks nailed across outside, one hanging off a nail
        for k, zz in enumerate((z0 + 20, zm + 2, z1 - 18)):
            if k == 1:
                c = P(um + 8, 6.5, zz - 6)
                b.box(c, D(u1 - u0 + 30, 2.5, 14), "M_Wood", rot=(0, 0, 0) if axis == "Y" else None)
                continue
            b.box(P(um, 6.5, zz), D(u1 - u0 + 34, 2.5, 14), "M_Wood")
    if state == "broken" and axis == "X":   # one plank across, diagonal
        A = Vector(P(u0 - 12, 6.5, z0 + 8))
        B = Vector(P(u1 + 12, 6.5, z1 - 8))
        beam(b, A, B, 2.5, 14, "M_Wood")


# ---------------------------------------------------------------- workshop shell
def roof_top(dy):
    """Top of the rafters at horizontal distance dy from the ridge"""
    return R - (R - E) * dy / (YR - Y0)


def build_workshop(rnd):
    name = "SM_Hunter_Workshop"
    b = Builder(name, ["M_Board", "M_Trim", "M_Wood", "M_Floor", "M_Rust", "M_Iron", "M_Glass", "M_Stone"])
    cols = []
    half = YR - Y0
    gable = lambda u: E + (R - E) * max(0.0, 1 - abs(u - YR) / half)
    flat = lambda u: E
    fd0, fd1 = FRONT_DOOR
    sd0, sd1 = SIDE_DOOR
    op = {
        "-Y": [WIN["-Y"]],
        "+Y": [(sd0, sd1, FLOOR - 2, FLOOR + DOOR_H), WIN["+Y"]],
        "-X": [WIN["-X"]],
        "+X": [(fd0, fd1, FLOOR - 2, FLOOR + DOOR_H), WIN["+X"]],
    }
    # floor slab (plank top) and walls
    b.box(((X0 + X1) / 2, YR, FLOOR / 2), (X1 - X0 - 2, Y1 - Y0 - 2, FLOOR), "M_Floor", side_mat="M_Wood")
    cols.append((((X0 + X1) / 2, YR, FLOOR / 2), (X1 - X0, Y1 - Y0, FLOOR)))
    board_wall(b, rnd, "X", Y0, -1, X0, X1, flat, op["-Y"])
    board_wall(b, rnd, "X", Y1, 1, X0, X1, flat, op["+Y"])
    board_wall(b, rnd, "Y", X0, -1, Y0, Y1, gable, op["-X"], plate=False)
    board_wall(b, rnd, "Y", X1, 1, Y0, Y1, gable, op["+X"], plate=False, dmg=0.05)
    wall_ucx(cols, "X", Y0, -1, X0, X1, op["-Y"], E)
    wall_ucx(cols, "X", Y1, 1, X0, X1, op["+Y"], E)
    wall_ucx(cols, "Y", X0, -1, Y0, Y1, op["-X"], E)
    wall_ucx(cols, "Y", X1, 1, Y0, Y1, op["+X"], E)
    for x in (X0, X1):   # corner boards
        for y in (Y0, Y1):
            sx, sy = (1 if x == X1 else -1), (1 if y == Y1 else -1)
            b.box((x + sx * 2.5, y + sy * 2.5, (E - 4) / 2), (13, 13, E + 4), "M_Trim")
    # windows
    window(b, rnd, "X", Y0, -1, WIN["-Y"], "broken")
    window(b, rnd, "X", Y1, 1, WIN["+Y"], "boarded")
    window(b, rnd, "Y", X0, -1, WIN["-X"], "empty")
    window(b, rnd, "Y", X1, 1, WIN["+X"], "cracked")
    # thresholds and steps
    b.box((X1 + 3, (fd0 + fd1) / 2, FLOOR - 1), (12, fd1 - fd0, 3), "M_Trim")
    b.box(((sd0 + sd1) / 2, Y1 + 18, 9), (sd1 - sd0 + 30, 32, 9), "M_Wood")             # side step plank on blocks
    for x in (sd0 - 5, sd1 + 5):
        b.box((x, Y1 + 18, 2.5), (14, 26, 5), "M_Stone")
    cols.append((((sd0 + sd1) / 2, Y1 + 18, 6.5), (sd1 - sd0 + 30, 32, 13)))
    # roof: rafters, collar ties, ridge beam, corrugated sheets
    run = half + 35
    ang = math.atan2(R - E, half)
    for x in RAFTERS:
        for s in (-1, 1):
            beam(b, (x, YR + s * run, E - 4 - 35 * math.tan(ang)), (x, YR, R - 6), 6, 14, "M_Trim")
    for x in RAFTERS[1:-1]:
        b.box((x, YR, E + 8), (8, Y1 - Y0 - 20, 12), "M_Trim")
    b.box(((X0 + X1) / 2, YR, R - 4), (X1 - X0 + 50, 8, 16), "M_Trim")
    Ls = math.hypot(run, run * math.tan(ang)) + 14
    nx = int(math.ceil((X1 - X0 + 50) / 70))
    x_first = X0 - 25 + 35
    miss_k = round((TABLE[0] + 35 - x_first) / 70)
    for s in (-1, 1):
        for k in range(nx):
            if s > 0 and k == miss_k:
                continue
            slip = 40 if (s < 0 and k == nx - 2) else 0    # one sheet slid down the slope, ridge gap above it
            d = run / 2 - 4 + slip * math.cos(ang)
            cz = roof_top(d) + 9 + (0.8 if slip else 0.4 * (k % 2))
            b.corrugated((x_first + 70 * k, YR + s * d, cz), 76, Ls, "M_Rust", amp=1.8, pitch=10,
                         rot=(s * (90 - math.degrees(ang)), 90, 0))
    b.hull([(xx, YR + s * 18, roof_top(18) + 11) for xx in (X0 - 30, X1 + 30) for s in (-1, 1)]
           + [(xx, YR, R + 14) for xx in (X0 - 30, X1 + 30)], "M_Rust")                     # ridge cap
    # porch: deck, steps, posts, beam, rafters, lean-to roof
    b.box(((X1 + PX_DECK) / 2, YR, 9), (PX_DECK - X1, Y1 - Y0 + 20, 18), "M_Floor", side_mat="M_Wood")
    cols.append((((X1 + PX_DECK) / 2, YR, 9), (PX_DECK - X1, Y1 - Y0 + 20, 18)))
    b.box((PX_DECK + 20, (fd0 + fd1) / 2, 4.5), (40, 180, 9), "M_Wood")
    cols.append(((PX_DECK + 20, (fd0 + fd1) / 2, 4.5), (40, 180, 9)))
    for y in (Y0 + 10, YR, Y1 - 10):
        b.chamfer_box((PX_POST, y, (18 + PORCH_BEAM_Z) / 2), (14, 14, PORCH_BEAM_Z - 18), "M_Trim", bev=1)
        cols.append(((PX_POST, y, (18 + PORCH_BEAM_Z) / 2), (14, 14, PORCH_BEAM_Z - 18)))
        for sy in (-1, 1):   # knee braces
            beam(b, (PX_POST, y + sy * 4, PORCH_BEAM_Z - 45), (PX_POST, y + sy * 45, PORCH_BEAM_Z + 2), 8, 8, "M_Trim")
    b.box((PX_POST, YR, PORCH_BEAM_Z + 8), (16, Y1 - Y0 + 40, 16), "M_Trim")
    pz0, pz1 = 272, PORCH_BEAM_Z + 22          # lean-to rafters: wall end, beam end
    for y in [Y0 - 10 + k * (Y1 - Y0 + 20) / 6 for k in range(7)]:
        beam(b, (X1 + 4, y, pz0), (PX_DECK + 15, y, pz1 - (PX_DECK + 15 - PX_POST) * (pz0 - pz1) / (PX_POST - X1)),
             6, 12, "M_Trim")
    b.box((X1 + 8, YR, pz0 - 2), (8, Y1 - Y0 + 20, 12), "M_Trim")    # ledger on the gable
    pang = math.atan2(pz0 - pz1, PX_POST - X1)
    pL = (PX_DECK + 30 - X1) / math.cos(pang)
    for k in range(10):
        y = Y0 - 25 + 35 + 70 * k
        if k == 8:
            continue                                                    # hole at the +Y corner
        cx = (X1 + PX_DECK + 30) / 2
        cz = pz0 + 8 - (cx - X1) * math.tan(pang) + 0.4 * (k % 2)
        b.corrugated((cx, y, cz), 76, pL, "M_Rust", amp=1.8, pitch=10, rot=(90 - math.degrees(pang), 0, 0))
    # gambrel hooks and chains under the porch beam
    for y in HOOKS_Y:
        b.torus((PX_POST, y, PORCH_BEAM_Z - 2), 2.4, 0.7, "M_Iron", seg=8, ring=4, rot=(90, 0, 0))
        s_hook(b, PX_POST, y, HOOK_Z - 3)
    # doors: the leaves are separate meshes (build_door). Drawn into a scrap builder here only so the random
    # wear of everything after them stays as it was
    scrap = Builder(name + "_scrap", ["M_Board", "M_Trim", "M_Iron"])
    th = math.radians(97)
    u = (math.sin(th), -math.cos(th), 0)
    mp = frame_map((X1 + 5, fd1 - 3, FLOOR + 1), u, (0, 0, 1))
    door_leaf(scrap, rnd, mp, fd1 - fd0 - 6, DOOR_H - 3)
    th2 = math.radians(72)
    u = (math.cos(th2), math.sin(th2), 0)
    mp = frame_map((sd0 + 3, Y1 + 5, FLOOR + 1), u, (0, 0, 1))
    door_leaf(scrap, rnd, mp, sd1 - sd0 - 6, DOOR_H - 3, broken=4)
    # skinning table with a hook rail above
    tx, ty, tl, td, th_ = TABLE
    tz = FLOOR + th_
    b.chamfer_box((tx, ty, tz - 4), (tl, td, 8), "M_Trim", bev=0.8)
    for sx in (-1, 1):
        for sy in (-1, 1):
            b.box((tx + sx * (tl / 2 - 10), ty + sy * (td / 2 - 8), (FLOOR + tz - 8) / 2), (10, 10, th_ - 8), "M_Wood")
        b.box((tx + sx * (tl / 2 - 10), ty, FLOOR + 22), (6, td - 20, 6), "M_Wood")
    b.box((tx, ty, FLOOR + 22), (tl - 24, 6, 6), "M_Wood")
    cols.append(((tx, ty, (FLOOR + tz) / 2), (tl, td, th_)))
    rx0, rx1 = RAFTERS[3], RAFTERS[5]
    b.cyl(((rx0 + rx1) / 2, ty, 215), 2.2, rx1 - rx0 + 10, "X", "M_Rust", seg=8, jitter=0)
    for x in (rx0, rx1):
        chain_v(b, x, ty, E + 2, E + 2 - 217)
    for x in (tx - 70, tx - 30, tx + 60):
        s_hook(b, x, ty, 213, flip=1 if x < tx else -1)
    # gun rack (empty) on the -X wall
    gx = X0 + STUD
    b.box((gx + 1.5, -470, 140), (3, 90, 90), "M_Trim")
    for z, notch in ((105, 8), (175, 6)):
        b.box((gx + 8, -470, z), (12, 90, 5), "M_Wood")
        for k in range(4):
            b.box((gx + 13.5, -470 - 33 + 22 * k, z + 4), (1.5, 6, 4), "M_Trim")
    # shelf on the +Y wall, over the hanging traps
    sy_ = Y1 - STUD
    for z in (150, 195):
        b.box((-65, sy_ - 13, z), (110, 26, 3), "M_Wood")
    for x in (-115, -15):
        beam(b, (x, sy_ - 1, 120), (x, sy_ - 22, 148), 3, 4, "M_Trim")
        b.box((x, sy_ - 1.5, 170), (4, 3, 100), "M_Trim")
    o = b.finish(smooth=35)
    for i, c in enumerate(cols):
        ucx(name, i, c[0], c[1], rot=c[2] if len(c) > 2 else None)
    return o


# ---------------------------------------------------------------- interior and yard clutter (no collision)
def jar(b, c, r, h, rnd):
    b.cyl((c[0], c[1], c[2] + h / 2), r, h, "Z", "M_Glass", seg=10, jitter=0)
    b.cyl((c[0], c[1], c[2] + h * 0.35), r * 0.86, h * 0.65, "Z", "M_Smoked", seg=10, jitter=0)
    b.cyl((c[0], c[1], c[2] + h + 0.8), r * 0.8, 1.6, "Z", "M_Rust", seg=10, jitter=0)


def bucket(b, c, rnd, fill="M_Smoked"):
    b.lathe([(0, 0), (11, 0), (14, 26), (14.6, 27), (13.8, 27), (10.4, 1.2), (0, 1.2)], "M_Galv", c=c, seg=16)
    b.cyl((c[0], c[1], c[2] + 12), 12.2, 1, "Z", fill, seg=16, jitter=0)
    a = rnd.uniform(0, 360)
    b.lathe([(14.5, 0), (15.2, 0), (15.2, 1), (14.5, 1)], "M_Iron", c=(c[0], c[1], c[2] + 26), axis="X",
            seg=12, closed=True, arc=(0, 180), rot=(0, a, 0))


def knife(b, c, yaw, L=26):
    mp = frame_map(c, (math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), 0), (-math.sin(math.radians(yaw)),
                                                                                       math.cos(math.radians(yaw)), 0))
    mapped_box(b, mp, (0, 0, 1.2), (L * 0.45, 2.6, 2.4), "M_Wood")
    b.hull([tuple(mp((L * 0.22, -1.3, 0.3))), tuple(mp((L * 0.22, 1.3, 0.3))), tuple(mp((L * 0.22, -1.3, 0.7))),
            tuple(mp((L * 0.22, 1.3, 0.7))), tuple(mp((L * 0.75, -1.6, 0.4))), tuple(mp((L * 0.75, -1.6, 0.6))),
            tuple(mp((L, 0.6, 0.5)))], "M_Iron")


def build_clutter(rnd):
    name = "SM_Hunter_Clutter"
    b = Builder(name, ["M_Trim", "M_Bone", "M_Hide", "M_HideDark", "M_Rust", "M_Iron", "M_Glass", "M_Smoked",
                       "M_Galv", "M_Wood", "M_Paper", "M_Brass", "M_Meat"])
    xi, yi = X0 + STUD, Y1 - STUD
    # antler mounts: over the reloading bench, over the front door inside, on the -X wall, three on the +X gable
    antler_mount(b, (-330, Y0 + STUD + 0.5, 205), (0, 1, 0), 1.0, 3)
    antler_mount(b, (X1 - STUD - 0.5, (FRONT_DOOR[0] + FRONT_DOOR[1]) / 2, 236), (-1, 0, 0), 0.8, 2)
    antler_mount(b, (xi + 0.5, -60, 185), (1, 0, 0), 1.15, 4)
    for y, z, s in ((YR, 318, 1.2), (YR - 100, 296, 0.85), (YR + 100, 296, 0.9)):
        antler_mount(b, (X1 + 5, y, z), (1, 0, 0), s, 3 if s > 1 else 2)
    # pelts nailed flat to the walls
    for (o, u, v, L, W, mat) in (((xi + 1, -120, 150), (0, 1, 0), (0, 0, 1), 120, 76, "M_Hide"),
                                 ((-360, yi - 1, 145), (-1, 0, 0), (0, 0.15, 1), 110, 70, "M_HideDark")):
        slab(b, hide_outline(L, W, rnd), 1.2, frame_map(o, u, v), mat)
    # traps hanging from nails under the shelf, one lying by the stove
    for x, z in ((-98, 112), (-40, 106)):
        bear_trap(b, (x, yi - 3, z), (90, 90, 0), 0.85)
    bear_trap(b, (-20, -470, FLOOR + 1.2), (0, 30, 0), 0.9)
    # shelf: jars of something dark, cartridge boxes, a tin
    for z in (151.5, 196.5):
        x = -112
        while x < -22:
            if rnd.random() < 0.6:
                r = rnd.uniform(4.5, 7)
                jar(b, (x + r, yi - 13 + rnd.uniform(-4, 4), z), r, rnd.uniform(12, 20), rnd)
                x += 2 * r + rnd.uniform(3, 8)
            else:
                b.box((x + 6, yi - 12, z + 3), (12, 8, 6), "M_Paper", rot=(0, rnd.uniform(-10, 10), 0))
                x += 15
    # lantern hanging off a collar tie
    lx, ly = RAFTERS[4], -200
    chain_v(b, lx, ly, E + 2, E + 2 - 212)
    b.cyl((lx, ly, 196), 6, 18, "Z", "M_Glass", seg=10, jitter=0)
    for z in (186, 206):
        b.cyl((lx, ly, z), 7.5, 3, "Z", "M_Rust", seg=10, jitter=0)
    b.lathe([(0, 0), (7.5, 0), (3, 6), (0, 7)], "M_Rust", c=(lx, ly, 207.5), seg=10)
    # skinning table: knives, bone saw, a skull, a scraped hide folded over the end
    tx, ty, tl, td, th_ = TABLE
    tz = FLOOR + th_
    knife(b, (tx - 40, ty - 20, tz), 15)
    knife(b, (tx - 10, ty - 25, tz), -8, 22)
    b.box((tx + 30, ty + 18, tz + 0.6), (40, 9, 1.2), "M_Iron", rot=(0, 12, 0))     # saw blade
    b.box((tx + 6, ty + 13, tz + 3), (12, 4, 6), "M_Wood", rot=(0, 12, 0))
    skull(b, (tx - 55, ty + 18, tz + 6), (0, 0, 1), (0.8, 0.3, -0.1), 0.95)
    mp = frame_map((tx + tl / 2 - 30, ty - td / 2 + 5, tz + 0.8), (0, 1, 0), (1, 0, 0))
    slab(b, [(0, 0), (td - 10, 0), (td - 7, 29.4), (4, 29.4)], 1.2, mp, "M_Hide")
    hang = frame_map((tx + tl / 2 + 0.6, ty - td / 2 + 5, tz), (0, 1, 0), (0, 0, -1))
    slab(b, [(0, 0), (td - 10, 0), (td - 16, 38), (td - 34, 52), (8, 44)], 1.2, hang, "M_Hide")
    # buckets: under the skinned carcass on the porch and by the table
    bucket(b, (PX_POST - 40, HOOKS_Y[1], 18), rnd)
    bucket(b, (tx + tl / 2 + 25, ty + 40, FLOOR), rnd)
    # bone pile behind the smokehouse
    for k in range(7):
        a = rnd.uniform(0, 2 * math.pi)
        r = rnd.uniform(0, 45)
        cx, cy = 230 + math.cos(a) * r, 760 + math.sin(a) * r
        if k < 2:
            skull(b, (cx, cy, 5), (0, 0, 1), (math.cos(a), math.sin(a), -0.2), 0.9)
        else:
            L = rnd.uniform(25, 40)
            d = Vector((math.cos(a + 1.3), math.sin(a + 1.3), 0))
            p0 = Vector((cx, cy, 2.5)) - d * L / 2
            p1 = p0 + d * L
            b.tube([tuple(p0), tuple((p0 + p1) / 2 + Vector((0, 0, 0.5))), tuple(p1)], [2.6, 1.6, 2.6], "M_Bone",
                   seg=6, cap_start=True)
    for k in range(3):
        a = rnd.uniform(0, 2 * math.pi)
        base = Vector((230 + math.cos(a) * 30, 760 + math.sin(a) * 30, 2))
        antler(b, base, (math.cos(a), math.sin(a), 0.25), (math.cos(a + 1.5), math.sin(a + 1.5), 0), (0, 0, 1),
               0.9, points=2)
    o = b.finish(smooth=40)
    return o


# ---------------------------------------------------------------- smokehouse
def build_smokehouse(rnd):
    name = "SM_Hunter_Smokehouse"
    b = Builder(name, ["M_Soot", "M_Trim", "M_Tar", "M_Stone", "M_Ash", "M_Smoked", "M_Iron", "M_Rust", "M_Bone"])
    H = SMOKE_H
    E2, R2 = 205, 300
    DW = 46
    cols = []
    gable = lambda u: E2 + (R2 - E2) * max(0.0, 1 - abs(u) / H)
    flat = lambda u: E2
    door = [(-DW, DW, -4, 188)]
    global FLOOR
    keep = FLOOR
    FLOOR = 0                     # earth floor
    board_wall(b, rnd, "X", -H, -1, -H, H, flat, [], mat="M_Soot", dmg=0.1)
    board_wall(b, rnd, "X", H, 1, -H, H, flat, [], mat="M_Soot", dmg=0.1)
    board_wall(b, rnd, "Y", -H, -1, -H, H, gable, door, mat="M_Soot", dmg=0.05, plate=False)
    board_wall(b, rnd, "Y", H, 1, -H, H, gable, [], mat="M_Soot", dmg=0.08, plate=False)
    FLOOR = keep
    wall_ucx(cols, "X", -H, -1, -H, H, [], E2)
    wall_ucx(cols, "X", H, 1, -H, H, [], E2)
    wall_ucx(cols, "Y", -H, -1, -H, H, door, E2)
    wall_ucx(cols, "Y", H, 1, -H, H, [], E2)
    for x in (-H, H):
        for y in (-H, H):
            b.box((x + math.copysign(2.5, x), y + math.copysign(2.5, y), E2 / 2 - 2), (12, 12, E2 + 4), "M_Trim")
    # roof: rafters, planks along the slope, torn tar paper
    ang = math.atan2(R2 - E2, H)
    run = H + 25
    for x in (-H + 5, -50, 50, H - 5):
        for s in (-1, 1):
            beam(b, (x, s * run, E2 - 25 * math.tan(ang) - 2), (x, 0, R2 - 4), 6, 12, "M_Trim")
    b.box((0, 0, R2 - 3), (2 * H + 40, 8, 12), "M_Trim")
    Ls = run / math.cos(ang) + 6
    RL = 2 * H + 44
    for s in (-1, 1):
        # slope frame: local x along the ridge from one gable end, y up the slope from the eave, z out of the roof
        ux = -1 if s > 0 else 1
        mp = frame_map((-ux * (H + 22), s * run, E2 - 25 * math.tan(ang) + 5), (ux, 0, 0),
                       (0, -s * math.cos(ang), math.sin(ang)))
        x = 0
        while x < RL:
            w = rnd.uniform(18, 26)
            if not (s > 0 and abs(x - 90) < 14):           # one plank gone: a smoke gap
                mapped_box(b, mp, (x + w / 2, Ls / 2, 1.25), (w - 0.8, Ls, 2.5), "M_Soot")
            x += w
        tar = [(0, 0), (RL, 0), (RL, Ls * 0.55), (RL - 34, Ls * 0.7), (RL - 74, Ls * 0.62),
               (RL - 104, Ls * 0.98), (10, Ls * 0.98), (0, Ls * 0.8)] if s < 0 else \
              [(0, 0), (60, 0), (52, Ls * 0.3), (75, Ls * 0.42), (110, 0), (RL, 0), (RL, Ls * 0.98),
               (130, Ls * 0.98), (0, Ls * 0.98)]
        slab(b, tar, 0.6, lambda p, mp=mp: mp((p[0], p[1], p[2] + 2.9)), "M_Tar")
        if s > 0:   # torn flap hanging over the eave where the tar paper is missing
            fl = frame_map(tuple(mp((62, 0, 3))), (ux, 0, 0), (0, 0.3, -1))
            slab(b, [(0, 0), (46, 0), (40, 30), (18, 38), (4, 24)], 0.6, fl, "M_Tar")
    # vent on the ridge
    b.box((10, 0, R2 + 14), (36, 36, 26), "M_Soot")
    b.hull([(10 + sx * 26, sy * 26, R2 + 28) for sx in (-1, 1) for sy in (-1, 1)] + [(10 + sx * 26, 0, R2 + 42)
                                                                                     for sx in (-1, 1)], "M_Soot")
    # door leaf: separate mesh, see build_door
    scrap = Builder(name + "_scrap", ["M_Soot", "M_Trim", "M_Iron"])
    th = math.radians(115)
    u = (-math.sin(th), math.cos(th), 0)
    mp = frame_map((-H - 4, -DW + 3, 2), u, (0, 0, 1))
    door_leaf(scrap, rnd, mp, 2 * DW - 6, 184, mat="M_Soot")
    print("SMOKEDOOR hinge", -H - 4, -DW + 3, 2)
    # fire pit: stone ring with ash and charred ends
    fx, fy = 40, -40
    for k in range(10):
        a = 2 * math.pi * k / 10 + rnd.uniform(-0.1, 0.1)
        c = (fx + 38 * math.cos(a), fy + 38 * math.sin(a), 4)
        b.hull([(p[0] + rnd.uniform(-1.5, 1.5), p[1] + rnd.uniform(-1.5, 1.5), max(-2.0, p[2]))
                for p in ell_pts(c, rnd.uniform(8, 11), rnd.uniform(6, 8), rnd.uniform(6, 9), 7, 3)], "M_Stone")
    b.mound((fx, fy, 0), 32, 30, 6, "M_Ash", rnd)
    for k in range(4):
        a = rnd.uniform(0, 2 * math.pi)
        p0 = Vector((fx + math.cos(a) * 6, fy + math.sin(a) * 6, 6))
        p1 = p0 + Vector((math.cos(a), math.sin(a), 0.1)) * rnd.uniform(25, 40)
        b.tube([tuple(p0), tuple(p1)], [3, 3.5], "M_Smoked", seg=6, cap_start=True)
    # rails across the hut with smoked strips and a whole leg
    for ry in (-75, 0):
        b.cyl((0, ry, 186), 2.5, 2 * H - 6, "X", "M_Trim", seg=8)
        x = -H + 25
        while x < H - 25:
            if rnd.random() < 0.7:
                Lm = rnd.uniform(35, 65)
                wm = rnd.uniform(6, 11)
                mp = frame_map((x, ry + 1.5, 186), (1, 0, 0), (0, 0, -1))
                slab(b, [(-wm / 2, 0), (wm / 2, 0), (wm / 2 + 1, Lm * 0.6), (wm / 3, Lm), (-wm / 3, Lm * 0.95),
                         (-wm / 2 - 1, Lm * 0.5)], rnd.uniform(1.5, 3), mp, "M_Smoked")
                b.cyl((x, ry, 184), 1.2, 6, "Z", "M_Iron", seg=5, jitter=0)
            x += rnd.uniform(14, 22)
    lx, ly = -40, 60                                                    # smoked haunch on a hook
    b.cyl((lx, ly, 196), 0.8, 20, "Z", "M_Iron", seg=5, jitter=0)
    b.lathe([(0, 0), (3, 2), (12, 14), (14, 28), (9, 42), (3, 48), (0, 50)], "M_Smoked", c=(lx, ly, 136), seg=12,
            ring_scale=lambda i, a: 1 / math.sqrt(math.cos(a) ** 2 + (math.sin(a) / 0.75) ** 2))
    b.tube([(lx, ly, 186), (lx, ly, 194)], [2.4, 2.0], "M_Bone", seg=6, cap_start=True)
    o = b.finish(smooth=35)
    for i, c in enumerate(cols):
        ucx(name, i, c[0], c[1], rot=c[2] if len(c) > 2 else None)
    return o


# ---------------------------------------------------------------- carcasses (origin = hook point, head down)
def _body_scale(i, a):
    return 1 / math.sqrt(math.cos(a) ** 2 + (math.sin(a) / 0.7) ** 2)


def build_carcass(rnd, name, skinned):
    b = Builder(name, ["M_Hide", "M_Meat", "M_Smoked", "M_Bone", "M_Iron", "M_Rust"])
    body = "M_Meat" if skinned else "M_Hide"
    S = 0.8
    # Hung by the hocks: the gambrel runs through both hocks, the cannon bones and hooves stick up past it in a
    # wide V, the hams hang below. Belly faces +X, back -X, head at the bottom with the neck bent toward +X.
    b.cyl((0, 0, -9), 1.6, 70, "Y", "M_Rust", seg=8, jitter=0)
    b.torus((0, 0, -3), 3.2, 0.8, "M_Rust", seg=10, ring=4, rot=(90, 90, 0))
    for s in (-1, 1):
        b.cyl((0, s * 33, -9), 2.2, 4, "Y", "M_Rust", seg=8, jitter=0)
    for s in (-1, 1):
        cannon = [(0, s * 28, -12), (-1, s * 34, -2), (-2, s * 39, 7)]
        b.tube(cannon, [4.2, 3.0, 2.7], "M_Hide", seg=7)
        b.hull(ell_pts((-2, s * 40.5, 10), 2.4, 2.2, 4, 6, 3) + ell_pts((-1, s * 42, 14), 1.6, 1.8, 1.4, 6, 2),
               "M_Smoked")                                                                   # hooves splayed up
        b.hull(ell_pts((-2, s * 28, -12), 4.5, 3.6, 5, 6, 3), "M_Hide")                     # hock knob
        ham = [(-2, s * 27, -14), (1, s * 23, -28), (3, s * 17, -42), (3, s * 10, -54)]
        b.tube(ham, [4.5, 8, 12, 15], body, seg=10)
    # body: long barrel, deep chest, hams wider than the shoulders
    prof = [(0, -46), (12, -48), (19, -58), (22, -74), (22, -96), (23, -114), (21, -130), (16, -142), (9, -150),
            (0, -152)]
    b.lathe(prof, body, c=(3, 0, 0), seg=18, ring_scale=_body_scale)
    if skinned:   # opened belly: dark cavity strip on the +X side, a pale membrane line down the back
        mp = frame_map((25.2, 0, -62), (0, 0, -1), (0, 1, 0))
        slab(b, [(0, -3), (16, -7), (52, -9), (74, -3), (74, 3), (52, 9), (16, 7), (0, 3)], 2, mp, "M_Smoked")
        mp = frame_map((-18.6, 0, -60), (0, 0, -1), (0, 1, 0))
        slab(b, [(0, -2), (80, -2), (80, 2), (0, 2)], 1, mp, "M_Bone")
    else:         # tail
        b.hull(ell_pts((-16, 0, -45), 3, 5, 9, 6, 3), "M_Hide")
    # long neck curving toward +X, head hanging snout-down (hide stays on the head of the skinned one)
    neck = [(4, 0, -144), (8, 0, -160), (13, 0, -174), (17, 0, -184)]
    b.tube(neck, [11, 8.5, 7, 6.5], body, seg=10)
    if skinned:
        b.tube(neck[2:], [7.2, 6.8], "M_Hide", seg=10)
    hc = Vector((20, 0, -190))
    snout = Vector((0.45, 0, -1)).normalized()
    head = ell_pts(tuple(hc), 7, 6.5, 7.5, 8, 4) + ell_pts(tuple(hc + snout * 16), 3.4, 3.4, 3.6, 6, 3)
    b.hull(head, "M_Hide")
    b.hull(ell_pts(tuple(hc + snout * 19), 2.2, 2.4, 1.6, 6, 3), "M_Smoked")                 # nose
    for s in (-1, 1):
        e0 = hc + Vector((-4, s * 5, 2))
        b.hull([tuple(e0), tuple(e0 + Vector((0, s * 2, -2))), tuple(e0 + Vector((-9, s * 10, 4))),
                tuple(e0 + Vector((-13, s * 9, 7))), tuple(e0 + Vector((-5, s * 4, 3))), tuple(e0 + Vector((-1, 0, 1)))],
               "M_Hide")                                                                       # ears, splayed back
        b.hull(ell_pts(tuple(hc + snout * 7 + Vector((2, s * 5.5, 0))), 1.2, 0.8, 1.3, 5, 2), "M_Smoked")
    # front legs hanging limp toward +X, knees bent, hooves past the head
    for s in (-1, 1):
        pts = [(9, s * 12, -128), (16, s * 15, -146), (22, s * 16, -162), (24, s * 16, -180), (27, s * 15, -198)]
        if skinned:
            b.tube(pts[:3], [8, 5.5, 3.6], "M_Meat", seg=8)
            b.tube(pts[2:], [3.6, 2.9, 2.6], "M_Hide", seg=7)
        else:
            b.tube(pts, [8, 5.5, 3.5, 2.9, 2.6], "M_Hide", seg=8)
        b.hull(ell_pts((28, s * 15, -203), 2.4, 2.2, 4.5, 6, 3), "M_Smoked")
    if not skinned:   # buck: antlers sweep back (-X) from the top of the skull
        top = hc + Vector((-6, 0, 3))
        for s in (-1, 1):
            antler(b, top + Vector((0, s * 4, 0)), (-1, 0, 0.35), (0.35, 0, -1), (0, s, 0), 0.85, points=3)
    bmesh.ops.scale(b.bm, vec=(S, S, S), verts=b.bm.verts)
    o = b.finish(smooth=40)
    ucx(name, 0, (8 * S, 0, -120 * S), (52 * S, 40 * S, 170 * S))
    return o


# ---------------------------------------------------------------- yard props
def build_hideframe(rnd, name, torn):
    """Stretching frame in the local YZ plane, hide on the +X face, leaning back toward -X"""
    b = Builder(name, ["M_Wood", "M_Rope", "M_Hide", "M_HideDark"])
    lean = math.radians(14 if not torn else 20)
    up = Vector((-math.sin(lean), 0, math.cos(lean)))
    W, Hh = 150, 220

    def P(y, h, n=0.0):
        return Vector((0, y, 0)) + up * h + Vector((math.cos(lean), 0, math.sin(lean))) * n
    for s in (-1, 1):
        if torn and s > 0:   # snapped upright: lower stub and the upper part hanging off the crossbar
            b.tube([tuple(P(s * W / 2, -8)), tuple(P(s * W / 2, 95))], [4.5, 4.2], "M_Wood", seg=8, cap_start=True)
            b.tube([tuple(P(s * W / 2, 150) + Vector((0, 8, 0))), tuple(P(s * W / 2 + 14, 104, 6))], [4.0, 4.2],
                   "M_Wood", seg=8, cap_start=True)
        else:
            b.tube([tuple(P(s * W / 2, -8)), tuple(P(s * W / 2, Hh))], [4.5, 3.8], "M_Wood", seg=8, cap_start=True)
    for h in (35, Hh - 20):
        b.tube([tuple(P(-W / 2 - 12, h, -5)), tuple(P(W / 2 + 12, h, -5))], [3.4, 3.2], "M_Wood", seg=8,
               cap_start=True)
        for s in (-1, 1):
            b.torus(tuple(P(s * W / 2, h, -2)), 5, 1, "M_Rope", seg=10, ring=4, rot=(0, 0, 90))
    for s in (-1, 1):   # back props
        top = P(s * (W / 2 - 10), Hh - 30, -6)
        b.tube([tuple(top), (-110, s * (W / 2 - 18), -3)], [3.2, 3.6], "M_Wood", seg=7, cap_start=True)
    # hide laced in the frame
    mat = "M_HideDark" if torn else "M_Hide"
    L, Wd = (150, 105) if not torn else (165, 100)
    outline = hide_outline(L, Wd, rnd)
    cen = (0, 128)
    mp = lambda p: P(p[0] + cen[0], p[1] + cen[1], 2 + p[2])
    if torn:   # lower half has ripped off the lacing and folds forward
        upper = [p for p in outline if p[1] > -0.1 * L]
        upper = [(upper[0][0], -0.1 * L)] + upper + [(upper[-1][0], -0.1 * L)] if upper else upper
        slab(b, outline, 1.3, lambda p: mp((p[0], p[1], p[2] + (0 if p[1] > -0.1 * L else
                                                                    (-0.1 * L - p[1]) * 0.55))), mat)
    else:
        slab(b, outline, 1.3, mp, mat)
    for (u, v) in outline[::2]:
        if torn and v < -0.1 * L:
            continue
        a = mp((u, v, 0))
        # lace to the nearest frame member
        targets = [P(math.copysign(W / 2, u), cen[1] + v, -1), P(u + cen[0], 35 if v < 0 else Hh - 20, -4)]
        t = min(targets, key=lambda q: (q - a).length)
        if (t - a).length < 70:
            b.tube([tuple(a), tuple(t)], [0.45, 0.45], "M_Rope", seg=4)
    o = b.finish(smooth=40)
    ucx(name, 0, (-40, 0, 110), (90, W + 20, 220))
    return o


def build_woodpile(rnd):
    name = "SM_Hunter_Woodpile"
    b = Builder(name, ["M_Wood", "M_Trim"])
    L, D = 260, 52
    for s in (-1, 1):
        for y in (-D / 2 + 4, D / 2 - 4):
            b.tube([(s * (L / 2 + 6), y, -10), (s * (L / 2 + 7), y, 135)], [4, 3.4], "M_Trim", seg=7, cap_start=True)
    z = 6
    row = 0
    while z < 118:
        x = -L / 2 + rnd.uniform(4, 10)
        while x < L / 2 - 6:
            r = rnd.uniform(6, 9)
            if row > 9 and x > L / 2 - 70:          # the top courses have slumped at the +X end
                break
            seg = rnd.choice((3, 4, 5))
            b.cyl((x + r, rnd.uniform(-2, 2), z + r * 0.8), r, D + rnd.uniform(-6, 6), "Y", "M_Wood", seg=seg,
                  rot=(rnd.uniform(0, 360), rnd.uniform(-4, 4), 0), jitter=0.15)
            x += 2 * r * 0.95
        z += 13
        row += 1
    for k in range(7):                               # logs rolled off the end
        x = L / 2 - 30 + rnd.uniform(0, 70)
        y = rnd.uniform(D / 2, D / 2 + 70)
        r = rnd.uniform(6, 9)
        b.cyl((x, y, r * 0.75), r, rnd.uniform(40, 50), "Y", "M_Wood", seg=rnd.choice((3, 4, 5)),
              rot=(rnd.uniform(0, 360), rnd.uniform(0, 180), 0), jitter=0.15)
    o = b.finish(smooth=30)
    ucx(name, 0, (0, 0, 62), (L + 16, D + 6, 124))
    return o


def build_chopping_block(rnd):
    name = "SM_Hunter_ChoppingBlock"
    b = Builder(name, ["M_Wood", "M_Trim", "M_Iron", "M_Rust"])
    H = 52
    bark = lambda i, a: 1 + 0.06 * math.sin(9 * a) + (0.18 if i == 0 else 0) * (1 + 0.4 * math.sin(3 * a))
    b.tube([(0, 0, -4), (0, 0, 8), (0, 0, H * 0.6), (0, 0, H)], [33, 31, 30, 30], "M_Trim", seg=16, ring_scale=bark,
           cap_mat="M_Wood")
    b.cyl((0, 0, H + 0.5), 28, 1, "Z", "M_Wood", seg=16, jitter=0.02)
    # axe sunk in the top, handle up toward +X
    hx, hz = 6, H + 1
    b.hull([(hx - 9, -1.6, hz - 6), (hx + 9, -1.6, hz - 6), (hx - 9, 1.6, hz - 6), (hx + 9, 1.6, hz - 6),
            (hx - 6, -2.4, hz + 6), (hx + 6, -2.4, hz + 6), (hx - 6, 2.4, hz + 6), (hx + 6, 2.4, hz + 6),
            (hx - 3, -3, hz + 12), (hx + 3, -3, hz + 12), (hx - 3, 3, hz + 12), (hx + 3, 3, hz + 12)], "M_Rust")
    b.tube([(hx, 0, hz + 9), (hx + 22, 0, hz + 30), (hx + 46, 0, hz + 48), (hx + 54, 0, hz + 54)], [1.8, 1.7, 1.8, 2.2],
           "M_Wood", seg=7, cap_start=True)
    # split pieces and two rounds waiting
    for k in range(8):
        a = rnd.uniform(0, 2 * math.pi)
        r = rnd.uniform(45, 95)
        b.cyl((math.cos(a) * r, math.sin(a) * r, 6), rnd.uniform(5, 8), rnd.uniform(35, 48), "X", "M_Wood", seg=3,
              rot=(0, rnd.uniform(0, 360), rnd.uniform(0, 360)), jitter=0.2)
    for (x, y) in ((-70, 40), (-60, -55)):
        b.tube([(x, y, 0), (x, y, 42)], [20, 19], "M_Trim", seg=12, ring_scale=lambda i, a: 1 + 0.05 * math.sin(9 * a),
               cap_mat="M_Wood")
    o = b.finish(smooth=35)
    ucx(name, 0, (0, 0, H / 2), (64, 64, H))
    return o


# ---------------------------------------------------------------- item furniture
def build_reload_bench(rnd):
    """Pivot = bottom centre, front faces +Y. Top 90 cm is one flush board; the press sits on the +X end"""
    name = "SM_Hunter_ReloadBench"
    b = Builder(name, ["M_Wood", "M_Trim", "M_Iron", "M_Rust", "M_Paper", "M_Brass", "M_Galv"])
    W, D, T = 140, 60, 90
    b.chamfer_box((0, 0, T - 2.5), (W, D, 5), "M_Wood", bev=0.6)
    for sx in (-1, 1):
        for sy in (-1, 1):
            b.box((sx * (W / 2 - 5), sy * (D / 2 - 5), (T - 5) / 2), (7, 7, T - 5), "M_Trim")
    b.box((0, 0, 22), (W - 14, D - 14, 2.5), "M_Wood")                          # lower shelf
    b.box((0, D / 2 - 5, T - 12), (W - 14, 3, 14), "M_Trim")                    # front apron
    # riser at the back with a narrow shelf
    b.box((0, -D / 2 + 2, T + 30), (W, 3, 60), "M_Trim")
    b.box((0, -D / 2 + 9, T + 34), (W, 12, 2), "M_Wood")
    for sx in (-1, 1):
        b.box((sx * (W / 2 - 2), -D / 2 + 8, T + 17), (3, 12, 34), "M_Trim")
    for k in range(5):
        b.box((-55 + k * 16 + rnd.uniform(-2, 2), -D / 2 + 9, T + 35 + 3.5), (13, 9, 7), "M_Paper",
              rot=(0, rnd.uniform(-6, 6), 0))
    # press on the right end: base, cast frame, ram, handle
    px = W / 2 - 18
    b.box((px, 4, T + 1.5), (24, 18, 3), "M_Iron")
    b.chamfer_box((px, -2, T + 18), (9, 8, 30), "M_Iron", bev=1)
    b.chamfer_box((px, 4, T + 33), (14, 18, 8), "M_Iron", bev=1)
    b.cyl((px, 6, T + 18), 2.2, 22, "Z", "M_Rust", seg=8, jitter=0)
    b.tube([(px + 7, 4, T + 33), (px + 14, 14, T + 38), (px + 16, 30, T + 52)], [1.2, 1.1, 1], "M_Iron", seg=6)
    b.hull(ell_pts((px + 16, 30, T + 54), 2.4, 2.4, 3.4, 6, 3), "M_Wood")
    # under the top: powder cans and a crate of empty cases
    for k, x in enumerate((-50, -34, -18)):
        b.cyl((x, 0, 23.5 + 9), 6, 18, "Z", "M_Galv", seg=10, jitter=0)
    b.box((25, 0, 30), (40, 30, 14), "M_Wood")
    for k in range(10):
        b.cyl((10 + (k % 5) * 7, -6 + (k // 5) * 10, 37.5), 1, 5, "Z", "M_Brass", seg=6, jitter=0)
    o = b.finish(smooth=35)
    ucx(name, 0, (0, 0, T / 2), (W, D, T))
    ucx(name, 1, (0, -D / 2 + 6, T + 30), (W, 14, 60))
    return o


def build_trunk(rnd):
    """Pivot = bottom centre, front faces +Y, flat lid top at 55 cm"""
    name = "SM_Hunter_Trunk"
    b = Builder(name, ["M_Wood", "M_Trim", "M_Iron", "M_Rust"])
    W, D, H = 100, 55, 55
    for k in range(4):
        b.box((0, 0, 3 + k * 11.5 + 5.5), (W, D, 11), "M_Trim" if k % 2 else "M_Wood")
    b.chamfer_box((0, 0, H - 4), (W + 2, D + 2, 8), "M_Wood", bev=0.8)           # lid, flat top = item surface
    for x in (-W / 2 + 18, W / 2 - 18):                                            # iron straps over body and lid
        b.box((x, 0, H - 0.2), (5, D + 3.5, 0.6), "M_Iron")
        for sy in (-1, 1):
            b.box((x, sy * (D / 2 + 1.5), H / 2), (5, 0.8, H - 1), "M_Iron")
    for sx in (-1, 1):
        for sy in (-1, 1):
            b.box((sx * (W / 2 - 2), sy * (D / 2 - 2), H / 2), (6, 6, H + 1), "M_Rust")
        b.torus((sx * (W / 2 + 2), 0, H * 0.6), 5, 0.8, "M_Iron", seg=10, ring=4, rot=(90, 0, 0))
    b.box((0, D / 2 + 1.5, H - 8), (8, 1.5, 12), "M_Rust")                          # hasp
    b.box((0, D / 2 + 3, H - 14), (5, 2.5, 6), "M_Iron")
    b.box((0, 0, 1.5), (W - 10, D - 10, 3), "M_Trim")
    o = b.finish(smooth=35)
    ucx(name, 0, (0, 0, H / 2), (W + 4, D + 4, H))
    return o


# ---------------------------------------------------------------- build / layout / export
def ensure_mats():
    for n, (c, r) in COLORS.items():
        m = ensure_material(n, c, r)
        m.diffuse_color = (*c, 0.28 if n == "M_Glass" else 1.0)


def build_all():
    for o in [o for o in bpy.data.objects if o.name.startswith(tuple(NAMES)) or o.name.startswith(tuple("UCX_" + n for n in NAMES))]:
        bpy.data.objects.remove(o, do_unlink=True)
    ensure_mats()
    jobs = [(build_workshop, 3101), (build_clutter, 3102), (build_smokehouse, 3103),
            (lambda r: build_carcass(r, "SM_Hunter_Carcass_A", False), 3104),
            (lambda r: build_carcass(r, "SM_Hunter_Carcass_B", True), 3105),
            (lambda r: build_hideframe(r, "SM_Hunter_HideFrame_A", False), 3106),
            (lambda r: build_hideframe(r, "SM_Hunter_HideFrame_B", True), 3107),
            (build_woodpile, 3108), (build_chopping_block, 3109), (build_reload_bench, 3110), (build_trunk, 3111),
            (lambda r: build_door("SM_Hunter_DoorFront", FRONT_DOOR[1] - FRONT_DOOR[0] - 6, DOOR_H - 3), 3112),
            (lambda r: build_door("SM_Hunter_DoorSide", SIDE_DOOR[1] - SIDE_DOOR[0] - 6, DOOR_H - 3, broken=4), 3113),
            (lambda r: build_door("SM_Hunter_DoorSmoke", 86, 184, mat="M_Soot"), 3114)]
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
    "SM_Hunter_Workshop": [((0, 0, 0), 0)],
    "SM_Hunter_Clutter": [((0, 0, 0), 0)],
    "SM_Hunter_Smokehouse": [((SMOKE_C[0], SMOKE_C[1], 0), 0)],
    "SM_Hunter_Carcass_A": [((PX_POST, HOOKS_Y[0], CARCASS_Z), 15),
                            ((PX_POST, HOOKS_Y[2], CARCASS_Z), -30)],
    "SM_Hunter_Carcass_B": [((PX_POST, HOOKS_Y[1], CARCASS_Z), 8)],
    "SM_Hunter_HideFrame_A": [((-520, 470, 0), -70), ((-280, 520, 0), -50)],
    "SM_Hunter_HideFrame_B": [((-40, 590, 0), -25)],
    "SM_Hunter_Woodpile": [((-190, 42, 0), 0)],
    "SM_Hunter_ChoppingBlock": [((-30, 175, 0), 20)],
    "SM_Hunter_ReloadBench": [((-330, Y0 + STUD + 30, FLOOR), 0)],
    "SM_Hunter_Trunk": [((X0 + STUD + 28, -260, FLOOR), -90)],
}
LAYOUT_PROPS = {   # existing shared props placed in the UE level (preview shows stand-in boxes)
    "SM_Prop_Workbench": ((-560, -538, FLOOR), 180, (160, 104, 90)),      # item area 01 on its top (110)
    "SM_Prop_BarrelWood": ((540, 540, 0), 0, (58, 58, 86)),                # in the smokehouse, item area 04 (86)
    "SM_Cabin_Stove": ((30, -530, FLOOR), 90, (57, 62, 120)),
}


def preview_layout():
    """Places the meshes (duplicates for repeated placements) on a ground plate with the 20 m slot outline,
    stand-in boxes for reused props and orange markers on the item spots. All in Hunter_Preview."""
    col = bpy.data.collections.get("Hunter_Preview")
    if not col:
        col = bpy.data.collections.new("Hunter_Preview")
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
        m.diffuse_color = (*m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value[:3], 1)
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
    ("hu_front", (1450, -1150, 520), (150, -250, 140), 30),
    ("hu_yard", (700, 1350, 480), (-150, 250, 120), 28),
    ("hu_back", (-1350, -1300, 700), (-250, -200, 150), 30),
    ("hu_porch", (560, -120, 165), (330, -480, 120), 20),
    ("hu_int_bench", (-150, -120, 170), (-460, -560, 110), 16),
    ("hu_int_door", (-620, -420, 170), (100, -150, 130), 16),
    ("hu_smoke", (330, 410, 165), (560, 480, 120), 15),
    ("hu_plan", (0, 0, 3000), (0, 0, 0), 0),
]


def render_previews(out_dir, names=None, size=(1400, 900)):
    """Workbench stills for review"""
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
