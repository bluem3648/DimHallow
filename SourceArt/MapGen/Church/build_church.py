"""Builds the abandoned church module meshes (L grade, 60 m slot). Entrance (tower door) faces +X.

Run inside Blender after loading mapgen_blender.py:
    exec(open(r"<repo>/SourceArt/MapGen/Church/build_church.py", encoding="utf-8").read())
    build_all()
All sizes are UE cm.
"""
import math
import random

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Church"

# nave: X -1100..1100, Y +-550 (outer face), walls 60 thick
NX0, NX1, NY = -1100, 1100, 550
T = 60
EAVE, RIDGE = 780, 1350
# tower: X 1100..1600, Y +-250
TX0, TX1, TY = 1100, 1600, 250
TOWER_H = 2000

WIN_X = (-800, -400, 0, 400, 800)
WIN_HALF, WIN_SILL, WIN_TOP, WIN_ARCH = 70, 250, 540, 130


def opening_top(off, half, top, arch):
    """Pointed arch: opening top height at horizontal offset from the opening centre."""
    return top + arch * max(0.0, 1 - (abs(off) / half) ** 1.4)


def wall(b, rnd, axis, fixed, lo, hi, top_fn, openings, mat="M_Stone", col=40, thick=T):
    """Wall built from vertical columns so pointed openings and broken tops are easy.
    axis 'x': runs along X at y=fixed; 'y': runs along Y at x=fixed.
    openings: list of (centre, half, sill, top, arch)."""
    a = lo
    while a < hi - 1:
        a1 = min(a + col, hi)
        c = (a + a1) / 2
        top = top_fn(c)
        spans = [(0, top)]
        for oc, oh, sill, otop, arch in openings:
            if abs(c - oc) < oh:
                cut_top = opening_top(c - oc, oh, otop, arch)
                new = []
                for s0, s1 in spans:
                    if cut_top <= s0 or sill >= s1:
                        new.append((s0, s1))
                        continue
                    if sill > s0:
                        new.append((s0, sill))
                    if cut_top < s1:
                        new.append((cut_top, s1))
                spans = new
        for s0, s1 in spans:
            if s1 - s0 < 5:
                continue
            j = rnd.uniform(-1.5, 1.5)
            if axis == "x":
                b.box((c, fixed + j, (s0 + s1) / 2), (a1 - a, thick, s1 - s0), mat, world_uv=True)
            else:
                b.box((fixed + j, c, (s0 + s1) / 2), (thick, a1 - a, s1 - s0), mat, world_uv=True)
        a = a1


def broken_top(base, rnd, x0, x1, low, seed_shift=0.0):
    """Returns a top function that drops to a jagged low height between x0 and x1."""
    jag = {}

    def f(c):
        if x0 < c < x1:
            k = int(c // 40)
            if k not in jag:
                edge = min(c - x0, x1 - c) / 150.0
                jag[k] = low + rnd.uniform(-60, 80) + min(1.0, edge) * (base - low) * 0.6
            return min(base, jag[k])
        return base
    return f


def build_church(rnd):
    # M_Stone = nave walls (MI_Wall_Rubble), M_WallTower = tower walls (MI_Wall_Ashlar). New slots go at the end
    # so the slot indices already set up in UE stay the same.
    b = Builder("SM_Church_Main", ["M_Stone", "M_StoneDark", "M_Wood", "M_Roof", "M_Metal", "M_WallTower"])
    # floor
    b.box(((NX0 + TX1) / 2, 0, 5), (TX1 - NX0 + 40, 2 * NY + 40, 10), "M_StoneDark")
    # side walls with tall pointed windows; the south wall has a collapsed stretch
    wins = [(x, WIN_HALF, WIN_SILL, WIN_TOP, WIN_ARCH) for x in WIN_X]
    wall(b, rnd, "x", NY - T / 2, NX0, NX1, lambda c: EAVE, wins)
    wall(b, rnd, "x", -NY + T / 2, NX0, NX1, broken_top(EAVE, rnd, 150, 750, 230), wins)
    # gables
    def gable(c):
        return EAVE + (NY - abs(c)) / NY * (RIDGE - EAVE)
    wall(b, rnd, "y", NX0 + T / 2, -NY, NY, gable, [(0, 110, 300, 650, 160)])          # rose-ish window over the altar
    wall(b, rnd, "y", NX1 - T / 2, -NY, NY, gable, [(0, 160, 0, 420, 140)])           # opening into the tower
    # buttresses
    for x in (-1100, -600, -200, 200, 600, 1100):
        for s in (-1, 1):
            if s == -1 and 150 < x < 750:
                continue
            b.box((x, s * (NY + 30), 280), (80, 70, 560), "M_StoneDark", rot=(0, 0, 0))
            b.box((x, s * (NY + 15), 590), (80, 40, 70), "M_StoneDark")
    # tower
    tw = [(0, 75, 1550, 1800, 90)]
    wall(b, rnd, "y", TX1 - T / 2, -TY, TY, lambda c: TOWER_H, tw + [(0, 110, 0, 330, 90)], mat="M_WallTower")   # front with door
    wall(b, rnd, "y", TX0 + T / 2, -TY, TY, lambda c: TOWER_H, tw + [(0, 160, 0, 420, 140)], mat="M_WallTower")  # back into the nave
    for s in (-1, 1):
        wall(b, rnd, "x", s * (TY - T / 2), TX0, TX1, lambda c: TOWER_H, [((TX0 + TX1) / 2, 75, 1550, 1800, 90)],
             mat="M_WallTower")
    b.box(((TX0 + TX1) / 2, 0, TOWER_H + 15), (TX1 - TX0 + 30, 2 * TY + 30, 30), "M_StoneDark")
    b.box(((TX0 + TX1) / 2, 0, 1500), (TX1 - TX0 - 2 * T, 2 * TY - 2 * T, 15), "M_Wood")      # belfry floor
    # spire: square pyramid and an iron cross, slightly leaning
    b.cyl(((TX0 + TX1) / 2, 0, TOWER_H + 30 + 450), 330, 900, "Z", "M_Roof", seg=4, r2=6, jitter=0.0, rot=(0, 45, 0))
    cx = (TX0 + TX1) / 2 + 20
    b.box((cx, 0, TOWER_H + 1010), (10, 10, 200), "M_Metal", rot=(4, 0, 0))
    b.box((cx, 0, TOWER_H + 1060), (10, 90, 10), "M_Metal", rot=(4, 0, 0))
    # roof: rafters everywhere except the collapsed stretch, boards only on part of it
    pitch = math.degrees(math.atan2(RIDGE - EAVE, NY))
    slope_len = math.hypot(NY + 60, RIDGE - EAVE + 55)
    x = NX0 + 30
    while x < NX1 - 20:
        for s in (-1, 1):
            if s == -1 and 50 < x < 850 and rnd.random() < 0.8:
                continue
            ymid = s * (NY + 60) / 2
            zmid = (EAVE - 55 + RIDGE) / 2
            b.box((x, ymid, zmid), (14, slope_len, 22), "M_Wood", rot=(0, 0, -s * pitch))
        x += 120
    b.box((0, 0, RIDGE - 5), (NX1 - NX0, 18, 25), "M_Wood")
    for s, x0, x1 in ((1, NX0 - 40, 350), (-1, NX0 - 40, -500), (1, 650, NX1 + 10)):
        L = x1 - x0
        ymid = s * (NY + 60) / 2
        zmid = (EAVE - 55 + RIDGE) / 2 + 14
        b.box(((x0 + x1) / 2, ymid, zmid), (L, slope_len, 6), "M_Roof", rot=(0, 0, -s * pitch))
    # front steps
    for k in range(3):
        b.box((TX1 + 60 + k * 40, 0, 10 + (2 - k) * 15 - 7), (40 + (2 - k) * 0, 380, 15 + (2 - k) * 15), "M_StoneDark")
    o = b.finish()
    # collision: walls only up to a sensible height, openings left free
    ucx("SM_Church_Main", 0, ((NX0 + TX1) / 2, 0, 5), (TX1 - NX0 + 40, 2 * NY + 40, 10))
    ucx("SM_Church_Main", 1, (0, NY - T / 2, 400), (NX1 - NX0, T, 800))
    ucx("SM_Church_Main", 2, (-500, -NY + T / 2, 400), (1200, T, 800))
    ucx("SM_Church_Main", 3, (450, -NY + T / 2, 120), (600, T, 240))
    ucx("SM_Church_Main", 4, (950, -NY + T / 2, 400), (300, T, 800))
    ucx("SM_Church_Main", 5, (NX0 + T / 2, 0, 600), (T, 2 * NY, 1200))
    for i, s in enumerate((-1, 1)):
        ucx("SM_Church_Main", 6 + i, (NX1 - T / 2, s * 355, 600), (T, 390, 1200))
        ucx("SM_Church_Main", 8 + i, (TX1 - T / 2, s * 180, 1000), (T, 140, 2000))
        ucx("SM_Church_Main", 10 + i, ((TX0 + TX1) / 2, s * (TY - T / 2), 1000), (TX1 - TX0, T, 2000))
    ucx("SM_Church_Main", 12, (TX1 - T / 2, 0, 1170), (T, 220, 1660))
    ucx("SM_Church_Main", 13, (NX1 - T / 2, 0, 860), (T, 320, 880))
    return o


def build_door():
    b = Builder("SM_Church_Door", ["M_Wood", "M_Metal"])
    y = 0
    while y < 105:
        b.box((0, y + 10, 160), (6, 19, 320), "M_Wood")
        y += 21
    for z in (60, 260):
        b.box((-4, 52, z), (3, 105, 12), "M_Metal")
    b.torus((-8, 85, 150), 8, 1.5, "M_Metal", seg=10, ring=4, rot=(0, 0, 90))
    o = b.finish()
    ucx("SM_Church_Door", 0, (0, 52, 160), (10, 105, 320))
    return o


def build_pew(rnd, broken=False):
    name = "SM_Church_PewBroken" if broken else "SM_Church_Pew"
    b = Builder(name, ["M_Wood"])
    L = 300 if not broken else 170
    b.box((0, 0, 45), (L, 42, 5), "M_Wood")
    b.box((0, -20, 75), (L, 5, 55), "M_Wood", rot=(-8, 0, 0))
    for x in ((-L / 2 + 10, L / 2 - 10) if not broken else (-L / 2 + 10,)):
        b.box((x, 0, 40), (6, 46, 80), "M_Wood")
    if broken:
        b.box((L / 2 + 40, 5, 6), (110, 40, 5), "M_Wood", rot=(0, 18, 4))
        b.box((L / 2 + 20, -40, 10), (90, 5, 40), "M_Wood", rot=(0, -10, 80))
    o = b.finish()
    ucx(name, 0, (0, 0, 45), (L, 50, 90))
    return o


def build_altar():
    b = Builder("SM_Church_Altar", ["M_StoneDark", "M_Wood", "M_Metal"])
    b.box((0, 0, 15), (260, 420, 30), "M_StoneDark")
    b.box((0, 0, 75), (90, 220, 90), "M_StoneDark")
    b.box((0, 0, 124), (110, 240, 8), "M_StoneDark")
    b.box((-30, 0, 240), (10, 12, 210), "M_Wood")
    b.box((-30, 0, 300), (10, 110, 12), "M_Wood")
    for y in (-80, 80):
        b.cyl((10, y, 140), 4, 30, "Z", "M_Metal", seg=8)
    o = b.finish()
    ucx("SM_Church_Altar", 0, (0, 0, 64), (110, 240, 128))
    return o


def build_graves(rnd):
    made = []
    a = Builder("SM_Church_GraveA", ["M_Stone"])
    a.box((0, 0, 50), (16, 60, 100), "M_Stone")
    a.cyl((0, 0, 100), 30, 16, "X", "M_Stone", seg=12, jitter=0.0)
    a.box((10, 0, 0), (180, 70, 8), "M_Stone")
    made.append(a.finish())
    ucx("SM_Church_GraveA", 0, (0, 0, 60), (18, 62, 130))
    c = Builder("SM_Church_GraveCross", ["M_Stone"])
    c.box((0, 0, 70), (14, 16, 140), "M_Stone")
    c.box((0, 0, 105), (14, 70, 14), "M_Stone")
    c.box((0, 0, 8), (40, 40, 16), "M_Stone")
    made.append(c.finish())
    ucx("SM_Church_GraveCross", 0, (0, 0, 70), (20, 70, 140))
    o = Builder("SM_Church_GraveObelisk", ["M_Stone"])
    o.box((0, 0, 20), (70, 70, 40), "M_Stone")
    o.cyl((0, 0, 140), 22, 200, "Z", "M_Stone", seg=4, r2=12, jitter=0.0, rot=(0, 45, 0))
    o.cyl((0, 0, 250), 13, 20, "Z", "M_Stone", seg=4, r2=1, jitter=0.0, rot=(0, 45, 0))
    made.append(o.finish())
    ucx("SM_Church_GraveObelisk", 0, (0, 0, 130), (70, 70, 260))
    return made


def build_iron_fence(rnd):
    b = Builder("SM_Church_IronFence", ["M_Metal", "M_StoneDark"])
    for y in (-150, 150):
        b.box((0, y, 70), (25, 25, 140), "M_StoneDark")
    for z in (30, 110):
        b.box((0, 0, z), (4, 280, 4), "M_Metal")
    y = -130
    while y <= 130:
        if rnd.random() > 0.12:
            lean = rnd.uniform(-6, 6)
            b.box((0, y, 65), (3, 3, 130), "M_Metal", rot=(0, 0, lean))
            b.cyl((0, y + math.sin(math.radians(lean)) * 65, 134), 4, 10, "Z", "M_Metal", seg=4, r2=0.5, jitter=0.0)
        y += 16
    o = b.finish()
    ucx("SM_Church_IronFence", 0, (0, 0, 70), (25, 300, 140))
    return o


def build_rubble(rnd):
    b = Builder("SM_Church_Rubble", ["M_Stone", "M_Wood"])
    for k in range(40):
        a = rnd.uniform(0, 2 * math.pi)
        d = rnd.uniform(0, 220) ** 0.9
        h = max(0, 70 - d * 0.3) * rnd.uniform(0.3, 1)
        b.box((math.cos(a) * d * 1.4, math.sin(a) * d, h + 12), (rnd.uniform(30, 60), rnd.uniform(25, 40), rnd.uniform(20, 30)),
              "M_Stone", rot=(rnd.uniform(-30, 30), rnd.uniform(0, 360), rnd.uniform(-30, 30)))
    for k in range(4):
        b.box((rnd.uniform(-150, 150), rnd.uniform(-80, 80), 40), (rnd.uniform(250, 450), 16, 22), "M_Wood",
              rot=(rnd.uniform(-20, 20), rnd.uniform(0, 180), rnd.uniform(-10, 10)))
    o = b.finish()
    ucx("SM_Church_Rubble", 0, (0, 0, 30), (500, 320, 60))
    return o


def build_bell():
    b = Builder("SM_Church_Bell", ["M_Metal", "M_Wood"])
    b.cyl((0, 0, 60), 55, 110, "Z", "M_Metal", seg=16, r2=30, jitter=0.0)
    b.cyl((0, 0, 4), 62, 8, "Z", "M_Metal", seg=16, jitter=0.0)
    b.box((0, 0, 140), (30, 20, 50), "M_Wood")
    o = b.finish()
    ucx("SM_Church_Bell", 0, (0, 0, 60), (120, 120, 120))
    return o


NAMES = ["SM_Church_Main", "SM_Church_Door", "SM_Church_Pew", "SM_Church_PewBroken", "SM_Church_Altar",
         "SM_Church_GraveA", "SM_Church_GraveCross", "SM_Church_GraveObelisk", "SM_Church_IronFence",
         "SM_Church_Rubble", "SM_Church_Bell"]


def build_all():
    for o in [o for o in bpy.data.objects if o.name.startswith(("SM_Church_", "UCX_SM_Church_"))]:
        bpy.data.objects.remove(o, do_unlink=True)
    rnd = random.Random(666)
    random.seed(666)
    made = [build_church(rnd), build_door(), build_pew(rnd), build_pew(rnd, True), build_altar(),
            *build_graves(rnd), build_iron_fence(rnd), build_rubble(rnd), build_bell()]
    # the bell is the only "tilted" piece: it lies on its side as a prop, rotated when placed
    x = 0.0
    for o in made:
        o.location = (x, 0, 0)
        x += o.dimensions.x + 2
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_set(True)
    return made
