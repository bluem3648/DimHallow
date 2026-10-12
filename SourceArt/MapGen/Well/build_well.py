"""Builds the well module meshes (S grade, 20 m slot). The stepping-stone path leads in from +X.

Run inside Blender after loading mapgen_blender.py:
    exec(open(r"<repo>/SourceArt/MapGen/Well/build_well.py", encoding="utf-8").read())
    build_all()
All sizes are UE cm.
"""
import math
import random

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Well"
R_WALL = 78          # stone ring centre radius
WALL_TOP = 92


def stone_ring(b, rnd, radius, z, h, n, thick, mat, phase=0.0, jitter=1.0):
    for i in range(n):
        a = 2 * math.pi * (i + phase) / n + rnd.uniform(-0.04, 0.04) * jitter
        tang = 2 * math.pi * radius / n * rnd.uniform(0.82, 0.97)
        r = radius + rnd.uniform(-2.5, 2.5) * jitter
        b.box((r * math.cos(a), r * math.sin(a), z + rnd.uniform(-1.5, 1.5) * jitter),
              (thick * rnd.uniform(0.85, 1.1), tang, h * rnd.uniform(0.85, 1.1)), mat,
              rot=(rnd.uniform(-3, 3) * jitter, math.degrees(a) + rnd.uniform(-4, 4) * jitter, rnd.uniform(-3, 3) * jitter))


def build_well(rnd):
    b = Builder("SM_Well_Main", ["M_Stone", "M_Wood", "M_Rope", "M_Metal", "M_Void"])
    # stone shaft: three hidden courses below ground, five above, then a cap course
    for k in range(-3, 5):
        stone_ring(b, rnd, R_WALL, 8 + k * 17, 16, 14, 26, "M_Stone", phase=0.5 * (k % 2))
    stone_ring(b, rnd, R_WALL + 2, WALL_TOP - 4, 9, 12, 36, "M_Stone", phase=0.25)
    # a few fallen top stones on the ground
    for i in range(3):
        a = rnd.uniform(0, 2 * math.pi)
        d = rnd.uniform(110, 160)
        b.box((d * math.cos(a), d * math.sin(a), 6), (30, 22, 12), "M_Stone", rot=(rnd.uniform(-8, 8), rnd.uniform(0, 360), rnd.uniform(-8, 8)))
    # black void inside the shaft (the ground plane would otherwise show through)
    b.cyl((0, 0, 4), R_WALL - 10, 4, "Z", "M_Void", seg=16, jitter=0.0)
    # posts, axle and crank
    for s in (-1, 1):
        b.box((0, s * 92, 140), (16, 16, 280), "M_Wood", rot=(0, 0, s * rnd.uniform(-2, 2)))
    b.cyl((0, 0, 200), 7, 200, "Y", "M_Wood", seg=8)
    b.box((0, 110, 200), (4, 4, 40), "M_Metal")
    b.box((0, 114, 180), (4, 30, 4), "M_Metal")
    b.cyl((0, 132, 180), 3, 20, "Y", "M_Wood", seg=6)
    # rope wound on the axle, hanging into the well
    b.cyl((0, -10, 200), 10, 40, "Y", "M_Rope", seg=10)
    b.tube([(0, -10, 192), (4, -12, 140), (2, -8, 80), (-3, -10, 20)], [1.4, 1.4, 1.4, 1.4], "M_Rope", seg=5)
    # small gable roof (ridge along Y, 37 degree slopes), one board missing
    for side in (-1, 1):
        k = 0
        d = 8
        while d < 115:
            if not (side == 1 and k == 3):
                b.box((side * d, 0, 300 - d * 0.75), (15, 230, 3), "M_Wood", rot=(-37 * side, 0, 0))
            d += 15.5
            k += 1
        for y in (-110, 110):
            b.box((side * 58, y, 293 - 58 * 0.75), (120, 8, 9), "M_Wood", rot=(-37 * side, 0, 0))
    b.box((0, 0, 302), (10, 240, 10), "M_Wood")
    for y in (-110, 110):
        b.box((0, y, 262), (150, 6, 8), "M_Wood")
    # broken lid: two boards across the opening, one snapped and tilted
    b.box((-20, 0, WALL_TOP + 2), (24, 170, 4), "M_Wood", rot=(0, 3, 0))
    b.box((10, 30, WALL_TOP + 2), (24, 110, 4), "M_Wood", rot=(0, -4, 0))
    b.box((40, -40, WALL_TOP - 10), (24, 80, 4), "M_Wood", rot=(0, 10, 28))
    o = b.finish()
    ucx("SM_Well_Main", 0, (0, 0, WALL_TOP / 2), (2 * R_WALL + 26, 2 * R_WALL + 26, WALL_TOP))
    for i, s in enumerate((-1, 1)):
        ucx("SM_Well_Main", 1 + i, (0, s * 92, 140), (16, 16, 280))
    return o


def build_bucket():
    b = Builder("SM_Well_Bucket", ["M_Wood", "M_Metal"])
    b.cyl((0, 0, 16), 16, 32, "Z", "M_Wood", seg=12, jitter=0.0, r2=20)
    for z in (6, 26):
        b.cyl((0, 0, z), 17 + (z - 6) * 0.15, 3, "Z", "M_Metal", seg=12, jitter=0.0)
    b.torus((0, 0, 40), 18, 1, "M_Metal", seg=12, ring=4, rot=(0, 0, 90))
    o = b.finish()
    ucx("SM_Well_Bucket", 0, (0, 0, 18), (40, 40, 36))
    return o


def build_picket(rnd):
    """Picket fence section, 2 m along Y, pointed pickets, a couple missing."""
    b = Builder("SM_Well_Picket", ["M_Wood"])
    for y in (-100, 100):
        b.box((0, y, 55), (9, 9, 110), "M_Wood")
    for z in (30, 80):
        b.box((-6, 0, z), (4, 205, 8), "M_Wood", rot=(0, 0, rnd.uniform(-1.5, 1.5)))
    y = -85
    while y <= 85:
        if rnd.random() > 0.2:
            h = rnd.uniform(95, 115)
            b.box((-10, y, h / 2), (3, 10, h), "M_Wood", rot=(rnd.uniform(-3, 3), 0, rnd.uniform(-3, 3)))
            b.box((-10, y, h + 2), (3, 7, 7), "M_Wood", rot=(0, 0, 45))
        y += 21
    o = b.finish()
    ucx("SM_Well_Picket", 0, (-4, 0, 55), (16, 200, 110))
    return o


def build_log(rnd):
    b = Builder("SM_Well_Log", ["M_Bark", "M_EndGrain"])
    pts = [(-150, 0, 22), (-50, 3, 21), (50, -2, 20), (150, 2, 18)]
    b.tube(pts, [22, 21, 20, 17], "M_Bark", seg=12, cap_mat="M_EndGrain")
    b.tube([(-60, 15, 30), (-20, 60, 55)], [5, 2], "M_Bark", seg=5, cap_mat="M_EndGrain")
    o = b.finish(recalc_normals=False)
    ucx("SM_Well_Log", 0, (0, 0, 20), (300, 44, 40))
    return o


def build_stones(rnd):
    """Stepping-stone path piece, about 3 m along X."""
    b = Builder("SM_Well_Stones", ["M_Stone"])
    x = -140
    while x < 150:
        b.box((x, rnd.uniform(-20, 20), 3), (rnd.uniform(35, 50), rnd.uniform(30, 45), 6), "M_Stone", rot=(rnd.uniform(-3, 3), rnd.uniform(0, 360), rnd.uniform(-3, 3)))
        x += rnd.uniform(55, 70)
    return b.finish()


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
