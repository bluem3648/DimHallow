"""Quota board (AQuotaMonitor): the shelter's floor-standing Cold War bunker command mainframe & status board.
Built directly on the shelter floor against the back wall (replacing the old workbench): a massive ~344 x 270 x 52 cm
industrial steel console housing a 260 x 130 cm (2:1) backlit status display at eye level, flanked by mechanical
instrument wings (heatsink fins, analog gauges, circuit breakers, power disconnect lever, caged beacons, armored pipes
and rubber cable bundles), supported by a heavy lower server/relay pedestal with a sloped analog control desk,
access doors, cooling louvers, and a floor skid, topped by an armored light/exhaust canopy with twin ceiling conduits.

The glass is 260 x 130 cm (2:1). The quota widget (UQuotaScreenWidget) is drawn over it in UE, so the glass itself is
only a dark slot (M_Screen).

Mesh (UE cm): SM_QuotaBoard, pivot at the floor centre on its back face (the wall, X = 0, Z = 0), screen faces +X.
In the shelter AQuotaMonitor places it at 1.0 scale and MountHeight = 0.

Material slots (same as SM_QuotaTerminal, mapped in UE):
    M_Paint   olive sheet steel      -> MI_Gen_PaintOlive
    M_Iron    bare/black steel       -> MI_Lib_Iron
    M_Rust    rusted patches         -> MI_Lib_Rust
    M_Rubber  cables, dark rubber    -> MI_Lib_Rubber
    M_Hazard  warning stripe, levers -> MI_Exit_PaintYellow
    M_Black   dark insides, letters  -> MI_Lib_Rubber
    M_Gauge   dial faces, nameplates -> MI_Lib_PaintCream
    M_Tape    duct tape              -> MI_Lib_Canvas
    M_Lamp    light strip, beacons   -> MI_Exit_LampOff
    M_Screen  glass under the widget -> dark material

Run headless:
    blender -b --python SourceArt/Interaction/QuotaBoard/run_quota_board.py
"""
import math
import random
import bpy
from mathutils import Vector, Matrix

# ---------------------------------------------------------------- layout (shared with AQuotaMonitor)
SCR_W, SCR_H = 260.0, 130.0          # glass, 2:1 (more than 2x area of the old 173x86 board)
FW = 10.0                            # heavy armored bezel width around glass
WING_W = 30.0                        # mechanical instrument wings on left & right of the screen bezel
BASE_H = 94.0                        # lower machine pedestal / console height (Z = 0 .. 94)
BASE_D = 44.0                        # lower chassis depth from wall
DESK_D = 52.0                        # sloped control desk front depth
UPP_H = 154.0                        # upper mainframe housing height (Z = 94 .. 248)
UPP_D = 34.0                         # upper cabinet depth from wall
CAB_W = SCR_W + 2 * FW + 2 * WING_W  # 260 + 20 + 60 = 340 cm total chassis width
SCR_Z = BASE_H + UPP_H / 2           # 94 + 77 = 171 cm (player eye level)
BEZ_X0, BEZ_D = UPP_D, 7.0           # deep armored screen shroud protruding from upper cabinet
GLASS_X = UPP_D + 1.5                # recessed glass slab centre
VAL_D, VAL_H, VAL_W = 48.0, 22.0, CAB_W + 4.0  # heavy top hood / light canopy (Z = 248 .. 270)
VAL_Z0 = BASE_H + UPP_H              # 248 cm

MATS = ["M_Paint", "M_Iron", "M_Rust", "M_Rubber", "M_Hazard", "M_Black", "M_Gauge", "M_Tape", "M_Lamp", "M_Screen"]
PLATE_TEXT = "OPERATIONS STATUS"


def glass_centre():
    """Middle of the glass face and its normal, in mesh space (UE cm)"""
    return Vector((GLASS_X + 0.8, 0.0, SCR_Z)), Vector((1, 0, 0))


def bolt(b, c, axis, rot=None, r=1.1, L=1.4, mat="M_Iron"):
    b.cyl(c, r, L, axis, mat, seg=6, rot=rot, jitter=0.0)


def streak(b, top, length, width=1.8, mat="M_Rust", x_off=0.25):
    """Rust run-off hanging down from a bolt or seam on a face that looks +X"""
    t = Vector(top)
    b.box((t.x + x_off, t.y, t.z - length / 2), (0.35, width, length), mat)


def text_mesh(b, s, c, height, depth, mat):
    """Raised letters on a face that looks +X."""
    cu = bpy.data.curves.new("plate_text", "FONT")
    cu.body = s
    cu.align_x, cu.align_y = "CENTER", "CENTER"
    cu.size = 1.0
    cu.extrude = 0.5
    cu.fill_mode = "BOTH"
    ob = bpy.data.objects.new("plate_text", cu)
    bpy.context.scene.collection.objects.link(ob)
    bpy.context.view_layer.update()
    me = ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
    zs = [v.co.y for v in me.vertices]
    k = height / max(1e-6, (max(zs) - min(zs)))
    verts = [(v.co.z * depth / 1.0, -v.co.x * k, v.co.y * k) for v in me.vertices]
    faces = [tuple(p.vertices) for p in me.polygons]
    uvs = [[(0.0, 0.0)] * len(f) for f in faces]
    b._add(verts, faces, uvs, [mat] * len(faces), Matrix.Translation(Vector(c)))
    ob.to_mesh_clear()
    bpy.data.objects.remove(ob)
    bpy.data.curves.remove(cu)


def hazard_strip(b, x, y_centre, z, length, height, pitch=10.0, x_thick=0.6):
    """Yellow/black chevron hazard band on a +X facing surface."""
    b.box((x, y_centre, z), (x_thick, length, height), "M_Hazard")
    count = max(1, int((length - 4) / pitch))
    start = y_centre - (count * pitch) / 2 + 2
    for i in range(count):
        y0 = start + i * pitch
        b.hull([(xx, y0 + dy + (dz + height / 2) * 0.9, z + dz)
                for xx in (x + x_thick * 0.1, x + x_thick * 0.65)
                for dy in (0, pitch * 0.38)
                for dz in (-height / 2, height / 2)], "M_Black")


def analog_gauge(b, x, y, z, r=7.5, needle_deg=35.0):
    """Recessed round analog dial gauge facing +X."""
    b.cyl((x + 1.2, y, z), r + 1.4, 2.8, "X", "M_Iron", seg=16, jitter=0.0)
    b.cyl((x + 2.0, y, z), r, 1.4, "X", "M_Gauge", seg=16, jitter=0.0)
    # tick marks around upper arc
    for a_deg in range(-120, 121, 40):
        a = math.radians(a_deg)
        ty = y + math.sin(a) * (r * 0.72)
        tz = z + math.cos(a) * (r * 0.72)
        b.box((x + 2.85, ty, tz), (0.3, 0.7, 1.4), "M_Black", rot=(0, 0, a_deg))
    # needle + centre hub
    a = math.radians(needle_deg)
    nl = r * 0.68
    b.box((x + 3.0, y + math.sin(a) * nl * 0.45, z + math.cos(a) * nl * 0.45),
          (0.35, 0.7, nl), "M_Black", rot=(0, 0, needle_deg))
    b.cyl((x + 3.1, y, z), 1.3, 0.9, "X", "M_Iron", seg=10, jitter=0.0)


def caged_beacon(b, x, y, z, r=3.2):
    """Industrial indicator lamp with iron protective cage facing +X."""
    b.cyl((x + 0.8, y, z), r + 1.6, 1.8, "X", "M_Iron", seg=12, jitter=0.0)
    b.cyl((x + 2.6, y, z), r, 3.0, "X", "M_Lamp", seg=12, jitter=0.0)
    # protective wire guard ring & crossbars
    b.cyl((x + 4.3, y, z), r + 1.2, 0.7, "X", "M_Iron", seg=12, jitter=0.0)
    for a_deg in (0, 90):
        b.box((x + 4.5, y, z), (0.5, (r + 1.2) * 2, 0.6), "M_Iron", rot=(0, 0, a_deg))


def build_board():
    rnd = random.Random(23)
    random.seed(23)
    b = Builder("SM_QuotaBoard", MATS)

    # ================================================================ 1. FLOOR PLINTH / STEEL SKID (Z = 0 .. 10)
    b.chamfer_box((BASE_D / 2 + 1.0, 0, 5.0), (BASE_D + 2.0, CAB_W + 4.0, 10.0), "M_Iron", bev=0.8)
    # heavy anchor feet bolted into the concrete floor along front and sides
    for y in (-CAB_W / 2 + 12, -85, 0, 85, CAB_W / 2 - 12):
        b.chamfer_box((BASE_D + 4.0, y, 2.0), (8.0, 14.0, 4.0), "M_Iron", bev=0.4)
        for dy in (-4.0, 4.0):
            bolt(b, (BASE_D + 5.5, y + dy, 4.4), "Z", r=1.1, L=1.4)
    hazard_strip(b, BASE_D + 2.2, 0.0, 5.5, CAB_W - 24.0, 4.2, pitch=12.0)

    # ================================================================ 2. LOWER MACHINE PEDESTAL & CONSOLE (Z = 10 .. 94)
    # main heavy steel lower cabinet
    b.chamfer_box((BASE_D / 2, 0, 52.0), (BASE_D, CAB_W, 84.0), "M_Paint", bev=1.5)
    # heavy vertical I-beam ribs dividing the pedestal into 3 bays (left cooling, centre server/console, right instrumentation)
    bay_xs = (-CAB_W / 2 + 2.5, -72.0, 72.0, CAB_W / 2 - 2.5)
    for y in bay_xs:
        b.chamfer_box((BASE_D + 0.8, y, 52.0), (4.5, 5.5, 84.0), "M_Iron", bev=0.6)
        for z in (18, 42, 66, 86):
            bolt(b, (BASE_D + 3.2, y, z), "X", r=1.1, L=1.2)

    # ---- Left Lower Bay (Y = +76 .. +166): heavy cooling intake louvers + power box
    ly = 121.0
    b.box((BASE_D + 0.2, ly, 44.0), (1.0, 76.0, 52.0), "M_Black")
    b.chamfer_box((BASE_D + 1.0, ly, 71.0), (2.4, 80.0, 3.0), "M_Iron", bev=0.4)
    b.chamfer_box((BASE_D + 1.0, ly, 17.0), (2.4, 80.0, 3.0), "M_Iron", bev=0.4)
    for i in range(10):
        b.box((BASE_D + 1.1, ly, 21.0 + i * 4.9), (2.2, 74.0, 1.4), "M_Paint", rot=(24, 0, 0))
    # rusted welded repair patch on bottom left
    b.chamfer_box((BASE_D + 0.5, 148.0, 18.0), (0.8, 22.0, 12.0), "M_Rust", bev=0.2)

    # ---- Centre Lower Bay (Y = -68 .. +68): twin locked steel maintenance access doors
    for sy in (-1, 1):
        dy = sy * 34.0
        b.chamfer_box((BASE_D + 1.2, dy, 43.0), (2.4, 62.0, 58.0), "M_Paint", bev=0.7)
        # dark door seam border
        b.box((BASE_D + 0.2, dy, 43.0), (0.8, 64.0, 60.0), "M_Black")
        # industrial pull handle near centre gap
        hy = sy * 8.0
        b.box((BASE_D + 3.6, hy, 46.0), (1.6, 2.0, 14.0), "M_Iron")
        for dz in (-6.0, 6.0):
            b.box((BASE_D + 2.4, hy, 46.0 + dz), (2.6, 2.2, 2.0), "M_Iron")
        # twin heavy barrel hinges on outer edge
        for dz in (-19.0, 19.0):
            b.cyl((BASE_D + 2.4, sy * 64.5, 43.0 + dz), 1.4, 6.5, "Z", "M_Iron", seg=8, jitter=0.0)
        # louver slots near bottom of each door
        for i in range(4):
            b.box((BASE_D + 2.5, dy, 20.0 + i * 3.4), (0.6, 40.0, 1.4), "M_Black")
    # warning spec plate on left door
    b.chamfer_box((BASE_D + 2.6, 36.0, 58.0), (0.6, 24.0, 9.0), "M_Gauge", bev=0.2)
    for dy in (-10.0, 10.0):
        bolt(b, (BASE_D + 3.0, 36.0 + dy, 58.0), "X", r=0.6, L=0.6)

    # ---- Right Lower Bay (Y = -166 .. -76): relay rack & gauge bank + heavy cables
    ry = -121.0
    b.chamfer_box((BASE_D + 1.0, ry, 43.0), (2.2, 78.0, 58.0), "M_Iron", bev=0.6)
    b.box((BASE_D + 2.2, ry, 43.0), (0.4, 72.0, 52.0), "M_Black")
    # three round analog gauges across upper half of relay bay
    for idx, (gy, ang) in enumerate(((-96.0, -40.0), (-121.0, 22.0), (-146.0, 65.0))):
        analog_gauge(b, BASE_D + 1.4, gy, 54.0, r=7.2, needle_deg=ang)
    # lower row of heavy rotary knobs & toggle switches inside relay bay
    for gy in (-92.0, -106.0, -120.0, -134.0, -148.0):
        b.cyl((BASE_D + 3.4, gy, 32.0), 2.4, 2.8, "X", "M_Iron", seg=10, jitter=0.0)
        b.box((BASE_D + 4.9, gy, 32.0), (1.0, 1.0, 4.0), "M_Gauge", rot=(0, 0, rnd.uniform(-50, 50)))
    # thick rubber power cables looping out of bottom-right relay bay into the back wall
    for idx, (z0, dz) in enumerate(((22.0, -6.0), (17.0, -4.0))):
        pts = [(BASE_D + 2.0, -155.0 - idx * 5.0, z0),
               (BASE_D + 6.0, -162.0 - idx * 4.0, z0 - 4.0),
               (BASE_D - 4.0, -172.0 - idx * 2.0, z0 + dz),
               (16.0, -172.0 - idx * 2.0, z0 + dz),
               (4.0, -168.0, z0 + dz + 2.0)]
        b.tube(pts, [1.8] * len(pts), "M_Rubber", seg=8)

    # ---- Sloped Analog Control Desk Deck (Z = 76 .. 94, protruding to DESK_D = 52)
    # wedge hull spanning the full machine width
    deck_pts = []
    for y in (-CAB_W / 2 + 2.0, CAB_W / 2 - 2.0):
        deck_pts += [(UPP_D, y, BASE_H), (DESK_D, y, 83.0), (DESK_D, y, 76.0), (BASE_D, y, 74.0), (UPP_D, y, 74.0)]
    b.hull(deck_pts, "M_Iron")
    # sloped control panel insert face (normal tilts +X and +Z)
    # panel runs from (UPP_D+1, Z=93.5) down to (DESK_D-1, Z=83.5): slope angle ~29 deg
    slope_cx = (UPP_D + DESK_D) / 2 + 0.5
    slope_cz = (BASE_H + 83.0) / 2 + 0.6
    slope_len = math.hypot(DESK_D - UPP_D, BASE_H - 83.0)
    slope_deg = math.degrees(math.atan2(BASE_H - 83.0, DESK_D - UPP_D))  # ~31 deg
    # dark recessed button/switch console strip in centre of desk
    b.box((slope_cx, 0.0, slope_cz), (slope_len - 3.0, 210.0, 1.4), "M_Black", rot=(-slope_deg, 0, 0))
    # tactile industrial buttons, rocker switches & rotary knobs across the sloped console
    btn_mats = ["M_Hazard", "M_Iron", "M_Gauge", "M_Lamp", "M_Rust", "M_Iron", "M_Hazard", "M_Gauge"]
    for i in range(16):
        by = -92.0 + i * 12.2
        mat = btn_mats[i % len(btn_mats)]
        # upper row: chunky illuminated/coloured pushbuttons
        b.chamfer_box((slope_cx - 2.6, by, slope_cz + 2.2), (3.4, 4.2, 2.2), mat, bev=0.3, rot=(-slope_deg, 0, 0))
        # lower row: metallic toggle switches with protective U-guards
        if i % 2 == 0:
            b.cyl((slope_cx + 2.8, by, slope_cz - 1.0), 0.7, 3.2, "Z", "M_Iron", seg=6, rot=(-slope_deg + 18, 0, 0), jitter=0.0)
        else:
            b.cyl((slope_cx + 2.8, by, slope_cz - 1.0), 1.9, 2.2, "Z", "M_Iron", seg=10, rot=(-slope_deg, 0, 0), jitter=0.0)
    # emergency big mushroom stop button on far left wing of desk (clear of the bezel strut at Y=+136)
    b.chamfer_box((slope_cx, 155.0, slope_cz + 0.6), (11.0, 11.0, 3.2), "M_Hazard", bev=0.4, rot=(-slope_deg, 0, 0))
    b.cyl((slope_cx + 0.8, 155.0, slope_cz + 2.6), 3.6, 2.6, "Z", "M_Rust", seg=12, rot=(-slope_deg, 0, 0), jitter=0.0)
    # heavy rotary selector knob on far right wing of desk (clear of the bezel strut at Y=-136)
    b.chamfer_box((slope_cx, -155.0, slope_cz + 0.5), (10.0, 10.0, 2.4), "M_Iron", bev=0.4, rot=(-slope_deg, 0, 0))
    b.cyl((slope_cx + 0.6, -155.0, slope_cz + 2.2), 3.0, 2.4, "Z", "M_Rubber", seg=12, rot=(-slope_deg, 0, 0), jitter=0.0)
    b.box((slope_cx + 1.0, -155.0, slope_cz + 3.4), (5.2, 1.2, 1.0), "M_Gauge", rot=(-slope_deg, 25, 0))
    # steel protective crash/grab bar along the front lip of the control desk
    b.cyl((DESK_D + 2.8, 0.0, 80.5), 1.4, CAB_W - 18.0, "Y", "M_Iron", seg=10, jitter=0.0)
    for y in (-CAB_W / 2 + 12, -72.0, 72.0, CAB_W / 2 - 12):
        b.box((DESK_D + 1.0, y, 80.5), (4.0, 2.4, 2.4), "M_Iron")
    # gusset brackets underneath desk overhang
    for y in (-CAB_W / 2 + 12, -72.0, 0.0, 72.0, CAB_W / 2 - 12):
        b.hull([(BASE_D, y + dy, z) for dy in (-1.0, 1.0) for z in (64.0, 76.0)] +
               [(DESK_D - 1.0, y + dy, 76.0) for dy in (-1.0, 1.0)], "M_Iron")

    # ================================================================ 3. UPPER MAINFRAME HOUSING (Z = 94 .. 248)
    b.chamfer_box((UPP_D / 2, 0.0, SCR_Z), (UPP_D, CAB_W, UPP_H), "M_Paint", bev=1.8)
    # heavy vertical corner angle-irons and bolts
    for sy in (-1, 1):
        yy = sy * (CAB_W / 2 + 0.3)
        b.box((UPP_D - 0.8, yy - sy * 3.5, SCR_Z), (2.0, 8.0, UPP_H + 1.0), "M_Iron")
        b.box((UPP_D - 5.0, yy + sy * 1.0, SCR_Z), (10.0, 2.0, UPP_H + 1.0), "M_Iron")
        for z in (104, 138, 171, 204, 238):
            bolt(b, (UPP_D - 5.0, yy + sy * 2.2, z), "Y", r=1.2, L=1.5)
    # heavy side cooling vent stacks on the outer flanks
    for sy in (-1, 1):
        ys = sy * (CAB_W / 2 + 0.5)
        b.box((UPP_D / 2 - 1.0, ys, SCR_Z), (18.0, 1.0, 90.0), "M_Black")
        for i in range(15):
            b.box((UPP_D / 2 - 1.0, ys + sy * 1.1, SCR_Z - 42.0 + i * 6.0), (16.5, 2.0, 1.4), "M_Paint", rot=(0, 0, sy * 28))

    # ---- Heavy Beveled Armored Screen Collar & Recessed Glass (260 x 130 cm)
    ow, oh = SCR_W + 2 * FW, SCR_H + 2 * FW
    bx = BEZ_X0 + BEZ_D / 2
    for sz in (-1, 1):
        b.chamfer_box((bx, 0.0, SCR_Z + sz * (SCR_H / 2 + FW / 2)), (BEZ_D, ow, FW), "M_Iron", bev=1.3)
    for sy in (-1, 1):
        b.chamfer_box((bx, sy * (SCR_W / 2 + FW / 2), SCR_Z), (BEZ_D, FW, SCR_H), "M_Iron", bev=1.3)
    # corner reinforcement gusset brackets around the screen frame
    fx = BEZ_X0 + BEZ_D
    for sy in (-1, 1):
        for sz in (-1, 1):
            b.chamfer_box((fx - 0.5, sy * (ow / 2 - 7.0), SCR_Z + sz * (oh / 2 - 7.0)),
                          (2.2, 16.0, 16.0), "M_Iron", bev=0.4)
    # recessed dark glass panel + inner rubber gasket
    b.box((GLASS_X, 0.0, SCR_Z), (1.4, SCR_W, SCR_H), "M_Screen")
    for sz in (-1, 1):
        b.box((GLASS_X + 1.0, 0.0, SCR_Z + sz * (SCR_H / 2 + 0.8)), (1.2, SCR_W + 3.0, 1.6), "M_Black")
    for sy in (-1, 1):
        b.box((GLASS_X + 1.0, sy * (SCR_W / 2 + 0.8), SCR_Z), (1.2, 1.6, SCR_H), "M_Black")

    # bezel hex bolts (one missing, rust streaks under several)
    spots = []
    n = 10
    for i in range(n):
        y = -(ow - FW) / 2 + i * (ow - FW) / (n - 1)
        spots += [(y, SCR_Z + sz * (oh / 2 - FW / 2)) for sz in (1, -1)]
    for z in (-0.3, 0.0, 0.3):
        spots += [(sy * (ow / 2 - FW / 2), SCR_Z + z * SCR_H) for sy in (-1, 1)]
    for k, (y, z) in enumerate(spots):
        if k == 11:
            b.cyl((fx + 0.1, y, z), 1.0, 0.3, "X", "M_Black", seg=8, jitter=0.0)
        else:
            bolt(b, (fx + 0.5, y, z), "X", r=1.4, L=1.8)
        if k in (1, 5, 8, 14, 19, 21, 24):
            top = z - 1.8
            room = 9.0 if z < SCR_Z + SCR_H / 2 else min(7.0, top - (SCR_Z + SCR_H / 2) - 0.5)
            if room > 2.5:
                streak(b, (fx, y + rnd.uniform(-0.5, 0.5), top), min(room, rnd.uniform(4.5, 8.5)), width=rnd.uniform(1.0, 1.8))

    # duct tape across cracked top-left bezel corner
    cy, cz = SCR_W / 2 + 3.5, SCR_Z + SCR_H / 2 + 3.0
    b.box((fx + 0.5, cy, cz), (0.35, 22.0, 5.5), "M_Tape", rot=(0, 0, -40))
    b.box((fx + 0.7, cy - 1.5, cz - 1.2), (0.35, 18.0, 5.0), "M_Tape", rot=(0, 0, 34))

    # structural steel diagonal struts bracing the lower corners of the screen shroud to the console desk
    for sy in (-1, 1):
        sy_pos = sy * (ow / 2 - 4.0)
        b.hull([(UPP_D + 2.0, sy_pos + dy, z) for dy in (-2.0, 2.0) for z in (BASE_H, BASE_H + 18.0)] +
               [(DESK_D - 5.0, sy_pos + dy, BASE_H - 6.0) for dy in (-2.0, 2.0)], "M_Iron")

    # ---- Left Mechanical Instrument Wing (Y = +140 .. +170)
    lwy = SCR_W / 2 + FW + WING_W / 2   # +155 cm
    # recessed steel instrument bay frame
    b.chamfer_box((UPP_D + 1.0, lwy, SCR_Z), (2.4, WING_W - 4.0, UPP_H - 16.0), "M_Iron", bev=0.5)
    # top: two stacked analog pressure/volt gauges
    analog_gauge(b, UPP_D + 1.4, lwy, 222.0, r=8.2, needle_deg=-25.0)
    analog_gauge(b, UPP_D + 1.4, lwy, 198.0, r=8.2, needle_deg=48.0)
    # middle: vertical stack of horizontal heatsink cooling fins protruding out
    for i in range(9):
        b.box((UPP_D + 4.0, lwy, 142.0 + i * 4.5), (6.5, WING_W - 8.0, 1.2), "M_Iron")
    # bottom: 3 caged industrial indicator beacons
    for z in (128.0, 117.0, 106.0):
        caged_beacon(b, UPP_D + 1.8, lwy - 4.0, z, r=2.6)
    # thick armored vertical steel conduit pipe along the outer left side (+Y) from top hood down to base
    px_l = UPP_D - 10.0
    py_l = CAB_W / 2 + 3.5
    b.cyl((px_l, py_l, 152.0), 3.0, 210.0, "Z", "M_Iron", seg=12, jitter=0.0)
    for z in (65, 115, 165, 215):
        b.chamfer_box((px_l, py_l - 1.8, z), (8.0, 7.5, 4.0), "M_Iron", bev=0.4)
        b.cyl((px_l, py_l, z + 18.0), 3.8, 3.0, "Z", "M_Iron", seg=10, jitter=0.0)  # pipe union coupling
    # flexible ribbed rubber hose curving from left pipe into the lower cooling bay
    hose_l = [(px_l, py_l, 48.0), (px_l + 4.0, py_l + 2.0, 32.0), (px_l + 10.0, py_l - 2.0, 22.0), (BASE_D - 6.0, CAB_W / 2 - 4.0, 22.0)]
    b.tube(hose_l, [2.2] * len(hose_l), "M_Rubber", seg=10)

    # ---- Right Mechanical Instrument Wing (Y = -170 .. -140)
    rwy = -(SCR_W / 2 + FW + WING_W / 2)   # -155 cm
    b.chamfer_box((UPP_D + 1.0, rwy, SCR_Z), (2.4, WING_W - 4.0, UPP_H - 16.0), "M_Iron", bev=0.5)
    # top: vertical circuit-breaker / fuse rack inside recessed dark box
    b.box((UPP_D + 2.2, rwy, 208.0), (0.8, 20.0, 44.0), "M_Black")
    for i in range(6):
        bz = 191.0 + i * 6.8
        b.chamfer_box((UPP_D + 3.2, rwy + 4.0, bz), (2.4, 6.0, 3.2), "M_Iron", bev=0.2)
        b.box((UPP_D + 4.6, rwy + 4.0, bz), (2.2, 2.0, 1.4), "M_Hazard", rot=(20 if i % 2 else -20, 0, 0))
        b.cyl((UPP_D + 3.2, rwy - 5.0, bz), 1.2, 2.6, "X", "M_Gauge", seg=8, jitter=0.0)
    # middle: BIG heavy industrial main power disconnect lever handle (classic bunker machine silhouette!)
    b.chamfer_box((UPP_D + 3.2, rwy, 158.0), (5.0, 18.0, 24.0), "M_Iron", bev=0.6)
    b.box((UPP_D + 6.0, rwy, 162.0), (1.4, 12.0, 12.0), "M_Hazard")
    # crank arm + crossbar handle sticking forward & down
    b.box((UPP_D + 8.5, rwy - 5.5, 162.0), (7.0, 1.8, 2.2), "M_Iron", rot=(-30, 0, 0))
    b.box((UPP_D + 8.5, rwy + 5.5, 162.0), (7.0, 1.8, 2.2), "M_Iron", rot=(-30, 0, 0))
    b.cyl((UPP_D + 12.2, rwy, 164.5), 1.7, 15.0, "Y", "M_Rubber", seg=10, jitter=0.0)
    # bottom: riveted metal spec & serial plates + hazard warning tag
    b.chamfer_box((UPP_D + 2.4, rwy, 124.0), (0.8, 20.0, 16.0), "M_Gauge", bev=0.2)
    for dy in (-8.2, 8.2):
        for dz in (-6.2, 6.2):
            bolt(b, (UPP_D + 2.9, rwy + dy, 124.0 + dz), "X", r=0.55, L=0.6)
    hazard_strip(b, UPP_D + 2.4, rwy, 108.0, 22.0, 4.5, pitch=7.0)
    # twin heavy armored pipes running down the outer right flank (-Y)
    py_r = -(CAB_W / 2 + 3.2)
    for px_off, rad in ((-8.0, 2.8), (-18.0, 2.2)):
        b.cyl((UPP_D + px_off, py_r, 152.0), rad, 212.0, "Z", "M_Iron", seg=12, jitter=0.0)
    for z in (65, 125, 185, 230):
        b.chamfer_box((UPP_D - 13.0, py_r + 1.5, z), (18.0, 7.0, 3.8), "M_Iron", bev=0.4)

    # ================================================================ 4. TOP ARMORED HOOD / LIGHT & EXHAUST CANOPY (Z = 248 .. 270)
    vz = VAL_Z0 + VAL_H / 2
    b.chamfer_box((VAL_D / 2, 0.0, vz), (VAL_D, VAL_W, VAL_H), "M_Paint", bev=1.5)
    # heavy lower steel drip lip & angled side cheek gussets
    b.chamfer_box((VAL_D - 2.0, 0.0, VAL_Z0 + 1.5), (4.0, VAL_W - 2.0, 3.0), "M_Iron", bev=0.5)
    for sy in (-1, 1):
        yy = sy * (VAL_W / 2 - 3.0)
        b.hull([(UPP_D, yy + dy, z) for dy in (-1.5, 1.5) for z in (VAL_Z0 - 14.0, VAL_Z0)] +
               [(VAL_D - 1.0, yy + dy, VAL_Z0) for dy in (-1.5, 1.5)], "M_Iron")
    # bold riveted OPERATIONS STATUS stencil nameplate
    pz = vz + 0.5
    b.chamfer_box((VAL_D + 0.5, 0.0, pz), (1.0, 124.0, 13.5), "M_Gauge", bev=0.35)
    for sy in (-1, 1):
        for sz in (-1, 1):
            bolt(b, (VAL_D + 1.1, sy * 59.0, pz + sz * 4.8), "X", r=0.85, L=0.85)
    text_mesh(b, PLATE_TEXT, (VAL_D + 1.05, 0.0, pz), 6.4, 0.45, "M_Black")
    # hazard bands flanking the nameplate
    for sy in (-1, 1):
        hazard_strip(b, VAL_D + 0.4, sy * 116.0, pz - 3.0, 72.0, 5.2, pitch=10.0)
    # twin exhaust vent grilles on front corners of hood
    for sy in (-1, 1):
        ey = sy * (VAL_W / 2 - 18.0)
        b.box((VAL_D + 0.2, ey, pz + 3.0), (0.8, 22.0, 7.0), "M_Black")
        for i in range(3):
            b.box((VAL_D + 0.7, ey, pz + 1.0 + i * 2.1), (0.8, 20.0, 0.8), "M_Iron")
    # recessed fluorescent strip light under canopy with protective metal wire ribs
    b.chamfer_box((VAL_D - 10.0, 0.0, VAL_Z0 - 1.0), (7.0, SCR_W - 8.0, 3.0), "M_Iron", bev=0.5, rot=(18, 0, 0))
    b.box((VAL_D - 9.6, 0.0, VAL_Z0 - 2.5), (4.0, SCR_W - 16.0, 0.8), "M_Lamp", rot=(18, 0, 0))
    for i in range(9):
        ry_rib = -(SCR_W - 24.0) / 2 + i * (SCR_W - 24.0) / 8
        b.box((VAL_D - 9.6, ry_rib, VAL_Z0 - 2.8), (5.5, 1.0, 1.2), "M_Iron", rot=(18, 0, 0))
    # rust streaks on hood fascia & bolted repair plate on top
    for y in (VAL_W / 2 - 6.0, -VAL_W / 2 + 8.0, 72.0):
        streak(b, (VAL_D, y, vz - 2.0), rnd.uniform(5.0, 8.5), width=2.8)
    # top steel junction manifold + twin thick conduits entering the 280 cm ceiling
    for jy in (-92.0, 92.0):
        b.chamfer_box((16.0, jy, VAL_Z0 + VAL_H + 5.0), (18.0, 22.0, 10.0), "M_Iron", bev=1.0)
        for dy in (-7.5, 7.5):
            bolt(b, (25.4, jy + dy, VAL_Z0 + VAL_H + 5.0), "X", r=0.9, L=0.9)
        for dy_c in (-4.5, 4.5):
            b.cyl((16.0, jy + dy_c, VAL_Z0 + VAL_H + 16.0), 2.8, 16.0, "Z", "M_Iron", seg=10, jitter=0.0)
            b.cyl((16.0, jy + dy_c, VAL_Z0 + VAL_H + 11.0), 3.7, 2.4, "Z", "M_Iron", seg=10, jitter=0.0)

    o = b.finish(smooth=35)
    # simple convex collision boxes matching the floor pedestal, upper cabinet, and canopy
    ucx("SM_QuotaBoard", 0, (DESK_D / 2, 0.0, BASE_H / 2), (DESK_D, CAB_W + 4.0, BASE_H))
    ucx("SM_QuotaBoard", 1, ((UPP_D + BEZ_D) / 2, 0.0, SCR_Z), (UPP_D + BEZ_D, CAB_W + 8.0, UPP_H))
    ucx("SM_QuotaBoard", 2, (VAL_D / 2, 0.0, vz), (VAL_D, VAL_W, VAL_H))
    return o


def build_all():
    for m in MATS:
        ensure_material(m)
    return [build_board()]
