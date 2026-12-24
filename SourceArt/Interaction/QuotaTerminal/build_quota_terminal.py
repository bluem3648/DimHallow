"""Quota terminal (AQuotaMonitor): the shelter's quota screen, a beaten-up sloped control console on the workbench.

Replaces SM_MapMonitor in the shelter (the lobby keeps the old CRT). Concept C of the 12-19 monitor drafts, made
rougher: dented and patched olive sheet steel, a crooked rain hood, angle iron bolted over the corners, a switch deck
with a missing toggle and a dead lamp, taped cables hanging out the back.

The glass is 1.5x the old one: 86 x 64.5 cm, tilted back 10 degrees. The quota widget (UQuotaScreenWidget) is drawn
over it in UE, so the glass itself is only a dark slot (M_Screen).

Mesh (UE cm): SM_QuotaTerminal, pivot at the floor centre of the base, the screen faces +X (yaw 0 in AQuotaMonitor).
Footprint 136 (Y) x about 125 (X) cm, about 111 cm high. Sits on the 160 x 102 cm shelter workbench.

Material slots (mapped in UE):
    M_Paint   olive sheet steel     -> MI_Gen_PaintOlive
    M_Iron    bare/black steel      -> MI_Lib_Iron
    M_Rust    rusted patches, skids -> MI_Lib_Rust
    M_Rubber  cables, bumpers       -> MI_Lib_Rubber
    M_Hazard  warning stripe        -> MI_Exit_PaintYellow
    M_Black   dark insides, stripes -> MI_Lib_Rubber
    M_Gauge   gauge faces, labels   -> MI_Lib_PaintCream
    M_Tape    duct tape             -> MI_Lib_Canvas
    M_Lamp    indicator lamps       -> MI_Exit_LampOff
    M_Screen  glass under the widget -> a near black glossy material

Run headless:
    blender -b --python SourceArt/Interaction/QuotaTerminal/run_quota_terminal.py
"""
import math
import random
from mathutils import Vector, Matrix

# ---------------------------------------------------------------- layout (shared with AQuotaMonitor)
W = 136.0                       # width along Y
SKID_H = 4.0
BASE_X0, BASE_X1, BASE_Z1 = -28.0, 50.0, 16.0      # base cabinet, back to front, top
DECK_FRONT = (50.0, 21.0)       # (x, z) front top edge of the sloped switch deck
DECK_BACK = (14.0, 31.0)        # (x, z) back top edge, where the screen housing starts
TILT = 10.0                     # housing leans back by this much (UE pitch)
HOUSING_PIVOT = (14.0, 0.0, 31.0)     # front bottom edge of the housing, on top of the deck
HOUSING_D, HOUSING_H = 46.0, 84.0
SCR_W, SCR_H = 86.0, 64.5       # glass, 1.5x the shelter's old 57 x 43
SCR_Z = 42.0                    # glass centre above the housing pivot, in the housing's frame
SCR_X = 0.6                     # glass centre just in front of the housing face, recessed in the bezel

MATS = ["M_Paint", "M_Iron", "M_Rust", "M_Rubber", "M_Hazard", "M_Black", "M_Gauge", "M_Tape", "M_Lamp", "M_Screen"]


def _ry(deg):
    """UE pitch as a matrix (same convention as Builder rot)"""
    return Matrix.Rotation(math.radians(-deg), 4, "Y")


HR = _ry(TILT)


def H(x, y, z):
    """Point in the housing's frame (origin at its front bottom edge, front face at x=0) -> mesh space"""
    p = HR @ Vector((x, y, z))
    return (HOUSING_PIVOT[0] + p.x, HOUSING_PIVOT[1] + p.y, HOUSING_PIVOT[2] + p.z)


SLOPE = math.degrees(math.atan2(DECK_BACK[1] - DECK_FRONT[1], DECK_FRONT[0] - DECK_BACK[0]))
DR = _ry(-SLOPE)


def D(u, y, w):
    """Point on the switch deck: u up the slope from the front edge, w out of the deck -> mesh space"""
    p = DR @ Vector((-u, y, w))
    return (DECK_FRONT[0] + p.x, p.y, DECK_FRONT[1] + p.z)


def glass_centre():
    """Middle of the glass face and its normal, in mesh space (UE cm)"""
    c = Vector(H(SCR_X + 0.6, 0.0, SCR_Z))
    n = HR @ Vector((1, 0, 0))
    return c, n


def bolt(b, c, axis, rot=None, r=1.1, L=1.4, mat="M_Iron"):
    b.cyl(c, r, L, axis, mat, seg=6, rot=rot, jitter=0.0)


def hazard(b, x0, x1, y, z, h, rnd):
    """Yellow/black warning band along Y on a face that looks +X"""
    b.box((x0, y, z), (0.8, x1, h), "M_Hazard")
    n = int(x1 / 9)
    for i in range(n):
        y0 = -x1 / 2 + 3 + i * 9
        b.hull([(x, y0 + dy + (0 if dz < 0 else h * 0.8), z + dz) for x in (x0 + 0.1, x0 + 0.7) for dy in (0, 3.2)
                for dz in (-h / 2, h / 2)], "M_Black")


def streak(b, top, length, width=1.6, mat="M_Rust", rot=None):
    """Rust run-off below a bolt or seam, on a face that looks +X: a thin strip hanging down from top"""
    t = Vector(top)
    if rot is None:
        b.box((t.x + 0.25, t.y, t.z - length / 2), (0.3, width, length), mat)
    else:
        d = _ry(rot[0]) @ Vector((0.25, 0, -length / 2))
        b.box((t.x + d.x, t.y, t.z + d.z), (0.3, width, length), mat, rot=rot)


def build_terminal():
    rnd = random.Random(7)
    random.seed(7)
    b = Builder("SM_QuotaTerminal", MATS)

    # ================================================================ skids and base cabinet
    for y in (-50.0, 50.0):                                   # two rusty channel skids
        b.box(((BASE_X0 + BASE_X1) / 2, y, SKID_H / 2), (BASE_X1 - BASE_X0 + 6, 9.0, SKID_H), "M_Rust")
        for x in (BASE_X0 + 6, BASE_X1 - 6):
            bolt(b, (x, y, SKID_H + 0.6), "Z", r=1.4)
    bx, bw = (BASE_X0 + BASE_X1) / 2, BASE_X1 - BASE_X0
    b.chamfer_box((bx, 0, (SKID_H + BASE_Z1) / 2), (bw, W, BASE_Z1 - SKID_H), "M_Paint", bev=1.5)
    # sloped deck wedge on top of the base
    fx, fz = DECK_FRONT
    kx, kz = DECK_BACK
    pts = []
    for y in (-W / 2, W / 2):
        pts += [(fx, y, BASE_Z1), (fx, y, fz), (kx, y, kz), (kx, y, BASE_Z1), (BASE_X0, y, BASE_Z1), (BASE_X0, y, kz)]
    b.hull(pts, "M_Paint")
    # kick plate along the front: dented, bolted on, warning stripe across it
    b.chamfer_box((BASE_X1 + 0.8, 0, 10.0), (1.6, W - 8, 9.0), "M_Paint", bev=0.4, rot=(0, 0, 0.6))
    hazard(b, BASE_X1 + 1.8, W - 16, 0, 10.0, 4.5, rnd)
    for y in (-60, -20, 20, 60):
        bolt(b, (BASE_X1 + 1.9, y, 13.4), "X")
    # rubber corner bumpers
    for y in (-W / 2, W / 2):
        b.chamfer_box((BASE_X1 - 2, y, 10), (8, 4, 11), "M_Rubber", bev=1.0)
    # rust bloom and a welded patch low on the sides
    for y in (-W / 2 - 0.3, W / 2 + 0.3):
        b.chamfer_box((BASE_X1 - 14, y, 9), (22, 0.8, 7), "M_Rust", bev=0.3, rot=(0, 0, 0))
        b.chamfer_box((BASE_X0 + 22, y * 1.002, 11), (26, 1.2, 8), "M_Paint", bev=0.4, rot=(0, 0, rnd.uniform(-4, 4)))
        for dx in (-11, 11):
            for dz in (-3.5, 3.5):
                bolt(b, (BASE_X0 + 22 + dx, y * 1.012, 11 + dz * 0.8), "Y", r=0.8, L=1.0)

    # ================================================================ switch deck
    du = math.hypot(fx - kx, kz - fz)
    dc = D(du / 2, 0, 0.6)
    b.chamfer_box(dc, (du - 2, W - 6, 1.6), "M_Iron", bev=0.4, rot=(-SLOPE, 0, 0))     # deck plate
    for y in (-W / 2 + 6, W / 2 - 6):                                                  # deck plate screws
        for u in (3.0, du - 3.0):
            bolt(b, D(u, y, 1.6), "Z", rot=(-SLOPE, 0, 0), r=0.9, L=1.0)
    # grab rail across the front edge
    rail = [D(-3.0, y, 7.0) for y in (-W / 2 + 4, W / 2 - 4)]
    for p in rail:
        b.cyl((p[0], p[1], (p[2] + fz) / 2 - 1), 1.4, p[2] - fz + 4, "Z", "M_Iron", seg=8, jitter=0.0)
    b.cyl((rail[0][0], 0, rail[0][2]), 1.6, W - 8, "Y", "M_Iron", seg=10, jitter=0.0)
    # row of guarded toggle switches; the sixth is snapped off, the third bent over
    for i in range(8):
        y = -38 + i * 11
        b.chamfer_box(D(9, y, 2.4), (5, 5, 1.8), "M_Black", bev=0.4, rot=(-SLOPE, 0, 0))
        for gy in (-3.2, 3.2):                                                        # guard ears
            b.box(D(9, y + gy, 3.9), (3.6, 0.7, 3.2), "M_Iron", rot=(-SLOPE, 0, 0))
        if i == 5:
            b.cyl(D(9, y, 3.6), 0.7, 1.2, "Z", "M_Iron", seg=6, rot=(-SLOPE, 0, 0), jitter=0.0)
            continue
        lean = 25 if i != 2 else 70
        b.cyl(D(9 + 1.2, y + (1.4 if i == 2 else 0), 6.0), 0.75, 6.5, "Z", "M_Iron", seg=8, rot=(-SLOPE + lean, 0, 0 if i != 2 else 20), jitter=0.0)
        b.chamfer_box(D(4.0, y, 1.8), (2.6, 7, 0.4), "M_Gauge", bev=0.1, rot=(-SLOPE, 0, 0))   # label strip
    # two round gauges on the left, a big selector on the right
    for y in (-57.0, -44.5):
        b.cyl(D(21, y, 2.6), 5.4, 3.2, "Z", "M_Iron", seg=16, rot=(-SLOPE, 0, 0), jitter=0.0)
        b.cyl(D(21, y, 4.3), 4.5, 0.4, "Z", "M_Gauge", seg=16, rot=(-SLOPE, 0, 0), jitter=0.0)
        b.box(D(21 + 1.2, y + 1.0, 4.7), (3.8, 0.5, 0.3), "M_Black", rot=(-SLOPE, 0, 35 if y < -50 else -60))
    b.cyl(D(18, 52, 3.0), 7.5, 3.4, "Z", "M_Iron", seg=20, rot=(-SLOPE, 0, 0), jitter=0.0)
    b.cyl(D(18, 52, 6.8), 4.6, 4.4, "Z", "M_Black", seg=10, rot=(-SLOPE, 0, 0), jitter=0.0)
    b.box(D(18 + 3.5, 52, 7.4), (6, 1.4, 2.2), "M_Black", rot=(-SLOPE, 0, 20))
    # three lamps and two chunky push buttons
    for k, y in enumerate((-12.0, 0.0, 12.0)):                                          # the middle one is dead
        b.cyl(D(22, y, 2.8), 3.0, 3.0, "Z", "M_Iron", seg=12, rot=(-SLOPE, 0, 0), jitter=0.0)
        b.cyl(D(22, y, 4.8), 2.2, 2.0, "Z", "M_Lamp" if k != 1 else "M_Black", seg=12, rot=(-SLOPE, 0, 0), jitter=0.0)
    for y in (26.0, 36.0):
        b.chamfer_box(D(22, y, 3.2), (7, 7, 3.6), "M_Black", bev=0.6, rot=(-SLOPE, 0, 0))
        b.chamfer_box(D(22, y, 5.6), (5.2, 5.2, 2.2), "M_Hazard" if y < 30 else "M_Iron", bev=0.8, rot=(-SLOPE, 0, 0))
    # duct tape over a broken corner of the deck plate
    b.box(D(29, -60, 1.55), (16, 5, 0.25), "M_Tape", rot=(-SLOPE, 0, 38))

    # ================================================================ screen housing (leans back by TILT)
    R = (TILT, 0, 0)
    hd, hh = HOUSING_D, HOUSING_H
    b.chamfer_box(H(-hd / 2, 0, hh / 2), (hd, W, hh), "M_Paint", bev=3.0, rot=R)
    # tapered tube bulge at the back
    pts = []
    for sy in (-1, 1):
        for sz in (-1, 1):
            pts += [(-hd, sy * 52, hh / 2 + sz * 34), (-hd - 22, sy * 32, hh / 2 + sz * 22)]
    b.hull([tuple(Vector(H(*p)) - Vector((0, 0, 0))) for p in pts], "M_Paint")
    b.chamfer_box(H(-hd - 23, 0, hh / 2), (2, 40, 28), "M_Iron", bev=0.5, rot=R)       # back plate
    for sy in (-1, 1):
        for sz in (-1, 1):
            bolt(b, H(-hd - 24.2, sy * 16, hh / 2 + sz * 11), "X", rot=R)
    # thick bezel frame around the glass
    fw = 10.0
    ow, oh = SCR_W + 2 * fw, SCR_H + 2 * fw
    for sz in (-1, 1):
        b.chamfer_box(H(1.5, 0, SCR_Z + sz * (SCR_H / 2 + fw / 2)), (5, ow, fw), "M_Iron", bev=1.0, rot=R)
    for sy in (-1, 1):
        b.chamfer_box(H(1.5, sy * (SCR_W / 2 + fw / 2), SCR_Z), (5, fw, SCR_H), "M_Iron", bev=1.0, rot=R)
    b.box(H(SCR_X, 0, SCR_Z), (1.2, SCR_W, SCR_H), "M_Screen", rot=R)                 # the glass the widget sits on
    # bezel bolts, one gone (just its hole)
    spots = []
    for t in (-0.5, -0.17, 0.17, 0.5):
        spots += [(t * (ow - fw), SCR_Z + sz * (oh / 2 - fw / 2)) for sz in (-1, 1)]
    for sz in (-0.33, 0.33):
        spots += [(sy * (ow / 2 - fw / 2), SCR_Z + sz * SCR_H) for sy in (-1, 1)]
    for k, (y, z) in enumerate(spots):
        if k == 5:
            b.cyl(H(4.05, y, z), 0.9, 0.2, "X", "M_Black", seg=8, rot=R, jitter=0.0)
        else:
            bolt(b, H(4.4, y, z), "X", rot=R, r=1.3, L=1.6)
    # rust run-off under the bezel bolts and down the frame
    for k, (y, z) in enumerate(spots):
        if k in (0, 3, 6, 9, 10):
            streak(b, H(4.0, y + rnd.uniform(-0.6, 0.6), z - 1.6), rnd.uniform(5, 9), width=rnd.uniform(0.9, 1.6), rot=R)
    for y in (-30, 6, 38):
        streak(b, H(4.0, y, SCR_Z + SCR_H / 2 + fw - 0.5), rnd.uniform(4, 7), width=rnd.uniform(2, 4), rot=R)
    # cracked bezel corner held with tape
    b.box(H(4.3, -SCR_W / 2 - 3, SCR_Z + SCR_H / 2 + 2), (0.3, 18, 5), "M_Tape", rot=(TILT, 0, -40))
    b.box(H(4.5, -SCR_W / 2 - 2, SCR_Z + SCR_H / 2 + 1), (0.3, 15, 4.5), "M_Tape", rot=(TILT, 0, 35))
    # label plate under the glass and two control knobs
    b.chamfer_box(H(4.3, 0, 4.6), (0.8, 34, 6), "M_Gauge", bev=0.3, rot=R)
    for y in (-28, -22, 22, 28):
        b.box(H(4.8, y * 0.4, 4.6), (0.4, 0.8, 3), "M_Black", rot=R)
    for y in (-57, 57):
        b.cyl(H(2.0, y, 7.0), 3.4, 4.0, "X", "M_Black", seg=10, rot=R, jitter=0.0)
    # angle iron bolted down both front corners
    for sy in (-1, 1):
        yy = sy * (W / 2 + 0.2)
        b.box(H(0.8, yy - sy * 3.0, hh / 2), (1.6, 7.0, hh + 2), "M_Iron", rot=R)
        b.box(H(-3.0, yy + sy * 0.8, hh / 2), (7.0, 1.6, hh + 2), "M_Iron", rot=R)
        for z in (8, hh / 2, hh - 8):
            bolt(b, H(1.8, yy - sy * 3.0, z), "X", rot=R)
            bolt(b, H(-3.0, yy + sy * 1.8, z), "Y", rot=R)
    # rain hood, bent and sitting crooked
    hood = (TILT, 0, 1.6)
    b.chamfer_box(H(5, 0, hh + 2.0), (34, W + 10, 3.0), "M_Paint", bev=0.8, rot=hood)
    b.chamfer_box(H(21.5, 0, hh - 1.2), (2.0, W + 10, 6.0), "M_Paint", bev=0.5, rot=hood)    # front lip
    for sy in (-1, 1):
        zs = 0.9 if sy < 0 else -0.9                                                     # the bend
        b.hull([H(x, sy * (W / 2 + 4), z + zs * (x + 12) / 34) for x in (-12, 22) for z in (hh + 0.5, hh - 30)]
               + [H(x, sy * (W / 2 + 5.4), z + zs * (x + 12) / 34) for x in (-12, 22) for z in (hh + 0.5, hh - 30)], "M_Paint")
    for i in range(8):                                                                   # rivets along the hood
        bolt(b, H(-6 + i * 3.6, -W / 2 - 5.6, hh - 2), "Y", rot=R, r=0.8, L=0.8)
        bolt(b, H(-6 + i * 3.6, W / 2 + 5.6, hh - 2), "Y", rot=R, r=0.8, L=0.8)
    b.chamfer_box(H(10, 30, hh + 3.8), (14, 30, 0.8), "M_Rust", bev=0.2, rot=hood)       # rusted through, patched
    for dy in (-13, 13):
        for dx in (-5, 5):
            bolt(b, H(10 + dx, 30 + dy, hh + 4.3), "Z", rot=hood, r=0.8, L=0.8)
    # louvred vents and carry handles on the sides
    for sy in (-1, 1):
        ys = sy * (W / 2 + 0.3)
        b.box(H(-26, ys, 52), (24, 0.8, 30), "M_Black", rot=R)
        for i in range(7):
            b.box(H(-26, ys + sy * 0.9, 40 + i * 4), (22, 1.6, 1.2), "M_Paint", rot=(TILT, 0, sy * 30))
        b.tube([H(-8, ys, 30), H(-8, ys + sy * 6, 33), H(-8, ys + sy * 6, 61), H(-8, ys, 64)], [1.6] * 4, "M_Iron", seg=8)
        for z in (30, 64):
            b.chamfer_box(H(-8, ys + sy * 0.6, z), (6, 1.6, 5), "M_Iron", bev=0.4, rot=R)
    # dented welded patch on the left side
    b.chamfer_box(H(-24, -W / 2 - 0.9, 20), (22, 1.2, 14), "M_Rust", bev=0.3, rot=(TILT, 0, 6))
    # cables out the back, one taped where it split
    back = [Vector(H(-hd - 10, y, 14)) for y in (-30, -18, 26)]
    for k, p0 in enumerate(back):
        sag = (-8, -4, -12)[k]
        pts = [tuple(p0), (p0.x - 8, p0.y + sag, p0.z - 6), (BASE_X0 - 6, p0.y + sag * 1.4, 4), (BASE_X0 - 12, p0.y + sag * 1.8, -4),
               (BASE_X0 - 14, p0.y + sag * 2, -40)]
        b.tube(pts, [1.3 if k != 1 else 1.0] * len(pts), "M_Rubber", seg=8)
        b.chamfer_box(tuple(p0 + Vector((2, 0, 0))), (5, 4.2, 4.2), "M_Iron", bev=0.6)   # gland
    b.cyl((BASE_X0 - 12.5, back[2].y - 21, -14.0), 2.0, 7, "Z", "M_Tape", seg=10, jitter=0.0)

    o = b.finish(smooth=35)
    ucx("SM_QuotaTerminal", 0, (bx, 0, (BASE_Z1 + 0.0) / 2), (bw, W, BASE_Z1))
    ucx("SM_QuotaTerminal", 1, (32, 0, 28), (36, W, 18))
    ucx("SM_QuotaTerminal", 2, H(-hd / 2 - 8, 0, hh / 2 + 2), (hd + 22, W + 10, hh + 6), rot=R)
    return o


def build_all():
    for m in MATS:
        ensure_material(m)
    return [build_terminal()]
