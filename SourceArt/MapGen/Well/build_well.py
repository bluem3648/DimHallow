"""Builds the well module meshes (S grade, 20 m slot), medium detail. The stepping-stone path leads in from +X.

Run inside Blender after loading mapgen_blender.py:
    exec(open(r"<repo>/SourceArt/MapGen/Well/build_well.py", encoding="utf-8").read())
    build_all()
All sizes are UE cm. Each mesh keeps the size and pivot of the first version so the level placement still fits.

Material slots (UE instances):
    M_Stone -> MI_Well_Stone      M_Wood -> MI_Lib_Wood      M_Rope -> MI_Lib_Rope
    M_Metal -> MI_Lib_Iron        M_Void -> MI_Well_Void     M_Bark / M_EndGrain -> MI_Forest_*
"""
import math
import random

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Well"
R_WALL = 78          # stone ring centre radius
WALL_TOP = 92


def rough_stone(b, c, d, mat, rnd, rot=None, chip=0.18):
    """Roughly dressed stone: a box whose corners are knocked off by random amounts (convex hull)"""
    hx, hy, hz = d[0] / 2, d[1] / 2, d[2] / 2
    pts = []
    for sx in (-1, 1):
        for sy in (-1, 1):
            for sz in (-1, 1):
                k = [rnd.uniform(chip * 0.3, chip) for _ in range(3)]
                # each corner becomes three points pulled in along two axes, like a chamfer of uneven size
                pts.append((sx * hx * (1 - k[0]), sy * hy * (1 - k[0]), sz * hz))
                pts.append((sx * hx, sy * hy * (1 - k[1]), sz * hz * (1 - k[1] * 1.6)))
                pts.append((sx * hx * (1 - k[2]), sy * hy, sz * hz * (1 - k[2] * 1.6)))
    b.hull(pts, mat, c=c, rot=rot)


def stone_ring(b, rnd, radius, z, h, n, thick, mat, phase=0.0, jitter=1.0):
    for i in range(n):
        a = 2 * math.pi * (i + phase) / n + rnd.uniform(-0.04, 0.04) * jitter
        tang = 2 * math.pi * radius / n * rnd.uniform(0.86, 0.97)
        r = radius + rnd.uniform(-2.5, 2.5) * jitter
        rough_stone(b, (r * math.cos(a), r * math.sin(a), z + rnd.uniform(-1.5, 1.5) * jitter),
                    (thick * rnd.uniform(0.85, 1.1), tang, h * rnd.uniform(0.88, 1.08)), mat, rnd,
                    rot=(rnd.uniform(-3, 3) * jitter, math.degrees(a) + rnd.uniform(-4, 4) * jitter, rnd.uniform(-3, 3) * jitter))


def plank(b, c, d, rot=None, mat="M_Wood"):
    b.chamfer_box(c, d, mat, bev=min(d) * 0.25, rot=rot)


def build_well(rnd):
    b = Builder("SM_Well_Main", ["M_Stone", "M_Wood", "M_Rope", "M_Metal", "M_Void"])
    # stone shaft: two hidden courses below ground, five above, then a cap course of wide flat stones
    for k in range(-2, 5):
        stone_ring(b, rnd, R_WALL, 8 + k * 17, 16, 14, 26, "M_Stone", phase=0.5 * (k % 2))
    stone_ring(b, rnd, R_WALL + 2, WALL_TOP - 4, 9, 12, 36, "M_Stone", phase=0.25)
    # a few fallen cap stones on the ground
    for i in range(3):
        a = rnd.uniform(0, 2 * math.pi)
        d = rnd.uniform(110, 160)
        rough_stone(b, (d * math.cos(a), d * math.sin(a), 5), (34, 24, 11), "M_Stone", rnd,
                    rot=(rnd.uniform(-8, 8), rnd.uniform(0, 360), rnd.uniform(-8, 8)))
    # black void inside the shaft (the ground plane would otherwise show through)
    b.cyl((0, 0, 4), R_WALL - 10, 4, "Z", "M_Void", seg=16, jitter=0.0)
    # posts on sill blocks, with braces to the cap stones
    for s in (-1, 1):
        lean = rnd.uniform(-2, 2)
        b.chamfer_box((0, s * 92, 140), (16, 16, 280), "M_Wood", bev=2, rot=(0, 0, s * lean))
        for dx in (-1, 1):
            plank(b, (dx * 26, s * 92, 112), (52, 7, 8), rot=(dx * -40, 0, 0))
    # axle (octagonal), iron crank and wooden grip, rope wound on the drum and hanging into the shaft
    b.lathe([(0, -100), (6.5, -100), (6.5, 100), (0, 100)], "M_Wood", c=(0, 0, 200), axis="Y", seg=8)
    b.lathe([(0, -4), (10, -4), (11.5, 0), (10, 4), (0, 4)], "M_Metal", c=(0, -102, 200), axis="Y", seg=12)
    crank = [(0, 104, 200), (0, 114, 200), (0, 116, 190), (0, 116, 176), (0, 120, 172), (0, 132, 172)]
    b.tube(crank, [1.6] * len(crank), "M_Metal", seg=6)
    b.lathe([(0, 0), (2.4, 0), (2.8, 6), (2.4, 14), (0, 14)], "M_Wood", c=(0, 120, 172), axis="Y", seg=8)
    for k in range(9):        # coil of rope turns on the drum
        y = -42 + k * 3.4
        b.lathe([(8.5, -1.6), (10.1, 0), (8.5, 1.6), (6.9, 0)], "M_Rope", c=(0, y, 200), axis="Y", seg=14, closed=True)
    hang = [(0, -10, 191), (3, -12, 150), (5, -9, 110), (2, -7, 60), (-3, -10, 15)]
    b.tube(hang, [1.4] * len(hang), "M_Rope", seg=5)
    # roof: ridge along Y on a gable truss at each end; overlapping boards, one missing, barge boards
    ridge = 302
    for y in (-110, 110):
        for side in (-1, 1):
            plank(b, (side * 58, y, ridge - 9 - 58 * 0.75), (150, 7, 9), rot=(-37 * side, 0, 0))
        plank(b, (0, y, 262), (160, 7, 9))                                   # tie beam
    plank(b, (0, 0, ridge), (10, 250, 11))
    for side in (-1, 1):
        k = 0
        d = 8
        while d < 118:
            if not (side == 1 and k == 3):
                # each board overlaps the one below and sags a little at the ends
                plank(b, (side * d, rnd.uniform(-2, 2), ridge + 3 - d * 0.75 + 1.4 * (k % 2)), (18, 234 + rnd.uniform(-6, 6), 2.6),
                      rot=(-37 * side + rnd.uniform(-1.5, 1.5), rnd.uniform(-0.8, 0.8), 0))
            d += 15.5
            k += 1
        for y in (-118, 118):
            plank(b, (side * 60, y, ridge - 2 - 60 * 0.75), (152, 3, 13), rot=(-37 * side, 0, 0))   # barge boards
    # broken lid: two cleated boards across the opening, a third snapped and fallen in
    for x, w, yo, yaw in ((-20, 170, 0, 3), (10, 110, 30, -4)):
        plank(b, (x, yo, WALL_TOP + 2), (24, w, 3.5), rot=(0, yaw, 0))
    plank(b, (-5, -40, WALL_TOP + 5.5), (60, 8, 3), rot=(0, 2, 0))
    plank(b, (-5, 50, WALL_TOP + 5.5), (60, 8, 3), rot=(0, 2, 0))
    plank(b, (40, -40, WALL_TOP - 12), (24, 78, 3.5), rot=(0, 10, 28))
    o = b.finish(smooth=30)
    ucx("SM_Well_Main", 0, (0, 0, WALL_TOP / 2), (2 * R_WALL + 26, 2 * R_WALL + 26, WALL_TOP))
    for i, s in enumerate((-1, 1)):
        ucx("SM_Well_Main", 1 + i, (0, s * 92, 140), (16, 16, 280))
    return o


def build_bucket():
    """Coopered bucket: tapered staves, two iron hoops, iron bail"""
    b = Builder("SM_Well_Bucket", ["M_Wood", "M_Metal"])
    n = 14
    for k in range(n):
        a0, a1 = 2 * math.pi * k / n + 0.01, 2 * math.pi * (k + 1) / n - 0.01
        pts = []
        for z, r in ((0, 16), (16, 18.4), (34, 20)):
            for a in (a0, a1):
                for t in (0, 1.6):
                    pts.append(((r - t) * math.cos(a), (r - t) * math.sin(a), z + (2 if k % 3 == 0 and z == 34 else 0)))
        b.hull(pts, "M_Wood")
    b.cyl((0, 0, 3), 15, 2.5, "Z", "M_Wood", seg=14, jitter=0.0)
    for z, r in ((5, 16.7), (27, 19.9)):
        b.lathe([(r, -1.6), (r + 0.8, -1.6), (r + 0.8, 1.6), (r, 1.6)], "M_Metal", c=(0, 0, z), seg=20, closed=True)
    for s in (-1, 1):
        b.chamfer_box((0, s * 20.6, 31), (5, 1.6, 7), "M_Metal", bev=0.4)
    bail = [(0, -21.5, 33)] + [(0, -21.5 * math.cos(t), 33 + 25 * math.sin(t)) for t in [math.pi * k / 8 for k in range(1, 8)]] + [(0, 21.5, 33)]
    b.tube(bail, [0.7] * len(bail), "M_Metal", seg=5)
    o = b.finish(smooth=40)
    ucx("SM_Well_Bucket", 0, (0, 0, 18), (40, 40, 36))
    return o


def build_picket(rnd):
    """Picket fence section, 2 m along Y, pointed pickets, one missing and one snapped."""
    b = Builder("SM_Well_Picket", ["M_Wood"])
    for y in (-100, 100):
        b.chamfer_box((0, y, 55), (9, 9, 110), "M_Wood", bev=1.2)
        b.hull([(sx * 4.5, y + sy * 4.5, 110) for sx in (-1, 1) for sy in (-1, 1)] + [(0, y, 117)], "M_Wood")
    for z in (30, 80):
        b.chamfer_box((-6, 0, z), (4, 205, 8), "M_Wood", bev=0.8, rot=(0, rnd.uniform(-1.2, 1.2), rnd.uniform(-1.5, 1.5)))
    y = -85
    k = 0
    while y <= 85:
        if k != 5:
            h = rnd.uniform(98, 114) if k != 2 else rnd.uniform(55, 65)
            w = rnd.uniform(8.5, 10.5)
            tip = 0 if k == 2 else 9
            pts = [(sx * 1.4, sy * w / 2, 0) for sx in (-1, 1) for sy in (-1, 1)]
            pts += [(sx * 1.4, sy * w / 2, h - tip) for sx in (-1, 1) for sy in (-1, 1)]
            pts += [(sx * 1.4, rnd.uniform(-1, 1), h) for sx in (-1, 1)] if tip else []
            b.hull(pts, "M_Wood", c=(-10, y, 0), rot=(rnd.uniform(-3, 3), 0, rnd.uniform(-3, 3)))
            if k == 2:   # jagged snapped top
                b.hull([(-10 + sx * 1.4, y + sy * w / 2 * 0.8, h - 1) for sx in (-1, 1) for sy in (-1, 1)] + [(-10, y + w * 0.3, h + 8)], "M_Wood")
        y += 21
        k += 1
    o = b.finish(smooth=30)
    ucx("SM_Well_Picket", 0, (-4, 0, 55), (16, 200, 110))
    return o


def build_log(rnd):
    """Fallen log, one end sawn and the other snapped, a broken branch sticking up"""
    b = Builder("SM_Well_Log", ["M_Bark", "M_EndGrain"])
    n = 13
    ph = rnd.uniform(0, 6.28)
    bark = lambda i, a: 1 + 0.045 * (abs(math.sin(6 * a + ph + 0.3 * i)) - 0.6) + 0.04 * math.sin(2 * a)
    pts = [(-150, 0, 22), (-75, 3, 21.5), (0, 0, 20.5), (75, -2, 19.5), (148, 2, 18)]
    b.tube(pts, [22, 21, 20, 19, 17], "M_Bark", seg=16, cap_mat="M_EndGrain", close_end=True, cap_start=False, ring_scale=bark)
    # snapped end at -X: end grain cap set back plus splinters
    b.cyl((-149.5, 0, 22), 20.5, 1.0, "X", "M_EndGrain", seg=14, jitter=0.0)
    for k in range(12):
        a = rnd.uniform(0, 2 * math.pi)
        d = rnd.uniform(0, 17)
        y, z = math.cos(a) * d, 22 + math.sin(a) * d
        L = rnd.uniform(6, 26)
        w = rnd.uniform(3, 7)
        b.hull([(-150, y + dy, z + dz) for dy in (-w / 2, w / 2) for dz in (-1.5, 1.5)] + [(-150 - L, y + rnd.uniform(-2, 2), z + rnd.uniform(-2, 2))], "M_EndGrain")
    b.tube([(-60, 14, 32), (-38, 40, 46), (-20, 60, 55)], [6, 3.5, 2], "M_Bark", seg=7, cap_mat="M_EndGrain")
    b.tube([(60, -12, 34), (66, -20, 42)], [4.5, 3.5], "M_Bark", seg=6, cap_mat="M_EndGrain")
    o = b.finish(recalc_normals=False, smooth=50)
    ucx("SM_Well_Log", 0, (0, 0, 20), (300, 44, 40))
    return o


def build_stones(rnd):
    """Stepping-stone path piece, about 3 m along X: flat field stones with rounded edges."""
    b = Builder("SM_Well_Stones", ["M_Stone"])
    x = -140
    while x < 150:
        rx, ry = rnd.uniform(18, 26), rnd.uniform(15, 22)
        pts = []
        ph = rnd.uniform(0, 6.28)
        for k in range(9):
            a = 2 * math.pi * k / 9 + rnd.uniform(-0.15, 0.15)
            w = 1 + 0.12 * math.sin(3 * a + ph)
            for z, s in ((-1, 1.0), (4, 0.96), (6.5, 0.8)):
                pts.append((rx * w * s * math.cos(a), ry * w * s * math.sin(a), z + rnd.uniform(-0.4, 0.4) * (z > 0)))
        b.hull(pts, "M_Stone", c=(x, rnd.uniform(-18, 14), 0), rot=(rnd.uniform(-2, 2), rnd.uniform(0, 360), rnd.uniform(-2, 2)))
        x += rnd.uniform(55, 70)
    return b.finish(smooth=35)


NAMES = ["SM_Well_Main", "SM_Well_Bucket", "SM_Well_Picket", "SM_Well_Log", "SM_Well_Stones"]


def build_all():
    for o in [o for o in bpy.data.objects if o.name.startswith(("SM_Well_", "UCX_SM_Well_"))]:
        bpy.data.objects.remove(o, do_unlink=True)
    rnd = random.Random(77)
    random.seed(77)
    made = [build_well(rnd), build_bucket(), build_picket(rnd), build_log(rnd), build_stones(rnd)]
    x = 0.0
    for o in made:
        o.location = (x, 0, 0)
        x += o.dimensions.x + 1.5
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_set(True)
    return made
