"""Sell hopper (SM_Prop_SellHopper): a floor-standing steel funnel where players will drop valuables to sell them.
Decoration only for now; the selling itself is ASellMachineActor's job.

A square galvanised hopper with a rolled rim and an open lid hinged on the back edge, standing on four angle-iron legs with braces. Its outlet narrows into
a short square throat with a dark mouth, then a rusty pipe runs straight down into a flanged hole in the floor
(the goods drop away underground). A yellow plate is riveted to the front face for a sign.

Material slots (mapped in UE):
    M_Galv    hopper sheet and throat   -> MI_Lib_Galv
    M_Iron    legs, braces, rim         -> MI_Lib_Iron
    M_Rust    pipe, flanges, bolts      -> MI_Lib_Rust
    M_Hazard  sign plate                -> MI_Exit_PaintYellow
    M_Black   dark mouth of the throat  -> MI_Lib_Rubber

Run headless:
    blender -b --python run_mod.py -- Props/build_hopper.py out.blend export
All sizes are UE cm. Pivot is the bottom centre, the sign faces -Y.
"""
import math
import random

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Props"
TOP, TOP_Z = 55.0, 120.0     # half width and height of the rim
NECK, NECK_Z = 15.0, 65.0    # half width and height of the outlet
THROAT_Z = 45.0              # bottom of the square throat
SHEET = 1.5                  # sheet thickness
LEG = 57.0                   # leg position (half spacing)
PIPE_R = 11.0
LID_LEAN = 18.0              # how far the open lid leans back past upright, degrees


def _turn(p, k):
    """Rotates (x, y, z) by k quarter turns around Z"""
    x, y, z = p
    for _ in range(k % 4):
        x, y = -y, x
    return (x, y, z)


def _wall_pt(t, u):
    """Point on the +Y hopper wall: t = 0 at the outlet, 1 at the rim; u = -1..1 across"""
    h = NECK + (TOP - NECK) * t
    return (u * h, h, NECK_Z + (TOP_Z - NECK_Z) * t)


def _normal():
    """Outward normal of the +Y wall"""
    dy, dz = TOP - NECK, TOP_Z - NECK_Z
    l = math.hypot(dy, dz)
    return (0.0, dz / l, -dy / l)


def _offset(p, n, d):
    return (p[0] + n[0] * d, p[1] + n[1] * d, p[2] + n[2] * d)


def build_hopper(name="SM_Prop_SellHopper", seed=7):
    rnd = random.Random(seed)
    random.seed(seed)
    b = Builder(name, ["M_Galv", "M_Iron", "M_Rust", "M_Hazard", "M_Black"])
    n = _normal()

    # hopper: four thin trapezoid sheets
    for k in range(4):
        q = [_wall_pt(0, -1), _wall_pt(0, 1), _wall_pt(1, 1), _wall_pt(1, -1)]
        pts = q + [_offset(p, n, SHEET) for p in q]
        b.hull([_turn(p, k) for p in pts], "M_Galv")
        # rolled rim and a stiffening band half way down
        b.chamfer_box(_turn((0, TOP + 1.5, TOP_Z + 1), k), (TOP * 2 + 6, 4, 4), "M_Iron", bev=0.8, rot=(0, 90 * k, 0))
        mid = _offset(_wall_pt(0.55, 0), n, SHEET + 0.6)
        b.chamfer_box(_turn(mid, k), (2 * (NECK + (TOP - NECK) * 0.55) + 2, 1.5, 3), "M_Iron", bev=0.4,
                      rot=(0, 90 * k, 0))

    # square throat under the outlet, dark mouth inside
    for k in range(4):
        b.box(_turn((0, NECK + SHEET / 2, (NECK_Z + THROAT_Z) / 2), k), (NECK * 2 + SHEET * 2, SHEET, NECK_Z - THROAT_Z),
              "M_Galv", rot=(0, 90 * k, 0))
    b.box((0, 0, NECK_Z - 4), (NECK * 2, NECK * 2, 0.6), "M_Black")

    # legs (angle iron), feet, braces
    for k in range(4):
        x, y, _ = _turn((LEG, LEG, 0), k)
        sx, sy = (1 if x > 0 else -1), (1 if y > 0 else -1)
        b.box((x, y - sy * 1.5, TOP_Z / 2), (5, 0.8, TOP_Z), "M_Iron")
        b.box((x - sx * 1.5, y, TOP_Z / 2), (0.8, 5, TOP_Z), "M_Iron")
        b.chamfer_box((x, y, 0.5), (12, 12, 1), "M_Iron", bev=0.3)
        for dx, dy in ((4, 4), (-4, -4), (4, -4), (-4, 4)):
            b.cyl((x + dx, y + dy, 1.2), 0.9, 1.0, "Z", "M_Rust", seg=6, jitter=0.0)
        # bars from each leg to the throat corner
        b.tube([(x, y, NECK_Z - 4), (sx * (NECK + 1), sy * (NECK + 1), NECK_Z - 4)], [1.4, 1.4], "M_Iron", seg=6)
    for k in range(4):   # low rail and the frame under the rim
        b.chamfer_box(_turn((0, LEG, 25), k), (LEG * 2, 3, 5), "M_Iron", bev=0.4, rot=(0, 90 * k, 0))
        b.chamfer_box(_turn((0, LEG, TOP_Z - 3), k), (LEG * 2, 3, 4), "M_Iron", bev=0.4, rot=(0, 90 * k, 0))

    # pipe straight down into the floor, flanged at both ends
    b.cyl((0, 0, THROAT_Z / 2), PIPE_R, THROAT_Z - 2, "Z", "M_Rust", seg=16, jitter=0.0)
    for z, r in ((THROAT_Z - 2, 19.0), (0.0, 23.0)):
        b.lathe([(PIPE_R - 0.5, z), (r, z), (r, z + 2.2), (PIPE_R - 0.5, z + 2.2)], "M_Rust", seg=20, closed=True)
        for i in range(6):
            a = math.radians(30 + 60 * i)
            rb = (r + PIPE_R) / 2 + 1
            b.cyl((rb * math.cos(a), rb * math.sin(a), z + 2.9), 1.3, 1.4, "Z", "M_Rust", seg=6, jitter=0.0)
    b.box((0, 0, THROAT_Z - 0.5), (NECK * 2 + 4, NECK * 2 + 4, 3), "M_Iron")   # plate joining throat and pipe flange

    # sign plate riveted to the front (-Y) face
    q = [_wall_pt(0.38, -0.55), _wall_pt(0.38, 0.55), _wall_pt(0.78, 0.55), _wall_pt(0.78, -0.55)]
    q = [(p[0], p[1], p[2]) for p in q]
    pts = [_offset(p, n, SHEET + 0.2) for p in q] + [_offset(p, n, SHEET + 0.9) for p in q]
    b.hull([_turn(p, 2) for p in pts], "M_Hazard")
    for t, u in ((0.42, -0.5), (0.42, 0.5), (0.74, -0.5), (0.74, 0.5)):
        p = _offset(_wall_pt(t, u), n, SHEET + 1.0)
        b.cyl(_turn(p, 2), 0.8, 0.8, "Z", "M_Rust", seg=6, jitter=0.0, rot=(math.degrees(math.atan2(TOP - NECK, TOP_Z - NECK_Z)), 180, 0))

    # lid hinged on the back (+Y) rim, swung open past upright
    lean = math.radians(LID_LEAN)
    up = (0.0, math.sin(lean), math.cos(lean))
    hz, hy = TOP_Z + 3, TOP + 2
    corners = [(-TOP - 2, hy, hz), (TOP + 2, hy, hz)]
    far = [(x, y + up[1] * (TOP * 2), z + up[2] * (TOP * 2)) for x, y, z in corners]
    sheet = corners + far[::-1]
    b.hull(sheet + [(x, y + up[2] * 1.2, z - up[1] * 1.2) for x, y, z in sheet], "M_Galv")
    for x in (-TOP - 2, TOP + 2):   # folded edges along the sides of the lid
        b.hull([(x, hy, hz), (x, far[0][1], far[0][2]), (x - math.copysign(0.1, x), hy + 3, hz),
                (x - math.copysign(0.1, x), far[0][1] + up[2] * 3, far[0][2] - up[1] * 3)] +
               [(x - math.copysign(2.5, x), hy, hz), (x - math.copysign(2.5, x), far[0][1], far[0][2])], "M_Iron")
    for x in (-35, 35):   # hinges
        b.cyl((x, hy, hz), 1.8, 14, "X", "M_Rust", seg=8, jitter=0.0)
    hp = (0, hy + up[1] * (TOP * 2 - 8) - up[2] * 1.2, hz + up[2] * (TOP * 2 - 8) + up[1] * 1.2)   # handle on the inside
    b.tube([(-14, hp[1], hp[2]), (-14, hp[1] - up[2] * 5, hp[2] + up[1] * 5), (14, hp[1] - up[2] * 5, hp[2] + up[1] * 5),
            (14, hp[1], hp[2])], [1.0] * 4, "M_Iron", seg=6)

    o = b.finish(smooth=35)
    ucx(name, 0, (0, 0, TOP_Z / 2 + 1), (LEG * 2 + 6, LEG * 2 + 6, TOP_Z + 2))
    ucx(name, 1, (0, hy + up[1] * TOP, hz + up[2] * TOP), (TOP * 2 + 6, 3 + up[1] * TOP * 2, up[2] * TOP * 2))   # open lid
    return o


def build_all():
    for o in [o for o in bpy.data.objects if o.name.startswith(("SM_Prop_SellHopper", "UCX_SM_Prop_SellHopper"))]:
        bpy.data.objects.remove(o, do_unlink=True)
    made = [build_hopper()]
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_set(True)
    return made
