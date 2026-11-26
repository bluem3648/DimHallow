"""Generator (AGeneratorActor): an abandoned diesel generator on a steel skid, built in parts that move on their own.

Reference: Saved/MeshyDrafts/Generator/generator_concept_02_lamp.png and generator_views_*.png.
The engine (olive) sits at the -X end with the flywheel, the alternator (blue-grey) at the +X end. The repair side,
where players stand, is -Y. The exhaust rises at the back (+Y) and the work lamp stands on the back corner at +X.

Meshes (UE cm, each with its own pivot):
    SM_Gen_Skid       I-beam skid, rubber mounts, lamp pole, cage and cable. Never moves.    pivot: floor centre
    SM_Gen_Body       engine, open head, hanging valve cover, alternator, control box, exhaust. Shakes on the mounts.
                                                                                               pivot: floor centre
    SM_Gen_Flywheel   spoked flywheel, spins around X.                                         pivot: its axle
    SM_Gen_Rocker     one rocker arm, rocks around X. Placed four times along the head.        pivot: its shaft
    SM_Gen_ExhaustCap round rain cap on the exhaust, lifts around Y.                          pivot: its hinge
    SM_Gen_Bulb       the work lamp bulb, lit by swapping its material.                        pivot: socket top
    SM_Gen_Needle     one gauge needle, swings around Y (the gauge faces -Y).                  pivot: gauge centre
    SM_Gen_Beacon     rotating warning beacon on top of the lamp pole; its dome lights once running.
                                                                                               pivot: base bottom
    SM_Gen_PanelLid   lid of the control box, swings up and back around X on the box's +Y top edge.
                                                                                               pivot: hinge line
    SM_Item_Battery   two-handed lead-acid battery that goes into the control box. 28 x 17 x 18 cm case,
                      terminals 2.4 cm above it, grips on both short ends.                     pivot: bottom centre

Material slots (mapped in UE):
    M_Olive   engine paint            -> MI_Prop_SupplyPaint
    M_Blue    alternator paint        -> MI_Lib_PaintBlue
    M_Iron    bare steel              -> MI_Lib_Iron
    M_Rust    rusty steel, exhaust    -> MI_Lib_Rust
    M_Rubber  mounts, cable, gaskets  -> MI_Lib_Rubber
    M_Hazard  warning stripe, marks   -> MI_Exit_PaintYellow
    M_Black   dark insides            -> MI_Lib_Rubber
    M_Gauge   gauge faces             -> MI_Lib_PaintWhite
    M_Bulb    bulb glass              -> MI_Exit_LampOff (MI_Lamp_BulbWarm when lit)
    M_Red     red cable clamp, + cap  -> MI_Gen_PaintRed
    M_Case    battery case            -> MI_Item_BatteryCase
    M_Lead    battery terminals       -> MI_Gen_Iron
    M_Label   faded battery label     -> MI_Lib_PaintWhite
    M_Beacon  beacon dome             -> MI_Exit_LampOff (orange emissive when running)

Run headless:
    blender -b --python run_generator.py
"""
import math
import random

# ---------------------------------------------------------------- layout (shared with GeneratorActor)
SKID_TOP = 12.0
MOUNT_TOP = 20.0
FLY_X, FLY_Z, FLY_R = -100.0, 58.0, 34.0
HEAD_X0, HEAD_X1, HEAD_Y, HEAD_Z0, HEAD_Z1 = -84.0, 4.0, 26.0, 96.0, 112.0
ROCKER_XS = (-70.0, -50.0, -30.0, -10.0)
ROCKER_Z = 108.0
ALT_X0, ALT_X1, ALT_Z, ALT_R = 16.0, 104.0, 57.0, 33.0
EXH_X, EXH_Y, EXH_TOP = -38.0, 38.0, 190.0
POLE_X, POLE_Y, POLE_TOP = 108.0, 42.0, 245.0
LAMP_X, LAMP_Y, LAMP_Z = 74.0, 28.0, 226.0     # socket top of the bulb

GAUGE_XS, GAUGE_Y, GAUGE_Z = (52.0, 70.0), -18.6, ALT_Z + ALT_R + 14
BEACON = (POLE_X - 1.0, POLE_Y - 0.5, POLE_TOP + 2.5)
# control box on the alternator: open-topped, the lid is SM_Gen_PanelLid hinged on its +Y top edge, the battery sits inside
BOX_X, BOX_Z, BOX_W, BOX_D, BOX_H = 62.0, ALT_Z + ALT_R + 12, 40.0, 34.0, 24.0
PANEL_HINGE = (BOX_X, BOX_D / 2, BOX_Z + BOX_H / 2)
BATTERY_SEAT = (BOX_X, 0.0, BOX_Z - BOX_H / 2 + 2.4)     # bottom centre of the battery once it is in

MATS = ["M_Olive", "M_Blue", "M_Iron", "M_Rust", "M_Rubber", "M_Hazard", "M_Black", "M_Gauge", "M_Bulb", "M_Beacon", "M_Red",
        "M_Case", "M_Lead", "M_Label", "M_Top", "M_Vent"]


def ibeam(b, c, length, axis, h=12.0, w=10.0, t=1.6, mat="M_Rust"):
    """I-beam centred at c, running along X or Y"""
    x, y, z = c
    if axis == "X":
        b.box((x, y, z - h / 2 + t / 2), (length, w, t), mat)
        b.box((x, y, z + h / 2 - t / 2), (length, w, t), mat)
        b.box((x, y, z), (length, t, h - 2 * t), mat)
    else:
        b.box((x, y, z - h / 2 + t / 2), (w, length, t), mat)
        b.box((x, y, z + h / 2 - t / 2), (w, length, t), mat)
        b.box((x, y, z), (t, length, h - 2 * t), mat)


def build_skid():
    b = Builder("SM_Gen_Skid", MATS)
    z = SKID_TOP / 2
    for y in (-42.0, 42.0):
        ibeam(b, (0, y, z), 240, "X")
    for x in (-110.0, 0.0, 110.0):
        ibeam(b, (x, 0, z), 74, "Y", h=10)
    # rubber mounts on top of the skid, with steel plates
    for x in (-72.0, 82.0):
        for y in (-30.0, 30.0):
            b.cyl((x, y, SKID_TOP + 0.6), 9.0, 1.2, "Z", "M_Iron", seg=12, jitter=0.0)
            b.lathe([(0, SKID_TOP + 1.2), (7.5, SKID_TOP + 1.2), (8.2, SKID_TOP + 4.0), (7.5, MOUNT_TOP - 1.2), (0, MOUNT_TOP - 1.2)],
                    "M_Rubber", seg=14)
            for dx, dy in ((6, 6), (-6, -6)):
                b.cyl((x + dx, y + dy, SKID_TOP + 1.6), 1.0, 1.0, "Z", "M_Rust", seg=6, jitter=0.0)
    # lamp pole: pipe bolted to the skid, bent arm at the top reaching back over the alternator
    b.chamfer_box((POLE_X, POLE_Y, SKID_TOP + 0.8), (14, 14, 1.6), "M_Rust", bev=0.3)
    b.tube([(POLE_X, POLE_Y, SKID_TOP), (POLE_X, POLE_Y, POLE_TOP - 6)], [2.4, 2.2], "M_Rust", seg=10)
    b.tube([(POLE_X, POLE_Y, POLE_TOP - 6), (POLE_X - 2, POLE_Y - 1, POLE_TOP), (POLE_X - 10, POLE_Y - 4, POLE_TOP + 1),
            (LAMP_X, LAMP_Y, POLE_TOP + 1)], [2.2, 2.1, 2.0, 1.9], "M_Rust", seg=10)
    b.cyl((LAMP_X - 2, LAMP_Y, POLE_TOP + 1), 2.6, 3.0, "X", "M_Rust", seg=10, jitter=0.0)   # end cap
    # drop cord to the socket, then the socket and the wire cage
    b.tube([(LAMP_X, LAMP_Y, POLE_TOP - 1), (LAMP_X, LAMP_Y, LAMP_Z + 7)], [0.7, 0.7], "M_Rubber", seg=6)
    b.lathe([(0, LAMP_Z + 7), (2.2, LAMP_Z + 7), (2.6, LAMP_Z + 4), (2.6, LAMP_Z), (0, LAMP_Z)], "M_Iron", c=(LAMP_X, LAMP_Y, 0), seg=12)
    cz = LAMP_Z - 6.5
    for k in range(6):                      # cage ribs
        a = 2 * math.pi * k / 6
        pts, rad = [], []
        for t in range(7):
            u = t / 6
            r = 6.4 * math.sin(math.pi * (0.12 + 0.82 * u))
            pts.append((LAMP_X + r * math.cos(a), LAMP_Y + r * math.sin(a), LAMP_Z + 0.5 - 15 * u))
            rad.append(0.35)
        b.tube(pts, rad, "M_Iron", seg=5)
    for zz, rr in ((LAMP_Z - 2.5, 4.6), (cz, 6.4), (LAMP_Z - 11, 4.8)):
        b.lathe([(rr - 0.4, zz - 0.4), (rr + 0.4, zz - 0.4), (rr + 0.4, zz + 0.4), (rr - 0.4, zz + 0.4)], "M_Iron",
                c=(LAMP_X, LAMP_Y, 0), seg=16, closed=True)
    b.cyl((LAMP_X, LAMP_Y, LAMP_Z - 14.8), 1.2, 0.8, "Z", "M_Iron", seg=8, jitter=0.0)
    # power cable from the pole down to the control box, sagging
    cable = [(POLE_X - 2, POLE_Y - 2, 180), (POLE_X - 6, POLE_Y - 6, 150), (POLE_X - 14, POLE_Y - 12, 128),
             (POLE_X - 26, POLE_Y - 22, 120), (78, 14, 118)]
    b.tube(cable, [0.9] * len(cable), "M_Rubber", seg=6)
    for zz in (60.0, 120.0, 180.0):        # cable clips on the pole
        b.lathe([(2.3, zz - 0.8), (3.0, zz - 0.8), (3.0, zz + 0.8), (2.3, zz + 0.8)], "M_Iron", c=(POLE_X, POLE_Y, 0), seg=10, closed=True)
    o = b.finish(smooth=35)
    ucx("SM_Gen_Skid", 0, (0, 0, SKID_TOP / 2), (240, 94, SKID_TOP))
    ucx("SM_Gen_Skid", 1, (POLE_X, POLE_Y, POLE_TOP / 2), (6, 6, POLE_TOP))
    return o


def build_body():
    rnd = random.Random(3)
    random.seed(3)
    b = Builder("SM_Gen_Body", MATS)
    # ---- engine block, sump and feet
    b.chamfer_box((-40, 0, 26), (80, 52, 12), "M_Olive", bev=2.0)                      # sump
    b.chamfer_box((-40, 0, 61), (88, 60, 58), "M_Olive", bev=3.0)                      # block
    for y in (-30.6, 30.6):                                                           # hazard stripe both sides
        b.box((-40, y, 60), (80, 1.0, 7), "M_Hazard")
        for i in range(9):
            b.box((-76 + i * 9, y * 1.01, 60), (3.5, 1.0, 7.4), "M_Black", rot=(45, 0, 0))
    for y in (-30.4, 30.4):                                                           # side plates and bolts
        b.chamfer_box((-40, y * 1.02, 78), (60, 1.6, 12), "M_Olive", bev=0.5)
        for x in (-66, -48, -32, -14):
            b.cyl((x, y * 1.06, 78), 0.9, 1.2, "Y", "M_Iron", seg=6, jitter=0.0)
    for x, y in ((-72, -30), (-72, 30)):
        b.chamfer_box((x, y, MOUNT_TOP + 6), (14, 14, 12), "M_Olive", bev=1.0)
    for x, y in ((82, -30), (82, 30)):
        b.chamfer_box((x, y, MOUNT_TOP + 4), (16, 14, 8), "M_Blue", bev=1.0)
    b.box((60, 0, MOUNT_TOP + 1.2), (60, 66, 2.4), "M_Iron")                          # alternator base plate
    b.box((-40, 0, MOUNT_TOP + 1.2), (96, 66, 2.4), "M_Iron")
    # ---- bell housing to the flywheel
    b.cyl((-88, 0, FLY_Z), 24, 8, "X", "M_Olive", seg=20, jitter=0.0)
    b.cyl((FLY_X + 5, 0, FLY_Z), 4.5, 10, "X", "M_Iron", seg=12, jitter=0.0)          # crank stub the flywheel sits on
    # ---- cylinder head: an open tray with the rocker arms showing, springs and studs inside
    hx, hw = (HEAD_X0 + HEAD_X1) / 2, HEAD_X1 - HEAD_X0
    b.chamfer_box((hx, 0, HEAD_Z0 - 3), (hw + 4, HEAD_Y * 2 + 4, 6), "M_Olive", bev=1.0)  # head deck
    b.box((hx, 0, HEAD_Z0 + 0.6), (hw - 6, HEAD_Y * 2 - 6, 1.2), "M_Black")            # dark floor inside
    for y in (-HEAD_Y, HEAD_Y):                                                        # tray walls
        b.box((hx, y, (HEAD_Z0 + HEAD_Z1) / 2), (hw, 3, HEAD_Z1 - HEAD_Z0), "M_Olive")
    for x in (HEAD_X0, HEAD_X1):
        b.box((x, 0, (HEAD_Z0 + HEAD_Z1) / 2), (3, HEAD_Y * 2, HEAD_Z1 - HEAD_Z0), "M_Olive")
    b.box((hx, -HEAD_Y, HEAD_Z1 + 0.4), (hw + 2, 4, 0.8), "M_Rubber")                  # torn gasket on the rim
    b.cyl((hx, 0, ROCKER_Z - 1.5), 1.6, hw - 6, "X", "M_Iron", seg=8, jitter=0.0)     # rocker shaft
    for x in ROCKER_XS:
        for y in (-9.0, 9.0):
            b.cyl((x, y, HEAD_Z0 + 5), 2.6, 8, "Z", "M_Rust", seg=10, jitter=0.0)       # valve spring
            b.cyl((x, y, HEAD_Z0 + 9.5), 3.0, 1.0, "Z", "M_Iron", seg=10, jitter=0.0)   # spring cap
        b.chamfer_box((x, 0, ROCKER_Z - 4), (5, 5, 6), "M_Iron", bev=0.5)              # pedestal
    # valve cover, fallen off and hanging crooked against the -Y side on one bolt
    b.round_box((-36, -HEAD_Y - 8, HEAD_Z0 - 8), (84, 26, 8), "M_Olive", r=3.0, rot=(-12, 0, -72))
    b.cyl((-72, -HEAD_Y - 2, HEAD_Z0 + 2), 1.2, 6, "Y", "M_Iron", seg=6, jitter=0.0)
    # ---- exhaust manifold out the back, up into the muffler and the stack
    for x in (-66, -46, -26, -6):
        b.cyl((x, HEAD_Y + 3, 88), 3.0, 6, "Y", "M_Rust", seg=8, jitter=0.0)
    b.cyl((-36, HEAD_Y + 7, 88), 4.0, 70, "X", "M_Rust", seg=12, jitter=0.0)
    b.tube([(-36, HEAD_Y + 8, 88), (EXH_X, EXH_Y - 2, 96), (EXH_X, EXH_Y, 112), (EXH_X, EXH_Y, 126)], [4.0, 4.0, 4.2, 4.2],
           "M_Rust", seg=12)
    b.lathe([(0, 126), (8.5, 126), (11, 129), (11, 166), (8.5, 169), (0, 169)], "M_Rust", c=(EXH_X, EXH_Y, 0), seg=16)
    for zz in (134.0, 160.0):
        b.lathe([(10.8, zz - 1), (11.8, zz - 1), (11.8, zz + 1), (10.8, zz + 1)], "M_Iron", c=(EXH_X, EXH_Y, 0), seg=16, closed=True)
    b.cyl((EXH_X, EXH_Y, (169 + EXH_TOP) / 2), 4.6, EXH_TOP - 169, "Z", "M_Rust", seg=12, jitter=0.0)
    b.lathe([(4.2, EXH_TOP - 0.1), (5.6, EXH_TOP - 0.1), (5.6, EXH_TOP - 2), (4.2, EXH_TOP - 2)], "M_Iron",
            c=(EXH_X, EXH_Y, 0), seg=12, closed=True)
    b.chamfer_box((EXH_X - 6.2, EXH_Y, EXH_TOP - 1.5), (2, 4, 3), "M_Iron", bev=0.3)   # hinge lug for the cap
    # ---- coupling between engine and alternator
    b.cyl((10, 0, ALT_Z), 26, 12, "X", "M_Olive", seg=20, jitter=0.0)
    # ---- alternator: ribbed drum, end bell with vents
    b.cyl(((ALT_X0 + ALT_X1) / 2, 0, ALT_Z), ALT_R - 2, ALT_X1 - ALT_X0, "X", "M_Blue", seg=28, jitter=0.0)
    for i in range(9):
        x = ALT_X0 + 10 + i * 8.6
        b.lathe([(ALT_R - 2.5, -1.2), (ALT_R + 1, -1.2), (ALT_R + 1, 1.2), (ALT_R - 2.5, 1.2)], "M_Blue",
                c=(x, 0, ALT_Z), seg=28, closed=True, rot=(90, 0, 0))
    b.lathe([(0, 0), (ALT_R - 3, 0), (ALT_R - 3, 6), (ALT_R - 8, 10), (0, 11)], "M_Blue", c=(ALT_X1, 0, ALT_Z), seg=28,
            rot=(-90, 0, 0))
    for side in (-1, 1):
        for i in range(6):
            b.box((ALT_X0 + 6, side * (ALT_R - 1), ALT_Z - 12 + i * 4.8), (10, 2, 2), "M_Black")
    # ---- control box on top of the alternator, gauges facing the repair side. Open-topped: the battery goes in from above
    # and SM_Gen_PanelLid closes over it. Cable clamps wait over the back wall for the battery terminals
    cx, cz, W, D, H, T = BOX_X, BOX_Z, BOX_W, BOX_D, BOX_H, 1.5
    b.chamfer_box((cx, 0, cz - H / 2 + T / 2), (W, D, T), "M_Blue", bev=0.4)                      # floor
    for sy in (-1, 1):
        b.chamfer_box((cx, sy * (D / 2 - T / 2), cz), (W, T, H), "M_Blue", bev=0.4)              # long walls (gauges on -Y)
    for sx in (-1, 1):
        b.chamfer_box((cx + sx * (W / 2 - T / 2), 0, cz), (T, D - 2 * T, H), "M_Blue", bev=0.4)
    b.box((cx, 0, cz - H / 2 + T + 0.3), (W - 2 * T - 0.2, D - 2 * T - 0.2, 0.6), "M_Black")        # dark floor inside
    b.box((cx, 0, cz - H / 2 + T + 0.9), (31, 20, 0.6), "M_Rubber")                               # pad the battery sits on
    for sy in (-1, 1):                                                                               # rim the lid closes on
        b.box((cx, sy * (D / 2 - T - 0.5), cz + H / 2 - 1.0), (W - 2 * T, 1.0, 2.0), "M_Iron")
    for x, mat in ((cx - 10.0, "M_Red"), (cx + 10.0, "M_Black")):
        b.tube([(x, 14.5, cz - 4), (x, 15.5, cz + 8), (x, 13.5, cz + 10.4), (x, 9.0, cz + 9.0), (x, 6.5, cz + 4.0)],
               [0.9, 0.9, 0.9, 0.9, 0.9], "M_Rubber", seg=6)
        b.chamfer_box((x, 6.5, cz + 2.6), (2.4, 3.2, 2.6), mat, bev=0.4)
        b.chamfer_box((x, 6.5, cz + 1.0), (1.4, 2.2, 1.0), "M_Iron", bev=0.2)
    b.box((62, 0, ALT_Z + ALT_R + 0.5), (34, 28, 3), "M_Iron")
    for x in (52.0, 70.0):
        b.cyl((x, -17.4, ALT_Z + ALT_R + 14), 5.2, 1.0, "Y", "M_Iron", seg=16, jitter=0.0)
        b.cyl((x, -18.0, ALT_Z + ALT_R + 14), 4.4, 0.6, "Y", "M_Gauge", seg=16, jitter=0.0)
    b.cyl((78, 14, ALT_Z + ALT_R + 20), 1.6, 3, "Y", "M_Rubber", seg=8, jitter=0.0)     # cable gland
    o = b.finish(smooth=35)
    ucx("SM_Gen_Body", 0, (-40, 0, 62), (92, 62, 84))
    ucx("SM_Gen_Body", 1, (60, 0, ALT_Z + 4), (90, ALT_R * 2 + 2, ALT_R * 2 + 26))
    ucx("SM_Gen_Body", 2, (FLY_X, 0, FLY_Z), (12, FLY_R * 2, FLY_R * 2))
    ucx("SM_Gen_Body", 3, (EXH_X, EXH_Y, 150), (24, 24, 80))
    return o


def build_flywheel():
    """Pivot on the axle; the wheel turns around X"""
    b = Builder("SM_Gen_Flywheel", MATS)
    rot = (90, 0, 0)
    b.lathe([(FLY_R - 6, -4), (FLY_R, -4), (FLY_R, 4), (FLY_R - 6, 4)], "M_Iron", seg=36, closed=True, rot=rot)
    for k in range(48):                      # ring gear teeth
        a = 2 * math.pi * k / 48
        b.box((0, (FLY_R + 0.8) * math.cos(a), (FLY_R + 0.8) * math.sin(a)), (5, 1.6, 2.2), "M_Iron",
              rot=(0, 0, math.degrees(a)))
    for k in range(5):
        a = 2 * math.pi * k / 5 + 0.3
        mid = (FLY_R - 6 + 8) / 2
        b.chamfer_box((0, mid * math.cos(a), mid * math.sin(a)), (4, FLY_R - 13, 6), "M_Iron", bev=0.8,
                      rot=(0, 0, math.degrees(a)))
    b.lathe([(0, -5), (8, -5), (9, -3), (9, 3), (8, 5), (0, 5)], "M_Iron", seg=20, rot=rot)
    for k in range(6):
        a = 2 * math.pi * k / 6
        b.cyl((-5.4, 5.5 * math.cos(a), 5.5 * math.sin(a)), 0.9, 1.2, "X", "M_Rust", seg=6, jitter=0.0)
    b.box((-4.2, 0, FLY_R - 3), (0.6, 2.2, 6), "M_Hazard")                              # timing mark
    b.box((-4.2, 0, -(FLY_R - 3)), (0.6, 2.2, 6), "M_Hazard")
    return b.finish(smooth=35)


def build_rocker():
    """Pivot on the shaft; rocks around X"""
    b = Builder("SM_Gen_Rocker", MATS)
    b.cyl((0, 0, 0), 2.2, 4.4, "X", "M_Iron", seg=10, jitter=0.0)
    b.hull([(-1.3, -10.5, 0.4), (1.3, -10.5, 0.4), (-1.3, 10.5, 0.4), (1.3, 10.5, 0.4),
            (-1.6, -2, 2.4), (1.6, -2, 2.4), (-1.6, 2, 2.4), (1.6, 2, 2.4),
            (-1.3, -10.5, -1.6), (1.3, -10.5, -1.6), (-1.3, 10.5, -1.6), (1.3, 10.5, -1.6)], "M_Rust")
    b.cyl((0, 9.0, -2.4), 0.8, 2.2, "Z", "M_Iron", seg=6, jitter=0.0)                   # adjusting screw
    b.cyl((0, 9.0, 1.4), 1.3, 1.2, "Z", "M_Iron", seg=6, jitter=0.0)                    # lock nut
    return b.finish(smooth=35)


def build_cap():
    """Pivot on the hinge at the cap's -X edge; the cap lifts around Y"""
    b = Builder("SM_Gen_ExhaustCap", MATS)
    r = 6.4
    b.lathe([(0, 0), (r, 0), (r, 0.8), (r - 0.6, 1.4), (0, 1.6)], "M_Rust", c=(r + 0.6, 0, 0), seg=18)
    b.cyl((0, 0, 0.5), 0.9, 4.2, "Y", "M_Iron", seg=8, jitter=0.0)
    return b.finish(smooth=35)


def build_bulb():
    """Pivot at the socket top"""
    b = Builder("SM_Gen_Bulb", MATS)
    prof = [(0, 0), (1.6, 0), (1.7, -2.4), (2.4, -3.6), (3.6, -5.4), (4.0, -7.4), (3.6, -9.4), (2.4, -10.8), (0, -11.4)]
    b.lathe(prof, "M_Bulb", seg=18)
    return b.finish(smooth=60)


def build_needle():
    """Pivot at the gauge centre; the needle points up (+Z) at rest and swings around Y"""
    b = Builder("SM_Gen_Needle", MATS)
    b.hull([(-0.35, -0.15, -0.6), (0.35, -0.15, -0.6), (-0.35, 0.15, -0.6), (0.35, 0.15, -0.6),
            (-0.1, -0.15, 3.9), (0.1, -0.15, 3.9), (-0.1, 0.15, 3.9), (0.1, 0.15, 3.9)], "M_Black")
    b.cyl((0, 0.1, 0), 0.6, 0.5, "Y", "M_Iron", seg=8, jitter=0.0)
    return b.finish(smooth=35)


def build_beacon():
    """Pivot at the bottom of the base; sits on top of the lamp pole"""
    b = Builder("SM_Gen_Beacon", MATS)
    b.cyl((0, 0, 1.5), 6.5, 3.0, "Z", "M_Rust", seg=14, jitter=0.0)
    b.lathe([(0, 3.0), (6.0, 3.0), (6.0, 9.0), (5.2, 12.5), (3.0, 14.6), (0, 15.2)], "M_Beacon", seg=18)
    for z in (6.0, 10.5):                   # guard rings
        b.lathe([(6.2, z - 0.4), (6.9, z - 0.4), (6.9, z + 0.4), (6.2, z + 0.4)], "M_Rust", seg=16, closed=True)
    for k in range(4):                      # guard bars
        a = math.pi / 2 * k + math.pi / 4
        b.tube([(6.6 * math.cos(a), 6.6 * math.sin(a), 3.0), (6.6 * math.cos(a), 6.6 * math.sin(a), 11.0),
                (3.2 * math.cos(a), 3.2 * math.sin(a), 15.0)], [0.4, 0.4, 0.4], "M_Rust", seg=5)
    return b.finish(smooth=40)


def build_panel_lid():
    """Pivot on the hinge line (top of the box's +Y wall). Closed it lies flat over the box towards -Y"""
    b = Builder("SM_Gen_PanelLid", MATS)
    b.chamfer_box((0, -BOX_D / 2, 0.75), (BOX_W + 0.6, BOX_D + 0.6, 1.5), "M_Blue", bev=0.5)
    b.cyl((0, -BOX_D / 2, 2.3), 1.8, 1.6, "Z", "M_Iron", seg=10, jitter=0.0)           # indicator socket
    b.chamfer_box((0, -BOX_D + 0.6, 1.6), (10, 1.6, 1.4), "M_Iron", bev=0.3)           # pull tab on the free edge
    for x in (-14.0, 14.0):                                                              # hinge knuckles
        b.cyl((x, 0.0, 0.75), 1.1, 6.0, "X", "M_Iron", seg=8, jitter=0.0)
    return b.finish(smooth=35)


def label_uv(o, mat_index):
    """Spreads the label picture over the front face of the label (u across, v up); its thin edges take a plain corner of it"""
    me = o.data
    uv = me.uv_layers.active.data
    # 바깥을 보는 면(케이스에서 가장 먼 면)만 고릅니다. 블렌더와 언리얼의 Y 방향이 달라 법선 부호로는 고르지 않습니다
    faces = [p for p in me.polygons if p.material_index == mat_index and abs(p.normal.y) > 0.5]
    outer = max(abs(p.center.y) for p in faces)
    front = [p for p in faces if abs(abs(p.center.y) - outer) < 1e-4]
    front_ids = {p.index for p in front}
    xs = [me.vertices[v].co.x for p in front for v in p.vertices]
    zs = [me.vertices[v].co.z for p in front for v in p.vertices]
    x0, x1, z0, z1 = min(xs), max(xs), min(zs), max(zs)
    for p in me.polygons:
        if p.material_index != mat_index:
            continue
        for li in p.loop_indices:
            co = me.vertices[me.loops[li].vertex_index].co
            uv[li].uv = ((x1 - co.x) / (x1 - x0), (co.z - z0) / (z1 - z0)) if p.index in front_ids else (0.02, 0.5)


def build_battery():
    """Old lead-acid battery, pivot at the bottom centre. Carried in both hands by the grips on its short ends;
    nothing stands above the terminals, so it fits under the panel lid"""
    b = Builder("SM_Item_Battery", MATS)
    L, W, H = 28.0, 17.0, 18.0
    b.chamfer_box((0, 0, H / 2), (L, W, H), "M_Case", bev=0.8)
    for x in (-12.0, -10.5, -9.0, 9.0, 10.5, 12.0):                                     # moulded ribs near the ends of the long sides
        for sy in (-1, 1):
            b.chamfer_box((x, sy * (W / 2 + 0.3), H / 2 - 1.0), (1.2, 0.8, H - 5.0), "M_Case", bev=0.2)
    b.chamfer_box((0, 0, H + 0.4), (L - 1.0, W - 1.0, 0.8), "M_Top", bev=0.3)           # top cover, its own colour
    for i in range(6):                                                                   # cell vent caps
        b.cyl((-10.0 + i * 4.0, 2.8, H + 1.1), 1.0, 0.8, "Z", "M_Vent", seg=8, jitter=0.0)
    for x, mat in ((-10.5, "M_Red"), (10.5, "M_Black")):                                # lead terminals and their caps
        b.cyl((x, -5.0, H + 1.6), 1.25, 2.4, "Z", "M_Lead", seg=10, jitter=0.0)
        b.cyl((x, -5.0, H + 0.9), 2.0, 0.6, "Z", mat, seg=10, jitter=0.0)
    b.box((0, -W / 2 - 0.05, H / 2 - 0.3), (14, 0.1, 8.2), "M_Label")                   # worn label on the front, between the ribs
    for sx in (-1, 1):                                                                   # grips on the short ends
        b.chamfer_box((sx * (L / 2 + 1.0), 0, H - 3.5), (2.0, 11.0, 1.4), "M_Case", bev=0.4)
        for sy in (-1, 1):
            b.chamfer_box((sx * (L / 2 + 0.6), sy * 5.0, H - 5.0), (1.2, 1.2, 3.0), "M_Case", bev=0.3)
    o = b.finish(smooth=35)
    label_uv(o, MATS.index("M_Label"))
    ucx("SM_Item_Battery", 0, (0, 0, H / 2 + 1.2), (L + 3.0, W + 1.0, H + 2.4))
    return o


def build_all():
    names = ("SM_Gen_", "UCX_SM_Gen_")
    for o in [o for o in bpy.data.objects if o.name.startswith(names)]:
        bpy.data.objects.remove(o, do_unlink=True)
    names = names + ("SM_Item_", "UCX_SM_Item_")
    for o in [o for o in bpy.data.objects if o.name.startswith(names)]:
        bpy.data.objects.remove(o, do_unlink=True)
    made = [build_skid(), build_body(), build_flywheel(), build_rocker(), build_cap(), build_bulb(), build_needle(), build_beacon(),
            build_panel_lid(), build_battery()]
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_set(True)
    return made
