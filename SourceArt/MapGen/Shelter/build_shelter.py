"""Shelter (L module): a concrete bunker buried under an earth mound, with the shop and the start lift inside.
The round starts here: the players ride the start lift up out of a shaft in the middle of the room (2026-12-19,
the separate start module was folded into the shelter and the room grew from 11.6 x 10 m to 16 x 14 m).

Load in Blender after mapgen_blender.py, then call build_all() and export_all().
All sizes are UE cm, module origin = slot centre at ground level (z = 0). Nothing goes below z = 0 except
slab undersides, because the fixed Landscape closes the ground off at z = 0.

Layout (top view, +X towards the trench, i.e. the way in):
    Mound        plateau x -1440..240, y -740..740 at 4.8 m, skirt falling 0.55 per cm to the ground.
                 A trench is cut out of it for x > 240, |y| < 300, so the way to the door is open.
    Body         outer x -1440..240, y -740..740, buried. One room inside: x -1400..200, y -700..700,
                 ceiling 2.8 m. The start lift's 4.2 m shaft opens in the floor at START_LIFT.
                 The shop is the booth set into the far wall (x -1400), which
                 faces the door: a partition used to stand here for six vending machines, taken out
                 2026-11-23 because the booth's window has to look into solid wall for the dark behind it.
    Entry stub   outer x 240..560, y -230..230. Corridor x 240..520, y -150..150, ceiling 2.3 m, blast door
                 in the x 520..560 wall. A concrete visor sticks out over the door.
    Trench       x 560..1120, |y| < 300: concrete apron with stepped retaining walls holding the mound back.

Material slots (UE instances, see Docs/MAP_GENERATION.md):
    M_Wall MI_Exit_Concrete (bare concrete, world UV), M_Floor MI_Floor_Concrete, M_Ceiling MI_Lobby_Ceiling,
    M_Hazard MI_Exit_PaintYellow, M_Black MI_Lib_Rubber, M_Steel MI_Lib_Iron, M_Rust MI_Lib_Rust,
    M_Galv MI_Lib_Galv, M_Paint MI_Lib_PaintGreen, M_Dirt mound material (ground material instance)
"""
import math
import random

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Shelter"

# ---------------------------------------------------------------- layout (cm)
X0, X1 = -1440.0, 240.0        # buried body, outer faces
Y0, Y1 = -740.0, 740.0
SX1 = 560.0                    # entry stub outer face (+X)
SY = 230.0                     # entry stub outer half width
T = 40.0                       # wall thickness (thick concrete)
F = 20.0                       # floor slab
CS = 30.0                      # ceiling slab
ROOM = (-1400.0, 200.0, -700.0, 700.0, 280.0)     # the one room inside: interior x0, x1, y0, y1, ceiling
COR = (240.0, 520.0, -150.0, 150.0, 230.0)
ROOF = 310.0                   # top of the hall's ceiling slab
HEADWALL = 330.0               # the front wall reaches this high, just over the earth banked on the corridor
DOOR_W, DOOR_H = 80.0, 215.0   # blast door opening: half width, height

SHOP_X = -1398.0                # the shop booth stands here, 2 cm proud of the room's far wall
# Openings cut through the far wall where the booth's windows are. The booth lines each window and
# closes it off itself, so without these you look at the wall's own inner face 2 cm behind the glass.
# They are 4 cm wider all round than the booth's lining so that no two faces share a plane, and the
# booth's concrete hides them from the room: (y0, y1, z0, z1)
SHOP_HOLES = [(-52.0, 52.0, 108.0, 182.0),        # the serving window
               (88.5, 214.5, 100.0, 236.0),       # the two boarded windows on each side, as one opening
               (-214.5, -88.5, 100.0, 236.0)]
SHOP_PLUG = 6.0                 # the outside of each opening is plugged, or the mound's open skin lets daylight in

# The sell lift is gone (2026-12-19): the start lift sells now, so the slab no longer opens here and LIFT_HOLE is kept
# only as a record of where it was.
# Hole in the floor slab for the sell lift at (-860, -330). Its shaft goes 2.3 m down and the plate
# travels 2 m into it, so the slab has to be open over the whole 140 x 140 opening. 2 cm clear all
# round, and the lift's own kerb (168 x 168) covers the join: (x0, x1, y0, y1).
# The lift was 80 x 80 at (-860, -310) until 2026-11-24, then 113 and 124 as it was widened. At
# 140 x 140 the barrels that stood beside it had to go; now the kerb clears the west wall by 7 cm,
# the shop booth by 22 cm, and the post's button clears the workbench by 7 cm
LIFT_HOLE = (-1381.0, -1237.0, -428.0, -284.0)   # moved 440 cm west with the far wall (2026-12-19)

# Start lift (SM_Shelter_StartLift from run_start_lift.py, driven by AStartLiftActor): a 4.2 m opening, the same as the exit's shaft, with
# the deck waiting START_TRAVEL below the floor while the round loads. The deck's frame hangs 41 cm under its top,
# so the pit floor is 4 cm below that. Open side (+X) faces the door.
START_LIFT = (-450.0, 0.0)
START_O = 210.0                 # half size of the opening
START_TRAVEL = 350.0            # AStartLiftActor.LiftTravel in the shelter level
START_PIT = START_TRAVEL + 45.0
START_HOLE = (START_LIFT[0] - START_O, START_LIFT[0] + START_O, START_LIFT[1] - START_O, START_LIFT[1] + START_O)

MOUND_C = (-600.0, 0.0)        # plateau centre
MOUND_A = (840.0, 740.0)       # plateau half extents (the body's footprint)
MOUND_H = 480.0                # plateau height
MOUND_SLOPE = 0.55             # skirt fall per cm out from the plateau
TRENCH_X = 560.0               # the cut starts at the front wall, so the earth stays on the corridor's roof
TRENCH_Y = 300.0               # cut half width
# stepped retaining walls along the trench: (x0, x1, height)
REVET = [(560.0, 760.0, 300.0), (760.0, 960.0, 190.0), (960.0, 1120.0, 80.0)]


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


def floor_holes(s, x0, x1, y0, y1, z0, z1, holes, mat="M_Floor"):
    """Floor slab laid as a grid of pieces round rectangular holes = [(hx0, hx1, hy0, hy1), ...]."""
    xs = sorted({x0, x1, *[h[0] for h in holes], *[h[1] for h in holes]})
    ys = sorted({y0, y1, *[h[2] for h in holes], *[h[3] for h in holes]})
    for xa, xb in zip(xs, xs[1:]):
        for ya, yb in zip(ys, ys[1:]):
            cx, cy = (xa + xb) / 2, (ya + yb) / 2
            if any(h[0] < cx < h[1] and h[2] < cy < h[3] for h in holes):
                continue
            s.box(xa, xb, ya, yb, z0, z1, mat)


def build_start_shaft(s):
    """Shaft under the start lift: concrete walls and a pit floor, a steel frame and a hazard band round the opening."""
    hx0, hx1, hy0, hy1 = START_HOLE
    W = 30.0
    zb = -START_PIT
    s.box(hx0 - W, hx1 + W, hy0 - W, hy1 + W, zb - 20, zb, "M_Wall")
    s.box(hx0 - W, hx0, hy0 - W, hy1 + W, zb, -F, "M_Wall")
    s.box(hx1, hx1 + W, hy0 - W, hy1 + W, zb, -F, "M_Wall")
    s.box(hx0, hx1, hy0 - W, hy0, zb, -F, "M_Wall")
    s.box(hx0, hx1, hy1, hy1 + W, zb, -F, "M_Wall")
    # guide rails in the corners, the same as in the exit's shaft
    for sx in (hx0 + 8, hx1 - 8):
        for sy in (hy0 + 8, hy1 - 8):
            s.box(sx - 7, sx + 7, sy - 7, sy + 7, zb, 0, "M_Steel", col=False)
    # steel frame flush round the opening and a striped hazard band outside it, a hair above the floor
    FR, BAND = 15.0, 40.0
    s.box(hx0 - FR, hx1 + FR, hy0 - FR, hy0, 0, 1.0, "M_Steel", col=False)
    s.box(hx0 - FR, hx1 + FR, hy1, hy1 + FR, 0, 1.0, "M_Steel", col=False)
    s.box(hx0 - FR, hx0, hy0, hy1, 0, 1.0, "M_Steel", col=False)
    s.box(hx1, hx1 + FR, hy0, hy1, 0, 1.0, "M_Steel", col=False)
    a0, a1 = hx0 - FR - BAND, hx1 + FR + BAND
    b0, b1 = hy0 - FR - BAND, hy1 + FR + BAND
    n = 12
    for k in range(n):   # stripes along the +-Y sides (full length) and the +-X sides (between them)
        xa, xb = a0 + k * (a1 - a0) / n, a0 + (k + 1) * (a1 - a0) / n
        mat = "M_Hazard" if k % 2 == 0 else "M_Black"
        s.box(xa, xb, b0, hy0 - FR, 0, 0.8, mat, col=False)
        s.box(xa, xb, hy1 + FR, b1, 0, 0.8, mat, col=False)
        ya, yb = hy0 - FR + k * (hy1 - hy0 + 2 * FR) / n, hy0 - FR + (k + 1) * (hy1 - hy0 + 2 * FR) / n
        mat = "M_Black" if k % 2 == 0 else "M_Hazard"
        s.box(a0, hx0 - FR, ya, yb, 0, 0.8, mat, col=False)
        s.box(hx1 + FR, a1, ya, yb, 0, 0.8, mat, col=False)


def wall_y(s, x0, x1, y0, y1, z1, holes=()):
    """Wall slab spanning y0..y1 (thin in x) with rectangular openings holes = [(ya, yb, za, zb)]"""
    ys = sorted({y0, y1, *[h[0] for h in holes], *[h[1] for h in holes]})
    for a, b_ in zip(ys, ys[1:]):
        cuts = [h for h in holes if h[0] <= a and b_ <= h[1]]
        z = 0.0
        for h in sorted(cuts, key=lambda h: h[2]):
            if h[2] > z:
                s.box(x0, x1, a, b_, z, h[2], "M_Wall")
            z = h[3]
        if z < z1:
            s.box(x0, x1, a, b_, z, z1, "M_Wall")


def wall_x(s, x0, x1, y0, y1, z1, holes=()):
    """Wall slab spanning x0..x1 (thin in y) with rectangular openings holes = [(xa, xb, za, zb)]"""
    xs = sorted({x0, x1, *[h[0] for h in holes], *[h[1] for h in holes]})
    for a, b_ in zip(xs, xs[1:]):
        cuts = [h for h in holes if h[0] <= a and b_ <= h[1]]
        z = 0.0
        for h in sorted(cuts, key=lambda h: h[2]):
            if h[2] > z:
                s.box(a, b_, y0, y1, z, h[2], "M_Wall")
            z = h[3]
        if z < z1:
            s.box(a, b_, y0, y1, z, z1, "M_Wall")


# ---------------------------------------------------------------- earth mound
def sstep01(e0, e1, x):
    t = min(1.0, max(0.0, (x - e0) / (e1 - e0)))
    return t * t * (3 - 2 * t)


def mound_height_fn(rnd):
    """Height of the mound over the module floor, 0 outside it and inside the trench.
    A rounded rectangle over the body's footprint: flat on top, straight slopes down to the ground."""
    ph = [rnd.uniform(0, 2 * math.pi) for _ in range(7)]

    def height(x, y):
        qx = max(0.0, abs(x - MOUND_C[0]) - MOUND_A[0])
        qy = max(0.0, abs(y - MOUND_C[1]) - MOUND_A[1])
        d = math.hypot(qx, qy)
        # the rim wobbles with the direction, so the heap is not a tidy rounded rectangle
        a = math.atan2(y - MOUND_C[1], x - MOUND_C[0])
        wob = 1 + 0.16 * (0.6 * math.sin(2 * a + ph[0]) + 0.3 * math.sin(3 * a + ph[1]) + 0.2 * math.sin(5 * a + ph[2]))
        h = MOUND_H - d * MOUND_SLOPE / max(0.5, wob)
        if h <= 0.0:
            return 0.0
        # gentle lumps, strongest on top and fading out at the rim so the edge still meets the ground
        lump = 1 + 0.06 * (math.sin(x / 190.0 + ph[3]) * math.sin(y / 160.0 + ph[4])
                           + 0.5 * math.sin(x / 95.0 + ph[5]) * math.sin(y / 115.0 + ph[6]))
        h *= lump
        # the way in: the earth stops dead inside the front wall and inside the retaining walls. The faces it
        # leaves along the retaining walls are hidden by them; the one across the front wall is dropped in
        # build_mound, because the doorway is a hole through that wall. The grid has a pair of lines at each cut
        if x > TRENCH_X - 25.0 and abs(y) < TRENCH_Y + 18.0:
            return 0.0
        return max(0.0, h)

    return height


def build_mound(rnd):
    """One skin of earth over the whole bunker. Walked on with complex collision, so it has no UCX boxes."""
    b = Builder("SM_Shelter_Mound", ["M_Dirt"])
    height = mound_height_fn(rnd)
    span = MOUND_H / MOUND_SLOPE + 120.0
    gx0, gx1 = MOUND_C[0] - MOUND_A[0] - span, MOUND_C[0] + MOUND_A[0] + span
    gy0, gy1 = MOUND_C[1] - MOUND_A[1] - span, MOUND_C[1] + MOUND_A[1] + span
    step = 55.0
    nx, ny = int((gx1 - gx0) / step) + 1, int((gy1 - gy0) / step) + 1
    xs = sorted([gx0 + i * (gx1 - gx0) / (nx - 1) for i in range(nx)] + [TRENCH_X - 26.0, TRENCH_X - 24.0])
    ys = sorted([gy0 + j * (gy1 - gy0) / (ny - 1) for j in range(ny)]
                + [TRENCH_Y + 17.0, TRENCH_Y + 19.0, -TRENCH_Y - 19.0, -TRENCH_Y - 17.0])
    nx, ny = len(xs), len(ys)
    # the skin sits 3 cm into the ground, so no seam shows where it meets the Landscape
    v = [(x, y, height(x, y) - 3.0) for x in xs for y in ys]
    f, uvs = [], []
    for i in range(nx - 1):
        for j in range(ny - 1):
            q = (i * ny + j, (i + 1) * ny + j, (i + 1) * ny + j + 1, i * ny + j + 1)
            # skip the flat ground outside the mound and inside the trench: the Landscape is the ground there
            if all(v[k][2] < -2.0 for k in q):
                continue
            # the earth stops at the cut with an open edge. Closing it with a wall down to the ground would put
            # that wall right across the open blast doorway, which is a hole through the same front wall
            xc = 0.5 * (v[q[0]][0] + v[q[1]][0])
            yc = 0.5 * (v[q[0]][1] + v[q[3]][1])
            if xc > TRENCH_X - 25.5 and abs(yc) < TRENCH_Y + 18.0:
                continue
            f.append(q)
            uvs.append([(v[k][0] / 100.0, v[k][1] / 100.0) for k in q])
    b._add(v, f, uvs, ["M_Dirt"] * len(f), b._M((0, 0, 0), None))
    # the skin is open, so recalc_face_normals would be free to turn the whole sheet face down
    return b.finish(smooth=70, recalc_normals=False)


# ---------------------------------------------------------------- bunker shell
def build_shell(rnd):
    s = Shell("SM_Shelter_Shell", ["M_Wall", "M_Floor", "M_Ceiling", "M_Hazard", "M_Black", "M_Steel"])
    rx0, rx1, ry0, ry1, rh = ROOM
    cx0, cx1, cy0, cy1, ch = COR

    # --- floors: one slab under the body, one under the stub, a thin apron down the trench.
    # The body's slab is laid in pieces round the start lift's hole, because its shaft goes under the floor
    # and a solid slab would fill the opening with concrete. The sell lift's hole went with the sell lift (2026-12-19)
    floor_holes(s, X0, X1, Y0, Y1, -F, 0, [START_HOLE])
    build_start_shaft(s)
    s.box(X1, SX1, -SY, SY, -F, 0, "M_Floor")
    s.box(SX1, REVET[-1][1], -TRENCH_Y, TRENCH_Y, -12, 4, "M_Floor")

    # --- outer walls of the body. Nothing is built across the inside: it is one room
    s.box(X0, X1, ry1, Y1, 0, ROOF, "M_Wall")
    s.box(X0, X1, Y0, ry0, 0, ROOF, "M_Wall")
    wall_y(s, X0, rx0, Y0, Y1, ROOF, holes=SHOP_HOLES)
    for ya, yb, za, zb in SHOP_HOLES:
        s.box(X0, X0 + SHOP_PLUG, ya, yb, za, zb, "M_Wall", col=False)
    # front wall of the body, with the way through to the corridor
    wall_y(s, rx1, X1, Y0, Y1, ROOF, holes=[(cy0, cy1, 0, ch)])

    # --- ceilings: one slab over the room, a lower one over the corridor
    s.box(rx0, rx1, ry0, ry1, rh, rh + CS, "M_Ceiling")
    s.box(cx0, cx1, cy0, cy1, ch, ch + CS, "M_Ceiling")

    # --- entry stub: side walls, front wall with the blast door, visor over the door
    s.box(X1, SX1, cy1, SY, 0, ch + CS, "M_Wall")
    s.box(X1, SX1, -SY, cy0, 0, ch + CS, "M_Wall")
    # the front wall is a headwall: it reaches past the stub to the retaining walls and holds the earth bank back
    wall_y(s, cx1, SX1, -TRENCH_Y - T, TRENCH_Y + T, HEADWALL, holes=[(-DOOR_W, DOOR_W, 0, DOOR_H)])
    s.box(SX1, SX1 + 90, -SY, SY, DOOR_H + 10, DOOR_H + 55, "M_Wall")
    for sy in (-1, 1):   # brackets under the visor
        s.box(SX1, SX1 + 70, sy * (SY - 36), sy * SY, DOOR_H - 40, DOOR_H + 10, "M_Wall", col=False)

    # --- steel frame around the blast door opening, standing 4 cm proud of the concrete so no two faces share a plane
    for sy in (-DOOR_W - 10, DOOR_W):
        s.box(cx1 - 4, SX1 + 4, sy, sy + 10, 0, DOOR_H + 4, "M_Steel", col=False)
    s.box(cx1 - 4, SX1 + 4, -DOOR_W - 10, DOOR_W + 10, DOOR_H + 4, DOOR_H + 16, "M_Steel", col=False)
    # door sill and a hazard band across it
    s.box(cx1 - 6, SX1 + 6, -DOOR_W - 10, DOOR_W + 10, 0, 6, "M_Steel", col=False)
    for k in range(10):
        y = -DOOR_W - 10 + k * (2 * DOOR_W + 20) / 10
        s.box(cx1 - 70, cx1 - 20, y, y + (2 * DOOR_W + 20) / 10, 0, 1.2,
              "M_Hazard" if k % 2 == 0 else "M_Black", col=False)

    # --- stepped retaining walls holding the mound out of the trench, with a coping along the top.
    # own names here: rx0/rx1/rh belong to the room and are still needed below
    for vx0, vx1, vh in REVET:
        for sy in (1, -1):
            s.box(vx0, vx1, sy * TRENCH_Y, sy * (TRENCH_Y + T), 0, vh, "M_Wall")
            s.box(vx0 - 6, vx1 + 6, sy * (TRENCH_Y - 6), sy * (TRENCH_Y + T + 6), vh, vh + 12, "M_Floor", col=False)

    # The floor of the room is bare. A sealed hatch with hazard paint used to sit at (-90, -370) and a
    # concrete bench along the -Y wall: both went on 2026-11-23. The hatch sat exactly where the old
    # sell machine stood, so once that machine moved to the booth the plate read as its leftover
    # footprint, and the bench was a slab poking out of the wall with the floor material stretched
    # up its face. The table's own two benches already seat everybody.

    return s.finish()


# ---------------------------------------------------------------- props
def build_blastdoor():
    """Thick steel blast door, 160 x 215. Origin on the hinge axis at floor level, the leaf reaching to +Y."""
    b = Builder("SM_Shelter_BlastDoor", ["M_Steel", "M_Rust", "M_Paint", "M_Black"])
    W, H, TH = 160.0, 215.0, 16.0
    b.chamfer_box((0, W / 2, H / 2), (TH, W - 4, H - 4), "M_Paint", bev=1.5)
    # ribs across the back, lock bolts down the free edge, hinges on the origin side
    for k in range(3):
        b.chamfer_box((-TH / 2 - 3, W / 2, 40 + k * 65), (7, W - 16, 10), "M_Steel", bev=1)
    for k in range(3):
        b.cyl((TH / 2 + 4, W - 14, 46 + k * 62), 5, 26, "Y", "M_Steel", seg=10)
    for z in (34.0, H - 34.0):
        b.cyl((0, -6, z), 9, 26, "Y", "M_Rust", seg=12)
        b.chamfer_box((0, 4, z), (TH + 8, 26, 26), "M_Steel", bev=2)
    # hand wheel: a plate on the door, a spindle, three crossing spokes, the rim and a hub cap over the crossing.
    # the wheel lies in the leaf's own plane (normal +X), so the torus is stood up with pitch, rot=(-90, 0, 0).
    # rot=(0, 0, a) is roll about X, which keeps the spokes in that same plane
    wy, wz, R = W - 46.0, 118.0, 27.0
    b.cyl((TH / 2 + 2, wy, wz), 13, 4, "X", "M_Steel", seg=20)
    b.cyl((TH / 2 + 7, wy, wz), 5.5, 14, "X", "M_Steel", seg=14)
    for k in range(3):
        b.cyl((TH / 2 + 14, wy, wz), 1.9, 2 * R, "Z", "M_Steel", seg=8, rot=(0, 0, 60 * k))
    b.torus((TH / 2 + 14, wy, wz), R, 3.0, "M_Steel", seg=28, ring=8, rot=(-90, 0, 0))
    b.cyl((TH / 2 + 14, wy, wz), 7.0, 10, "X", "M_Steel", seg=18)
    b.cyl((TH / 2 + 20, wy, wz), 3.2, 3, "X", "M_Rust", seg=12)
    # stencil plate
    b.chamfer_box((-TH / 2 - 1, W / 2 + 10, H - 44), (1.4, 64, 22), "M_Black", bev=0.3)
    o = b.finish(smooth=35)
    ucx("SM_Shelter_BlastDoor", 0, (0, W / 2, H / 2), (TH + 6, W, H))
    return o


def build_vent():
    """Mushroom vent head rising out of the mound. Origin at the bottom of the pipe, 190 cm tall."""
    b = Builder("SM_Shelter_Vent", ["M_Rust", "M_Galv", "M_Steel"])
    b.cyl((0, 0, 95), 17, 190, "Z", "M_Rust", seg=14)
    b.lathe([(17, 0), (20, 2), (20, 6), (17, 8)], "M_Steel", c=(0, 0, 60), seg=14, closed=True)
    # cap: a dome over a gap, with a grille ring under it
    b.lathe([(0, 18), (12, 16), (26, 8), (30, 0)], "M_Galv", c=(0, 0, 196), seg=16)
    for k in range(10):
        b.cyl((0, 0, 182), 1.4, 20, "Z", "M_Galv", seg=6, rot=(0, 36 * k, 0))
        b.chamfer_box((math.cos(math.radians(36 * k)) * 18, math.sin(math.radians(36 * k)) * 18, 182),
                      (3, 3, 22), "M_Galv", bev=0.4)
    # concrete-free base ring, so the pipe does not end in mid air where it meets the earth
    b.lathe([(17, 0), (34, 0), (30, 14), (17, 18)], "M_Rust", c=(0, 0, 2), seg=14)
    o = b.finish(smooth=40)
    ucx("SM_Shelter_Vent", 0, (0, 0, 100), (40, 40, 200))
    return o


def build_hatch():
    """Emergency hatch on top of the mound, shut. Origin at the bottom of its concrete curb."""
    b = Builder("SM_Shelter_Hatch", ["M_Wall", "M_Steel", "M_Rust"])
    b.lathe([(0, 0), (72, 0), (72, 34), (54, 34)], "M_Wall", c=(0, 0, 0), seg=20)
    b.lathe([(0, 36), (56, 36), (56, 28), (54, 28)], "M_Steel", c=(0, 0, 0), seg=20)
    b.torus((0, 0, 44), 24, 3.2, "M_Rust", seg=18, ring=7)
    for k in range(3):   # dogs round the rim
        a = math.radians(120 * k + 20)
        b.chamfer_box((math.cos(a) * 58, math.sin(a) * 58, 32), (20, 12, 12), "M_Rust", bev=1.5)
    o = b.finish(smooth=35)
    ucx("SM_Shelter_Hatch", 0, (0, 0, 20), (150, 150, 48))
    return o


def build_pipes(rnd):
    """Ceiling services inside the bunker, built in module coordinates (place at the origin). No collision in UE."""
    b = Builder("SM_Shelter_Pipes", ["M_Rust", "M_Paint", "M_Galv", "M_Steel"])
    rx0, rx1, ry0, ry1, rh = ROOM
    # two runs the length of the room, under the ceiling along the +Y wall
    for y, r, mat, z in ((ry1 - 70, 7.0, "M_Rust", rh - 36), (ry1 - 104, 4.5, "M_Paint", rh - 52)):
        b.tube([(rx1 - 20, y, z), (rx0 + 160, y, z)], [r, r], mat, seg=10)
        for x in range(int(rx0) + 40, int(rx1) - 40, 190):
            b.chamfer_box((x, y, (z + r + rh) / 2), (3.5, 3.5, rh - z - r), "M_Steel", bev=0.3)
            b.lathe([(r + 0.6, -2), (r + 1.5, -2), (r + 1.5, 2), (r + 0.6, 2)], "M_Steel",
                    c=(x, y, z), axis="X", seg=10, closed=True)
    # air duct down the room, with a grille under it
    dx = (rx0 + rx1) / 2 - 60
    b.chamfer_box((dx, -300, rh - 20), (rx1 - rx0 - 260, 46, 34), "M_Galv", bev=1.5)
    for gx in (dx - 380, dx + 380):
        b.chamfer_box((gx, -300, rh - 38), (56, 34, 3), "M_Steel", bev=0.5)
    # vent shafts up through the roof where the two mound vents stand
    for x, y in ((-150.0, 330.0), (-610.0, -330.0)):
        b.cyl((x, y, rh - 20), 15, 70, "Z", "M_Galv", seg=12)
        b.lathe([(15, 0), (19, 3), (19, 8), (15, 11)], "M_Steel", c=(x, y, rh - 50), seg=12, closed=True)
    # conduit down the -Y wall to a junction box
    b.tube([(rx1 - 40, ry0 + 6, rh - 10), (rx1 - 40, ry0 + 6, 150)], [1.8, 1.8], "M_Steel", seg=6)
    b.chamfer_box((rx1 - 40, ry0 + 12, 140), (14, 8, 18), "M_Steel", bev=1)
    return b.finish(smooth=40, recalc_normals=False)


NAMES = ["SM_Shelter_Mound", "SM_Shelter_Shell", "SM_Shelter_BlastDoor", "SM_Shelter_Vent",
         "SM_Shelter_Hatch", "SM_Shelter_Pipes"]


def build_all():
    for o in [o for o in bpy.data.objects if o.name.startswith(("SM_Shelter_", "UCX_SM_Shelter_"))]:
        bpy.data.objects.remove(o, do_unlink=True)
    rnd = random.Random(7714)
    random.seed(7714)
    made = [build_mound(rnd), build_shell(rnd), build_blastdoor(), build_vent(), build_hatch(), build_pipes(rnd)]
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_set(True)
    return made


def export_all():
    for n in NAMES:
        export_fbx(n, OUT)
    return NAMES


def mound_heights(points=((-700.0, 0.0), (-150.0, 330.0), (-610.0, -330.0))):
    """Mound height at the spots the hatch and the vents stand on, for placing them in the level."""
    height = mound_height_fn(random.Random(7714))
    return [(x, y, round(height(x, y) - 3.0, 1)) for x, y in points]
