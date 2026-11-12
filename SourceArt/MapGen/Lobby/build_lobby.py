"""Lobby: an abandoned underground shelter at the bottom of the lift shaft (players wait here, then ride up).

Run headless:
    blender -b --python run_mod.py -- Lobby/build_lobby.py out.blend export
All sizes are UE cm, floor top at z = 0. Shell, pipes and rubble are built in level coordinates (place at the origin);
props are built around their own pivot.

Layout (top view, +X right):
    Lift hall   x -450..450,  y -450..450, ceiling 4.2 m. Lift pit 4.4 x 4.4 m in the middle (SM_Lobby_LiftPlatform = exit lift without the chain,
                open side +X), shaft rises to 18 m and ends at the closed hatch with a crack of daylight.
    Waiting room x 480..1580, y -550..550, ceiling 3.4 m. Cots, table, stove, lockers, map board.
    Supply room x 650..1350, y -1130..-580, ceiling 3.0 m. Reached only through the counter window in the
                waiting room's -Y wall (shop); its steel door is shut.
    Stair alcove x 1610..2050, y -160..160: stairs up to the surface, caved in and boarded over.

Material slots (UE instances, see ue_lobby.py):
    M_Wall MI_Wall_CMU, M_Floor MI_Floor_Concrete, M_Ceiling MI_Lobby_Ceiling (MI_Exit_Concrete with Wetness 0), M_Hazard MI_Exit_PaintYellow,
    M_Black MI_Lib_Rubber, M_Steel MI_Lib_Iron, M_Rust MI_Lib_Rust, M_Galv MI_Lib_Galv, M_Paint MI_Lib_PaintGreen,
    M_Wood MI_Lib_WoodDark, M_Canvas MI_Lib_Canvas, M_Cloth MI_Lib_Cloth, M_Paper MI_Lib_PaintCream,
    M_Red MI_Lib_PaintRed, M_Glass MI_Lib_PaintCream, M_Stone MI_Exit_Concrete
"""
import math
import random

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Lobby"

# room extents (cm)
HALL = (-450, 450, -450, 450, 420)
WAIT = (480, 1580, -550, 550, 340)
SUPPLY = (650, 1350, -1130, -580, 300)
ALCOVE = (1610, 2050, -160, 160, 560)
PIT, PIT_D = 220, 620          # pit half size, depth
SHAFT, SHAFT_TOP = 240, 1800   # shaft half size, hatch height
DOOR_W, DOOR_H = 120, 260      # hall -> waiting room doorway half width, height
WIN = (850, 1150, 95, 215)     # shop window in the waiting room's -Y wall: x0, x1, z0, z1
SDOOR = (680, 780, 220)        # supply room steel door: x0, x1, height
T = 30                         # wall thickness


class Shell:
    """Boxes with world UVs plus one UCX box each (the shell is walked on and against everywhere)."""

    def __init__(self, name, mats):
        self.b = Builder(name, mats)
        self.name = name
        self.boxes = []

    def box(self, x0, x1, y0, y1, z0, z1, mat, col=True):
        c = ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2)
        d = (x1 - x0, y1 - y0, z1 - z0)
        self.b.box(c, d, mat, world_uv=True)
        if col:
            self.boxes.append((c, d))

    def finish(self):
        o = self.b.finish()
        for i, (c, d) in enumerate(self.boxes):
            ucx(self.name, i, c, d)
        return o


def wall_x(s, x0, x1, y0, y1, z1, holes=()):
    """Wall slab spanning x0..x1 (thin in y) with rectangular openings holes = [(xa, xb, za, zb)]"""
    xs = sorted({x0, x1, *[h[0] for h in holes], *[h[1] for h in holes]})
    for a, b_ in zip(xs, xs[1:]):
        cuts = [h for h in holes if h[0] <= a and b_ <= h[1]]
        z = 0
        for h in sorted(cuts, key=lambda h: h[2]):
            if h[2] > z:
                s.box(a, b_, y0, y1, z, h[2], "M_Wall")
            z = h[3]
        if z < z1:
            s.box(a, b_, y0, y1, z, z1, "M_Wall")


def wall_y(s, x0, x1, y0, y1, z1, holes=()):
    ys = sorted({y0, y1, *[h[0] for h in holes], *[h[1] for h in holes]})
    for a, b_ in zip(ys, ys[1:]):
        cuts = [h for h in holes if h[0] <= a and b_ <= h[1]]
        z = 0
        for h in sorted(cuts, key=lambda h: h[2]):
            if h[2] > z:
                s.box(x0, x1, a, b_, z, h[2], "M_Wall")
            z = h[3]
        if z < z1:
            s.box(x0, x1, a, b_, z, z1, "M_Wall")


def build_shell(rnd):
    s = Shell("SM_Lobby_Shell", ["M_Wall", "M_Floor", "M_Ceiling", "M_Hazard", "M_Black", "M_Steel"])
    hx0, hx1, hy0, hy1, hh = HALL
    wx0, wx1, wy0, wy1, wh = WAIT
    sx0, sx1, sy0, sy1, sh = SUPPLY
    ax0, ax1, ay0, ay1, ah = ALCOVE
    F = 20   # floor / ceiling slab thickness
    # --- lift hall: floor around the pit, pit walls and bottom
    s.box(hx0, hx1, PIT, hy1, -F, 0, "M_Floor")
    s.box(hx0, hx1, hy0, -PIT, -F, 0, "M_Floor")
    s.box(hx0, -PIT, -PIT, PIT, -F, 0, "M_Floor")
    s.box(PIT, hx1, -PIT, PIT, -F, 0, "M_Floor")
    s.box(-PIT - 20, PIT + 20, PIT, PIT + 20, -PIT_D, -F, "M_Wall")
    s.box(-PIT - 20, PIT + 20, -PIT - 20, -PIT, -PIT_D, -F, "M_Wall")
    s.box(-PIT - 20, -PIT, -PIT, PIT, -PIT_D, -F, "M_Wall")
    s.box(PIT, PIT + 20, -PIT, PIT, -PIT_D, -F, "M_Wall")
    s.box(-PIT, PIT, -PIT, PIT, -PIT_D - F, -PIT_D, "M_Black")
    # hazard band round the pit: yellow / black blocks
    k = 0
    for side in range(4):
        for t in range(-PIT - 30, PIT + 30, 30):
            mat = "M_Hazard" if k % 2 == 0 else "M_Black"
            k += 1
            if side == 0:
                s.box(t, t + 30, PIT, PIT + 30, 0, 0.6, mat, col=False)
            elif side == 1:
                s.box(t, t + 30, -PIT - 30, -PIT, 0, 0.6, mat, col=False)
            elif side == 2 and -PIT <= t < PIT:
                s.box(-PIT - 30, -PIT, t, t + 30, 0, 0.6, mat, col=False)
            elif side == 3 and -PIT <= t < PIT:
                s.box(PIT, PIT + 30, t, t + 30, 0, 0.6, mat, col=False)
    # hall walls (the +X wall is shared with the waiting room)
    s.box(hx0 - T, hx0, hy0 - T, hy1 + T, 0, hh + F, "M_Wall")
    s.box(hx0, hx1, hy1, hy1 + T, 0, hh + F, "M_Wall")
    s.box(hx0, hx1, hy0 - T, hy0, 0, hh + F, "M_Wall")
    wall_y(s, hx1, wx0, wy0 - T, wy1 + T, hh + F, holes=[(-DOOR_W, DOOR_W, 0, DOOR_H)])
    # hall ceiling around the shaft, shaft walls, guide rails, the shut hatch with a crack of light
    s.box(hx0, hx1, SHAFT, hy1, hh, hh + F, "M_Ceiling")
    s.box(hx0, hx1, hy0, -SHAFT, hh, hh + F, "M_Ceiling")
    s.box(hx0, -SHAFT, -SHAFT, SHAFT, hh, hh + F, "M_Ceiling")
    s.box(SHAFT, hx1, -SHAFT, SHAFT, hh, hh + F, "M_Ceiling")
    # shaft walls start on top of the ceiling slab. Starting them at the ceiling's underside made them overlap the
    # slab, so the slab's underside and inner edge shared a plane with the walls there (that flickers)
    s.box(-SHAFT - T, SHAFT + T, SHAFT, SHAFT + T, hh + F, SHAFT_TOP + 40, "M_Wall")
    s.box(-SHAFT - T, SHAFT + T, -SHAFT - T, -SHAFT, hh + F, SHAFT_TOP + 40, "M_Wall")
    s.box(-SHAFT - T, -SHAFT, -SHAFT, SHAFT, hh + F, SHAFT_TOP + 40, "M_Wall")
    s.box(SHAFT, SHAFT + T, -SHAFT, SHAFT, hh + F, SHAFT_TOP + 40, "M_Wall")
    for sx in (-1, 1):
        for sy in (-1, 1):
            s.box(sx * 228 - 6, sx * 228 + 6, sy * 228 - 6, sy * 228 + 6, -PIT_D, SHAFT_TOP, "M_Steel", col=False)
    for sx in (-1, 1):   # two hatch leaves meeting at x = 0, a 3 cm gap between them
        s.box(min(sx * 1.5, sx * SHAFT), max(sx * 1.5, sx * SHAFT), -SHAFT, SHAFT, SHAFT_TOP, SHAFT_TOP + 12, "M_Steel")
    for z in range(int(hh) + 200, SHAFT_TOP, 300):   # rungs of a service ladder up one shaft wall
        s.box(-60, 60, -SHAFT + 2, -SHAFT + 8, z, z + 4, "M_Steel", col=False)
    # --- waiting room
    s.box(wx0, wx1, wy0, wy1, -F, 0, "M_Floor")
    s.box(wx0, wx1, wy0, wy1, wh, wh + F, "M_Ceiling")
    s.box(hx1, wx1 + T, wy1, wy1 + T, 0, wh + F, "M_Wall")
    wall_x(s, hx1, wx1 + T, wy0 - T, wy0, wh + F, holes=[(WIN[0], WIN[1], WIN[2], WIN[3]), (SDOOR[0], SDOOR[1], 0, SDOOR[2])])
    wall_y(s, wx1, wx1 + T, wy0 - T, wy1 + T, wh + F, holes=[(ay0, ay1, 0, 300)])
    # --- supply room
    s.box(sx0, sx1, sy0, sy1, -F, 0, "M_Floor")
    s.box(sx0, sx1, sy0, sy1, sh, sh + F, "M_Ceiling")
    s.box(sx0 - T, sx1 + T, sy0 - T, sy0, 0, sh + F, "M_Wall")
    s.box(sx0 - T, sx0, sy0, sy1, 0, sh + F, "M_Wall")
    s.box(sx1, sx1 + T, sy0, sy1, 0, sh + F, "M_Wall")
    # --- stair alcove: stairs up to a caved-in landing
    s.box(ax0 - T, ax1, ay0, ay1, -F, 0, "M_Floor")
    s.box(ax0 - T, ax1 + T, ay1, ay1 + T, 0, ah + F, "M_Wall")
    s.box(ax0 - T, ax1 + T, ay0 - T, ay0, 0, ah + F, "M_Wall")
    s.box(ax1, ax1 + T, ay0, ay1, 0, ah + F, "M_Wall")
    s.box(ax0 - T, ax1, ay0, ay1, ah, ah + F, "M_Ceiling")
    s.box(wx1, wx1 + T, ay0, ay1, wh + F, ah + F, "M_Wall")    # the alcove is taller than the waiting room
    for k in range(14):
        x = ax0 + 30 + k * 28
        s.box(x, ax1, ay0, ay1, 0, (k + 1) * 18, "M_Floor")
    # floor under the door openings, so there is no slot in the floor where the walls are cut
    s.box(hx1, wx0, -DOOR_W, DOOR_W, -F, 0, "M_Floor")
    s.box(SDOOR[0], SDOOR[1], wy0 - T, wy0, -F, 0, "M_Floor")
    # steel frames round the doorway and the shop window. They stand 3 cm proud of the opening's faces so the
    # two never share a plane (that flickers)
    for y in (-DOOR_W - 6, DOOR_W - 3):
        s.box(hx1 - 4, wx0 + 4, y, y + 9, 0, DOOR_H - 3, "M_Steel", col=False)
    s.box(hx1 - 4, wx0 + 4, -DOOR_W - 6, DOOR_W + 6, DOOR_H - 3, DOOR_H + 6, "M_Steel", col=False)
    return s.finish()


def build_pipes(rnd):
    """Ceiling services: a rusty water main and a painted pipe along the rooms, conduit with junction boxes, a duct."""
    b = Builder("SM_Lobby_Pipes", ["M_Rust", "M_Paint", "M_Galv", "M_Steel"])
    wh = WAIT[4]
    # main pipes from the shaft wall through the hall and along the waiting room's +Y side
    for y, r, mat, z in ((395, 7, "M_Rust", 375), (365, 4.5, "M_Paint", 390)):
        run = [(-420, y, z), (430, y, z), (470, y, z), (520, y + 90, wh - 35), (1560, y + 90, wh - 35)]
        b.tube(run, [r] * len(run), mat, seg=10)
        for x in range(-400, 1560, 200):   # hangers
            zz = z if x < 450 else wh - 35
            yy = y if x < 450 else y + 90
            ceil = HALL[4] if x < 450 else wh
            b.chamfer_box((x, yy, (zz + r + ceil) / 2), (3, 3, ceil - zz - r), "M_Steel", bev=0.3)
            b.lathe([(r + 0.6, -2), (r + 1.4, -2), (r + 1.4, 2), (r + 0.6, 2)], "M_Steel", c=(x, yy, zz), axis="X", seg=10, closed=True)
    # valve wheel on the main near the stove corner
    b.lathe([(9, -1), (11, 0), (9, 1), (7, 0)], "M_Paint", c=(1400, 485, wh - 55), axis="Y", seg=14, closed=True)
    b.tube([(1400, 485, wh - 35), (1400, 485, wh - 55)], [1.5, 1.5], "M_Steel", seg=6)
    # vent duct across the waiting room ceiling, a grille over the table
    b.chamfer_box((1000, -200, wh - 18), (1080, 40, 30), "M_Galv", bev=1.5)
    b.chamfer_box((1000, -200, wh - 34), (50, 30, 3), "M_Steel", bev=0.5)
    # conduit with junction boxes down the hall walls to the light switches
    for x0, y0 in ((-440, -150), (-440, 150)):
        b.tube([(x0, y0, HALL[4] - 5), (x0, y0, 150)], [1.6, 1.6], "M_Steel", seg=6)
        b.chamfer_box((x0 + 3, y0, 140), (6, 12, 16), "M_Steel", bev=1)
    b.tube([(-440, -150, HALL[4] - 5), (-440, 150, HALL[4] - 5)], [1.6, 1.6], "M_Steel", seg=6)
    return b.finish(smooth=40)


def build_rubble(rnd):
    """Cave-in at the top of the stairs: a heap of broken slabs and earth, planks nailed across the stairwell"""
    b = Builder("SM_Lobby_Rubble", ["M_Stone", "M_Wood", "M_Rust", "M_Black"])
    ax0, ax1, ay0, ay1, ah = ALCOVE
    hgt = b.mound((2000, 0, 100), 220, 155, 380, "M_Black", rnd, seg=20, rings=6, rough=0.18, power=0.4, edge=0.05)
    for _ in range(26):
        x, y = rnd.uniform(1800, 2040), rnd.uniform(-150, 150)
        z = hgt(x, y)
        if z <= 101:
            continue
        sz = rnd.uniform(25, 70)
        b.chamfer_box((x, y, z + sz * 0.15), (sz, sz * rnd.uniform(0.5, 1), sz * 0.25), "M_Stone", bev=2,
                      rot=(rnd.uniform(-35, 35), rnd.uniform(0, 360), rnd.uniform(-35, 35)))
    for k in range(5):   # rebar sticking out of the slabs
        x, y = rnd.uniform(1850, 2000), rnd.uniform(-120, 120)
        z = hgt(x, y)
        b.tube([(x, y, z), (x - rnd.uniform(10, 40), y + rnd.uniform(-20, 20), z + rnd.uniform(40, 90))], [0.8, 0.8], "M_Rust", seg=4)
    # boards across the stairwell at the alcove mouth, one hanging loose
    for k, z in enumerate((40, 95, 150, 205)):
        rot = (0, 0, rnd.uniform(-6, 6)) if k != 2 else (0, 0, 24)
        b.chamfer_box((ax0 + 6, 0, z), (3, 330, 18), "M_Wood", bev=0.6, rot=rot)
    for y in (-150, 150):
        b.chamfer_box((ax0 + 10, y, 130), (8, 8, 260), "M_Wood", bev=1)
    return b.finish(smooth=35)


# ---------------------------------------------------------------------------------------------------- props
def build_cot(rnd):
    """Folding camp bed, 190 x 70, with a rumpled blanket and a pillow. Long axis X."""
    b = Builder("SM_Lobby_Cot", ["M_Steel", "M_Canvas", "M_Cloth"])
    for y in (-33, 33):
        b.tube([(-95, y, 40), (95, y, 40)], [1.6, 1.6], "M_Steel", seg=6)
    for x in (-80, 0, 80):     # X legs
        for s in (-1, 1):
            b.tube([(x - 12 * s, -33, 40), (x + 12 * s, -33, 1)], [1.3, 1.3], "M_Steel", seg=5)
            b.tube([(x - 12 * s, 33, 40), (x + 12 * s, 33, 1)], [1.3, 1.3], "M_Steel", seg=5)
    b.round_box((0, 0, 41), (186, 66, 2), "M_Canvas", r=1, steps=1, squash=lambda x, y, z: (x, y, z - 2.5 * (1 - (y / 33) ** 2)))
    b.round_box((-10, 0, 45), (130, 70, 6), "M_Cloth", r=3, steps=2,
                squash=lambda x, y, z: (x, y * (1 + 0.03 * math.sin(x / 9)), z + 2.5 * math.sin(x / 17) * math.cos(y / 20)))
    b.round_box((76, 0, 47), (28, 50, 10), "M_Cloth", r=4, steps=2)
    o = b.finish(smooth=40)
    ucx("SM_Lobby_Cot", 0, (0, 0, 25), (190, 70, 50))
    return o


def build_table(rnd):
    """Work table (wood top, steel legs) with two benches, a field radio and a few cans. Long axis X."""
    b = Builder("SM_Lobby_Table", ["M_Wood", "M_Steel", "M_Paint", "M_Black"])
    for k in range(5):
        b.chamfer_box((0, -36 + k * 18, 76), (200, 17, 4), "M_Wood", bev=0.6)
    for x in (-90, 90):
        for y in (-38, 38):
            b.chamfer_box((x, y, 37), (5, 5, 74), "M_Steel", bev=0.6)
        b.chamfer_box((x, 0, 15), (4, 76, 4), "M_Steel", bev=0.4)
    for y in (-75, 75):    # benches
        b.chamfer_box((0, y, 44), (180, 28, 5), "M_Wood", bev=0.8)
        for x in (-75, 75):
            b.chamfer_box((x, y, 21), (6, 22, 42), "M_Wood", bev=0.8)
    # field radio with handset and antenna
    b.chamfer_box((40, 10, 90), (34, 22, 24), "M_Paint", bev=1.5)
    b.chamfer_box((40, -1.5, 94), (26, 1, 10), "M_Black", bev=0.3)
    for k in range(2):
        b.lathe([(0, 0), (2.4, 0), (2.4, 2), (0, 2)], "M_Black", c=(32 + k * 10, -1, 84), axis="Y", seg=10, rot=(0, 0, 0))
    b.tube([(54, 18, 102), (60, 22, 150)], [0.5, 0.3], "M_Steel", seg=4)
    b.round_box((10, 20, 81), (20, 7, 6), "M_Black", r=2, steps=1)
    for x, y in ((-60, -10), (-50, 12), (-70, 18)):
        b.lathe([(0, 0), (4, 0), (4, 11), (3.6, 11.6), (0, 11.6)], "M_Steel", c=(x, y, 78), seg=10)
    o = b.finish(smooth=40)
    ucx("SM_Lobby_Table", 0, (0, 0, 39), (200, 90, 78))
    for i, y in enumerate((-75, 75)):
        ucx("SM_Lobby_Table", 1 + i, (0, y, 23), (180, 28, 46))
    return o


def build_stove(rnd):
    """Drum stove on legs with a fire door, flue pipe up to the 3.4 m ceiling"""
    b = Builder("SM_Lobby_Stove", ["M_Steel", "M_Rust", "M_Black"])
    b.lathe([(0, -42), (29, -42), (30, -40), (30, 40), (29, 42), (0, 42)], "M_Rust", c=(0, 0, 60), axis="X", seg=18)
    for x in (-30, 30):
        for y in (-22, 22):
            b.tube([(x, y, 40), (x * 1.1, y * 1.2, 0)], [1.8, 1.8], "M_Steel", seg=6)
    b.chamfer_box((43, 0, 58), (3, 30, 24), "M_Steel", bev=0.6)                 # fire door on the +X end
    b.chamfer_box((44.8, 0, 50), (1, 22, 4), "M_Black", bev=0.2)
    b.tube([(46, 12, 62), (52, 12, 62)], [0.9, 0.9], "M_Steel", seg=5)
    b.tube([(-20, 0, 88), (-20, 0, 140), (-24, 0, 200), (-24, 0, 340)], [7.5] * 4, "M_Black", seg=10)
    b.lathe([(7.4, 0), (12, 0), (12, 2), (7.4, 2)], "M_Steel", c=(-24, 0, 336), seg=12, closed=True)
    o = b.finish(smooth=40)
    ucx("SM_Lobby_Stove", 0, (0, 0, 45), (90, 64, 90))
    return o


def build_locker(rnd):
    """Bank of three steel lockers, 120 wide, front faces +X, the middle door hanging open"""
    b = Builder("SM_Lobby_Locker", ["M_Paint", "M_Steel", "M_Black"])
    b.chamfer_box((0, 0, 95), (45, 120, 190), "M_Paint", bev=1.2)
    b.chamfer_box((0, 0, 4), (40, 116, 8), "M_Black", bev=0.5)
    for k, y in enumerate((-40, 0, 40)):
        if k == 1:
            b.chamfer_box((22.6, y, 100), (0.6, 36, 170), "M_Black", bev=0.1)    # dark opening
            b.chamfer_box((22 + 17, y - 18 - 12, 100), (1.6, 36, 170), "M_Paint", bev=0.4, rot=(0, -62, 0))
            continue
        b.chamfer_box((23, y, 100), (1.6, 37, 172), "M_Paint", bev=0.4)
        for z in (170, 160, 150):
            b.chamfer_box((23.9, y, z), (0.4, 22, 2), "M_Black", bev=0.1)
        b.chamfer_box((24.4, y + 12, 105), (1.6, 3, 10), "M_Steel", bev=0.3)
    o = b.finish(smooth=30)
    ucx("SM_Lobby_Locker", 0, (0, 0, 95), (45, 120, 190))
    return o


def build_mapboard(rnd):
    """Wall board with a forest map, pinned notes and a route drawn in red. Front faces +X, back on the wall."""
    b = Builder("SM_Lobby_MapBoard", ["M_Wood", "M_Paper", "M_Red", "M_Steel"])
    b.chamfer_box((1.5, 0, 0), (3, 180, 110), "M_Wood", bev=0.6)
    for y in (-92, 92):
        b.chamfer_box((3, y, 0), (4, 5, 116), "M_Wood", bev=0.6)
    for z in (-57, 57):
        b.chamfer_box((3, 0, z), (4, 189, 5), "M_Wood", bev=0.6)
    b.chamfer_box((3.3, -20, 5), (0.4, 100, 76), "M_Paper", bev=0.05, rot=(0, 0, 1.5))     # the map
    for k in range(7):
        y, z = rnd.uniform(40, 80), rnd.uniform(-40, 40)
        b.chamfer_box((3.4, y, z), (0.3, rnd.uniform(14, 22), rnd.uniform(18, 26)), "M_Paper", bev=0.05, rot=(0, 0, rnd.uniform(-8, 8)))
        b.lathe([(0, 0), (1, 0), (1, 1.2), (0, 1.2)], "M_Red", c=(3.5, y, z + 9), axis="X", seg=6)
    route = [(3.6, -60, -20), (3.6, -40, -8), (3.6, -28, 10), (3.6, -5, 14), (3.6, 15, 30)]
    b.tube(route, [0.6] * len(route), "M_Red", seg=4)
    o = b.finish(smooth=30)
    return o


def build_lamp():
    """Caged bulkhead lamp, back plate on the wall, faces +X; the bulb centre is 14 cm out (put the light there)"""
    b = Builder("SM_Lobby_Lamp", ["M_Steel", "M_Glass"])
    b.lathe([(0, 0), (11, 0), (11, 3), (9, 4), (0, 4)], "M_Steel", c=(0, 0, 0), axis="X", seg=14)
    b.lathe([(0, 4), (7, 4), (8, 10), (6.5, 17), (0, 19)], "M_Glass", c=(0, 0, 0), axis="X", seg=14)
    for k in range(6):
        a = 2 * math.pi * k / 6
        pts = [(4, 9 * math.cos(a), 9 * math.sin(a)), (11, 10.5 * math.cos(a), 10.5 * math.sin(a)), (19, 7 * math.cos(a), 7 * math.sin(a)), (21, 0, 0)]
        b.tube(pts, [0.5] * 4, "M_Steel", seg=4, close_end=False)
    b.lathe([(10, 10.5), (11, 10.5), (11, 12), (10, 12)], "M_Steel", c=(0, 0, 0), axis="X", seg=14, closed=True)
    return b.finish(smooth=40)


def build_fluo():
    """Ceiling fluorescent fitting, 125 cm, hanging 30 cm on two chains; origin at the ceiling"""
    b = Builder("SM_Lobby_FluoLamp", ["M_Steel", "M_Glass"])
    b.chamfer_box((0, 0, -32), (126, 16, 5), "M_Steel", bev=0.8)
    for y in (-4, 4):
        b.lathe([(0, -60), (1.4, -60), (1.4, 60), (0, 60)], "M_Glass", c=(0, y, -36), axis="X", seg=8)
    for x in (-50, 50):
        b.tube([(x, 0, 0), (x, 0, -29.5)], [0.4, 0.4], "M_Steel", seg=4)
    return b.finish(smooth=40)


def build_shelf(rnd):
    """Steel shelving unit 120 x 45 x 200 (front +Y) stocked with boxes, cans and jerry cans"""
    b = Builder("SM_Lobby_Shelf", ["M_Galv", "M_Wood", "M_Paint", "M_Paper", "M_Red"])
    for x in (-58, 58):
        for y in (-20, 20):
            b.chamfer_box((x, y, 100), (4, 4, 200), "M_Galv", bev=0.4)
    for z in (12, 60, 108, 156, 198):
        b.chamfer_box((0, 0, z), (120, 44, 2), "M_Galv", bev=0.3)
    for z in (12, 60, 108, 156):
        x = -54
        while x < 50:
            kind = rnd.random() if x < 20 else rnd.random() * 0.4 + 0.75 if x < 36 else 1.0
            if kind >= 1.0:
                break
            if kind < 0.4:      # crate / box
                w = min(rnd.uniform(20, 34), 56 - x)
                h = rnd.uniform(16, 32)
                b.chamfer_box((x + w / 2, rnd.uniform(-4, 4), z + 1 + h / 2), (w, rnd.uniform(26, 38), h),
                              rnd.choice(["M_Wood", "M_Paper"]), bev=0.8, rot=(0, rnd.uniform(-5, 5), 0))
                x += w + 2
            elif kind < 0.75:   # row of cans
                for k in range(rnd.randint(2, 3)):
                    b.lathe([(0, 0), (5, 0), (5, 13), (4.4, 13.6), (0, 13.6)], rnd.choice(["M_Paint", "M_Red", "M_Galv"]),
                            c=(x + 5 + k * 11, rnd.uniform(-10, 10), z + 1), seg=10)
                x += 12 * 3
            else:               # jerry can
                b.round_box((x + 9, 0, z + 1 + 23), (17, 34, 46), "M_Red", r=3, steps=1)
                x += 20
    o = b.finish(smooth=40)
    ucx("SM_Lobby_Shelf", 0, (0, 0, 100), (120, 45, 200))
    return o


def build_counter(rnd):
    """Shop window fitted in the waiting room's -Y wall: counter slab through the wall, wire grille above with a
    pass-through slot, a call bell. Origin = window centre at floor level on the wall's centre line, waiting room +Y."""
    b = Builder("SM_Lobby_ShopCounter", ["M_Wood", "M_Steel", "M_Galv"])
    w = (WIN[1] - WIN[0]) / 2
    z0, z1 = WIN[2], WIN[3]
    b.chamfer_box((0, 10, z0 + 2.5), (2 * w + 20, 80, 5), "M_Wood", bev=0.8)
    for x in (-w + 15, w - 15):
        b.chamfer_box((x, 38, (z0 - 2) / 2), (8, 8, z0 - 2), "M_Steel", bev=0.5)   # brackets under the waiting room side
    # grille: frame and wire grid from 30 cm above the counter up to the lintel
    gz0 = z0 + 30
    b.chamfer_box((0, -2, gz0), (2 * w, 4, 3), "M_Steel", bev=0.4)
    for k in range(int(2 * w / 6) + 1):
        x = -w + k * 6
        b.chamfer_box((x, -2, (gz0 + z1) / 2), (0.6, 0.6, z1 - gz0), "M_Galv", bev=0.1)
    for z in range(int(gz0) + 6, int(z1), 6):
        b.chamfer_box((0, -2, z), (2 * w, 0.6, 0.6), "M_Galv", bev=0.1)
    b.chamfer_box((0, 30, z0 + 9), (8, 8, 8), "M_Steel", bev=2)          # call bell base
    b.lathe([(0, 0), (4, 0), (3.6, 3), (1.5, 5), (0, 5.3)], "M_Galv", c=(0, 30, z0 + 13), seg=12)
    o = b.finish(smooth=40)
    ucx("SM_Lobby_ShopCounter", 0, (0, 10, z0 + 2.5), (2 * w + 20, 80, 5))
    ucx("SM_Lobby_ShopCounter", 1, (0, -2, (gz0 + z1) / 2), (2 * w, 4, z1 - gz0))
    return o


def build_door():
    """Steel door 100 x 220 in a frame, shut. Origin at the bottom centre of the opening, door plane = wall centre"""
    b = Builder("SM_Lobby_Door", ["M_Paint", "M_Steel", "M_Black"])
    W, H = 100, 220
    b.chamfer_box((0, 0, H / 2), (W - 2, 5, H - 2), "M_Paint", bev=0.8)
    for x in (-W / 2 - 4, W / 2 + 4):
        b.chamfer_box((x, 0, H / 2 + 4), (8, 34, H + 8), "M_Steel", bev=0.6)
    b.chamfer_box((0, 0, H + 4), (W + 16, 34, 8), "M_Steel", bev=0.6)
    for s in (-1, 1):
        b.tube([(35, s * 3, 100), (35, s * 9, 100), (22, s * 9, 100)], [1.2] * 3, "M_Steel", seg=6)
        b.chamfer_box((0, s * 2.8, 175), (60, 0.6, 30), "M_Black", bev=0.2)   # stencil plate
    o = b.finish(smooth=30)
    ucx("SM_Lobby_Door", 0, (0, 0, H / 2), (W, 6, H))
    return o


NAMES = ["SM_Lobby_Shell", "SM_Lobby_Pipes", "SM_Lobby_Rubble", "SM_Lobby_Cot", "SM_Lobby_Table", "SM_Lobby_Stove",
         "SM_Lobby_Locker", "SM_Lobby_MapBoard", "SM_Lobby_Lamp", "SM_Lobby_FluoLamp", "SM_Lobby_Shelf",
         "SM_Lobby_ShopCounter", "SM_Lobby_Door", "SM_Lobby_LiftPlatform"]


def build_lift():
    """The exit module's lift platform without the chain across its open side (players walk on from the waiting room)."""
    ns = dict(globals())
    exec(open(OUT + "/../Exit/build_exit.py", encoding="utf-8").read(), ns)
    return ns["build_lift_platform"](random.Random(51), name="SM_Lobby_LiftPlatform", chain=False)


def build_all():
    for o in [o for o in bpy.data.objects if o.name.startswith(("SM_Lobby_", "UCX_SM_Lobby_"))]:
        bpy.data.objects.remove(o, do_unlink=True)
    rnd = random.Random(1203)
    random.seed(1203)
    made = [build_shell(rnd), build_pipes(rnd), build_rubble(rnd), build_cot(rnd), build_table(rnd), build_stove(rnd),
            build_locker(rnd), build_mapboard(rnd), build_lamp(), build_fluo(), build_shelf(rnd), build_counter(rnd), build_door(),
            build_lift()]
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_set(True)
    return made
