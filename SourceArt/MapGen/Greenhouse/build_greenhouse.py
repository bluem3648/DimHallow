"""Builds the abandoned greenhouse module meshes (S grade, 20 m slot), concept A "glasshouse + potting shed".

A small Victorian-style glasshouse (7 x 12 m, eaves 2.2 m, ridge 3.8 m) on a low brick dwarf wall, white paint peeling
off a timber frame, about a third of the panes gone. Two long slatted benches line the sides with dead potted plants,
a brick path runs down the middle. A brick potting shed with a rusty corrugated roof closes the -X end (door through
the shared wall, side door on +Y). Outside: two cold frames, a stack of clay pots and a wheelbarrow.

Module space: origin = slot centre on the ground, glasshouse door end faces +X, ridge runs along X.
SM_Greenhouse_Main, SM_Greenhouse_Shed and SM_Greenhouse_Pots share the module origin: place them at (0, 0, 0), yaw 0.
    SM_Greenhouse_Main        dwarf walls, frame, glass, +X door (one leaf open, one fallen outside), benches, brick
                              path, heating pipes, gutters, glass fallen on the floor and benches
    SM_Greenhouse_Shed        brick potting shed: walls, gables, chimney, corrugated roof (one sheet gone, one slipped),
                              side door, broken window, shelves, small boiler, concrete floor
    SM_Greenhouse_Pots        clutter: clay pots with dead plants on the benches and shelves, tipped pots, hanging
                              baskets, stacked pots and seed trays. Kept clear of ITEM_SPOTS
    SM_Greenhouse_ColdFrame   two brick cold frames side by side (left one lidded, right one's lid knocked off).
                              Origin = centre on the ground
    SM_Greenhouse_PotStack    nested pot stacks, a broken pot, seed trays, a tipped pot with spilled soil
    SM_Greenhouse_Wheelbarrow rusty wheelbarrow

Item areas (UE): on the bench tops at ITEM_SPOTS (flat solid boards, top BENCH_H) and on SM_Prop_Workbench in the
shed (see LAYOUT_PROPS). Benches are one flush board on top so the placement trace always finds them.

Run inside Blender after loading mapgen_blender.py, or headless:
    blender -b --python SourceArt/MapGen/Greenhouse/run_greenhouse.py
All sizes are UE cm (UE +Y), converted by Builder.finish().

Material slots (UE instances):
    M_Brick -> MI_Wall_Brick       M_Frame -> MI_Lib_PaintWhite   M_Wood -> MI_Lib_Wood     M_Iron -> MI_Lib_Iron
    M_Rust -> MI_Lib_Rust          M_Concrete -> MI_Exit_Concrete
    M_Glass -> MI_Greenhouse_Glass (new, translucent grimy glass)
    M_Clay -> MI_Lib_Terracotta (new)   M_Soil -> MI_Greenhouse_Soil (new)   M_Plant -> MI_Greenhouse_DeadPlant (new)
"""
import math
import os
import random
from mathutils import Vector, Matrix

if "Builder" not in globals():
    import bpy
    _here = os.path.dirname(os.path.abspath(__file__))
    exec(open(os.path.join(_here, "..", "Tools", "mapgen_blender.py"), encoding="utf-8").read())

_REPOS = [r"C:\Users\USER\Documents\GitHub\project-temp", r"D:\Unreal_Project\project-temp"]
REPO = next((p for p in _REPOS if os.path.isdir(p)), _REPOS[0])
OUT = os.path.join(REPO, "SourceArt", "MapGen", "Greenhouse")

GX0, GX1 = -400, 800          # glasshouse runs from the shed wall to the door end
GY = 340                      # side wall centre line (+-)
BAY = 150                     # post spacing; every bay has a glazing bar in the middle
WALL_H = 60                   # brick dwarf wall
EAVE, RIDGE = 220, 380
BENCH_H = 85                  # bench top (item surface)
BENCH_Y = (175, 305)          # bench inner / outer edge (+-)
DOOR_W, DOOR_H = 140, 210
SHED_X0, SHED_X1, SHED_Y = -825, -400, 350
SHED_EAVE, SHED_RIDGE = 250, 420
SHED_DOOR = (-660, -520)      # side door in the +Y wall
SHED_WIN = (-740, -600)       # window in the -Y wall, over the workbench
SAG = (-250, -100)            # +Y bench section that has rotted through
ITEM_SPOTS = [(140, 240), (550, -240)]
CLEAR_R = 70                  # no clutter this close to an item spot

NAMES = ["SM_Greenhouse_Main", "SM_Greenhouse_Shed", "SM_Greenhouse_Pots", "SM_Greenhouse_ColdFrame",
         "SM_Greenhouse_PotStack", "SM_Greenhouse_Wheelbarrow", "SM_Greenhouse_DoorGlass", "SM_Greenhouse_DoorShed"]
COLORS = {"M_Brick": ((0.34, 0.14, 0.09), 0.9), "M_Frame": ((0.62, 0.6, 0.55), 0.7),
          "M_Wood": ((0.33, 0.25, 0.16), 0.9), "M_Iron": ((0.11, 0.11, 0.11), 0.6),
          "M_Rust": ((0.32, 0.15, 0.07), 0.85), "M_Glass": ((0.55, 0.68, 0.66), 0.1),
          "M_Concrete": ((0.45, 0.44, 0.41), 0.9), "M_Clay": ((0.55, 0.26, 0.14), 0.85),
          "M_Soil": ((0.07, 0.055, 0.04), 1.0), "M_Plant": ((0.2, 0.16, 0.09), 0.9)}


def roof_z(y):
    """Underside of the glass roof (top of the rafters) at distance y from the ridge line"""
    return EAVE + 8 + (GY - abs(y)) / GY * (RIDGE - EAVE - 8)


def near_item(x, y, r=CLEAR_R):
    return any(math.hypot(x - ix, y - iy) < r for ix, iy in ITEM_SPOTS)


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
    """Flat plate through a planar polygon (glass pane, sheet). n: plate normal, if the first corners may be in line"""
    cs = [Vector(c) for c in corners]
    if n is None:
        n = (cs[1] - cs[0]).cross(cs[-1] - cs[0]).normalized()
    b.hull([tuple(c + n * s * th / 2) for c in cs for s in (-1, 1)], mat, uv_off=False)


CRACK_GAP = 0.45      # cm each shard is pulled back from its cracks, so the cracks read as thin dark lines


def shatter(b, rnd, corners, hole):
    """Pane broken around an impact point: radial cracks to the frame and one jagged ring crack (spider web).
    hole=False: every piece still in the frame (cracked pane). hole=True: the centre is punched out and some of
    the outer wedges fell out too. Returns the count of fallen pieces (for glass on the floor)."""
    c = [Vector(x) for x in corners]
    nrm = (c[1] - c[0]).cross(c[3] - c[0]).normalized()

    def P(s, t):   # pane-local (0..1, 0..1) -> world, bilinear so trapezoid gable panes work too
        return c[0].lerp(c[1], s).lerp(c[3].lerp(c[2], s), t)
    s0, t0 = rnd.uniform(0.3, 0.7), rnd.uniform(0.28, 0.65)
    n = rnd.randint(5, 8)
    a0 = rnd.uniform(0, 2 * math.pi)
    angs = [a0 + 2 * math.pi * (k + rnd.uniform(-0.28, 0.28)) / n for k in range(n)]

    def hit(a):
        dx, dy = math.cos(a), math.sin(a)
        ts = []
        if abs(dx) > 1e-6:
            ts.append(((1 if dx > 0 else 0) - s0) / dx)
        if abs(dy) > 1e-6:
            ts.append(((1 if dy > 0 else 0) - t0) / dy)
        d = min(ts)
        return (s0 + dx * d, t0 + dy * d), d
    corner_ang = [(math.atan2(cy - t0, cx - s0), (cx, cy)) for cx, cy in ((0, 0), (1, 0), (1, 1), (0, 1))]
    ring = []
    for a in angs:
        _, d = hit(a)
        ring.append(min(d * 0.7, rnd.uniform(0.12, 0.26)))
    fallen = 0
    keep_outer = [True] * n
    if hole:   # up to a third of the outer wedges went with the centre, never two side by side
        for k in rnd.sample(range(n), rnd.randint(1, max(1, n // 3))):
            if keep_outer[(k - 1) % n] and keep_outer[(k + 1) % n]:
                keep_outer[k] = False
    for k in range(n):
        a1, a2 = angs[k], angs[(k + 1) % n] + (2 * math.pi if k == n - 1 else 0)
        h1, _ = hit(a1)
        h2, _ = hit(a2)
        mids = []
        for ca, cp in corner_ang:
            while ca < a1:
                ca += 2 * math.pi
            if ca < a2:
                mids.append((ca, cp))
        i1 = (s0 + math.cos(a1) * ring[k], t0 + math.sin(a1) * ring[k])
        i2 = (s0 + math.cos(a2) * ring[(k + 1) % n], t0 + math.sin(a2) * ring[(k + 1) % n])
        pieces = []
        if keep_outer[k]:
            pieces.append([i1, h1] + [cp for _, cp in sorted(mids)] + [h2, i2])
        else:
            fallen += 1
        if not hole:
            pieces.append([(s0, t0), i1, i2])
        else:
            fallen += 1
        for pc in pieces:
            pts = [P(*q) for q in pc]
            cen = sum(pts, Vector()) / len(pts)
            pts = [p + (cen - p).normalized() * min(CRACK_GAP, (cen - p).length * 0.3) for p in pts]
            pane(b, pts, n=nrm)
    return fallen


def glaze(b, rnd, corners, p_miss, p_shard, fallen=None, p_crack=0.16, p_hole=0.16):
    """One pane: whole, gone, a jagged piece still held by the lower bar, cracked (spider web, all pieces in) or
    holed (centre punched out). corners: bottom-left, bottom-right, top-right, top-left. Gone and holed panes are
    appended to `fallen` (for glass on the floor)."""
    r = rnd.random()
    c = [Vector(x) for x in corners]
    a, bb, m, t = rnd.uniform(0.2, 0.6), rnd.uniform(0.15, 0.55), rnd.uniform(0.3, 0.7), rnd.uniform(0.3, 0.8)
    if r < p_miss:
        if fallen is not None:
            fallen.append(c)
        return
    if r < p_miss + p_shard:
        top = c[0].lerp(c[1], m).lerp(c[3].lerp(c[2], m), t)
        pane(b, [c[0], c[1], c[1].lerp(c[2], a), top, c[0].lerp(c[3], bb)])
        return
    if r < p_miss + p_shard + p_crack:
        shatter(b, rnd, corners, False)
        return
    if r < p_miss + p_shard + p_crack + p_hole:
        if shatter(b, rnd, corners, True) and fallen is not None:
            fallen.append(c)
        return
    pane(b, corners)


def mapped_box(b, mp, c, d, mat):
    """Box given in a local frame (c, d), placed by the point map mp (leaves, lids lying at any angle)"""
    pts = [mp((c[0] + sx * d[0] / 2, c[1] + sy * d[1] / 2, c[2] + sz * d[2] / 2))
           for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)]
    b.hull([tuple(p) for p in pts], mat)


def frame_map(origin, u, v):
    """Point map for a flat part: local x along u, y along v, z along u x v"""
    o, u, v = Vector(origin), Vector(u).normalized(), Vector(v).normalized()
    w = u.cross(v).normalized()
    return lambda p: o + u * p[0] + v * p[1] + w * p[2]


def shard_on(b, rnd, x, y, z):
    """Broken glass lying flat"""
    a0 = rnd.uniform(0, 2 * math.pi)
    pts = []
    for k in range(3):
        a = a0 + k * 2.1 + rnd.uniform(-0.3, 0.3)
        r = rnd.uniform(8, 24)
        pts.append((x + r * math.cos(a), y + r * math.sin(a), z + rnd.uniform(0, 0.6)))
    pane(b, pts, th=0.5)


# ---------------------------------------------------------------- glasshouse
def glass_leaf(b, rnd, mp, glass):
    """Glazed door leaf (68 x 205): local x across, y up, z thickness"""
    mapped_box(b, mp, (4, 102.5, 0), (8, 205, 4), "M_Frame")
    mapped_box(b, mp, (64, 102.5, 0), (8, 205, 4), "M_Frame")
    for yc, h in ((6, 12), (92, 8), (199, 12)):
        mapped_box(b, mp, (34, yc, 0), (52, h, 4), "M_Frame")
    mapped_box(b, mp, (34, 49, 0), (52, 74, 2), "M_Wood")
    mapped_box(b, mp, (34, 145.5, 0), (3, 99, 3), "M_Frame")
    for u0, state in zip((8, 35.5), glass):
        cs = [mp((u0, 96, 0)), mp((u0 + 24.5, 96, 0)), mp((u0 + 24.5, 193, 0)), mp((u0, 193, 0))]
        if state == "ok":
            pane(b, cs)
        elif state == "crack":
            shatter(b, rnd, cs, False)
        elif state == "shard":
            pane(b, [cs[0], cs[1], cs[1].lerp(cs[2], 0.4), cs[0].lerp(cs[2], 0.25), cs[0].lerp(cs[3], 0.55)])


def plank_leaf(b, mp):
    """Ledged and braced plank leaf of the shed (132 x 205), one plank snapped short"""
    for k in range(8):
        if k == 6:
            mapped_box(b, mp, (k * 16.5 + 8.25, 70, 0), (15.5, 140, 2.5), "M_Wood")   # one plank snapped short
            continue
        mapped_box(b, mp, (k * 16.5 + 8.25, 102.5, 0), (15.5, 205, 2.5), "M_Wood")
    for yy in (25, 102, 180):
        mapped_box(b, mp, (66, yy, -2.8), (120, 12, 3), "M_Wood")
    for ya, yb in ((25, 102), (102, 180)):
        A, B = mp((10, ya + 6, -2.8)), mp((122, yb - 6, -2.8))
        beam(b, A, B, 10, 3, "M_Wood")
    for yy in (25, 180):
        mapped_box(b, mp, (14, yy, -4.6), (28, 4, 1), "M_Iron")                       # strap hinges


def build_glassdoor(rnd):
    """Glasshouse door leaf, used for both sides. Origin on the hinge at the bottom, width along +Y, thickness along X"""
    name = "SM_Greenhouse_DoorGlass"
    b = Builder(name, ["M_Frame", "M_Wood", "M_Glass"])
    glass_leaf(b, rnd, frame_map((0, 0, 0), (0, 1, 0), (0, 0, 1)), ("crack", "shard"))
    o = b.finish(smooth=35)
    ucx(name, 0, (0, 34, 102.5), (6, 68, 205))
    return o


def build_sheddoor(rnd):
    """Side door leaf of the potting shed. Same origin and axes as build_glassdoor"""
    name = "SM_Greenhouse_DoorShed"
    b = Builder(name, ["M_Wood", "M_Iron"])
    plank_leaf(b, frame_map((0, 0, 0), (0, 1, 0), (0, 0, 1)))
    o = b.finish(smooth=35)
    ucx(name, 0, (0, 66, 102.5), (6, 132, 205))
    return o


def build_main(rnd):
    name = "SM_Greenhouse_Main"
    b = Builder(name, ["M_Brick", "M_Frame", "M_Wood", "M_Iron", "M_Rust", "M_Glass"])
    xs = [GX0 + BAY * i for i in range(int((GX1 - GX0) / BAY) + 1)]
    L, XC = GX1 - GX0, (GX0 + GX1) / 2
    fallen_wall, fallen_roof = [], []
    # dwarf walls and sills
    for s in (-1, 1):
        b.box((XC, s * GY, WALL_H / 2), (L, 25, WALL_H), "M_Brick", world_uv=True)
        b.box((XC, s * GY, WALL_H + 2), (L + 4, 30, 4), "M_Frame")
        y0, y1 = DOOR_W / 2 + 5, GY + 12.5
        b.box((GX1, s * (y0 + y1) / 2, WALL_H / 2), (25, y1 - y0, WALL_H), "M_Brick", world_uv=True)
        b.box((GX1, s * (y0 + y1) / 2, WALL_H + 2), (30, y1 - y0, 4), "M_Frame")
    # side walls: posts, glazing bars, transom, wall plate, glass
    for s in (-1, 1):
        for x in xs:
            b.box((x, s * GY, (WALL_H + 4 + EAVE) / 2), (8, 8, EAVE - WALL_H - 4), "M_Frame")
        for x in xs[:-1]:
            b.box((x + BAY / 2, s * GY, (WALL_H + 4 + EAVE) / 2), (4, 5, EAVE - WALL_H - 4), "M_Frame")
        b.box((XC, s * GY, 140), (L, 5, 4), "M_Frame")
        b.box((XC, s * GY, EAVE + 4), (L + 8, 10, 8), "M_Frame")
        for x in xs[:-1]:
            for x0 in (x, x + BAY / 2):
                for z0, z1 in ((WALL_H + 4, 140), (140, EAVE)):
                    glaze(b, rnd, [(x0, s * GY, z0), (x0 + BAY / 2, s * GY, z0), (x0 + BAY / 2, s * GY, z1),
                                   (x0, s * GY, z1)], 0.1, 0.08, fallen_wall)
    # roof: rafters, glazing bars, ridge, purlins, glass
    for x in xs:
        for s in (-1, 1):
            beam(b, (x, s * (GY + 4), EAVE + 6), (x, 0, RIDGE), 6, 10, "M_Frame")
    for x in xs[:-1]:
        for s in (-1, 1):
            beam(b, (x + BAY / 2, s * (GY + 4), EAVE + 8), (x + BAY / 2, 0, RIDGE + 2), 3, 6, "M_Frame")
    b.box((XC, 0, RIDGE + 4), (L + 10, 8, 14), "M_Frame")
    for s in (-1, 1):
        yp = s * GY / 2
        beam(b, (GX0, yp, roof_z(yp) - 4), (GX1, yp, roof_z(yp) - 4), 5, 5, "M_Frame")
        for x in xs[:-1]:
            for x0 in (x, x + BAY / 2):
                for ya, yb in ((GY + 4, GY / 2), (GY / 2, 0)):
                    glaze(b, rnd, [(x0, s * ya, roof_z(ya) + 1), (x0 + BAY / 2, s * ya, roof_z(ya) + 1),
                                   (x0 + BAY / 2, s * yb, roof_z(yb) + 1), (x0, s * yb, roof_z(yb) + 1)],
                          0.2, 0.08, fallen_roof)
    # gutters and down pipes; the -Y gutter has come loose and hangs at the door end
    b.cyl((XC, GY + 14, EAVE + 2), 5, L + 10, "X", "M_Iron", seg=8, jitter=0)
    b.cyl((XC - 150, -(GY + 14), EAVE + 2), 5, L - 290, "X", "M_Iron", seg=8, jitter=0)
    beam(b, (GX1 - 290, -(GY + 14), EAVE + 2), (GX1 + 10, -(GY + 30), 95), 9, 9, "M_Iron")
    b.cyl((GX0 + 15, GY + 14, EAVE / 2), 4, EAVE, "Z", "M_Iron", seg=8, jitter=0)
    # +X gable: door posts, posts, lintel, rails, glass
    for s in (-1, 1):
        y = s * DOOR_W / 2
        b.box((GX1, y + s * 5, roof_z(y) / 2), (10, 10, roof_z(y)), "M_Frame")
        y = s * 210
        b.box((GX1, y, (WALL_H + 4 + roof_z(y)) / 2), (8, 8, roof_z(y) - WALL_H - 4), "M_Frame")
        b.box((GX1, s * (DOOR_W / 2 + 10 + GY) / 2, 140), (5, GY - DOOR_W / 2 - 10, 4), "M_Frame")
        b.box((GX1, s * (DOOR_W / 2 + 10 + GY) / 2, EAVE), (5, GY - DOOR_W / 2 - 10, 4), "M_Frame")
        for ya, yb in ((DOOR_W / 2 + 10, 210), (210, GY)):
            for z0, z1 in ((WALL_H + 4, 140), (140, EAVE)):
                glaze(b, rnd, [(GX1, s * ya, z0), (GX1, s * yb, z0), (GX1, s * yb, z1), (GX1, s * ya, z1)], 0.1, 0.08,
                      fallen_wall)
            glaze(b, rnd, [(GX1, s * ya, EAVE), (GX1, s * yb, EAVE), (GX1, s * yb, roof_z(yb)), (GX1, s * ya, roof_z(ya))],
                  0.14, 0.08, fallen_wall)
        glaze(b, rnd, [(GX1, 0, DOOR_H + 8), (GX1, s * (DOOR_W / 2 + 10), DOOR_H + 8),
                       (GX1, s * (DOOR_W / 2 + 10), roof_z(DOOR_W / 2 + 10)), (GX1, 0, roof_z(0))], 0.14, 0.06)
    b.box((GX1, 0, DOOR_H + 4), (8, DOOR_W + 20, 8), "M_Frame")
    b.box((GX1, 0, 1), (14, DOOR_W, 2), "M_Frame")          # worn threshold board

    # door leaves: separate meshes (build_glassdoor). Drawn into a scrap builder here only so the random breakage of
    # everything after them stays as it was
    scrap = Builder(name + "_scrap", ["M_Frame", "M_Wood", "M_Glass"])
    th = math.radians(-108)                                  # left leaf swung out past square
    glass_leaf(scrap, rnd, frame_map((GX1 + 4, -DOOR_W / 2 + 1, 2), (-math.sin(th), math.cos(th), 0), (0, 0, 1)), ("crack", "shard"))
    yaw = math.radians(14)                                   # right leaf off its hinges, flat on the ground
    glass_leaf(scrap, rnd, frame_map((GX1 + 60, 80, 2.5), (math.cos(yaw), -math.sin(yaw), 0), (math.sin(yaw), math.cos(yaw), 0)),
         ("gone", "shard"))

    # benches: one flush board on top (item surface), legs on the post lines, slatted lower shelf
    legx = [GX0 + 20] + [x for x in xs if GX0 < x < GX1] + [GX1 - 25]
    for s in (-1, 1):
        yi, yo = BENCH_Y
        yc, dep = s * (yi + yo) / 2, yo - yi
        segs = [(GX0 + 15, SAG[0]), (SAG[1], GX1 - 20)] if s > 0 else [(GX0 + 15, GX1 - 20)]
        for x0, x1 in segs:
            b.box(((x0 + x1) / 2, yc, BENCH_H - 2), (x1 - x0, dep, 4), "M_Wood")
            b.box(((x0 + x1) / 2, s * (yi + 1), BENCH_H - 11), (x1 - x0, 2.5, 14), "M_Wood")
        if s > 0:   # rotted section: the board split in the middle and sagged into a V
            mid = (SAG[0] + SAG[1]) / 2 + 8
            beam(b, (SAG[0], yc, BENCH_H - 2), (mid, yc + 6, BENCH_H - 34), dep, 4, "M_Wood")
            beam(b, (mid + 4, yc - 4, BENCH_H - 38), (SAG[1], yc, BENCH_H - 2), dep - 6, 4, "M_Wood")
        for x in legx:
            for yy in (yi + 6, yo - 6):
                b.box((x, s * yy, (BENCH_H - 4) / 2), (6, 6, BENCH_H - 4), "M_Wood")
            b.box((x, yc, 25), (5, dep - 6, 5), "M_Wood")
        for k in range(5):
            b.box((XC - 2, s * (yi + 13 + k * 26), 28.5), (L - 35, 16, 2.5), "M_Wood")
    # brick path down the middle
    b.box((XC, 0, 1.5), (L, 90, 5), "M_Brick", world_uv=True)
    # heating pipes along both dwarf walls, joined by a bend at the door end
    for s in (-1, 1):
        for z in (14, 30):
            b.cyl((XC - 10, s * (GY - 30), z), 5, L - 20, "X", "M_Rust", seg=10, jitter=0)
        b.cyl((GX1 - 20, s * (GY - 30), 22), 5.5, 26, "Z", "M_Rust", seg=10, jitter=0)
        for x in xs[1:-1:2]:
            b.box((x, s * (GY - 30), 4), (6, 16, 8), "M_Iron")
    # glass on the floor and on the benches, under the gone panes
    for c in fallen_wall:
        cen = sum(c, Vector()) / 4
        if rnd.random() < 0.6:
            for _ in range(rnd.randint(1, 3)):
                inside = rnd.random() < 0.5
                if abs(cen.x - GX1) < 1:
                    x, y = cen.x + (-1 if inside else 1) * rnd.uniform(20, 80), cen.y + rnd.uniform(-40, 40)
                else:
                    x = cen.x + rnd.uniform(-40, 40)
                    y = cen.y + math.copysign(1, cen.y) * (rnd.uniform(-80, -40) if inside else rnd.uniform(25, 90))
                if inside and BENCH_Y[0] < abs(y) < BENCH_Y[1] and abs(cen.x - GX1) > 1:
                    y = math.copysign(BENCH_Y[1] + 10, y)     # under the bench, on the ground by the wall
                if not near_item(x, y):
                    shard_on(b, rnd, x, y, 0.5)
    for c in fallen_roof:
        cen = sum(c, Vector()) / 4
        if rnd.random() < 0.7:
            for _ in range(rnd.randint(1, 3)):
                x, y = cen.x + rnd.uniform(-50, 50), cen.y + rnd.uniform(-60, 60)
                if near_item(x, y) or abs(y) > GY - 20 or (y > 0 and SAG[0] - 10 < x < SAG[1] + 10):
                    continue
                z = BENCH_H + 0.3 if BENCH_Y[0] < abs(y) < BENCH_Y[1] else (4.5 if abs(y) < 45 else 0.5)
                shard_on(b, rnd, x, y, z)
    o = b.finish(smooth=35)
    # collision: walls full height, gable either side of the door, benches, the open leaf
    i = 0
    for s in (-1, 1):
        ucx(name, i, (XC, s * GY, 115), (L, 25, 230)); i += 1
        y0, y1 = DOOR_W / 2, GY + 12.5
        ucx(name, i, (GX1, s * (y0 + y1) / 2, 115), (25, y1 - y0, 230)); i += 1
    ucx(name, i, (XC - 2, -(BENCH_Y[0] + BENCH_Y[1]) / 2, BENCH_H / 2), (L - 35, BENCH_Y[1] - BENCH_Y[0], BENCH_H)); i += 1
    for x0, x1, h in ((GX0 + 15, SAG[0], BENCH_H), (SAG[0], SAG[1], BENCH_H - 30), (SAG[1], GX1 - 20, BENCH_H)):
        ucx(name, i, ((x0 + x1) / 2, (BENCH_Y[0] + BENCH_Y[1]) / 2, h / 2), (x1 - x0, BENCH_Y[1] - BENCH_Y[0], h)); i += 1
    return o


# ---------------------------------------------------------------- potting shed
def build_shed(rnd):
    name = "SM_Greenhouse_Shed"
    b = Builder(name, ["M_Brick", "M_Wood", "M_Rust", "M_Iron", "M_Concrete", "M_Frame", "M_Glass"])
    X0, X1, Y, T, E, R = SHED_X0, SHED_X1, SHED_Y, 25, SHED_EAVE, SHED_RIDGE
    cols = []

    def wall(c, d):
        b.box(c, d, "M_Brick", world_uv=True)
        cols.append((c, d))
    hw = DOOR_W / 2
    xw = X1 - T / 2                                          # wall shared with the glasshouse, door through it
    wall((xw, -(Y + hw) / 2, E / 2), (T, Y - hw, E))
    wall((xw, (Y + hw) / 2, E / 2), (T, Y - hw, E))
    wall((xw, 0, (DOOR_H + E) / 2), (T, DOOR_W, E - DOOR_H))
    wall((X0 + T / 2, 0, E / 2), (T, 2 * Y, E))              # back wall
    xa, xb = X0 + T, X1 - T                                  # side walls run between the end walls
    d0, d1 = SHED_DOOR
    wall(((xa + d0) / 2, Y - T / 2, E / 2), (d0 - xa, T, E))
    wall(((d1 + xb) / 2, Y - T / 2, E / 2), (xb - d1, T, E))
    wall(((d0 + d1) / 2, Y - T / 2, (DOOR_H + E) / 2), (d1 - d0, T, E - DOOR_H))
    w0, w1 = SHED_WIN
    wall(((xa + w0) / 2, -Y + T / 2, E / 2), (w0 - xa, T, E))
    wall(((w1 + xb) / 2, -Y + T / 2, E / 2), (xb - w1, T, E))
    wall(((w0 + w1) / 2, -Y + T / 2, 50), (w1 - w0, T, 100))
    wall(((w0 + w1) / 2, -Y + T / 2, (200 + E) / 2), (w1 - w0, T, E - 200))
    for x in (X0, X1 - T):                                   # gables
        b.hull([(xx, yy, zz) for xx in (x, x + T) for yy, zz in ((-Y, E), (Y, E), (0, R))], "M_Brick", uv_off=False)
    # chimney on the back wall
    b.box((X0 - 22, 230, 275), (44, 70, 550), "M_Brick", world_uv=True)
    b.cyl((X0 - 22, 230, 562), 11, 24, "Z", "M_Rust", seg=10, taper=0.85)
    cols.append(((X0 - 22, 230, 275), (44, 70, 550)))
    # roof timbers and corrugated sheets (one gone on +Y, one slipped down on -Y)
    for x in [X0 + 12 + k * (X1 - X0 - 24) / 6 for k in range(7)]:
        for s in (-1, 1):
            beam(b, (x, s * (Y + 25), E - 4), (x, 0, R - 4), 6, 14, "M_Wood")
    b.box(((X0 + X1) / 2, 0, R - 2), (X1 - X0 + 20, 6, 18), "M_Wood")
    for s in (-1, 1):
        b.box(((X0 + X1) / 2, s * (Y - 12), E + 4), (X1 - X0, 14, 10), "M_Wood")      # wall plates
    run = Y + 30
    ang = math.atan2(R - E, run)
    Ls = math.hypot(run, R - E) + 12
    nx = int(math.ceil((X1 - X0 + 20) / 70))
    for s in (-1, 1):
        for k in range(nx):
            if s > 0 and k == 2:
                continue
            slip = 45 if (s < 0 and k == 4) else 0
            cy = s * (run / 2 + slip * math.cos(ang))
            cz = (E + R) / 2 + 9 - slip * math.sin(ang) + 0.4 * (k % 2)
            b.corrugated((X0 - 10 + 37 + 70 * k, cy, cz), 76, Ls, "M_Rust", amp=1.8, pitch=10,
                         rot=(s * (90 - math.degrees(ang)), 90 + (3 if slip else 0), 0))
    # side door: frame and a ledged-and-braced plank leaf swung outward
    for x in (d0, d1):
        b.box((x + (4 if x == d0 else -4), Y - 4, DOOR_H / 2), (8, 10, DOOR_H), "M_Wood")
    b.box(((d0 + d1) / 2, Y - 4, DOOR_H + 4), (d1 - d0, 10, 8), "M_Wood")
    # its leaf is a separate mesh (build_sheddoor)
    plank_leaf(Builder(name + "_scrap", ["M_Wood", "M_Iron"]), frame_map((d1 - 6, Y + 3, 3), (-1, 0, 0), (0, 0, 1)))
    print("SHEDDOOR hinge", d1 - 6, Y + 3, 3)
    # window over the workbench: frame, sill, mullions, broken glass
    yw = -Y + T / 2
    b.box(((w0 + w1) / 2, yw - 4, 98), (w1 - w0 + 16, T + 14, 5), "M_Wood")
    for x in (w0 + 3, (w0 + w1) / 2, w1 - 3):
        b.box((x, yw, 150), (5 if x != (w0 + w1) / 2 else 3, 7, 100), "M_Frame")
    for z in (101, 150, 198):
        b.box(((w0 + w1) / 2, yw, z), (w1 - w0, 7, 4 if z != 150 else 3), "M_Frame")
    for i, (x0, z0) in enumerate([(w0 + 5, 103), ((w0 + w1) / 2 + 1, 103), (w0 + 5, 151.5), ((w0 + w1) / 2 + 1, 151.5)]):
        cs = [(x0, yw, z0), (x0 + 65, yw, z0), (x0 + 65, yw, z0 + 45), (x0, yw, z0 + 45)]
        if i == 0:
            shatter(b, rnd, cs, False)
        elif i == 1:
            shatter(b, rnd, cs, True)
        elif i == 3:
            c = [Vector(p) for p in cs]
            pane(b, [c[0], c[1], c[1].lerp(c[2], 0.35), c[0].lerp(c[2], 0.3), c[0].lerp(c[3], 0.6)])
    # concrete floor
    b.box(((X0 + X1) / 2, 0, 4), (X1 - X0 - 2 * T, 2 * Y - 2 * T, 8), "M_Concrete")
    # shelves along the +Y wall, west of the door
    sx0, sx1 = X0 + T + 3, d0 - 15
    for z in (60, 110, 160):
        b.box(((sx0 + sx1) / 2, Y - T - 17, z), (sx1 - sx0, 32, 3), "M_Wood")
    for x in (sx0 + 6, sx1 - 6):
        b.box((x, Y - T - 30, 85), (5, 5, 170), "M_Wood")
    cols.append((((sx0 + sx1) / 2, Y - T - 17, 85), (sx1 - sx0, 34, 170)))
    # small cast-iron boiler under the chimney, flue through the back wall
    bx, by = X0 + T + 38, 230
    b.chamfer_box((bx, by, 45), (62, 56, 82), "M_Iron", bev=3)
    b.chamfer_box((bx, by, 92), (68, 62, 8), "M_Iron", bev=1.5)
    b.box((bx + 32, by, 40), (3, 30, 26), "M_Rust")
    b.box((bx + 34, by + 9, 40), (3, 6, 3), "M_Iron")
    b.cyl((bx, by, 115), 9, 40, "Z", "M_Rust", seg=10, jitter=0)
    b.cyl(((bx + X0 + T) / 2 - 2, by, 140), 8, bx - X0 - T + 4, "X", "M_Rust", seg=10, jitter=0)
    cols.append(((bx, by, 48), (68, 62, 96)))
    for k, (ox, oy) in enumerate(((-30, -26), (30, 26))):
        b.box((bx + ox, by + oy, 2), (8, 8, 4), "M_Iron")
    o = b.finish(smooth=35)
    for i, (c, d) in enumerate(cols):
        ucx(name, i, c, d)
    return o


# ---------------------------------------------------------------- pots and dead plants
def pot(b, c, R, H, rnd, rot=None, plant=True, soil=True):
    """Clay pot, pivot = bottom centre. Tipped pots pass rot (pivot then is where the base centre ends up)."""
    if soil:
        prof = [(0, 0), (0.72 * R, 0), (R, 0.86 * H), (1.08 * R, 0.88 * H), (1.08 * R, H), (0.93 * R, H),
                (0.87 * R, 0.8 * H), (0, 0.8 * H)]
        mats = ["M_Clay"] * 6 + ["M_Soil"]
    else:
        prof = [(0, 0), (0.72 * R, 0), (R, 0.86 * H), (1.08 * R, 0.88 * H), (1.08 * R, H), (0.93 * R, H),
                (0.66 * R, 0.08 * H), (0, 0.08 * H)]
        mats = ["M_Clay"] * 7
    b.lathe(prof, "M_Clay", c=c, seg=14, rot=rot, mats=mats)
    if plant and soil and rot is None:
        dead_plant(b, (c[0], c[1], c[2] + 0.8 * H), R, rnd)


def dead_plant(b, base, R, rnd, n=None, tall=None):
    """A few dry stems from the soil, drooping at the tips"""
    n = n or rnd.randint(2, 5)
    tall = tall or rnd.uniform(25, 70)
    for _ in range(n):
        a = rnd.uniform(0, 2 * math.pi)
        lean = rnd.uniform(0.15, 0.5)
        x, y, z = base[0] + math.cos(a) * R * 0.3, base[1] + math.sin(a) * R * 0.3, base[2]
        pts = [(x, y, z - 2)]
        h = tall * rnd.uniform(0.6, 1.0)
        for k in range(1, 6):
            t = k / 5
            dz = h / 5 * (1 - 1.6 * max(0, t - 0.6))           # tip bends over
            x += math.cos(a) * lean * h / 5 * (0.5 + t)
            y += math.sin(a) * lean * h / 5 * (0.5 + t)
            z += dz
            pts.append((x + rnd.uniform(-1.5, 1.5), y + rnd.uniform(-1.5, 1.5), z))
        b.tube(pts, [0.7, 0.6, 0.5, 0.4, 0.3, 0.22], "M_Plant", seg=4)
        if rnd.random() < 0.6:                                  # a dry side shoot
            p = Vector(pts[2])
            q = p + Vector((math.cos(a + 1.2), math.sin(a + 1.2), 0.3)) * rnd.uniform(8, 16)
            b.tube([tuple(p), tuple((p + q) / 2 + Vector((0, 0, 1))), tuple(q - Vector((0, 0, 3)))], [0.35, 0.3, 0.2],
                   "M_Plant", seg=4)


def build_pots(rnd):
    name = "SM_Greenhouse_Pots"
    b = Builder(name, ["M_Clay", "M_Soil", "M_Plant", "M_Iron", "M_Wood"])
    # bench tops
    for s in (-1, 1):
        yi, yo = BENCH_Y
        x = GX0 + 35
        while x < GX1 - 40:
            step = rnd.uniform(28, 55)
            if s > 0 and SAG[0] - 15 < x < SAG[1] + 15:
                x += step
                continue
            if rnd.random() < 0.6:
                for _ in range(rnd.choice((1, 1, 2))):
                    y = s * rnd.uniform(yi + 20, yo - 20)
                    px = x + rnd.uniform(-8, 8)
                    if near_item(px, y):
                        continue
                    R, H = rnd.choice(((10, 18), (13, 23), (16, 28), (8, 14)))
                    if rnd.random() < 0.14:                     # tipped over, soil spilled
                        yaw = rnd.uniform(0, 360)
                        pot(b, (px, y, BENCH_H + R * 0.98), R, H, rnd, rot=(90, yaw, 0), plant=False)
                        d = Vector((math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), 0))
                        b.mound((px + d.x * (H + 8), y + d.y * (H + 8), BENCH_H), 9, 7, 2.5, "M_Soil", rnd)
                    else:
                        pot(b, (px, y, BENCH_H), R, H, rnd)
            x += step
    # pots that slid into the sagging bench
    yc = (BENCH_Y[0] + BENCH_Y[1]) / 2
    for dx, tilt in ((-35, 14), (-5, -6), (30, -18)):
        pot(b, ((SAG[0] + SAG[1]) / 2 + dx, yc + rnd.uniform(-30, 30), BENCH_H - 30 + abs(dx) * 0.4), 12, 21, rnd,
            rot=(tilt, rnd.uniform(0, 90), 0), plant=False)
    # lower shelves: nested pot stacks and seed trays
    for s in (-1, 1):
        for x in range(GX0 + 60, GX1 - 60, 95):
            if rnd.random() < 0.55:
                y = s * rnd.uniform(BENCH_Y[0] + 25, BENCH_Y[1] - 25)
                R = rnd.choice((9, 11, 13))
                for k in range(rnd.randint(2, 6)):
                    pot(b, (x, y, 30 + k * 4.5), R, R * 1.7, rnd, plant=False, soil=False)
            elif rnd.random() < 0.5:
                y = s * (BENCH_Y[0] + BENCH_Y[1]) / 2
                for k in range(rnd.randint(1, 4)):
                    b.box((x + rnd.uniform(-4, 4), y + rnd.uniform(-4, 4), 31 + k * 5.5), (36, 22, 5), "M_Wood",
                          rot=(0, rnd.uniform(-8, 8), 0))
    # hanging baskets from the ridge over the path
    for x in (40, 340, 640):
        z0 = rnd.uniform(240, 265)
        for k in range(3):
            a = 2 * math.pi * k / 3
            beam(b, (x + 16 * math.cos(a), 16 * math.sin(a), z0 + 14), (x, 0, RIDGE - 4), 0.8, 0.8, "M_Iron")
        b.lathe([(0, 0), (8, 0.5), (15, 5), (18, 13), (19, 15), (17.5, 15), (15, 7), (8, 2), (0, 1.5)], "M_Iron",
                c=(x, 0, z0), seg=16)
        b.cyl((x, 0, z0 + 12), 16, 1, "Z", "M_Soil", seg=14, jitter=0)
        for _ in range(rnd.randint(4, 7)):                    # dead trailing stems hanging over the rim
            a = rnd.uniform(0, 2 * math.pi)
            r0 = 17
            drop = rnd.uniform(40, 95)
            pts = [(x + math.cos(a) * 10, math.sin(a) * 10, z0 + 13)]
            for k in range(1, 6):
                t = k / 5
                rr = r0 + 6 * t + rnd.uniform(-2, 2)
                pts.append((x + math.cos(a) * rr, math.sin(a) * rr, z0 + 15 - drop * t ** 1.3))
            b.tube(pts, [0.5, 0.45, 0.4, 0.3, 0.25, 0.2], "M_Plant", seg=4)
    # shed shelves
    d0 = SHED_DOOR[0]
    sx0, sx1, sy = SHED_X0 + 30, d0 - 20, SHED_Y - 25 - 17
    for z in (61.5, 111.5, 161.5):
        x = sx0 + 12
        while x < sx1 - 10:
            R = rnd.choice((8, 10, 12))
            if rnd.random() < 0.7:
                if rnd.random() < 0.5:
                    for k in range(rnd.randint(2, 4)):
                        pot(b, (x, sy + rnd.uniform(-4, 4), z + k * 4), R, R * 1.7, rnd, plant=False, soil=False)
                else:
                    pot(b, (x, sy + rnd.uniform(-5, 5), z), R, R * 1.7, rnd, plant=z < 150)
            x += 2 * R + rnd.uniform(6, 14)
    o = b.finish(smooth=40)
    return o


# ---------------------------------------------------------------- outside props
def build_coldframe(rnd):
    name = "SM_Greenhouse_ColdFrame"
    b = Builder(name, ["M_Brick", "M_Frame", "M_Glass", "M_Soil", "M_Plant"])
    W, D, HB, HF, T = 130, 90, 45, 25, 11
    for k, cx in enumerate((-70, 70)):
        x0, x1 = cx - W / 2, cx + W / 2
        b.box((cx, D / 2 - T / 2, HB / 2), (W, T, HB), "M_Brick", world_uv=True)
        b.box((cx, -D / 2 + T / 2, HF / 2), (W, T, HF), "M_Brick", world_uv=True)
        for x in (x0 + T / 2, x1 - T / 2):
            b.hull([(xx, yy, zz) for xx in (x - T / 2, x + T / 2)
                    for yy, zz in ((-D / 2 + T, 0), (D / 2 - T, 0), (D / 2 - T, HB), (-D / 2 + T, HF))], "M_Brick",
                   uv_off=False)
        b.box((cx, 0, 8), (W - 2 * T, D - 2 * T, 16), "M_Soil")
        for _ in range(4):
            dead_plant(b, (cx + rnd.uniform(-40, 40), rnd.uniform(-20, 20), 16), 6, rnd, n=rnd.randint(2, 4),
                       tall=rnd.uniform(15, 35))
        if k == 0:   # lid in place: origin at the front-left corner, local x along the frame, y up the slope
            mp = frame_map((x0, -D / 2, HF + 2), (1, 0, 0), (0, D, HB - HF))
        else:        # lid knocked off, leaning against the front wall
            mp = frame_map((x0 + 8, -D / 2 - 78, 0.5), (1, 0.06, 0), (0, 0.8, 0.6))
        ln = math.hypot(D, HB - HF) + 4
        for u in (2.5, W - 2.5, W / 2):
            mapped_box(b, mp, (u, ln / 2, 2), (5 if u != W / 2 else 3, ln, 4), "M_Frame")
        for v in (2.5, ln - 2.5):
            mapped_box(b, mp, (W / 2, v, 2), (W, 5, 4), "M_Frame")
        for i, u0 in enumerate((5, W / 2 + 1.5)):
            cs = [mp((u0, 5, 2)), mp((u0 + W / 2 - 6.5, 5, 2)), mp((u0 + W / 2 - 6.5, ln - 5, 2)), mp((u0, ln - 5, 2))]
            if k == 0 and i == 0:
                pane(b, cs)
            elif (k == 0 and i == 1) or (k == 1 and i == 0):
                pane(b, [cs[0], cs[1], cs[1].lerp(cs[2], 0.5), cs[0].lerp(cs[2], 0.3), cs[0].lerp(cs[3], 0.4)])
        if k == 1:
            for _ in range(5):
                shard_on(b, rnd, cx + rnd.uniform(-45, 45), rnd.uniform(-25, 25), 16.5)
    o = b.finish(smooth=40)
    ucx(name, 0, (0, 0, HB / 2), (2 * W + 10, D, HB))
    return o


def build_potstack(rnd):
    name = "SM_Greenhouse_PotStack"
    b = Builder(name, ["M_Clay", "M_Soil", "M_Wood", "M_Plant"])
    for (x, y, R, n) in ((-40, -20, 14, 6), (-8, -38, 11, 8), (20, -10, 17, 4), (-30, 18, 9, 9), (48, 30, 12, 3)):
        for k in range(n):
            pot(b, (x + rnd.uniform(-1, 1), y + rnd.uniform(-1, 1), k * 4.2), R, R * 1.7, rnd, plant=False, soil=False)
    # a big pot knocked over, soil spilled
    pot(b, (55, -40, 25), 24, 40, rnd, rot=(90, -30, 0), plant=False)
    b.mound((95, -62, 0), 28, 20, 7, "M_Soil", rnd)
    dead_plant(b, (98, -64, 4), 6, rnd, n=3, tall=30)
    # shards of a broken pot
    for _ in range(7):
        a = rnd.uniform(0, 2 * math.pi)
        r = rnd.uniform(20, 55)
        cx, cy = -10 + math.cos(a) * r, 45 + math.sin(a) * r
        pts = [(cx + rnd.uniform(-7, 7), cy + rnd.uniform(-7, 7), rnd.uniform(0, 4)) for _ in range(5)]
        pts += [(p[0], p[1], p[2] + 1.2) for p in pts]
        b.hull(pts, "M_Clay")
    # seed trays
    for k in range(4):
        b.box((-75 + rnd.uniform(-3, 3), 40 + rnd.uniform(-3, 3), 2.5 + k * 5.5), (36, 22, 5), "M_Wood",
              rot=(0, 20 + rnd.uniform(-10, 10), 0))
    o = b.finish(smooth=40)
    ucx(name, 0, (0, -10, 15), (120, 90, 30))
    return o


def build_wheelbarrow(rnd):
    name = "SM_Greenhouse_Wheelbarrow"
    b = Builder(name, ["M_Rust", "M_Iron", "M_Wood", "M_Soil", "M_Plant"])
    # tray: shell of five plates, wheel end at +X
    zt, zb = 62, 30
    T = [(45, -32, zt), (45, 32, zt), (-45, 32, zt), (-45, -32, zt)]
    B = [(22, -20, zb), (22, 20, zb), (-28, 20, zb), (-28, -20, zb)]
    pane(b, B, "M_Rust", th=1.5)
    for i in range(4):
        j = (i + 1) % 4
        pane(b, [B[i], B[j], T[j], T[i]], "M_Rust", th=1.5)
    b.box((-2, 0, 40), (60, 50, 2), "M_Soil")                # old compost in the bottom
    dead_plant(b, (-10, 5, 41), 5, rnd, n=3, tall=20)
    b.torus((62, 0, 18), 15, 4, "M_Iron", seg=20, ring=8, rot=(0, 0, 90))
    b.cyl((62, 0, 18), 6, 10, "Y", "M_Rust", seg=10, jitter=0)
    for s in (-1, 1):
        beam(b, (62, s * 7, 18), (-30, s * 26, 48), 3.5, 4, "M_Rust")
        beam(b, (-30, s * 26, 48), (-95, s * 28, 58), 3.5, 4, "M_Rust")
        b.cyl((-100, s * 28, 59), 2.4, 14, "X", "M_Wood", seg=8)
        beam(b, (-20, s * 22, 44), (-26, s * 24, 1), 3, 3, "M_Rust")
        b.box((-26, s * 24, 1), (8, 4, 2), "M_Rust")
    o = b.finish(smooth=40)
    ucx(name, 0, (-10, 0, 35), (150, 70, 70))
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
    out = []
    for fn, seed in ((build_main, 2611), (build_shed, 2612), (build_pots, 2613), (build_coldframe, 2614),
                     (build_potstack, 2615), (build_wheelbarrow, 2616), (build_glassdoor, 2617),
                     (build_sheddoor, 2618)):
        random.seed(seed)
        out.append(fn(random.Random(seed)))
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_set(True)
            o.hide_render = True
    return out


LAYOUT = {   # module placement (UE cm, yaw deg) used by preview_layout and the UE level
    "SM_Greenhouse_Main": ((0, 0, 0), 0),
    "SM_Greenhouse_Shed": ((0, 0, 0), 0),
    "SM_Greenhouse_Pots": ((0, 0, 0), 0),
    "SM_Greenhouse_ColdFrame": ((150, 640, 0), 0),
    "SM_Greenhouse_PotStack": ((620, -600, 0), 20),
    "SM_Greenhouse_Wheelbarrow": ((880, 430, 0), 115),
}
LAYOUT_PROPS = {   # existing shared props placed in the UE level (preview shows stand-in boxes)
    "SM_Prop_Workbench": ((-680, -262, 8), 180, (160, 104, 90)),     # on the shed floor slab (top 8); item area 03 on its top (98)
    "SM_Prop_BarrelWood": ((-480, -265, 8), 0, (58, 58, 86)),
    "SM_Prop_BarrelWood (water butt)": ((-880, 480, 0), 0, (58, 58, 86)),
}


def preview_layout():
    """Puts the meshes where the module level places them, on a ground plate with the 20 m slot outline, stand-in
    boxes for the reused props and orange markers on the item spots. All in Greenhouse_Preview, never exported."""
    for n, (loc, yaw) in LAYOUT.items():
        o = bpy.data.objects[n]
        o.location = (loc[0] / 100, -loc[1] / 100, loc[2] / 100)
        o.rotation_euler = (0, 0, math.radians(-yaw))
    col = bpy.data.collections.get("Greenhouse_Preview")
    if not col:
        col = bpy.data.collections.new("Greenhouse_Preview")
        bpy.context.scene.collection.children.link(col)
    for o in list(col.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    g = ensure_material("Preview_Ground", (0.08, 0.075, 0.055), 1.0)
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
        bpy.ops.mesh.primitive_cube_add(location=(loc[0] / 100, -loc[1] / 100, d[2] / 200))
        c = bpy.context.active_object
        c.scale = (d[0] / 200, d[1] / 200, d[2] / 200)
        c.rotation_euler = (0, 0, math.radians(-yaw))
        c.name = "Preview_" + n.split(" ")[0]
        c.data.materials.append(p_mat)
    spots = [(x, y, BENCH_H) for x, y in ITEM_SPOTS] + [(-680, -262, 90)]
    for x, y, z in spots:
        bpy.ops.mesh.primitive_cube_add(location=(x / 100, -y / 100, (z + 6) / 100))
        c = bpy.context.active_object
        c.scale = (0.12, 0.12, 0.06)
        c.name = "Preview_ItemSpot"
        c.data.materials.append(it)
    for o in list(bpy.context.scene.collection.objects):
        if o.name.startswith("Preview_"):
            bpy.context.scene.collection.objects.unlink(o)
            col.objects.link(o)


def render_previews(out_dir):
    """Workbench stills for review: two outside views, an inside view down the path, and a plan view"""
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
    sc.render.resolution_x, sc.render.resolution_y = 1400, 900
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
    views = [
        ("gh_ext_ne", (1550, 1350, 850), (80, -30, 120), 30, False),
        ("gh_ext_sw", (-1300, -1350, 650), (-120, 0, 160), 30, False),
        ("gh_int", (760, 25, 165), (-400, -20, 120), 16, False),
        ("gh_int_back", (-360, -30, 170), (700, 120, 90), 16, False),
        ("gh_int_shed", (-440, 0, 170), (-800, 40, 100), 13, False),
        ("gh_glass_out", (260, -760, 175), (260, -340, 150), 30, False),
        ("gh_glass_in", (150, 60, 170), (420, 340, 150), 24, False),
        ("gh_plan", (0, 0, 3000), (0, 0, 0), 0, True),
    ]
    paths = []
    for name, eye, tgt, lens, ortho in views:
        sc.render.resolution_x, sc.render.resolution_y = (1100, 1100) if ortho else (1400, 900)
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
