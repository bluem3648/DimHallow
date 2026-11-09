"""Builds the exit module meshes (L grade, 60 m slot): a hatch-type lift buried in a concrete pad.

The lift is closed in the map: two steel hatch leaves lie flush over a 4.2 m shaft. The lift platform is
built too and sits hidden in the shaft, so the opening sequence (hatch leaves swing up, platform rises)
can be added later without new art. Separate meshes:
    SM_Exit_Pad            concrete pad, shaft, frame, hazard paint, bollards, cable
    SM_Exit_HatchDoor      one hatch leaf. Pivot on the hinge line, leaf extends along -X. Use two, the
                           second turned 180 degrees. Open by pitching about the hinge (local Y axis)
    SM_Exit_LiftPlatform   cage platform. Origin = top of the deck
    SM_Exit_ControlBox     post with a cabinet, 3 indicator lamps (one per generator) and a lever. Front = +X
    SM_Exit_BeaconPole     pole with an amber warning beacon (off)
    SM_Exit_Barrier        2 m concrete jersey barrier

Run inside Blender after loading mapgen_blender.py:
    exec(open(r"<repo>/SourceArt/MapGen/Exit/build_exit.py", encoding="utf-8").read())
    build_all()
    export_all()
All sizes are UE cm. Ground is z = 0, the pad top is PAD_TOP.
"""
import math
import random

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Exit"
O = 210          # half size of the shaft opening (4.2 m, room for four players)
P = 450          # half size of the concrete pad
PAD_TOP = 15
PAD_BOTTOM = -40
SHAFT_DEPTH = -900
WALL = 30        # shaft wall thickness
FRAME = 15       # steel frame around the opening
LEAF_T = 8       # hatch leaf thickness
BAND = 40        # hazard paint band around the frame
NAMES = ["SM_Exit_Pad", "SM_Exit_HatchDoor", "SM_Exit_LiftPlatform", "SM_Exit_ControlBox",
         "SM_Exit_BeaconPole", "SM_Exit_Barrier"]


def hazard_band(b, rnd, inner, width, z, seg=40, wear=0.15):
    """Yellow/black blocks in a square band from |x|,|y| = inner to inner + width. Some blocks worn off."""
    outer = inner + width
    for side in range(4):
        # walk along one edge, corners owned by the X edges
        L = 2 * outer if side < 2 else 2 * inner
        n = max(1, int(round(L / seg)))
        step = L / n
        for i in range(n):
            if rnd.random() < wear:
                continue
            t = -L / 2 + (i + 0.5) * step
            mat = "M_PaintYellow" if i % 2 == 0 else "M_PaintBlack"
            mid = inner + width / 2
            if side == 0:
                c, d = (t, mid, z), (step - 1, width, 0.6)
            elif side == 1:
                c, d = (t, -mid, z), (step - 1, width, 0.6)
            elif side == 2:
                c, d = (mid, t, z), (width, step - 1, 0.6)
            else:
                c, d = (-mid, t, z), (width, step - 1, 0.6)
            b.box(c, d, mat, rot=(0, rnd.uniform(-0.6, 0.6), 0))


def build_pad(rnd):
    b = Builder("SM_Exit_Pad", ["M_Concrete", "M_Rust", "M_PaintYellow", "M_PaintBlack", "M_Void"])
    h = PAD_TOP - PAD_BOTTOM
    zc = (PAD_TOP + PAD_BOTTOM) / 2
    w = P - O
    # four slabs around the opening, each a little out of level like settled concrete
    for s in (-1, 1):
        b.box((0, s * (O + w / 2), zc + rnd.uniform(-1, 1)), (2 * P, w, h), "M_Concrete", rot=(rnd.uniform(-0.3, 0.3), 0, 0))
        b.box((s * (O + w / 2), 0, zc + rnd.uniform(-1, 1)), (w, 2 * O, h), "M_Concrete", rot=(0, 0, rnd.uniform(-0.3, 0.3)))
    # broken corner: a chunk is missing at one corner and lies tilted on the ground next to it
    b.box((P + 40, P - 70, 10), (70, 50, 22), "M_Concrete", rot=(8, 23, -12))
    b.box((-P - 30, -P + 150, 6), (45, 35, 14), "M_Concrete", rot=(-5, 61, 9))
    # shaft walls: concrete near the top, black below so the shaft reads as deep
    for s in (-1, 1):
        for z0, z1, mat in ((-150, PAD_TOP - 1, "M_Concrete"), (SHAFT_DEPTH, -150, "M_Void")):
            hz = z1 - z0
            b.box((0, s * (O + WALL / 2), z0 + hz / 2), (2 * O + 2 * WALL, WALL, hz), mat)
            b.box((s * (O + WALL / 2), 0, z0 + hz / 2), (WALL, 2 * O, hz), mat)
    b.box((0, 0, SHAFT_DEPTH), (2 * O, 2 * O, 10), "M_Void")
    # guide rails in the shaft corners
    for sx in (-1, 1):
        for sy in (-1, 1):
            b.box((sx * (O - 8), sy * (O - 8), (SHAFT_DEPTH + PAD_TOP) / 2), (14, 14, PAD_TOP - SHAFT_DEPTH), "M_Rust")
    # steel frame the hatch leaves rest on (ledge inside, lip on top)
    for s in (-1, 1):
        b.box((0, s * (O + FRAME / 2), PAD_TOP + 4), (2 * O + 2 * FRAME, FRAME, 8), "M_Rust")
        b.box((s * (O + FRAME / 2), 0, PAD_TOP + 4), (FRAME, 2 * O, 8), "M_Rust")
        b.box((0, s * (O - 5), PAD_TOP - LEAF_T - 3), (2 * O, 10, 6), "M_Rust")
        b.box((s * (O - 5), 0, PAD_TOP - LEAF_T - 3), (10, 2 * O, 6), "M_Rust")
    # worn hazard paint band around the frame
    hazard_band(b, rnd, O + FRAME, BAND, PAD_TOP + 0.4)
    # bollards at the pad corners, yellow with a black band, one bent
    for i, (sx, sy) in enumerate(((-1, -1), (-1, 1), (1, -1), (1, 1))):
        x, y = sx * (P - 45), sy * (P - 45)
        tilt = (12, 30, 0) if i == 2 else (0, 0, 0)
        b.cyl((x, y, PAD_TOP + 55), 10, 110, "Z", "M_PaintYellow", seg=14, jitter=0.0, rot=tilt)
        b.cyl((x, y, PAD_TOP + 80), 10.4, 12, "Z", "M_PaintBlack", seg=14, jitter=0.0, rot=tilt)
    # cable from the pad edge to the control box, lying in the grass
    b.tube([(P - 20, -O - 120, PAD_TOP + 3), (P + 20, -O - 160, 4), (P + 120, -O - 200, 4), (P + 175, -O - 215, 30),
            (P + 185, -O - 220, 60)], [4, 4, 4, 4, 4], "M_PaintBlack", seg=6)
    o = b.finish()
    for i, s in enumerate((-1, 1)):
        ucx("SM_Exit_Pad", i * 2, (0, s * (O + w / 2), zc), (2 * P, w, h))
        ucx("SM_Exit_Pad", i * 2 + 1, (s * (O + w / 2), 0, zc), (w, 2 * O, h))
    # shaft walls below the pad, so nothing falls through the ground once the hatch is open
    k = 4
    for s in (-1, 1):
        ucx("SM_Exit_Pad", k, (0, s * (O + WALL / 2), (SHAFT_DEPTH + PAD_BOTTOM) / 2), (2 * O + 2 * WALL, WALL, PAD_BOTTOM - SHAFT_DEPTH))
        ucx("SM_Exit_Pad", k + 1, (s * (O + WALL / 2), 0, (SHAFT_DEPTH + PAD_BOTTOM) / 2), (WALL, 2 * O, PAD_BOTTOM - SHAFT_DEPTH))
        k += 2
    ucx("SM_Exit_Pad", k, (0, 0, SHAFT_DEPTH), (2 * O, 2 * O, 10))
    return o


def build_hatch_door(rnd):
    """One leaf: hinge line on local Y at x = 0, leaf covers x = -O..0 (minus a 1 cm gap), top at z = 0."""
    b = Builder("SM_Exit_HatchDoor", ["M_Rust", "M_PaintYellow", "M_PaintBlack"])
    W, L = O - 1, 2 * O - 2
    b.box((-W / 2, 0, -LEAF_T / 2), (W, L, LEAF_T), "M_Rust")
    # stiffening ribs on top so the leaf does not read as a flat plate
    for y in (-L / 3, 0, L / 3):
        b.box((-W / 2, y, 2), (W - 20, 8, 4), "M_Rust")
    b.box((-W + 30, 0, 2), (8, L - 20, 4), "M_Rust")
    # hazard stripes along the free (meeting) edge
    n = 10
    for i in range(n):
        y = -L / 2 + (i + 0.5) * L / n
        b.box((-W + 12, y, 0.4), (22, L / n - 1, 0.8), "M_PaintYellow" if i % 2 == 0 else "M_PaintBlack")
    # hinge knuckles on the hinge line
    for y in (-L / 2 + 40, 0, L / 2 - 40):
        b.cyl((0, y, -2), 6, 40, "Y", "M_Rust", seg=10, jitter=0.0)
    # recessed lifting handle near the free edge
    for y in (-60, 60):
        b.box((-W + 45, y, 3), (6, 6, 6), "M_Rust")
    b.box((-W + 45, 0, 7), (6, 126, 4), "M_Rust")
    o = b.finish()
    ucx("SM_Exit_HatchDoor", 0, (-W / 2, 0, -LEAF_T / 2 + 2), (W, L, LEAF_T + 4))
    return o


def build_lift_platform(rnd, name="SM_Exit_LiftPlatform", chain=True):
    """Cage platform, deck top at z = 0, railings on three sides, open towards +X (a chain across it unless chain=False)."""
    b = Builder(name, ["M_Rust", "M_PaintYellow", "M_PaintBlack"])
    D = O - 12
    b.box((0, 0, -10), (2 * D, 2 * D, 20), "M_Rust")
    # tread plates
    for i in range(-3, 4):
        b.box((0, i * 55, 0.8), (2 * D - 10, 50, 1.6), "M_Rust", rot=(0, 0, rnd.uniform(-0.4, 0.4)))
    # kick plates and railings
    rail_h = 110
    for side in ("-Y", "+Y", "-X"):
        for t in (-D + 4, -D / 3, D / 3, D - 4):
            x, y = {"-Y": (t, -D + 4), "+Y": (t, D - 4), "-X": (-D + 4, t)}[side]
            b.box((x, y, rail_h / 2), (6, 6, rail_h), "M_PaintYellow")
        for z in (rail_h, rail_h / 2):
            if side == "-X":
                b.box((-D + 4, 0, z), (5, 2 * D, 5), "M_PaintYellow")
            else:
                b.box((0, (-D + 4) if side == "-Y" else (D - 4), z), (2 * D, 5, 5), "M_PaintYellow")
        if side == "-X":
            b.box((-D + 3, 0, 8), (2, 2 * D, 16), "M_PaintBlack")
        else:
            b.box((0, (-D + 3) if side == "-Y" else (D - 3), 8), (2 * D, 2, 16), "M_PaintBlack")
    # chain across the open side
    if chain:
        b.tube([(D - 4, -D + 4, 90), (D - 2, -D / 2, 72), (D, 0, 66), (D - 2, D / 2, 72), (D - 4, D - 4, 90)], [1.5] * 5, "M_Rust", seg=4)
    # frame under the deck and the lifting ram
    for s in (-1, 1):
        b.box((0, s * (D - 30), -30), (2 * D, 16, 22), "M_Rust")
        b.box((s * (D - 30), 0, -30), (16, 2 * D, 22), "M_Rust")
    b.cyl((0, 0, -250), 26, 440, "Z", "M_Rust", seg=16, jitter=0.0)
    b.cyl((0, 0, -500), 34, 120, "Z", "M_PaintBlack", seg=16, jitter=0.0)
    o = b.finish()
    ucx(name, 0, (0, 0, -10), (2 * D, 2 * D, 20))
    ucx(name, 1, (0, -D + 4, rail_h / 2), (2 * D, 8, rail_h))
    ucx(name, 2, (0, D - 4, rail_h / 2), (2 * D, 8, rail_h))
    ucx(name, 3, (-D + 4, 0, rail_h / 2), (8, 2 * D, rail_h))
    return o


def build_control_box(rnd):
    """Post with a steel cabinet. Front faces +X: three indicator lamps (one per generator) and a lever."""
    b = Builder("SM_Exit_ControlBox", ["M_Rust", "M_PaintYellow", "M_PaintBlack", "M_Lamp", "M_PaintRed"])
    b.box((0, 0, 5), (50, 50, 10), "M_Rust")
    for y in (-18, 18):
        b.box((-5, y, 75), (10, 10, 150), "M_Rust")
    b.box((0, 0, 125), (34, 70, 90), "M_PaintYellow")
    b.box((0, 0, 172), (40, 76, 4), "M_Rust", rot=(-6, 0, 0))
    # door seam, hinges and a faded warning plate
    b.box((17.3, 0, 125), (0.6, 64, 84), "M_PaintBlack")
    b.box((17.6, 0, 125), (0.6, 62, 82), "M_PaintYellow")
    for z in (95, 155):
        b.cyl((17.5, -33, z), 2, 10, "Z", "M_Rust", seg=6, jitter=0.0)
    b.box((18.2, 10, 105), (0.6, 30, 16), "M_PaintBlack")
    # three indicator lamps with guards
    for i, y in enumerate((-20, 0, 20)):
        b.cyl((20, y, 152), 5, 6, "X", "M_Lamp", seg=12, jitter=0.0)
        b.torus((22, y, 152), 6, 1, "M_Rust", seg=12, ring=4, rot=(90, 0, 0))
    # lever in a slot, red knob
    b.box((18.4, 22, 122), (1, 8, 30), "M_PaintBlack")
    b.box((26, 22, 128), (16, 3, 3), "M_Rust", rot=(-35, 0, 0))
    b.cyl((33, 22, 134), 3.5, 7, "Y", "M_PaintRed", seg=10, jitter=0.0)
    # conduit into the ground
    b.cyl((-12, 0, 40), 4, 80, "Z", "M_PaintBlack", seg=8, jitter=0.0)
    o = b.finish()
    ucx("SM_Exit_ControlBox", 0, (0, 0, 90), (40, 76, 180))
    return o


def build_beacon_pole(rnd):
    b = Builder("SM_Exit_BeaconPole", ["M_Rust", "M_PaintYellow", "M_PaintBlack", "M_Lamp"])
    b.box((0, 0, 4), (40, 40, 8), "M_Rust")
    b.cyl((0, 0, 195), 6, 380, "Z", "M_PaintYellow", seg=10, jitter=0.0, r2=5)
    for z in (40, 100):
        b.cyl((0, 0, z), 6.4, 20, "Z", "M_PaintBlack", seg=10, jitter=0.0)
    b.cyl((0, 0, 388), 15, 8, "Z", "M_Rust", seg=14, jitter=0.0)
    b.cyl((0, 0, 402), 11, 20, "Z", "M_Lamp", seg=14, jitter=0.0, r2=9)
    for z in (397, 407):
        b.torus((0, 0, z), 12.5, 0.8, "M_Rust", seg=14, ring=4)
    b.cyl((0, 0, 413), 4, 3, "Z", "M_Rust", seg=8, jitter=0.0)
    # junction box on the pole
    b.box((9, 0, 140), (10, 18, 24), "M_Rust")
    o = b.finish()
    ucx("SM_Exit_BeaconPole", 0, (0, 0, 200), (16, 16, 400))
    return o


def build_barrier(rnd):
    """Jersey barrier, 2 m along Y, chipped top, rusty lifting loops."""
    b = Builder("SM_Exit_Barrier", ["M_Concrete", "M_Rust"])
    b.box((0, 0, 12.5), (60, 200, 25), "M_Concrete")
    b.box((0, 0, 40), (40, 199, 30), "M_Concrete")
    b.box((0, 0, 67), (22, 198, 24), "M_Concrete")
    # sloped faces between the steps
    for s in (-1, 1):
        b.box((s * 24, 0, 27), (14, 199, 12), "M_Concrete", rot=(s * 35, 0, 0))
        b.box((s * 15, 0, 55), (10, 198, 10), "M_Concrete", rot=(s * 30, 0, 0))
    b.box((6, rnd.uniform(-60, 60), 80), (14, 30, 8), "M_Concrete", rot=(20, 0, 0))
    for y in (-60, 60):
        b.torus((0, y, 82), 6, 1.2, "M_Rust", seg=10, ring=4, rot=(90, 0, 90))
    o = b.finish()
    ucx("SM_Exit_Barrier", 0, (0, 0, 40), (60, 200, 80))
    return o


def build_all():
    for o in [o for o in bpy.data.objects if o.name.startswith(("SM_Exit_", "UCX_SM_Exit_"))]:
        bpy.data.objects.remove(o, do_unlink=True)
    rnd = random.Random(51)
    random.seed(51)
    made = [build_pad(rnd), build_hatch_door(rnd), build_lift_platform(rnd), build_control_box(rnd),
            build_beacon_pole(rnd), build_barrier(rnd)]
    # assembled preview: hatch closed over the shaft, platform hidden below
    made[1].location = (O / 100, 0, PAD_TOP / 100)
    made[2].location = (0, 0, (PAD_TOP - LEAF_T - 250) / 100)
    x = 12.0
    for o in made[3:]:
        o.location = (x, 0, 0)
        x += o.dimensions.x + 1.5
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_set(True)
    return made


def export_all():
    for n in NAMES:
        export_fbx(n, OUT)
