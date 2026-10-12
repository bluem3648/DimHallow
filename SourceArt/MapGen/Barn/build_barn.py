"""Builds the barn module meshes (L grade, 60 m slot). Main doors face +X.

Run inside Blender after loading mapgen_blender.py:
    exec(open(r"<repo>/SourceArt/MapGen/Barn/build_barn.py", encoding="utf-8").read())
    build_all()
All sizes are UE cm. Material slot names are mapped to UE material instances in the import step.
"""
import math
import random

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Barn"

# barn footprint: 20 m along X, 12 m along Y
HX, HY = 1000, 600
EAVE, KNEE_Y, KNEE_Z, RIDGE = 500, 420, 800, 960
FLOOR = 20


def profile(y):
    """Gambrel gable height at |y| (top of the gable wall)."""
    a = abs(y)
    if a >= KNEE_Y:
        return EAVE + (HY - a) / (HY - KNEE_Y) * (KNEE_Z - EAVE)
    return KNEE_Z + (KNEE_Y - a) / KNEE_Y * (RIDGE - KNEE_Z)


def plank_run(b, axis, fixed, lo, hi, top_fn, openings, rnd, missing=0.06):
    """Vertical board-and-batten planks along one wall.
    axis 'x': wall runs along X at y=fixed; 'y': wall runs along Y at x=fixed.
    openings: list of (a0, a1, z0, z1) holes in wall coordinates."""
    w = 30
    a = lo
    while a < hi:
        a1 = min(a + w, hi)
        c = (a + a1) / 2
        top = top_fn(c)
        if rnd.random() < missing:
            a += w
            continue
        # cut the plank around openings
        segs = [(FLOOR, top)]
        for o0, o1, z0, z1 in openings:
            if o0 < c < o1:
                new = []
                for s0, s1 in segs:
                    if z1 <= s0 or z0 >= s1:
                        new.append((s0, s1))
                        continue
                    if z0 > s0:
                        new.append((s0, z0))
                    if z1 < s1:
                        new.append((z1, s1))
                segs = new
        for s0, s1 in segs:
            if rnd.random() < 0.05 and s0 == FLOOR:
                s0 += rnd.uniform(30, 90)  # rotted bottom
            if s1 - s0 < 8:
                continue
            zc, h = (s0 + s1) / 2, s1 - s0
            if axis == "x":
                b.box((c, fixed, zc), (a1 - a - 1.5, 4, h), "M_BarnWall")
                b.box((a1, fixed + (3 if fixed > 0 else -3), zc), (7, 3, h), "M_BarnWall")
            else:
                b.box((fixed, c, zc), (4, a1 - a - 1.5, h), "M_BarnWall")
                b.box((fixed + (3 if fixed > 0 else -3), a1, zc), (3, 7, h), "M_BarnWall")
        a += w


def roof_panel(b, p0, p1, length, rnd, skip=0.08, side_sign=1):
    """Corrugated-looking strips between two (y, z) points, running along X."""
    (y0, z0), (y1, z1) = p0, p1
    roll = math.degrees(math.atan2(z1 - z0, y1 - y0))
    span = math.hypot(y1 - y0, z1 - z0)
    yc, zc = (y0 + y1) / 2, (z0 + z1) / 2
    x = -length / 2
    while x < length / 2:
        sw = 95
        if rnd.random() > skip:
            sag = rnd.uniform(-2, 2)
            b.box((x + sw / 2, yc, zc + sag), (sw - 2, span, 3), "M_RoofMetal", rot=(rnd.uniform(-0.6, 0.6), 0, roll))
            for k in range(4):  # ribs
                b.box((x + 12 + k * 24, yc, zc + 2.5 + sag), (4, span, 3), "M_RoofMetal", rot=(0, 0, roll))
        x += sw


def build_barn(rnd):
    b = Builder("SM_Barn_Main", ["M_BarnWall", "M_BarnTrim", "M_RoofMetal", "M_Concrete"])
    b.box((0, 0, FLOOR / 2), (2 * HX + 40, 2 * HY + 40, FLOOR), "M_Concrete")
    # side walls with two small windows each
    win = [(-500, -420, 280, 360), (300, 380, 280, 360)]
    plank_run(b, "x", HY, -HX, HX, lambda c: EAVE, win, rnd)
    plank_run(b, "x", -HY, -HX, HX, lambda c: EAVE, win, rnd)
    # front gable (+X): big door and a hay door above it
    plank_run(b, "y", HX, -HY, HY, profile, [(-210, 210, 0, 460), (-90, 90, 600, 780)], rnd, missing=0.04)
    # back gable (-X): small man door
    plank_run(b, "y", -HX, -HY, HY, profile, [(-360, -250, 0, 220)], rnd, missing=0.08)
    # frame: corner posts, plates, door header and sliding-door track
    for x in (-HX, HX):
        for y in (-HY, HY):
            b.box((x, y, (FLOOR + EAVE) / 2), (22, 22, EAVE - FLOOR), "M_BarnTrim")
    for y in (-HY, HY):
        b.box((0, y, EAVE), (2 * HX + 20, 24, 18), "M_BarnTrim")
    b.box((HX + 6, 0, 470), (14, 2 * HY, 16), "M_BarnTrim")
    b.box((HX + 14, 0, 485), (6, 2 * HY + 200, 8), "M_RoofMetal")
    for y in (-215, 215):
        b.box((HX + 4, y, 240), (18, 16, 440), "M_BarnTrim")
    # interior frame: posts under the knee, tie beams, knee braces
    for x in range(-800, 801, 400):
        for y in (-KNEE_Y, KNEE_Y):
            b.box((x, y, (FLOOR + KNEE_Z) / 2), (20, 20, KNEE_Z - FLOOR), "M_BarnTrim")
        b.box((x, 0, EAVE), (16, 2 * HY, 22), "M_BarnTrim")
        b.box((x, 0, KNEE_Z), (16, 2 * KNEE_Y, 18), "M_BarnTrim")
        for s in (-1, 1):
            b.box((x, s * 510, 440), (12, 130, 12), "M_BarnTrim", rot=(0, 0, s * 45))
    # ridge beam and roof
    b.box((0, 0, RIDGE - 12), (2 * HX + 100, 18, 20), "M_BarnTrim")
    L = 2 * HX + 100
    for s in (1, -1):
        roof_panel(b, (s * (HY + 50), EAVE - 30), (s * KNEE_Y, KNEE_Z), L, rnd)
        roof_panel(b, (s * KNEE_Y, KNEE_Z), (0, RIDGE), L, rnd)
    b.box((0, 0, RIDGE + 6), (L, 50, 4), "M_RoofMetal")
    # stalls: partitions every 3 m on both sides, front 4.5 m left open
    for x in range(-850, 451, 300):
        for s in (-1, 1):
            for z in (45, 90, 135):
                if rnd.random() < 0.1:
                    continue
                b.box((x, s * 425, z), (6, 350, 18), "M_BarnTrim", rot=(rnd.uniform(-1.5, 1.5), 0, 0))
            b.box((x, s * 250, 80), (14, 14, 160), "M_BarnTrim")
    # back stall gates, some swung open
    for x in range(-700, 451, 300):
        for s in (-1, 1):
            ang = rnd.choice([0, 0, 35, 70])
            for z in (60, 110):
                off = 75
                cx = x + off * math.cos(math.radians(ang))
                cy = s * 250 + s * off * math.sin(math.radians(ang))
                b.box((cx, cy, z), (150, 5, 14), "M_BarnTrim", rot=(0, s * ang, 0))
    o = b.finish()
    # collision
    ucx("SM_Barn_Main", 0, (0, 0, FLOOR / 2), (2 * HX + 40, 2 * HY + 40, FLOOR))
    ucx("SM_Barn_Main", 1, (0, HY, 260), (2 * HX, 20, 500))
    ucx("SM_Barn_Main", 2, (0, -HY, 260), (2 * HX, 20, 500))
    ucx("SM_Barn_Main", 3, (-HX, 0, 480), (20, 2 * HY, 960))
    ucx("SM_Barn_Main", 4, (HX, -410, 480), (20, 380, 960))
    ucx("SM_Barn_Main", 5, (HX, 410, 480), (20, 380, 960))
    ucx("SM_Barn_Main", 6, (HX, 0, 715), (20, 440, 510))
    for i, s in enumerate((1, -1)):
        r1 = math.degrees(math.atan2(KNEE_Z - EAVE, s * (KNEE_Y - HY)))
        ucx("SM_Barn_Main", 7 + i, (0, s * 510, 650), (2 * HX + 100, 360, 10), rot=(0, 0, r1))
        r2 = math.degrees(math.atan2(RIDGE - KNEE_Z, -s * KNEE_Y))
        ucx("SM_Barn_Main", 9 + i, (0, s * 210, 880), (2 * HX + 100, 450, 10), rot=(0, 0, r2))
    n = 11
    for x in range(-850, 451, 300):
        for s in (-1, 1):
            ucx("SM_Barn_Main", n, (x, s * 425, 80), (8, 350, 160))
            n += 1
    return o


def build_door(rnd):
    """One sliding door leaf, 2.2 x 4.6 m, origin at the bottom centre."""
    b = Builder("SM_Barn_Door", ["M_BarnWall", "M_BarnTrim"])
    y = -110
    while y < 110:
        b.box((0, y + 13, 230), (5, 25, 460 - rnd.uniform(0, 10)), "M_BarnWall")
        y += 27
    for z in (30, 230, 430):
        b.box((-5, 0, z), (5, 220, 20), "M_BarnTrim")
    for s in (-1, 1):
        b.box((-5, s * 0, 130 + (1 - s) * 100), (5, 20, 230), "M_BarnTrim", rot=(0, 0, s * 47))
    o = b.finish()
    ucx("SM_Barn_Door", 0, (0, 0, 230), (12, 220, 460))
    return o


def build_silo():
    b = Builder("SM_Barn_Silo", ["M_Metal", "M_RoofMetal", "M_Concrete"])
    R, H = 250, 1200
    b.box((0, 0, 15), (560, 560, 30), "M_Concrete")
    b.cyl((0, 0, 30 + H / 2), R, H, "Z", "M_Metal", seg=28, jitter=0.0)
    for z in range(90, H, 60):
        b.cyl((0, 0, 30 + z), R + 3, 6, "Z", "M_RoofMetal", seg=28, jitter=0.0)
    b.cyl((0, 0, 30 + H + 90), R + 20, 180, "Z", "M_RoofMetal", seg=28, jitter=0.0, r2=25)
    # ladder up the +X side
    for s in (-1, 1):
        b.box((R + 30, s * 25, 30 + H / 2), (6, 6, H), "M_RoofMetal")
    for z in range(60, H, 40):
        b.box((R + 30, 0, 30 + z), (5, 50, 4), "M_RoofMetal")
    o = b.finish()
    ucx("SM_Barn_Silo", 0, (0, 0, 30 + H / 2), (2 * R * 0.9, 2 * R * 0.9, H))
    ucx("SM_Barn_Silo", 1, (0, 0, 15), (560, 560, 30))
    return o


def build_hay():
    rb = Builder("SM_Barn_HayRound", ["M_Hay"])
    rb.cyl((0, 0, 75), 75, 120, "Y", "M_Hay", seg=16, jitter=0.03)
    o1 = rb.finish()
    ucx("SM_Barn_HayRound", 0, (0, 0, 75), (140, 120, 150))
    sb = Builder("SM_Barn_HaySquare", ["M_Hay"])
    sb.box((0, 0, 20), (90, 45, 40), "M_Hay")
    for x in (-25, 25):
        sb.box((x, 0, 20), (2, 46, 41), "M_BarnTrim") if False else None
    o2 = sb.finish()
    ucx("SM_Barn_HaySquare", 0, (0, 0, 20), (90, 45, 40))
    return o1, o2


def build_fence(rnd):
    """Split-rail fence section, 3 m along Y."""
    b = Builder("SM_Barn_FenceRail", ["M_BarnTrim"])
    for y in (-150, 150):
        b.cyl((0, y, 65), 7, 130, "Z", "M_BarnTrim", seg=6)
    for z in (40, 80, 115):
        b.box((0, 0, z + rnd.uniform(-4, 4)), (9, 300, 11), "M_BarnTrim", rot=(0, rnd.uniform(-1, 1), rnd.uniform(-1.5, 1.5)))
    o = b.finish()
    ucx("SM_Barn_FenceRail", 0, (0, 0, 65), (14, 300, 130))
    return o


def build_tractor():
    b = Builder("SM_Barn_Tractor", ["M_Paint", "M_Rubber", "M_Metal"])
    b.box((40, 0, 110), (200, 70, 60), "M_Paint")               # hood
    b.box((-70, 0, 105), (80, 90, 70), "M_Paint")                # body
    b.box((-100, 0, 160), (40, 50, 8), "M_Metal")                # seat
    b.box((-120, 0, 190), (8, 50, 50), "M_Metal")
    b.cyl((-30, 0, 175), 3, 60, "Z", "M_Metal", rot=(0, 0, 0))   # steering column
    b.torus((-25, 0, 205), 18, 2, "M_Metal", seg=12, ring=4, rot=(25, 0, 0))
    b.cyl((120, 20, 190), 5, 90, "Z", "M_Metal")                  # exhaust
    for s in (-1, 1):
        b.torus((-90, s * 85, 75), 52, 20, "M_Rubber", seg=18, ring=8, rot=(0, 0, 90))
        b.cyl((-90, s * 85, 75), 40, 20, "Y", "M_Metal", seg=14, jitter=0.0)
        b.torus((95, s * 55, 38), 26, 11, "M_Rubber", seg=14, ring=6, rot=(0, 0, 90))
        b.box((-90, s * 85, 140), (130, 40, 5), "M_Paint", rot=(0, 0, 0))  # fenders
    b.cyl((-90, 0, 75), 6, 180, "Y", "M_Metal")
    b.cyl((95, 0, 38), 5, 120, "Y", "M_Metal")
    o = b.finish()
    ucx("SM_Barn_Tractor", 0, (0, 0, 100), (330, 220, 200))
    return o


def build_wagon(rnd):
    b = Builder("SM_Barn_Wagon", ["M_BarnTrim", "M_Metal", "M_Hay"])
    b.box((0, 0, 85), (380, 180, 10), "M_BarnTrim")
    for s in (-1, 1):
        b.box((0, s * 88, 115), (380, 5, 50), "M_BarnTrim")
    b.box((-188, 0, 115), (5, 180, 50), "M_BarnTrim")
    for x in (-120, 120):
        for s in (-1, 1):
            b.torus((x, s * 100, 50), 42, 5, "M_Metal", seg=16, ring=4, rot=(0, 0, 90))
            for k in range(6):
                b.box((x, s * 100, 50), (4, 3, 84), "M_BarnTrim", rot=(k * 30, 0, 0) if False else (0, 0, 0)) if False else None
            b.cyl((x, s * 100, 50), 9, 12, "Y", "M_BarnTrim")
    b.box((280, 0, 60), (200, 8, 8), "M_BarnTrim", rot=(14, 0, 0))   # tongue on the ground
    b.box((0, 0, 115), (300, 160, 50), "M_Hay")                         # spilled load
    o = b.finish()
    ucx("SM_Barn_Wagon", 0, (0, 0, 80), (380, 200, 160))
    return o


def build_trough():
    b = Builder("SM_Barn_Trough", ["M_Metal"])
    b.box((0, 0, 4), (200, 60, 8), "M_Metal")
    for s in (-1, 1):
        b.box((0, s * 28, 30), (200, 4, 52), "M_Metal")
        b.box((s * 98, 0, 30), (4, 60, 52), "M_Metal")
    o = b.finish()
    ucx("SM_Barn_Trough", 0, (0, 0, 28), (200, 60, 56))
    return o


NAMES = ["SM_Barn_Main", "SM_Barn_Door", "SM_Barn_Silo", "SM_Barn_HayRound", "SM_Barn_HaySquare",
         "SM_Barn_FenceRail", "SM_Barn_Tractor", "SM_Barn_Wagon", "SM_Barn_Trough"]


def build_all():
    for o in [o for o in bpy.data.objects if o.name.startswith(("SM_Barn_", "UCX_SM_Barn_"))]:
        bpy.data.objects.remove(o, do_unlink=True)
    rnd = random.Random(2024)
    random.seed(2024)
    made = [build_barn(rnd), build_door(rnd), build_silo(), *build_hay(), build_fence(rnd), build_tractor(),
            build_wagon(rnd), build_trough()]
    x = 0.0
    for o in made:
        o.location = (x, 0, 0)
        x += o.dimensions.x + 2
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_set(True)
    return made
