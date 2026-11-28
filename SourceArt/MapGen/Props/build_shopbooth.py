"""Shop booth (SM_Prop_ShopBooth): the 5 m shop front players buy from.

A ticket window built into a wall rather than a machine standing in the room, wide enough to be the
shop itself. In the middle is the window: a dark opening with bent bars across it, a half shut
roller shutter over it and a counter under it. Out in front of the window stands a 4 m market stall
table, long enough for eight items to be laid out side by side, and either side of the window the
wall carries two blank boards where the goods and their prices are listed later.

The boards are left empty on purpose - nothing in this game is written into the world, because it
ships in several languages, so the only mark on the whole booth is a currency sign on the plate
over the window. A widget draws the icons and prices on the boards' front faces, which stand at
x 4, so the list can be changed and translated without touching the mesh.

Whatever serves is not a person: the counter and the stall planks are gouged by three claws, the
middle bar of the window is snapped off, the shutter's bottom bar is buckled outwards, a board
hangs crooked, and a wide four fingered smear is dragged across the counter. A gooseneck microphone
on the -Y pilaster is wired into the wall, so it looks like the thing behind the dark talks to you
through it.

Front, the side the player walks up to, is +X. The origin is on the floor at the front face of the
wall slab, so the booth can be pushed straight against a wall and everything else sticks out in
front of it.

Material slots (mapped in UE):
    M_Concrete  wall, pilasters, lintel, counter      -> MI_Exit_Concrete
    M_Iron      frames, shutter, chute                -> MI_Lib_Iron
    M_Galv      bracket plates, bell, lamp shades   -> MI_Lib_Galv
    M_Rust      bars, conduit, stall frame, hardware  -> MI_Lib_Rust
    M_Hazard    the sign plate and the bulbs          -> MI_Exit_PaintYellow
    M_Black     the dark inside, cable, gouges        -> MI_Lib_Rubber
    M_Wood      the stall planks, fascia, boarding    -> MI_Lib_Wood
    M_Eye       the two points of light in the dark    -> MI_Shop_Eye (emissive)
    M_Void      what lines every window from inside    -> MI_Shop_Void (unlit black)

Run inside Blender after loading mapgen_blender.py:
    exec(open(r"<repo>/SourceArt/MapGen/Tools/mapgen_blender.py", encoding="utf-8").read())
    exec(open(r"<repo>/SourceArt/MapGen/Props/build_shopbooth.py", encoding="utf-8").read())
    build_all()
    export_all()
All sizes are UE cm.
"""
import math
import random

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Props"

WALL_D = 40.0            # how deep the wall slab is, behind the front face at x 0
HALF_W = 250.0           # half the width of the booth, so it is 5 m across
TOP = 264.0              # top of the lintel, which leaves the sign plate clear of the shutter
COUNTER_Z = 104.0        # top of the counter slab, about hip height
COUNTER_X = 40.0         # how far the counter sticks out in front of the wall
WIN_W = 96.0             # the opening, across
WIN_Z0, WIN_Z1 = 112.0, 178.0
ROLL_Z = WIN_Z1 + 13.0   # centre of the shutter's roll housing
SIGN_Z = 219.0           # centre of the currency plate, between the shutter and the lintel

PIL_Y = 70.0             # centre of the two pilasters that flank the window
END_Y = HALF_W - 17.0    # centre of the two pilasters at the ends
BAY_Y = 151.5            # centre of each side bay, between those pilasters
BAY_W = 118.0            # how wide a bay's boards are
BOARDS = [(104.0, 164.0), (172.0, 232.0)]   # the two blank boards in a bay, bottom and top
MIC_Y = -PIL_Y           # the microphone sits on the -Y pilaster, clear of the opening
EYE_Z = 149.0            # how high the two points of light sit in the dark behind the window
EYE_GAP = 16.0           # how far apart they are: wider than a person's, which is the point

TABLE_X0, TABLE_X1 = 52.0, 136.0    # the stall table out in front of the window, front to back
TABLE_HALF_W = 200.0     # half its width: 4 m holds eight items laid out side by side
TABLE_Z = 88.0           # top of its planks, low enough to see the window over it
LAMP_X = 92.0            # where the two lamps hang, out over the middle of the table

NAMES = ["SM_Prop_ShopBooth"]


def _claw(b, c, length, spread, mat, rot=None, on_wall=False):
    """Three gouges dragged side by side. On a counter they run along X, on a wall face along Z."""
    for s in (-1, 0, 1):
        run = length - abs(s) * length * 0.16
        d = (0.8, 1.8, run) if on_wall else (run, 1.8, 0.8)
        b.box((c[0], c[1] + s * spread, c[2]), d, mat, rot=rot)


def _dollar(b, c, mat, scale=1.0):
    """The currency sign on a plate that faces +X: the S as a tube, the bar through it as a box.

    Drawn in the plate's own plane, where the player's right is -Y and up is +Z, so the S opens
    the way it should when you stand in front of the booth. This is the only mark on the booth
    that is not a shape, and a currency sign on purpose - never a word in any language.
    """
    x, y0, z0 = c
    s = scale
    path = [(-9.0, 9.0), (-1.5, 11.5), (7.5, 9.5), (9.0, 5.5), (2.0, 1.5), (-5.0, -2.5),
            (-9.0, -6.0), (-6.0, -10.5), (1.5, -11.5), (9.0, -9.0)]
    pts = [(x, y0 + p[0] * s, z0 + p[1] * s) for p in path]
    b.tube(pts, [2.3 * s] * len(pts), mat, seg=12)
    b.box((x, y0, z0), (1.6 * s, 3.0 * s, 30.0 * s), mat)


def _lamp(b, c, y_arm=None):
    """A shade on a bent conduit arm with a bulb under it, hung off the wall at the given point."""
    x, y, z = c
    arm = [(11.0, y, z + 22.0), (x * 0.45, y, z + 20.0), (x * 0.8, y, z + 12.0), (x, y, z + 4.0)]
    b.tube(arm, [1.6] * len(arm), "M_Rust", seg=8)
    b.lathe([(0, 0), (3.0, -1.0), (10.5, -9.0), (11.0, -10.2), (2.0, -10.2), (0, -2.0)], "M_Galv",
            c=(x, y, z + 2.5), seg=18, closed=True)
    b.lathe([(0, 0), (3.4, 0), (3.8, -2.4), (3.0, -4.6), (0, -5.4)], "M_Hazard",
            c=(x, y, z - 4.5), seg=14, closed=True)


def _slab(b, y0, y1, z0, z1):
    """One piece of the wall. The wall is built in pieces because there is no boolean cut here:
    leaving the gaps out is what makes every window a real hole you can look into."""
    b.chamfer_box((-WALL_D / 2, (y0 + y1) / 2, (z0 + z1) / 2),
                  (WALL_D, y1 - y0, z1 - z0), "M_Concrete", bev=1.5)


def _recess(b, cy, cz, w, h, depth):
    """Lines a hole in the wall and closes it off `depth` back, so you look into a dark space."""
    b.box((-depth - 2.0, cy, cz), (4.0, w + 8.0, h + 8.0), "M_Void")
    for sz in (-1, 1):
        b.box((-depth / 2, cy, cz + sz * (h / 2 - 1.5)), (depth, w, 3.0), "M_Void")
    for sy in (-1, 1):
        b.box((-depth / 2, cy + sy * (w / 2 - 1.5), cz), (depth, 3.0, h), "M_Void")


def _eye(b, c, r, mat):
    """One point of light, far back in the dark behind the window. Two of them read as eyes."""
    prof = [(0.0, -r), (0.38 * r, -0.92 * r), (0.71 * r, -0.71 * r), (0.92 * r, -0.38 * r), (r, 0.0),
            (0.92 * r, 0.38 * r), (0.71 * r, 0.71 * r), (0.38 * r, 0.92 * r), (0.0, r)]
    b.lathe(prof, mat, c=c, seg=10, closed=True)


def _bay(b, sy, rnd, tilt):
    """One side bay: two windows boarded over with planks, with nothing but dark behind them.

    The planks are also what the goods are listed on. Their front faces stand at x 5, so a widget
    draws the icons and the prices over them, as if chalked on the boards.
    """
    y = sy * BAY_Y
    for k, (z0, z1) in enumerate(BOARDS):
        bz = (z0 + z1) / 2
        bh = z1 - z0
        rot = (0, 0, tilt if k else 0.0)

        # the window itself: a real hole with nothing but dark in it, so the plank gaps read as gaps
        _recess(b, y, bz, BAY_W, bh, 22.0)
        # the frame round it
        for sz in (-1, 1):
            b.chamfer_box((2.6, y, bz + sz * (bh / 2 - 2.0)), (6.0, BAY_W + 6.0, 5.0), "M_Iron", bev=0.5)
        for s in (-1, 1):
            b.chamfer_box((2.6, y + s * (BAY_W / 2 + 1.0), bz), (6.0, 5.0, bh + 10.0), "M_Iron", bev=0.5)

        # planks nailed across it in a hurry: the lengths, widths and angles are all different and
        # they lie over one another in three layers, but they still read as a boarded up window.
        # One runs across the others at a steep angle and one has been snapped in two
        order = [-6.0, 11.0, 58.0, -4.0, 13.0]
        for i, base in enumerate(order):
            steep = abs(base) > 40.0
            lean = base + rnd.uniform(-5.0, 5.0)
            pz = z0 + 9.0 + (bh - 18.0) * (i + rnd.uniform(-0.3, 0.3)) / (len(order) - 1)
            pz = min(max(pz, z0 + 8.0), z1 - 8.0)
            span = bh * 0.72 if steep else BAY_W * rnd.uniform(0.82, 1.08)
            thick = rnd.uniform(2.6, 3.4)
            wide = rnd.uniform(11.0, 17.0)
            layer = 3.2 + (i % 3) * 1.6
            off = rnd.uniform(-14.0, 14.0) if steep else rnd.uniform(-0.25, 0.25) * abs(BAY_W - span)
            if steep:
                pz = bz
            cl = math.cos(math.radians(lean))
            sl = math.sin(math.radians(lean))

            if i == 3:
                # the snapped one: two pieces of the same plank, the outer half dropped and skewed
                for sgn, frac, drop, skew in ((-1, 0.56, 0.0, 0.0), (1, 0.38, -3.2, 8.0)):
                    seg = span * frac
                    cy2 = off + sgn * (span / 2 - seg / 2) * cl
                    cz2 = pz + sgn * (span / 2 - seg / 2) * sl + drop
                    b.chamfer_box((layer, y + cy2, cz2), (thick, seg, wide), "M_Wood", bev=0.4,
                                  rot=(0, 0, lean + skew))
            else:
                b.chamfer_box((layer, y + off, pz), (thick, span, wide), "M_Wood", bev=0.4,
                              rot=(0, 0, lean))

            # two nails per plank, driven in crooked near the ends
            for sgn in (-1, 1):
                ny = y + off + sgn * (span / 2 - 5.0) * cl
                nz = pz + sgn * (span / 2 - 5.0) * sl
                b.cyl((layer + thick / 2 + 0.4, ny, nz), 0.9, 1.6, "X", "M_Rust", seg=6, jitter=0,
                      rot=(0, 0, rnd.uniform(-16.0, 16.0)))

        # an offcut jammed into one corner, far too short to do any good
        if k == 0:
            b.chamfer_box((8.0, y + sy * 34.0, z0 + 17.0), (2.8, 30.0, 11.0), "M_Wood", bev=0.4,
                          rot=(0, 0, 34.0 * sy))

        # the lugs the frame hangs from. The top window bolts straight to the lintel, so it gets none
        if k == 0:
            for s in (-1, 1):
                b.box((1.0, y + s * (BAY_W / 2 - 10.0), z1 + 4.0), (5.0, 5.0, 9.0), "M_Rust")


def _table(b, rnd):
    """The stall table standing out in front of the window, where the goods are laid out.

    A plank top on a welded steel frame, with a fascia board hanging off the front edge and a
    lower shelf under it. The top is flat at TABLE_Z over its whole 4 m, so eight items stand on
    it side by side at about 46 cm apart without anything else in the way.
    """
    mx = (TABLE_X0 + TABLE_X1) / 2
    depth = TABLE_X1 - TABLE_X0
    w = 2 * TABLE_HALF_W
    legs = (-TABLE_HALF_W + 7.0, -65.0, 65.0, TABLE_HALF_W - 7.0)

    # the frame: four pairs of legs, a rail round the top and rails low down carrying the shelf
    for lx in (TABLE_X0 + 7.0, TABLE_X1 - 7.0):
        for ly in legs:
            b.chamfer_box((lx, ly, (TABLE_Z - 8.0) / 2), (8.0, 8.0, TABLE_Z - 8.0), "M_Rust", bev=0.6)
        b.chamfer_box((lx, 0, TABLE_Z - 14.0), (6.0, w - 14.0, 6.0), "M_Rust", bev=0.5)
        b.chamfer_box((lx, 0, 22.0), (5.0, w - 14.0, 5.0), "M_Rust", bev=0.4)
    for ly in legs:
        b.chamfer_box((mx, ly, TABLE_Z - 14.0), (depth - 14.0, 6.0, 6.0), "M_Rust", bev=0.5)

    # the plank top. Boards run the length of the table with a gap between them, a couple sprung up
    boards = 6
    pitch = depth / boards
    for k in range(boards):
        x = TABLE_X0 + pitch * (k + 0.5)
        lift = 0.6 if k in (1, 4) else 0.0
        b.chamfer_box((x, rnd.uniform(-1.2, 1.2), TABLE_Z - 3.0 + lift),
                      (pitch - 1.4, w - rnd.uniform(0.0, 2.0), 6.0), "M_Wood", bev=0.5,
                      rot=(rnd.uniform(-0.4, 0.4), 0, 0))

    # the fascia hanging off the front edge, which is what you see walking up to the stall
    b.chamfer_box((TABLE_X1 + 1.5, 0, TABLE_Z - 14.0), (3.0, w + 4.0, 22.0), "M_Wood", bev=0.5)
    for s in (-1, 1):
        for ly in (TABLE_HALF_W - 22.0, 58.0):
            b.chamfer_box((TABLE_X1 + 1.0, s * ly, TABLE_Z - 24.0), (4.0, 4.0, 4.0), "M_Rust", bev=0.4)
    # four hooks screwed under it, bent over
    for s in (-1, 1):
        for ly in (34.0, 124.0):
            hook = [(TABLE_X1 + 3.0, s * ly, TABLE_Z - 22.0), (TABLE_X1 + 6.0, s * ly, TABLE_Z - 28.0),
                    (TABLE_X1 + 3.0, s * ly, TABLE_Z - 31.0)]
            b.tube(hook, [1.0] * len(hook), "M_Rust", seg=6)

    # the shelf low down, boards again, the outer bays left open
    for k in range(3):
        x = TABLE_X0 + 12.0 + k * 21.0
        b.chamfer_box((x, 0.0, 26.0), (19.0, w - 120.0 - k * 14.0, 4.0), "M_Wood", bev=0.4)

    # the same three claws dragged over the planks, so the stall is not untouched either
    _claw(b, (mx + 14.0, -26.0, TABLE_Z + 0.3), 24.0, 6.0, "M_Black", rot=(0, 0, 8))


def build_booth(name="SM_Prop_ShopBooth", seed=31):
    """The whole booth: wall, window, counter, list boards, stall table, microphone and sign."""
    rnd = random.Random(seed)
    b = Builder(name, ["M_Concrete", "M_Iron", "M_Galv", "M_Rust", "M_Hazard", "M_Black",
                       "M_Wood", "M_Eye", "M_Void"])

    # --- the wall, in pieces so the service window and the four bay windows are real holes
    _slab(b, -WIN_W / 2, WIN_W / 2, WIN_Z1, TOP)
    _slab(b, -WIN_W / 2, WIN_W / 2, 0.0, WIN_Z0)
    for sy in (-1, 1):
        edge = [sy * WIN_W / 2, sy * (BAY_Y - BAY_W / 2), sy * (BAY_Y + BAY_W / 2), sy * HALF_W]
        _slab(b, min(edge[0], edge[1]), max(edge[0], edge[1]), 0.0, TOP)
        _slab(b, min(edge[2], edge[3]), max(edge[2], edge[3]), 0.0, TOP)
        lo, hi = min(edge[1], edge[2]), max(edge[1], edge[2])
        _slab(b, lo, hi, 0.0, BOARDS[0][0])
        _slab(b, lo, hi, BOARDS[0][1], BOARDS[1][0])
        _slab(b, lo, hi, BOARDS[1][1], TOP)

    # --- four pilasters standing proud of it, the lintel over them and a plinth
    for py in (-END_Y, -PIL_Y, PIL_Y, END_Y):
        b.chamfer_box((-WALL_D / 2 + 7.0, py, TOP / 2 - 13.0),
                      (WALL_D + 14.0, 34.0, TOP - 26.0), "M_Concrete", bev=2.0)
    b.chamfer_box((-WALL_D / 2 + 7.0, 0, TOP - 13.0), (WALL_D + 14.0, 2 * HALF_W, 26.0),
                  "M_Concrete", bev=2.0)
    b.chamfer_box((-WALL_D / 2 + 3.5, 0, 8.0), (WALL_D + 7.0, 2 * HALF_W, 16.0), "M_Concrete", bev=1.2)
    # a shallow joint across the face, so the slab is not one blank sheet
    b.box((0.0, 0, 54.0), (2.0, 2 * HALF_W - 70.0, 2.4), "M_Black")

    # --- the opening: a hole with nothing but dark in it, set back behind a steel architrave
    _recess(b, 0.0, (WIN_Z0 + WIN_Z1) / 2, WIN_W, WIN_Z1 - WIN_Z0, 34.0)
    # two points of light far back in that dark, a little off level, so something is in there
    _eye(b, (-30.0, -EYE_GAP / 2, EYE_Z + 1.2), 2.7, "M_Eye")
    _eye(b, (-30.0, EYE_GAP / 2, EYE_Z - 1.2), 2.7, "M_Eye")
    for sy in (-1, 1):
        b.chamfer_box((1.5, sy * (WIN_W / 2 + 5.0), (WIN_Z0 + WIN_Z1) / 2),
                      (5.0, 10.0, WIN_Z1 - WIN_Z0 + 20.0), "M_Iron", bev=0.8)
    b.chamfer_box((1.5, 0, WIN_Z1 + 5.0), (5.0, WIN_W + 20.0, 10.0), "M_Iron", bev=0.8)
    b.chamfer_box((3.0, 0, WIN_Z0 - 3.5), (8.0, WIN_W + 20.0, 7.0), "M_Iron", bev=0.8)

    # bars across it. Two lean out of true and the middle one is snapped: only two stubs are left
    for y, lean in ((-30.0, 5.0), (30.0, -7.0)):
        b.cyl((2.0, y, (WIN_Z0 + WIN_Z1) / 2), 1.7, WIN_Z1 - WIN_Z0, "Z", "M_Rust", seg=10,
              jitter=0, rot=(lean, 0, 0))
    b.cyl((1.4, 0.0, WIN_Z1 - 11.0), 1.7, 22.0, "Z", "M_Rust", seg=10, jitter=0)
    b.cyl((4.0, 1.5, WIN_Z0 + 9.0), 1.7, 18.0, "Z", "M_Rust", seg=10, jitter=0, rot=(15, 0, 0))

    # --- roller shutter over the opening, pulled down a third of the way, its bottom bar buckled out
    b.cyl((-2.0, 0, ROLL_Z), 9.0, WIN_W + 12.0, "Y", "M_Iron", seg=14, jitter=0)
    for sy in (-1, 1):
        b.chamfer_box((0.5, sy * (WIN_W / 2 + 2.5), ROLL_Z - 9.0), (6.0, 5.0, 22.0), "M_Rust", bev=0.4)
    for k in range(5):
        z = WIN_Z1 - 2.0 - k * 4.6
        b.chamfer_box((-0.5 + k * 0.5, 0, z), (3.0, WIN_W - 1.0, 4.2), "M_Iron", bev=0.5)
    b.chamfer_box((2.2, 0, WIN_Z1 - 25.5), (5.0, WIN_W + 1.0, 4.2), "M_Galv", bev=0.6, rot=(0, 0, 2.5))
    b.box((3.8, -WIN_W / 2 + 10.0, WIN_Z1 - 25.0), (3.0, 17.0, 5.0), "M_Rust", rot=(0, 0, 17))

    # --- counter slab on two corbels, with the wall carried down behind it
    b.chamfer_box((2.5, 0, COUNTER_Z - 28.0), (7.0, WIN_W + 34.0, 36.0), "M_Concrete", bev=0.8)
    b.chamfer_box((COUNTER_X / 2, 0, COUNTER_Z - 5.5), (COUNTER_X, WIN_W + 48.0, 11.0),
                  "M_Concrete", bev=1.2)
    for sy in (-1, 1):
        b.chamfer_box((COUNTER_X / 2 - 5.0, sy * (WIN_W / 2 + 14.0), COUNTER_Z - 18.0),
                      (COUNTER_X - 10.0, 10.0, 14.0), "M_Concrete", bev=0.8)
    # three claw gouges dragged towards the window, and the wide smear of a hand far too big
    _claw(b, (COUNTER_X / 2 + 4.0, -34.0, COUNTER_Z - 0.3), 26.0, 6.0, "M_Black", rot=(0, 0, 12))
    _claw(b, (6.2, 40.0, WIN_Z0 - 13.0), 19.0, 5.6, "M_Black", rot=(0, 2, 0), on_wall=True)
    hx, hy = 10.0, 20.0
    b.hull([(-9, -9, 0), (9, -11, 0), (10, 9, 0), (-8, 8, 0),
            (-9, -9, 0.7), (9, -11, 0.7), (10, 9, 0.7), (-8, 8, 0.7)], "M_Black",
           c=(hx, hy, COUNTER_Z - 0.3))
    for k in range(4):
        b.box((hx + 17.0 - k * 1.2, hy - 8.0 + k * 5.6, COUNTER_Z - 0.3), (19.0 - k * 1.6, 3.0, 0.7),
              "M_Black", rot=(0, 0, -11 + k * 6))

    # --- chute set into the counter at +Y, where what you buy slides out
    cy = WIN_W / 2 + 2.0
    b.chamfer_box((COUNTER_X / 2 + 2.0, cy, COUNTER_Z + 1.4), (COUNTER_X - 8.0, 26.0, 3.0),
                  "M_Iron", bev=0.5, rot=(-7, 0, 0))
    for sy in (-1, 1):
        b.chamfer_box((COUNTER_X / 2 + 2.0, cy + sy * 14.0, COUNTER_Z + 3.6),
                      (COUNTER_X - 8.0, 2.6, 7.0), "M_Iron", bev=0.4, rot=(-7, 0, 0))
    b.box((-0.5, cy, COUNTER_Z + 7.0), (5.0, 28.0, 13.0), "M_Black")

    # --- call bell, the one thing on the counter you are meant to touch
    bx, by = COUNTER_X / 2 - 3.0, -(WIN_W / 2 + 4.0)
    b.cyl((bx, by, COUNTER_Z + 1.2), 7.2, 2.4, "Z", "M_Rust", seg=16, jitter=0)
    b.lathe([(0, 0), (6.4, 0), (6.4, 1.4), (5.6, 3.6), (3.4, 5.4), (0, 6.2)], "M_Galv",
            c=(bx, by, COUNTER_Z + 2.4), seg=16, closed=True)
    b.cyl((bx, by, COUNTER_Z + 9.6), 1.0, 2.8, "Z", "M_Rust", seg=10, jitter=0)
    b.cyl((bx, by, COUNTER_Z + 11.4), 2.2, 1.4, "Z", "M_Galv", seg=12, jitter=0)

    # --- the list boards either side. One of the top pair hangs a little crooked
    _bay(b, -1, rnd, tilt=0.0)
    _bay(b, 1, rnd, tilt=-1.6)

    # --- sign over the opening. No writing on it: a currency sign is the only mark on the booth
    b.chamfer_box((3.0, 0, SIGN_Z), (4.0, 64.0, 36.0), "M_Hazard", bev=1.0)
    for sy in (-1, 1):
        b.box((0.0, sy * 25.0, SIGN_Z + 24.0), (5.0, 5.0, 14.0), "M_Rust")
    _dollar(b, (5.8, 0.0, SIGN_Z), "M_Black", scale=1.15)

    # --- microphone on the -Y pilaster, clear of the opening, wired into the wall
    px = 16.0
    b.chamfer_box((px, MIC_Y, 150.0), (9.0, 15.0, 15.0), "M_Galv", bev=1.0)
    for sz in (-1, 1):
        b.cyl((px - 3.5, MIC_Y + sz * 5.0, 150.0 + sz * 5.0), 1.3, 1.4, "X", "M_Rust", seg=8, jitter=0)
    b.cyl((px + 4.5, MIC_Y, 150.0), 3.4, 3.2, "X", "M_Rust", seg=14, jitter=0)
    neck = [(px + 5.5, MIC_Y, 150.0), (px + 14.0, MIC_Y + 1.0, 152.0), (px + 22.0, MIC_Y + 6.0, 150.0),
            (px + 26.0, MIC_Y + 13.0, 145.0), (px + 25.0, MIC_Y + 16.0, 139.0)]
    b.tube(neck, [1.3] * len(neck), "M_Rust", seg=8)
    b.lathe([(0, 0), (3.6, 1.2), (4.2, 4.0), (4.2, 8.4), (3.0, 10.8), (0, 11.4)], "M_Galv",
            c=neck[-1], seg=16, closed=True, rot=(62, 0, -18))
    b.cyl((px + 25.4, MIC_Y + 19.5, 136.5), 3.4, 2.0, "Z", "M_Black", seg=16, jitter=0, rot=(62, 0, -18))
    cable = [(px - 1.0, MIC_Y - 7.0, 146.0), (px - 3.0, MIC_Y - 12.0, 137.0),
             (px - 2.0, MIC_Y - 14.0, 127.0), (px - 4.0, MIC_Y - 15.0, 116.0),
             (px - 5.0, MIC_Y - 15.0, 108.0)]
    b.tube(cable, [1.0] * len(cable), "M_Black", seg=6)
    b.chamfer_box((px - 3.0, MIC_Y - 15.0, 105.0), (7.0, 7.0, 5.0), "M_Rust", bev=0.6)

    # --- two lamps on long arms off the lintel, hung out over the goods on the stall
    for sy in (-1, 1):
        _lamp(b, (LAMP_X, sy * 89.5, 216.0))

    # --- the stall table out in front of the window, where the goods are laid out
    _table(b, rnd)

    # --- conduit tying the two lamps and the microphone back into the wall
    run = [(3.0, 94.0, 244.0), (3.0, -94.0, 244.0), (3.0, -104.0, 234.0), (3.0, -104.0, 170.0),
           (3.0, MIC_Y - 6.0, 160.0), (8.0, MIC_Y - 6.0, 156.0)]
    b.tube(run, [1.5] * len(run), "M_Rust", seg=8)
    for p in (run[1], run[3]):
        b.box((1.2, p[1], p[2]), (4.4, 4.4, 4.4), "M_Rust")

    o = b.finish(smooth=35)
    ucx(name, 0, (-WALL_D / 2 + 3.5, 0, TOP / 2), (WALL_D + 21.0, 2 * HALF_W, TOP))
    ucx(name, 1, (COUNTER_X / 2, 0, COUNTER_Z - 12.0), (COUNTER_X, WIN_W + 48.0, 24.0))
    ucx(name, 2, ((TABLE_X0 + TABLE_X1) / 2, 0, TABLE_Z / 2),
        (TABLE_X1 - TABLE_X0 + 6.0, 2 * TABLE_HALF_W + 4.0, TABLE_Z))
    return o


def build_all():
    for o in [o for o in bpy.data.objects if o.name.startswith(("SM_Prop_ShopBooth", "UCX_SM_Prop_ShopBooth"))]:
        bpy.data.objects.remove(o, do_unlink=True)
    made = [build_booth()]
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_set(True)
    return made


def export_all():
    for n in NAMES:
        export_fbx(n, OUT)
    return NAMES
