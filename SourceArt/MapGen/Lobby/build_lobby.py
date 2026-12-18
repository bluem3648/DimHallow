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


def _table_radio(b, cx, cy, z0):
    """Field radio set standing on the table at (cx, cy), its panel facing -Y.
    A painted case with a black panel (speaker grille, tuning dial, knobs, jacks), a carry handle
    and side latches, a whip antenna in its insulator, and the handset lying beside it on a curled
    cord. Everything is placed from the case centre, so the whole set moves with cx/cy/z0."""
    CW, CD, CH = 36.0, 24.0, 26.0       # case: width (X), depth (Y), height
    PY = -(CD / 2 + 0.5)                # the panel plate stands a little proud of the case front
    FY = PY - 0.5                       # face of that plate: everything on the panel sits here

    def at(x, y, z):
        return (cx + x, cy + y, z0 + z)

    def knob(x, z, r, h):
        """Knob on the panel: a collar, a tapered body and a pointer rib across its face."""
        b.cyl(at(x, FY - 0.3, z), r + 0.7, 0.6, "Y", "M_Steel", seg=14, jitter=0)
        b.cyl(at(x, FY - 0.6 - h / 2, z), r, h, "Y", "M_Black", seg=14, jitter=0, taper=0.84)
        b.box(at(x, FY - 0.75 - h, z), (0.6, 0.5, r * 1.5), "M_Steel")

    # --- case: shell, front plate, corner guards and a data plate on the side
    b.chamfer_box(at(0, 0, CH / 2), (CW, CD, CH), "M_Paint", bev=1.6)
    b.chamfer_box(at(0, PY, CH / 2), (CW - 6, 1.0, CH - 6), "M_Black", bev=0.3)
    for sx in (-1, 1):
        for sy in (-1, 1):
            b.chamfer_box(at(sx * (CW / 2 - 1.6), sy * (CD / 2 + 0.35), CH / 2), (3.6, 1.0, CH - 1),
                          "M_Steel", bev=0.3)
            b.chamfer_box(at(sx * (CW / 2 + 0.35), sy * (CD / 2 - 1.6), CH / 2), (1.0, 3.6, CH - 1),
                          "M_Steel", bev=0.3)
    b.chamfer_box(at(CW / 2 + 0.3, 3, 9), (0.8, 9, 5), "M_Steel", bev=0.3)

    # --- panel: speaker grille over a dark slot, tuning dial with a scale, knobs, a toggle, jacks
    b.box(at(-8, FY + 0.2, 15), (13.4, 0.4, 11.4), "M_Black")
    for k in range(6):
        b.chamfer_box(at(-8, FY - 0.35, 10.2 + k * 1.9), (12.6, 0.8, 0.95), "M_Paint", bev=0.2)
    b.cyl(at(8, FY - 0.4, 15.5), 6.3, 1.0, "Y", "M_Steel", seg=20, jitter=0)
    b.cyl(at(8, FY - 1.0, 15.5), 5.3, 0.4, "Y", "M_Paint", seg=20, jitter=0)
    for k in range(10):                 # scale ticks round the dial, then the pointer over them
        d = -120 + k * 24
        a = math.radians(d)
        b.box(at(8 + 4.5 * math.cos(a), FY - 1.25, 15.5 + 4.5 * math.sin(a)), (1.7, 0.3, 0.45),
              "M_Black", rot=(d, 0, 0))
    b.box(at(8 + 1.7 * math.cos(math.radians(40)), FY - 1.4, 15.5 + 1.7 * math.sin(math.radians(40))),
          (3.4, 0.35, 0.4), "M_Black", rot=(40, 0, 0))
    b.cyl(at(8, FY - 1.9, 15.5), 1.5, 1.4, "Y", "M_Black", seg=12, jitter=0, taper=0.8)
    for x, r, h in ((-11.0, 2.7, 2.6), (-2.5, 2.7, 2.6), (6.5, 1.9, 2.2)):
        knob(x, 6.0, r, h)
    b.chamfer_box(at(12.5, FY - 0.3, 6.0), (3.0, 0.8, 3.0), "M_Steel", bev=0.3)
    b.cyl(at(12.5, FY - 1.3, 6.9), 0.45, 2.6, "Y", "M_Black", seg=8, jitter=0, rot=(0, 0, 28))
    b.chamfer_box(at(-8, FY - 0.3, 21.4), (13.0, 0.8, 1.8), "M_Steel", bev=0.25)
    for x in (4.0, 8.0, 12.0):
        b.cyl(at(x, FY - 0.45, 21.4), 1.1, 0.9, "Y", "M_Steel", seg=10, jitter=0)
        b.cyl(at(x, FY - 0.95, 21.4), 0.5, 0.3, "Y", "M_Black", seg=8, jitter=0)
    b.cyl(at(-(CW / 2 + 0.6), 0, 8.0), 1.6, 1.2, "X", "M_Steel", seg=12, jitter=0)
    b.cyl(at(-(CW / 2 + 1.5), 0, 8.0), 0.9, 1.0, "X", "M_Black", seg=10, jitter=0)

    # --- carry handle on top, and a draw latch on each side
    for sx in (-1, 1):
        b.chamfer_box(at(sx * 8, 0, CH + 0.8), (3.2, 4.0, 2.0), "M_Steel", bev=0.4)
        b.chamfer_box(at(sx * (CW / 2 + 0.6), -2, 17), (1.4, 5.0, 3.4), "M_Steel", bev=0.4)
        b.chamfer_box(at(sx * (CW / 2 + 1.2), -2, 13.5), (1.2, 3.6, 4.6), "M_Steel", bev=0.4,
                      rot=(0, 0, sx * 4))
    b.tube([at(-8, 0, CH + 1.6), at(-5, 0, CH + 4.2), at(5, 0, CH + 4.2), at(8, 0, CH + 1.6)],
           [0.7] * 4, "M_Black", seg=8)

    # --- whip antenna: a ribbed insulator on the back corner and two telescoped sections
    b.lathe([(0, 0), (2.4, 0), (2.4, 1.2), (1.9, 1.6), (2.4, 2.0), (1.9, 2.4), (2.4, 2.8),
             (1.6, 3.4), (0, 3.4)], "M_Black", c=at(13, 8, CH), seg=12, closed=True)
    b.tube([at(13, 8, CH + 3.2), at(14.5, 9.5, CH + 26)], [0.55, 0.42], "M_Steel", seg=6)
    b.tube([at(14.5, 9.5, CH + 26), at(16.5, 11.5, CH + 48)], [0.34, 0.2], "M_Steel", seg=6)

    # --- handset lying on the table in front of the set, on a cord curling back to its jack
    hx, hy, ha = -30.0, -16.0, 18.0
    hc, hs = math.cos(math.radians(ha)), math.sin(math.radians(ha))

    def H(u, v, z):                     # along the handset (u) and across it (v)
        return at(hx + u * hc - v * hs, hy + u * hs + v * hc, z)

    b.chamfer_box(H(0, 0, 3.8), (13.0, 3.6, 2.6), "M_Black", bev=0.9, rot=(0, ha, 0))
    b.chamfer_box(H(0, -2.0, 4.0), (7.0, 1.2, 1.4), "M_Steel", bev=0.3, rot=(0, ha, 0))
    for u in (-8.2, 8.2):               # earpiece and mouthpiece cups, each with a grille face
        b.lathe([(0, 0), (3.4, 0), (3.6, 0.6), (3.6, 2.6), (3.1, 3.2), (0, 3.2)], "M_Black",
                c=H(u, 0, 0.2), seg=14, closed=True)
        b.cyl(H(u, 0, 3.6), 2.6, 0.5, "Z", "M_Steel", seg=14, jitter=0)
    cord = [H(10.5, 0, 2.8), at(-21.5, -11.0, 2.4), at(-24.0, -7.5, 3.4), at(-23.5, -3.0, 6.2),
            at(-20.5, -0.4, 7.8), at(-(CW / 2 + 1.8), 0, 8.0)]
    b.tube(cord, [0.34] * len(cord), "M_Black", seg=6)


def _table_tins(b, z0):
    """Ration tins left on the table: rolled rims top and bottom, a paper label band with printed
    stripes, and one of them opened with the cut lid bent back off the rim."""
    r = random.Random(4417)
    for k, (x, y, rr, h) in enumerate(((-60.0, -10.0, 4.6, 8.0), (-50.0, 12.0, 4.0, 6.2),
                                       (-70.0, 18.0, 5.0, 10.5))):
        # the rims are stepped square, not sloped: a sloped rim is inside the smoothing angle and
        # melts into the body, which makes the tin read as a plastic tub
        w = rr - 0.5
        b.lathe([(0, 0), (w, 0), (w, 0.35), (rr, 0.35), (rr, 1.15), (w, 1.15),
                 (w, h - 1.15), (rr, h - 1.15), (rr, h - 0.35), (w, h - 0.35), (w, h), (0, h)],
                "M_Steel", c=(x, y, z0), seg=16, closed=True)
        b.cyl((x, y, z0 + h * 0.5), w + 0.25, h * 0.58, "Z", "M_Paint", seg=16, jitter=0)
        for t in (0.28, 0.72):          # printed stripes round the label
            b.cyl((x, y, z0 + h * t), w + 0.4, h * 0.09, "Z", "M_Black", seg=16, jitter=0)
        if k == 1:                      # this one is open: the cut lid stands bent off the rim
            b.lathe([(0, 0), (w - 0.2, 0), (w - 0.2, 0.25), (0, 0.25)], "M_Steel",
                    c=(x + rr * 0.6, y, z0 + h + 1.6), seg=14, closed=True,
                    rot=(64, r.uniform(-20, 20), 0))
            b.lathe([(0, 0), (w - 0.6, 0), (w - 0.6, 0.3), (0, 0.3)], "M_Black",
                    c=(x, y, z0 + h - 1.3), seg=14, closed=True)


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
    _table_radio(b, 42.0, 12.0, 78.0)
    _table_tins(b, 78.0)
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
    """Bank of three steel lockers, 120 wide and 45 deep, front faces +X, the middle door hanging open.
    The carcass is panels (back, sides, top, floor, two dividers) so every bay is a real box, and one helper
    draws a door leaf turned about its own hinge line, so the shut doors and the open one are the same part."""
    state = random.getstate()        # this part makes its own draws; put the stream back so the rest of the lobby is unchanged
    r = random.Random(7741)
    b = Builder("SM_Lobby_Locker", ["M_Paint", "M_Steel", "M_Black"])
    W, D, H = 120.0, 45.0, 190.0
    FX = D / 2                       # front face of the carcass
    PL = 11.0                        # recessed plinth under the bays
    DW, DT, DX = 37.5, 2.2, FX - 1.1  # door leaf: width, thickness, mid plane
    DZ0, DZ1 = 13.5, 182.5
    DZC, DH = (DZ0 + DZ1) / 2, DZ1 - DZ0

    # carcass
    b.chamfer_box((-1.0, 0, PL / 2), (D - 4, W - 4, PL), "M_Black", bev=0.6)
    b.chamfer_box((0, 0, H - 3), (D + 1, W + 2, 6), "M_Paint", bev=0.8)                # top, slight overhang
    b.chamfer_box((-FX + 1, 0, 97.5), (2, W, 173), "M_Paint", bev=0.4)                 # back
    for s in (-1, 1):
        b.chamfer_box((0, s * (W / 2 - 1.5), 97.5), (D, 3, 173), "M_Paint", bev=0.5)   # sides
    b.chamfer_box((-0.5, 0, 12.2), (D - 2, W - 3, 2.4), "M_Paint", bev=0.3)            # floor of the bays
    for s in (-1, 1):
        b.chamfer_box((-0.5, s * 20, 97.5), (D - 3, 2, 171), "M_Paint", bev=0.3)       # dividers

    def leaf(yc, ang):
        """One door, hinged on the -Y edge of its bay. ang = 0 is shut, ang < 0 swings the leaf out to +X.
        Local coords: x from the leaf's own mid plane, y from the hinge line along the leaf."""
        a = math.radians(ang)
        ca, sa = math.cos(a), math.sin(a)
        yh = yc - DW / 2
        rot = (0, ang, 0)

        def P(x, y, z):
            return (DX + x * ca - y * sa, yh + x * sa + y * ca, z)

        b.chamfer_box(P(0, DW / 2, DZC), (DT, DW, DH), "M_Paint", bev=0.35, rot=rot)
        # pressed panel: a rib running round the face
        for y in (5.5, DW - 5.5):
            b.chamfer_box(P(1.35, y, DZC), (1.0, 2.0, DH - 15), "M_Paint", bev=0.25, rot=rot)
        for z in (DZ0 + 7.5, DZ1 - 7.5):
            b.chamfer_box(P(1.35, DW / 2, z), (1.0, DW - 11, 2.0), "M_Paint", bev=0.25, rot=rot)
        # louvres top and bottom: five shallow slats pressed out over a dark slot
        for z0 in (DZ0 + 19, DZ1 - 19):
            b.box(P(1.2, DW / 2, z0), (0.4, 25, 17), "M_Black", rot=rot)
            for i in range(5):
                b.chamfer_box(P(1.45, DW / 2, z0 - 6.4 + 3.2 * i), (0.9, 24, 2.2), "M_Paint", bev=0.2,
                              rot=(30, ang, 0))
        # number card in its holder
        b.chamfer_box(P(1.15, DW / 2, DZ1 - 40), (0.7, 9, 5), "M_Steel", bev=0.2, rot=rot)
        b.box(P(1.45, DW / 2, DZ1 - 40), (0.35, 7, 3.4), "M_Black", rot=rot)
        # handle: a sunk steel cup with a lift bar, and a hasp for a padlock below it
        hy, hz = DW - 7.0, DZC + 4
        b.chamfer_box(P(1.1, hy, hz), (0.8, 10, 27), "M_Steel", bev=0.3, rot=rot)
        b.box(P(1.5, hy, hz), (0.4, 7, 22), "M_Black", rot=rot)
        b.chamfer_box(P(2.0, hy, hz + 3), (1.6, 3.4, 13), "M_Steel", bev=0.3, rot=rot)
        b.chamfer_box(P(1.7, hy, hz - 19), (1.3, 5, 6), "M_Steel", bev=0.3, rot=rot)
        # three hinges on the knuckle line
        for z in (DZ0 + 14, DZC, DZ1 - 14):
            b.chamfer_box(P(1.15, 3.6, z), (0.7, 6.5, 7), "M_Steel", bev=0.2, rot=rot)
            b.cyl(P(1.1, 0.3, z), 1.0, 8.0, "Z", "M_Steel", seg=8, jitter=0)

    for k, yc in enumerate((-40.0, 0.0, 40.0)):
        leaf(yc, -62.0 if k == 1 else r.uniform(-0.7, 0.7))
    # the open bay: the carcass half of its hinges, a shelf, a hanging rail and two hooks
    for z in (DZ0 + 14, DZC, DZ1 - 14):
        b.chamfer_box((20.9, -19.8, z), (1.2, 3.6, 7), "M_Steel", bev=0.2)
    b.chamfer_box((-0.5, 0, 150), (D - 4, 37, 2.2), "M_Paint", bev=0.3)
    b.cyl((4, 0, 142), 0.9, 36, "Y", "M_Steel", seg=8, jitter=0)
    for y in (-11, 7):
        b.cyl((-17.5, y, 128), 0.6, 5, "X", "M_Steel", seg=6, jitter=0)
        b.cyl((-14.6, y, 126), 0.6, 4.5, "Z", "M_Steel", seg=6, jitter=0)
    o = b.finish(smooth=30)
    ucx("SM_Lobby_Locker", 0, (0, 0, 95), (45, 120, 190))
    random.setstate(state)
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
    """Steel shelving unit 120 x 45 x 200 (front +Y) stocked with tins, cartons, jerry cans, sacks and a crate.
    The stock has its own random stream, so re-cutting it leaves every other lobby mesh as it was."""
    b = Builder("SM_Lobby_Shelf", ["M_Galv", "M_Wood", "M_Paint", "M_Paper", "M_Red"])
    r = random.Random(4181)
    ZS = (12.0, 60.0, 108.0, 156.0, 198.0)

    # --- frame: angle-iron corner posts, a shelf pan with turned-down lips, a brace across the back
    for sx in (-1, 1):
        for sy in (-1, 1):
            x, y = sx * 57.8, sy * 20.2
            b.chamfer_box((x, y - sy * 1.3, 100), (4.4, 1.8, 200), "M_Galv", bev=0.3)
            b.chamfer_box((x - sx * 1.3, y, 100), (1.8, 4.4, 200), "M_Galv", bev=0.3)
            b.chamfer_box((x - sx * 1.0, y - sy * 1.0, 1.2), (7.0, 7.0, 2.4), "M_Galv", bev=0.5)
    for z in ZS:
        b.chamfer_box((0, 0, z - 0.8), (118, 43, 1.6), "M_Galv", bev=0.3)
        for sy in (-1, 1):
            b.chamfer_box((0, sy * 21.2, z - 2.6), (118, 1.6, 4.4), "M_Galv", bev=0.3)
    for sx in (-1, 1):   # cross brace on the back; the builder's Y is UE's Y, so the back is -Y
        b.chamfer_box((0, -19.4, (ZS[0] + ZS[-1]) / 2), (3.0, 1.4, 217), "M_Galv", bev=0.3,
                      rot=(sx * 31.0, 0, 0))

    # ---------------------------------------------------------------- stock
    def tin(x, y, z, rr, h, mat):
        """Tin can: rolled rim top and bottom, a paper label band round the body."""
        b.lathe([(0, 0), (rr - 0.5, 0), (rr, 0.7), (rr, h - 0.7), (rr - 0.5, h), (0, h)], "M_Galv",
                c=(x, y, z), seg=12)
        for zz in (0.8, h - 0.8):
            b.lathe([(rr - 0.2, zz - 0.5), (rr + 0.4, zz - 0.5), (rr + 0.4, zz + 0.5), (rr - 0.2, zz + 0.5)],
                    "M_Galv", c=(x, y, z), seg=12, closed=True)
        b.lathe([(rr + 0.05, 2.2), (rr + 0.3, 2.2), (rr + 0.3, h - 2.2), (rr + 0.05, h - 2.2)], mat,
                c=(x, y, z), seg=12, closed=True)

    def carton(x, y, z, w, d, h, mat):
        """Cardboard ration carton: taped seam across the top, a printed panel on the front."""
        tilt = r.uniform(-4, 4)
        b.chamfer_box((x, y, z + h / 2), (w, d, h), mat, bev=0.6, rot=(0, tilt, 0))
        b.chamfer_box((x, y, z + h + 0.15), (w * 0.26, d - 0.6, 0.4), "M_Paper", bev=0.1, rot=(0, tilt, 0))
        b.chamfer_box((x, y + d / 2 + 0.15, z + h * 0.56), (w * 0.62, 0.4, h * 0.36), "M_Red", bev=0.1,
                      rot=(0, tilt, 0))

    def jerry(x, y, z):
        """Jerry can: X-ribbed faces, three handles across the top, a capped spout."""
        b.chamfer_box((x, y, z + 15), (30, 15, 30), "M_Red", bev=1.6)
        for sy in (-1, 1):
            for p in (40, -40):
                b.chamfer_box((x, y + sy * 7.8, z + 15), (30, 0.8, 3.4), "M_Red", bev=0.2, rot=(p, 0, 0))
        for dx in (-9.5, 0, 9.5):
            b.chamfer_box((x + dx, y, z + 31.6), (6.0, 11.0, 3.6), "M_Red", bev=1.0)
        b.cyl((x + 11.5, y, z + 32.4), 2.8, 4.0, "Z", "M_Galv", seg=10, jitter=0)
        b.cyl((x + 11.5, y, z + 34.6), 3.2, 1.6, "Z", "M_Paint", seg=10, jitter=0)

    def sack(x, y, z, h):
        """Canvas sack, lumpy and tied at the neck."""
        prof = [(0, 0), (10.5, 0), (12.0, h * 0.26), (11.0, h * 0.5), (8.4, h * 0.68),
                (6.4, h * 0.8), (6.8, h * 0.88), (4.2, h)]
        b.lathe(prof, "M_Paper", c=(x, y, z), seg=14,
                ring_scale=lambda i, a: 1 + 0.10 * math.sin(3 * a + i) + 0.04 * math.sin(5 * a - i))
        b.lathe([(5.6, h * 0.78), (6.9, h * 0.78), (6.9, h * 0.84), (5.6, h * 0.84)], "M_Wood",
                c=(x, y, z), seg=12, closed=True)

    def minicrate(x, y, z, w, d, h):
        """Small slatted crate: three slats a side over a boarded box."""
        b.chamfer_box((x, y, z + h / 2), (w, d, h), "M_Wood", bev=0.5)
        for k in range(3):
            zz = z + h * (0.18 + 0.32 * k)
            b.chamfer_box((x, y, zz), (w + 0.5, d + 0.5, h * 0.2), "M_Wood", bev=0.3)
        for sx in (-1, 1):
            b.chamfer_box((x + sx * (w / 2 - 1.0), y, z + h / 2), (2.2, d + 0.6, h), "M_Wood", bev=0.3)

    # one row per shelf: walk a cursor along X and only place what still fits, so nothing overlaps
    # its neighbour or hangs off the end. Everything stays within y +/-17 so it clears the back brace.
    SX0, SX1, GAP = -55.0, 55.0, 3.0

    def tins(x, z, room):
        """Short row of tins; the filler when nothing bigger fits. Returns the new cursor."""
        rr = r.uniform(4.6, 5.6)
        pitch = 2 * rr + 1.4
        n = min(r.randint(2, 3), int((room - GAP) // pitch))
        if n < 1:
            return SX1
        h = r.uniform(10.0, 14.0)
        mat = r.choice(["M_Red", "M_Paint", "M_Paper"])
        for k in range(n):
            tin(x + rr + k * pitch, r.uniform(-8, 8), z, rr, h, mat)
        return x + n * pitch + GAP

    for zi, z in enumerate(ZS[:-1]):
        x = SX0
        if zi == 0:                                            # the bottom shelf starts with a crate
            minicrate(x + 17, 0, z, 34, 30, 24)
            x += 34.0 + GAP
        while SX1 - x >= 13.0:
            room = SX1 - x
            kind = r.random()
            if kind < 0.34:                                    # row of tins
                x = tins(x, z, room)
            elif kind < 0.62:                                  # carton, sometimes two stacked
                w = min(r.uniform(22, 32), room - GAP)
                if w < 16.0:
                    x = tins(x, z, room)
                    continue
                d = r.uniform(22, 30)
                h = r.uniform(14, 22)
                mat = r.choice(["M_Paper", "M_Wood"])
                carton(x + w / 2, r.uniform(-2, 3), z, w, d, h, mat)
                if r.random() < 0.45 and h < 19:
                    carton(x + w / 2 + r.uniform(-1.5, 1.5), r.uniform(-2, 2), z + h + 0.3,
                           w * r.uniform(0.7, 0.9), d * 0.85, r.uniform(10, 15), "M_Paper")
                x += w + GAP
            elif kind < 0.78:                                  # jerry can
                if room < 30.0 + GAP:
                    x = tins(x, z, room)
                    continue
                jerry(x + 16, r.uniform(-3, 3), z)
                x += 32.0 + GAP
            elif kind < 0.92:                                  # sack
                if room < 28.0 + GAP:
                    x = tins(x, z, room)
                    continue
                sack(x + 14, r.uniform(-3, 3), z, r.uniform(26, 34))
                x += 28.0 + GAP
            else:                                              # a gap in the stock
                x += r.uniform(8, 16)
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
