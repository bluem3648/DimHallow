"""Cast-iron wood stove for the cabin module (SM_Cabin_Stove).

Replaces the grey box + cylinder that stood in `Lv_Cabin_S01` (`Cabin_Interior.Stove` / `.Chimney`).
    legs       four splayed cast legs on pad feet
    ash drawer shallow drawer under the firebox, dished front with a bar pull
    firebox    cast shell with recessed panels on the sides and back, ash lip at the front
    door       hinged front door: raised bead frame, round mica window, two hinge knuckles,
               cam latch with a lever; spin draft below it
    top plate  overhanging plate with a raised rim and two cooking lids with lifter notches
    flue       stepped collar, rusted pipe up to the roof, a damper with a handle and two slip joints

The pivot is the floor under the flue axis, so the actor goes where the old chimney stood and the pipe
still lines up with the 16 cm hole in SM_Cabin_Roof. The door faces +X, so place the actor at yaw 90 to
turn it into the room.

Run inside Blender after loading mapgen_blender.py:
    exec(open(r"<repo>/SourceArt/MapGen/Tools/mapgen_blender.py", encoding="utf-8").read())
    exec(open(r"<repo>/SourceArt/MapGen/Cabin/build_stove.py", encoding="utf-8").read())
    build_stove()
    export_fbx("SM_Cabin_Stove", OUT)
All sizes are UE cm.
"""
import math
import random

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Cabin"

# ---- body ------------------------------------------------------------------------------------
W = 56.0            # width (Y)
D = 46.0            # depth (X)
CX = -2.0           # body centre X; the flue axis is the origin and sits a little behind centre
FX = CX + D / 2     # front face  (+21)
BX = CX - D / 2     # back face   (-25)
LEGH = 22.0         # leg height
ASH = 10.0          # ash drawer height
Z1 = LEGH + ASH     # firebox floor (32)
Z2 = 78.0           # firebox ceiling
TOPT = 6.0          # top plate thickness
TOPZ = Z2 + TOPT    # top of the plate (80)

# ---- flue ------------------------------------------------------------------------------------
PIPE_R = 8.0        # matches the 16 cm hole in the roof
PIPE_TOP = 455.0    # the old chimney ended 470 above the floor slab; the pivot sits on it at 15

IRON, RUST, GLASS = "M_Iron", "M_Rust", "M_Glass"


def _leg(b, sx, sy):
    """One cast leg: square at the shell, splayed and tapered down to a round-ish pad foot."""
    x0, y0 = CX + sx * (D / 2 - 8), sy * (W / 2 - 8)
    x1, y1 = CX + sx * (D / 2 - 4), sy * (W / 2 - 4)      # the foot splays a little past the top
    top = [(x0 + dx, y0 + dy, LEGH) for dx in (-5.0, 5.0) for dy in (-5.0, 5.0)]
    mid = [(x0 + (x1 - x0) * 0.55 + dx, y0 + (y1 - y0) * 0.55 + dy, LEGH * 0.45)
           for dx in (-3.4, 3.4) for dy in (-3.4, 3.4)]
    ankle = [(x1 + dx, y1 + dy, 3.2) for dx in (-2.8, 2.8) for dy in (-2.8, 2.8)]
    b.hull(top + mid + ankle, IRON)
    # pad foot: wider at the floor than at the ankle (cyl takes `r` at the -L/2 end, i.e. the bottom)
    b.cyl((x1, y1, 1.6), 6.4, 3.2, "Z", IRON, seg=12, jitter=0.0, r2=4.8)


def _panel(b, axis, sign):
    """Recessed cast panel on a side (axis 'Y') or the back (axis 'X') of the firebox."""
    z0, z1 = Z1 + 5, Z2 - 5
    zc, h = (z0 + z1) / 2, z1 - z0
    if axis == "Y":
        b.box((CX, sign * (W / 2 + 0.6), zc), (D - 10, 1.2, h), IRON)          # frame, proud
        b.box((CX, sign * (W / 2 + 0.3), zc), (D - 16, 0.6, h - 6), IRON)      # sunken field
    else:
        b.box((BX - 0.6, 0, zc), (1.2, W - 10, h), IRON)
        b.box((BX - 0.3, 0, zc), (0.6, W - 16, h - 6), IRON)


def _door(b):
    """Front door: leaf proud of the shell, bead frame, mica window, hinges, cam latch."""
    dz, dh, dw = 52.0, 32.0, 38.0       # centre height, leaf height, leaf width
    x = FX + 1.6
    b.box((x, 0, dz), (3.2, dw, dh), IRON)                                     # leaf
    # raised bead frame around the window opening
    for cy, cz, sy, sz in ((0, dz + dh / 2 - 3, dw - 6, 3.0), (0, dz - dh / 2 + 3, dw - 6, 3.0),
                           (-dw / 2 + 3, dz, 3.0, dh - 6), (dw / 2 - 3, dz, 3.0, dh - 6)):
        b.box((x + 2.2, cy, cz), (1.4, sy, sz), IRON)
    # mica pane just proud of the leaf front (x + 1.6), with a cast bezel ring standing round it
    b.cyl((x + 1.3, 0, dz), 7.6, 1.0, "X", GLASS, seg=22, jitter=0.0)
    b.torus((x + 1.7, 0, dz), 8.0, 1.3, IRON, seg=22, ring=6, rot=(-90, 0, 0))  # pitch -90 stands the ring up
    for hz in (dz - 11, dz + 11):                                              # hinge knuckles
        b.cyl((x - 0.4, -dw / 2 - 1.2, hz), 2.3, 6.0, "Z", IRON, seg=10, jitter=0.0)
        b.box((x - 0.4, -dw / 2 + 2.0, hz), (3.0, 7.0, 3.4), IRON)
    b.cyl((x + 2.6, dw / 2 + 2.4, dz), 2.6, 5.2, "X", IRON, seg=12, jitter=0.0)  # latch boss
    b.hull([(x + 4.6 + dx, dw / 2 + 2.4 + dy, dz + dzz)                          # latch lever
            for dx in (-1.0, 1.0) for dy in (-1.4, 1.4) for dzz in (-1.2, 1.2)]
           + [(x + 5.4 + dx, dw / 2 + 2.4 + dy, dz - 8.5) for dx in (-0.9, 0.9) for dy in (-1.1, 1.1)], IRON)
    # spin draft under the door
    b.cyl((FX + 1.0, -12.0, 37.0), 4.6, 2.0, "X", IRON, seg=14, jitter=0.0)
    b.cyl((FX + 2.2, -12.0, 37.0), 1.2, 2.4, "X", IRON, seg=8, jitter=0.0)
    b.box((FX + 3.2, -12.0, 37.0), (0.8, 5.6, 1.4), IRON)                      # wing nut


def _top(b):
    """Overhanging top plate with a raised rim and two cooking lids."""
    b.box((CX, 0, Z2 + TOPT / 2), (D + 6, W + 6, TOPT), IRON)
    for cx, cy, sx, sy in ((CX, (W + 6) / 2 - 1.1, D + 6, 2.2), (CX, -(W + 6) / 2 + 1.1, D + 6, 2.2),
                           (FX + 3 - 1.1, 0, 2.2, W + 6), (BX - 3 + 1.1, 0, 2.2, W + 6)):
        b.box((cx, cy, TOPZ + 0.9), (sx, sy, 1.8), IRON)                       # rim
    for ly in (-14.0, 14.0):                                                   # lids
        b.cyl((CX + 14, ly, TOPZ - 0.6), 7.6, 1.6, "Z", IRON, seg=20, jitter=0.0)
        b.cyl((CX + 14, ly, TOPZ + 0.5), 6.4, 1.4, "Z", IRON, seg=20, jitter=0.0)
        b.box((CX + 14, ly + 7.0, TOPZ + 0.4), (2.6, 2.4, 1.6), IRON)          # lifter notch


def _flue(b):
    """Stepped collar on the plate, then the rusted pipe with a damper and two slip joints."""
    b.cyl((0, 0, TOPZ + 1.6), 11.0, 3.2, "Z", IRON, seg=20, jitter=0.0)        # collar base
    b.cyl((0, 0, TOPZ + 6.0), 9.3, 6.0, "Z", IRON, seg=20, jitter=0.0, r2=8.6)
    L = PIPE_TOP - (TOPZ + 8)
    b.cyl((0, 0, (TOPZ + 8 + PIPE_TOP) / 2), PIPE_R, L, "Z", RUST, seg=20, jitter=0.012)
    for jz in (150.0, 265.0, 380.0):                                           # slip joints
        b.cyl((0, 0, jz), 8.9, 4.0, "Z", RUST, seg=20, jitter=0.0)
    dz = 118.0                                                                 # damper
    b.cyl((0, 0, dz), 8.6, 1.4, "Z", RUST, seg=20, jitter=0.0)
    b.cyl((PIPE_R + 5, 0, dz), 0.8, 12.0, "X", RUST, seg=8, jitter=0.0)
    b.box((PIPE_R + 12, 0, dz), (1.0, 1.4, 5.0), RUST, rot=(0, 18, 0))         # damper handle


def build_stove(name="SM_Cabin_Stove", seed=11):
    """Cast-iron box stove. Pivot: floor level on the flue axis, door facing +X."""
    random.seed(seed)
    b = Builder(name, [IRON, RUST, GLASS])
    for sx in (-1, 1):
        for sy in (-1, 1):
            _leg(b, sx, sy)
    # ash drawer: the stove floor slab, a dished drawer front and a bar pull
    b.box((CX, 0, LEGH + ASH / 2), (D - 3, W - 3, ASH), IRON)
    b.box((FX - 1.0, 0, LEGH + ASH / 2), (2.4, W - 9, ASH - 2.4), IRON)
    b.cyl((FX + 1.4, 0, LEGH + ASH / 2), 1.1, W - 22, "Y", IRON, seg=8, jitter=0.0)
    for sy in (-1, 1):
        b.box((FX + 0.7, sy * (W - 22) / 2, LEGH + ASH / 2), (2.2, 1.6, 1.6), IRON)
    # firebox shell and its cast panels
    b.box((CX, 0, (Z1 + Z2) / 2), (D, W, Z2 - Z1), IRON)
    for sy in (-1, 1):
        _panel(b, "Y", sy)
    _panel(b, "X", 1)
    b.box((FX + 2.0, 0, Z1 + 1.2), (8.0, W - 4, 2.4), IRON)                    # ash lip at the front
    _door(b)
    _top(b)
    _flue(b)
    o = b.finish(smooth=35)
    ucx(name, 0, (CX, 0, (TOPZ + 2) / 2), (D + 6, W + 6, TOPZ + 2))
    ucx(name, 1, (0, 0, (TOPZ + 2 + PIPE_TOP) / 2), (2 * PIPE_R + 2, 2 * PIPE_R + 2, PIPE_TOP - TOPZ - 2))
    return o


def build_all():
    for o in [o for o in bpy.data.objects if o.name.startswith(("SM_Cabin_Stove", "UCX_SM_Cabin_Stove"))]:
        bpy.data.objects.remove(o, do_unlink=True)
    o = build_stove()
    for u in bpy.data.objects:
        if u.name.startswith("UCX_"):
            u.hide_set(True)
    return o
