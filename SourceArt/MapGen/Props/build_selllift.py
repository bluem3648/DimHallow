"""Floor sell lift (SM_Prop_SellLift) and its plate (SM_Prop_SellLiftPlate).

A square steel plate set flush into the floor inside a kerb. Press the red button on the control post
and the plate drops two metres down the shaft, fast, taking whatever stands on it — goods, or a player
who did not step off. What the machine buys stays down there; everything else rides back up.
Everything about it is built to read as "this floor goes down" at a glance:
  - four guide rails run the full depth of the shaft, one in each corner of the opening, and the plate
    has a shoe on each cut corner riding them, so the travel is drawn before anything moves,
  - the plate sits 1.5 cm down in a rebate with a shadow line round all four sides, not a seam down
    the middle: one plate, not two doors,
  - the shaft is deep enough (2.3 m) to swallow a standing person whole, and lit by nothing,
  - a conduit runs from the control post down the outside of the kerb and into the shaft, so the
    thing the button talks to can be followed by eye.
Nothing on it is written in words. The signs are shapes only (arrows into the opening), because the
game ships in several languages.

The plate is a separate mesh because ASellMachineActor moves it: its origin is the centre of the
plate at mid thickness, so the actor only ever changes its Z.

Material slots (mapped in UE):
    M_Iron    kerb, plate body, post        -> MI_Lib_Iron
    M_Galv    tread plate, post head, shoes -> MI_Lib_Galv
    M_Rust    rails, machinery, brackets    -> MI_Lib_Rust
    M_Hazard  paint and the shape signs     -> MI_Exit_PaintYellow
    M_Black   shaft lining, seams, seals    -> MI_Lib_Rubber
    M_Red     the button                    -> MI_Lib_PaintRed (lift only)

Run inside Blender after loading mapgen_blender.py:
    exec(open(r"<repo>/SourceArt/MapGen/Tools/mapgen_blender.py", encoding="utf-8").read())
    exec(open(r"<repo>/SourceArt/MapGen/Props/build_selllift.py", encoding="utf-8").read())
    build_all()
    export_all()
All sizes are UE cm. The lift pivot is the floor centre of the opening, and its front, the side the
player walks up to, is +X.
"""
import math
import random

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Props"

OPEN = 140.0       # clear opening, square. 3.1x the area of the first 80 x 80 one (2026-11-24).
                   # The barrels that used to stand beside it were taken out to make room. What
                   # stops it growing further is the workbench: the post's button reaches
                   # OPEN/2 + 52 out in +X, and the west wall is OPEN/2 + 14 the other way
FRAME = 14.0       # kerb width round the opening, so the outside is 168 x 168
KERB = 7.0         # how high the kerb stands. Kept low on purpose: a tall kerb makes the whole thing
                   # read as a plinth standing on the floor rather than a hole in it
REBATE = 1.5       # how far the plate sits under the kerb top, which draws a shadow line round it
PLATE_T = 5.0      # plate thickness
PLATE = 137.6      # plate across the flats, 1.2 cm clear of the opening on each side
CUT = 18.0         # how much is cut off each corner of the plate, to clear the rails
PLATE_Z = KERB - REBATE - PLATE_T / 2   # height of the plate's middle when it is up (ASellMachineActor
                                        # puts the component at PlateTop - PlateHalf, the same number)
SHAFT = 1230.0     # how far the shaft goes under the floor. The actor drops the plate 1200, and
                   # only its top 6 m are survivable (ASellMachineActor::SafeDepth)
RAIL = 66.0        # centre of each corner guide rail = OPEN/2 - RAIL_W/2 - 0.5. Inside the shaft,
RAIL_W = 7.0       # not behind its wall: a rail nobody can see does not say the plate travels.
                   # It also runs up to the kerb top, because the plate's cut corners leave the
                   # four corners of the opening empty and the rail is what stands in them
POST_X = 105.0     # centre of the control post = OPEN/2 + FRAME + 21, so its 32 cm base clears the
POST_Y = 105.0     # kerb corner by 5 cm. It stands off a FRONT corner (+X is the side players walk
                   # up to). It was the RIGHT corner (-Y) until 2026-11-25, where the shelter's
                   # workbench stood in front of it and hid the button; it is now the LEFT one.
                   # Everything that hangs off the post, the conduit included, follows POST_Y's sign
                   # up to, -Y is their right as they face the opening),
                   # so nobody has to step over the opening to reach the button
NAMES = ["SM_Prop_SellLift", "SM_Prop_SellLiftPlate"]


def _arrow(b, c, length, width, mat, yaw=0.0):
    """Flat arrow lying on a surface, pointing along +X turned by yaw. Stands 0.6 cm proud."""
    head = length * 0.45
    rot = (0.0, yaw, 0.0)
    b.hull([(head / 2, 0, -0.3), (-head / 2, width / 2, -0.3), (-head / 2, -width / 2, -0.3),
            (head / 2, 0, 0.3), (-head / 2, width / 2, 0.3), (-head / 2, -width / 2, 0.3)],
           mat, c=(c[0], c[1], c[2] + 0.3), rot=rot)
    a = math.radians(yaw)
    back = -(length / 2 - head / 2) + 0.0
    b.box((c[0] + back * math.cos(a), c[1] + back * math.sin(a), c[2] + 0.3),
          (length - head, width * 0.40, 0.6), mat, rot=rot)


def _octagon(half, cut, z0, z1):
    """Corner points of a square of side 2*half with each corner cut back by `cut`, at two heights."""
    out = []
    for z in (z0, z1):
        for sx, sy in ((1, 1), (1, -1), (-1, -1), (-1, 1)):
            out.append((sx * half, sy * (half - cut), z))
            out.append((sx * (half - cut), sy * half, z))
    return out


def build_lift(name="SM_Prop_SellLift", seed=21):
    """Kerb, shaft, guide rails, the machinery at the bottom and the control post. Everything that stays put."""
    rnd = random.Random(seed)
    b = Builder(name, ["M_Iron", "M_Galv", "M_Rust", "M_Hazard", "M_Black", "M_Red"])
    O, F = OPEN / 2, OPEN / 2 + FRAME

    # --- kerb: four bars round the opening, the same height all the way round. There are no hinges
    # on a lift, so no side has to be kept low for them
    for sx in (-1, 1):
        b.chamfer_box((sx * (O + FRAME / 2), 0, KERB / 2), (FRAME, 2 * F, KERB), "M_Iron", bev=1.6)
    for sy in (-1, 1):
        b.chamfer_box((0, sy * (O + FRAME / 2), KERB / 2), (OPEN, FRAME, KERB), "M_Iron", bev=1.6)
    for sx in (-1, 1):
        for y in (-F + 8, -O / 2, O / 2, F - 8):
            b.cyl((sx * (O + FRAME / 2), y, KERB + 0.4), 1.8, 1.6, "Z", "M_Rust", seg=8, jitter=0)
        for x in (-O + 9, 0, O - 9):
            b.cyl((x, sx * (O + FRAME / 2), KERB + 0.4), 1.8, 1.6, "Z", "M_Rust", seg=8, jitter=0)

    # --- paint on the kerb, in shapes only. Arrows on the two walk-up sides point into the opening,
    # and the other two carry plain hazard blocks
    for sx in (-1, 1):
        for y in (-22.0, 22.0):
            _arrow(b, (sx * (O + FRAME / 2), y, KERB), 15.0, 11.0, "M_Hazard", yaw=0.0 if sx < 0 else 180.0)
    for sy in (-1, 1):
        for k in range(8):
            x = -O + k * (OPEN / 8)
            b.box((x + OPEN / 16, sy * (O + FRAME / 2), KERB + 0.3), (OPEN / 8 - 1.0, FRAME - 3.0, 0.7),
                  "M_Hazard" if k % 2 == 0 else "M_Black")

    # --- rebate the plate rests in, all the way round, and the dark lining that draws the shadow line
    for sx in (-1, 1):
        b.chamfer_box((sx * (O - 2.0), 0, PLATE_Z - PLATE_T / 2 - 1.2), (4.0, OPEN, 2.4), "M_Rust", bev=0.3)
    for sy in (-1, 1):
        b.chamfer_box((0, sy * (O - 2.0), PLATE_Z - PLATE_T / 2 - 1.2), (OPEN - 8.0, 4.0, 2.4), "M_Rust", bev=0.3)

    # --- shaft under the opening: four black walls down 2.3 m, ribbed, with a floor at the bottom
    for sx in (-1, 1):
        b.box((sx * (O + 1.0), 0, (KERB - SHAFT) / 2), (2.0, OPEN + 4.0, SHAFT + KERB), "M_Black")
    for sy in (-1, 1):
        b.box((0, sy * (O + 1.0), (KERB - SHAFT) / 2), (OPEN, 2.0, SHAFT + KERB), "M_Black")
    b.box((0, 0, -SHAFT - 0.8), (OPEN + 4.0, OPEN + 4.0, 1.6), "M_Black")
    for sy in (-1, 1):
        for k in range(int((SHAFT - 30.0) / 36.0) + 1):
            b.chamfer_box((0, sy * (O - 1.4), -14.0 - k * 36.0), (OPEN - 10.0, 2.0, 3.0), "M_Rust", bev=0.3)

    # --- four guide rails, one in each corner of the opening, from the kerb to the shaft floor.
    # They are what says the plate travels, and they are in view the whole way down
    for sx in (-1, 1):
        for sy in (-1, 1):
            # The rail runs the whole way up to the kerb top. It has to: the plate's cut corners leave
            # the four corners of the opening open, and the rail is what stands in them
            b.chamfer_box((sx * RAIL, sy * RAIL, (KERB - SHAFT) / 2), (RAIL_W, RAIL_W, SHAFT + KERB),
                          "M_Rust", bev=0.8)
            # bolt heads down the two faces that look into the shaft, so the rail reads as bolted
            # to the corner rather than floating
            # only down the first couple of metres: below that the shaft is unlit and the bolt
            # heads are polygons nobody can see
            for k in range(min(6, int((SHAFT - 30.0) / 38.0) + 1)):
                z = -10.0 - k * 38.0
                b.cyl((sx * (RAIL - RAIL_W / 2), sy * RAIL, z), 1.2, 1.2, "X", "M_Galv", seg=8, jitter=0)
                b.cyl((sx * RAIL, sy * (RAIL - RAIL_W / 2), z), 1.2, 1.2, "Y", "M_Galv", seg=8, jitter=0)

    # --- machinery under the plate: a motor box on the shaft floor and the screw it rides.
    # Out of sight while the plate is up, which is most of the time
    b.chamfer_box((0, 0, -SHAFT + 11.0), (44, 30, 20), "M_Iron", bev=1.4)
    b.cyl((0, 0, -SHAFT + 24.0), 3.4, 8.0, "Z", "M_Galv", seg=12, jitter=0)
    b.cyl((0, 0, -SHAFT + 60.0), 2.2, 66.0, "Z", "M_Rust", seg=10, jitter=0)
    for k in range(9):
        b.torus((0, 0, -SHAFT + 30.0 + k * 7.0), 2.6, 0.5, "M_Rust", seg=10, ring=6)
    for sy in (-1, 1):
        b.chamfer_box((0, sy * 17.0, -SHAFT + 22.0), (10, 3.0, 22), "M_Rust", bev=0.4)

    # --- conduit from the control post to the shaft, run outside the kerb so it can be followed by eye
    ps = 1.0 if POST_Y >= 0.0 else -1.0   # which side of the opening the post stands on
    duct = [(POST_X - 6.0, POST_Y, 16.0), (POST_X - 16.0, POST_Y - ps * 6.0, 11.0),
            (POST_X - 24.0, ps * (F + 4.0), 9.0), (0.0, ps * (F + 4.0), 9.0),
            (-O - 6.0, ps * (F + 4.0), 9.0), (-O - 6.0, ps * (O + 6.0), -10.0),
            (-O - 6.0, ps * (O + 6.0), -SHAFT + 16.0)]
    b.tube(duct, [1.7] * len(duct), "M_Rust", seg=8)
    for p in (duct[2], duct[3]):   # guide brackets, so the conduit reads as held to the floor
        b.chamfer_box((p[0], p[1] + ps * 3.6, p[2] / 2), (4.0, 3.0, p[2] + 1.0), "M_Rust", bev=0.4)

    # --- control post: base, column, head with the red button, and the lamp over it. Unchanged
    b.chamfer_box((POST_X, POST_Y, 1.4), (32, 32, 2.8), "M_Iron", bev=0.7)
    for sx in (-1, 1):
        for sy in (-1, 1):
            b.cyl((POST_X + sx * 12, POST_Y + sy * 12, 3.2), 1.6, 1.6, "Z", "M_Rust", seg=8, jitter=0)
    b.chamfer_box((POST_X, POST_Y, 45.0), (15, 15, 84), "M_Iron", bev=1.0, taper=(0.84, 0.84))
    b.chamfer_box((POST_X, POST_Y, 88.0), (20, 20, 4.0), "M_Rust", bev=0.6)
    # the head is only big enough to carry the button and the lamp over it
    b.chamfer_box((POST_X, POST_Y, 104.0), (20, 28, 28), "M_Galv", bev=1.8)

    # one red button on the front, and nothing else. Nothing on the machine says what it does:
    # that is the HUD prompt's job, and the prompt is the only part that has to be translated
    b.cyl((POST_X + 10.4, POST_Y, 104.0), 8.2, 2.6, "X", "M_Rust", seg=20, jitter=0)
    b.cyl((POST_X + 12.0, POST_Y, 104.0), 6.6, 1.8, "X", "M_Iron", seg=20, jitter=0)
    b.cyl((POST_X + 14.2, POST_Y, 104.0), 5.2, 4.2, "X", "M_Red", seg=20, jitter=0)
    b.cyl((POST_X + 16.6, POST_Y, 104.0), 4.4, 1.4, "X", "M_Red", seg=20, jitter=0)
    for sy in (-1, 1):
        b.cyl((POST_X + 10.6, POST_Y + sy * 6.4, 104.0 - 6.4), 0.9, 1.2, "X", "M_Rust", seg=6, jitter=0)

    # lamp on top, the one thing that says the machine has power
    b.lathe([(0, 0), (4.6, 0), (4.6, 1.4), (3.6, 1.4), (3.6, 5.8), (0, 7.0)], "M_Hazard",
            c=(POST_X, POST_Y, 119.0), seg=14, closed=True)
    b.chamfer_box((POST_X, POST_Y, 121.0), (11.0, 11.0, 1.8), "M_Rust", bev=0.3)

    o = b.finish(smooth=35)
    # the kerb is four bars, never a slab: the opening has to stay clear. The shaft walls are solid,
    # because anyone who rides the plate down has to stay down there, and the plate carries the rest
    for i, sx in enumerate((-1, 1)):
        ucx(name, i, (sx * (O + FRAME / 2), 0, KERB / 2), (FRAME, 2 * F, KERB))
    for i, sy in enumerate((-1, 1)):
        ucx(name, 2 + i, (0, sy * (O + FRAME / 2), KERB / 2), (OPEN, FRAME, KERB))
    for i, sx in enumerate((-1, 1)):
        ucx(name, 4 + i, (sx * (O + 1.0), 0, (KERB - SHAFT) / 2), (2.0, OPEN + 4.0, SHAFT + KERB))
    for i, sy in enumerate((-1, 1)):
        ucx(name, 6 + i, (0, sy * (O + 1.0), (KERB - SHAFT) / 2), (OPEN, 2.0, SHAFT + KERB))
    ucx(name, 8, (0, 0, -SHAFT - 1.0), (OPEN + 4.0, OPEN + 4.0, 2.0))
    ucx(name, 9, (POST_X, POST_Y, 45.0), (18, 18, 90))
    ucx(name, 10, (POST_X, POST_Y, 104.0), (21, 29, 29))
    return o


def build_plate(name="SM_Prop_SellLiftPlate", seed=22):
    """The plate. Its origin is the centre at mid thickness, so the actor only changes its Z."""
    b = Builder(name, ["M_Iron", "M_Galv", "M_Rust", "M_Hazard", "M_Black"])
    H = PLATE / 2

    # --- the plate itself: a square with the corners cut back so the rails pass outside it
    b.hull(_octagon(H, CUT, -PLATE_T / 2, PLATE_T / 2), "M_Iron")
    # tread plate laid over the top, a shade inside the edge so the body still draws an outline
    b.hull(_octagon(H - 2.2, CUT, PLATE_T / 2 - 0.4, PLATE_T / 2 + 0.5), "M_Galv")
    for ix in range(7):
        for iy in range(7):
            x = -H + 9.0 + ix * (PLATE - 18.0) / 6
            y = -H + 9.0 + iy * (PLATE - 18.0) / 6
            if abs(x) + abs(y) > 2 * H - CUT - 10.0:
                continue
            b.chamfer_box((x, y, PLATE_T / 2 + 0.45), (7.4, 1.8, 0.8), "M_Galv", bev=0.2,
                          rot=(0, 26 if (ix + iy) % 2 == 0 else -26, 0))

    # --- hazard band round the whole edge, so the moving part reads as the moving part
    for sx in (-1, 1):
        b.chamfer_box((sx * (H - 3.4), 0, PLATE_T / 2 + 0.4), (4.6, PLATE - 2 * CUT - 4.0, 0.9),
                      "M_Hazard", bev=0.25)
        b.chamfer_box((0, sx * (H - 3.4), PLATE_T / 2 + 0.4), (PLATE - 2 * CUT - 4.0, 4.6, 0.9),
                      "M_Hazard", bev=0.25)
    for sx in (-1, 1):
        for sy in (-1, 1):
            b.chamfer_box((sx * (H - CUT / 2 - 1.7), sy * (H - CUT / 2 - 1.7), PLATE_T / 2 + 0.4),
                          (CUT * 1.34, 4.6, 0.9), "M_Hazard", bev=0.25, rot=(0, -45 * sx * sy, 0))

    # --- a guide shoe on each cut corner, wrapping the rail it rides
    for sx in (-1, 1):
        for sy in (-1, 1):
            cx, cy = sx * (H - CUT / 2), sy * (H - CUT / 2)
            b.chamfer_box((cx, cy, 0.0), (CUT * 1.2, 7.0, PLATE_T + 3.0), "M_Galv", bev=0.6,
                          rot=(0, -45 * sx * sy, 0))
            for ez in (-PLATE_T / 2 - 0.6, PLATE_T / 2 + 0.6):
                b.cyl((cx, cy, ez), 1.5, 1.4, "Z", "M_Rust", seg=8, jitter=0)

    # --- underside: stiffeners, the nut the screw drives, and a rubber seal round the edge
    for s in (-1, 1):
        b.chamfer_box((s * 22.0, 0, -PLATE_T / 2 - 2.2), (4.4, PLATE - 2 * CUT, 4.4), "M_Rust", bev=0.4)
        b.chamfer_box((0, s * 22.0, -PLATE_T / 2 - 2.2), (PLATE - 2 * CUT, 4.4, 4.4), "M_Rust", bev=0.4)
    b.cyl((0, 0, -PLATE_T / 2 - 4.0), 5.4, 8.0, "Z", "M_Rust", seg=14, jitter=0)
    b.cyl((0, 0, -PLATE_T / 2 - 4.0), 2.8, 8.4, "Z", "M_Black", seg=12, jitter=0)
    for sx in (-1, 1):
        b.box((sx * (H - 0.6), 0, 0.0), (1.2, PLATE - 2 * CUT - 2.0, PLATE_T - 1.0), "M_Black")
        b.box((0, sx * (H - 0.6), 0.0), (PLATE - 2 * CUT - 2.0, 1.2, PLATE_T - 1.0), "M_Black")

    o = b.finish(smooth=35)
    ucx(name, 0, (0, 0, 0), (PLATE, PLATE, PLATE_T))
    return o


def build_all():
    for o in [o for o in bpy.data.objects if o.name.startswith(("SM_Prop_SellLift", "UCX_SM_Prop_SellLift"))]:
        bpy.data.objects.remove(o, do_unlink=True)
    made = [build_lift(), build_plate()]
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_set(True)
    return made


def export_all():
    for n in NAMES:
        export_fbx(n, OUT)
    return NAMES
