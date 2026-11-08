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


def _outline(w, h, top, n=10):
    """Convex 2D outline (y, z) of a slab w wide and h tall at the shoulders: top 'round' (half circle),
    'segment' (low arc), 'pointed' (gothic) or 'flat'"""
    pts = [(-w / 2, 0), (w / 2, 0)]
    if top == "flat":
        return pts + [(w / 2, h), (-w / 2, h)]
    for k in range(n + 1):
        t = k / n
        if top == "round":
            a = math.pi * t
            pts.append((w / 2 * math.cos(a), h + w / 2 * math.sin(a)))
        elif top == "segment":
            a = math.radians(30 + 120 * t)
            R = w / 2 / math.sin(math.radians(60))
            pts.append((R * math.cos(a), h + R * (math.sin(a) - math.sin(math.radians(30)))))
        else:  # pointed: two arcs of radius w meeting on the centre line
            if t <= 0.5:
                a = math.radians(60 * (t / 0.5))
                pts.append((-w / 2 + w * math.cos(a), h + w * math.sin(a)))
            else:
                a = math.radians(180 - 60 * ((1 - t) / 0.5))
                pts.append((w / 2 + w * math.cos(a), h + w * math.sin(a)))
    return pts


def _slab(b, c, outline, t, mat, bev=1.5, rot=None, rnd=None, chip=0.0):
    """Extrude a convex (y, z) outline t thick along X with chamfered edges. chip: random dents (cm) on the
    outline so old stones are not perfectly crisp"""
    ys = [p[0] for p in outline]
    zs = [p[1] for p in outline]
    cy, cz = (max(ys) + min(ys)) / 2, (max(zs) + min(zs)) / 2
    pts = []
    for (y, z) in outline:
        if rnd and chip:
            y += rnd.uniform(-chip, chip)
            z += rnd.uniform(-chip, 0) if z > 1 else 0
        for x, s in ((t / 2, bev), (t / 2 - bev, 0), (-t / 2 + bev, 0), (-t / 2, bev)):
            dy, dz = y - cy, z - cz
            L = math.hypot(dy, dz) or 1
            k = max(L - s, 0) / L
            zz = cz + dz * k if z > 0.5 else z      # keep the bottom flat on the ground
            pts.append((x, cy + dy * k, zz))
    b.hull(pts, mat, c=c, rot=rot)


def build_pew(rnd, broken=False):
    """Old oak pew facing +Y: shaped end panels, a seat with a rounded front, three back boards leaning back,
    a capping rail and a hymn-book shelf on the back. The broken one has lost an end: the seat and back
    snapped, the free end sagging to the floor, boards lying beside it"""
    name = "SM_Church_PewBroken" if broken else "SM_Church_Pew"
    rnd = random.Random(301 if broken else 300)
    b = Builder(name, ["M_Wood"])
    L = 300 if not broken else 170
    end = [(-23, 0), (23, 0), (23, 62), (21, 68), (16, 70), (2, 72), (-16, 104), (-20, 106), (-23, 104)]
    ends = (-L / 2 + 3, L / 2 - 3) if not broken else (-L / 2 + 3,)
    for x in ends:
        _slab(b, (x, 0, 0), end, 6, "M_Wood", bev=1.2, rnd=rnd, chip=0.4)
        b.chamfer_box((x, 0, 2), (9, 48, 4), "M_Wood", bev=0.8)                         # foot rail
    def seat(x0, x1, sag=0.0):
        ln = x1 - x0
        b.round_box(((x0 + x1) / 2, 3, 44 - sag / 2), (ln, 40, 4.5), "M_Wood", r=1.8, steps=2,
                    rot=(math.degrees(math.atan2(-sag, ln)), 0, 0))
    def back(x0, x1, sag=0.0):
        ln = x1 - x0
        p = math.degrees(math.atan2(-sag, ln))
        for k, z in enumerate((58, 74, 90)):
            yb = -17 - (z - 50) * 0.17
            b.chamfer_box(((x0 + x1) / 2, yb, z - sag / 2), (ln, 2.6, 15.2), "M_Wood", bev=0.5, rot=(p, 0, -10))
        b.round_box(((x0 + x1) / 2, -21.5, 100 - sag / 2), (ln + 2, 6, 4), "M_Wood", r=1.5, steps=1, rot=(p, 0, 0))
        b.chamfer_box(((x0 + x1) / 2, -26.5, 80 - sag / 2), (ln, 9, 1.8), "M_Wood", bev=0.4, rot=(p, 0, 0))   # book shelf
        b.chamfer_box(((x0 + x1) / 2, -30.5, 82.5 - sag / 2), (ln, 1.2, 5), "M_Wood", bev=0.3, rot=(p, 0, 0))
    if not broken:
        seat(-L / 2 + 6, L / 2 - 6)
        back(-L / 2 + 6, L / 2 - 6)
        b.chamfer_box((0, -6, 18), (L - 12, 4, 8), "M_Wood", bev=0.8)                  # stretcher
        for x in (-50, 50):
            b.chamfer_box((x, 0, 31), (5, 36, 22), "M_Wood", bev=0.6)                  # seat brackets
    else:
        # standing part, then the snapped part dropping to the floor
        seat(-L / 2 + 6, L / 2 - 30)
        back(-L / 2 + 6, L / 2 - 40)
        b.chamfer_box((L / 2 + 22, 2, 25), (110, 40, 4.5), "M_Wood", bev=1.2, rot=(-22, 4, 3))
        b.chamfer_box((L / 2 + 18, -18, 30), (100, 3, 16), "M_Wood", bev=0.5, rot=(-28, -3, -40))
        # splinters at the breaks
        for x0, z0 in ((L / 2 - 30, 44), (L / 2 - 40, 74), (L / 2 - 33, 30)):
            for _ in range(5):
                ln = rnd.uniform(6, 16)
                b.chamfer_box((x0 + ln / 2 - 2, rnd.uniform(-15, 15), z0 + rnd.uniform(-3, 3)), (ln, rnd.uniform(1, 2.5), rnd.uniform(0.8, 2)),
                              "M_Wood", bev=0.2, rot=(rnd.uniform(-20, 20), rnd.uniform(-10, 10), rnd.uniform(-15, 15)))
        # a fallen end panel and loose boards on the floor
        b.chamfer_box((L / 2 + 50, 40, 2), (90, 15, 2.6), "M_Wood", bev=0.5, rot=(0, 18, 3))
        b.chamfer_box((L / 2 + 15, -45, 1.5), (60, 15, 2.6), "M_Wood", bev=0.5, rot=(0, -12, 0))
    o = b.finish(smooth=30)
    ucx(name, 0, (0, 0, 45), (L, 50, 90))
    return o


def build_altar():
    """Stone altar on a two-step dais: moulded mensa overhanging a block with three arched panels on the front,
    a plain wooden cross on a stand behind, two bronze candlesticks"""
    rnd = random.Random(302)
    b = Builder("SM_Church_Altar", ["M_StoneDark", "M_Wood", "M_Metal"])
    b.chamfer_box((0, 0, 7.5), (260, 420, 15), "M_StoneDark", bev=1.5)
    b.chamfer_box((-20, 0, 22.5), (200, 340, 15), "M_StoneDark", bev=1.5)
    b.chamfer_box((0, 0, 38), (100, 230, 6), "M_StoneDark", bev=1.0, taper=(0.97, 0.98))          # plinth
    b.chamfer_box((0, 0, 79), (88, 216, 78), "M_StoneDark", bev=1.0)                                 # block
    b.chamfer_box((0, 0, 120), (104, 236, 4), "M_StoneDark", bev=1.0, taper=(1.03, 1.02))           # moulding
    b.chamfer_box((0, 0, 125.5), (112, 244, 7), "M_StoneDark", bev=1.6)                              # mensa
    for y in (-70, 0, 70):
        _slab(b, (45, y, 46), _outline(46, 44, "round"), 2.0, "M_StoneDark", bev=0.6, rot=(0, 0, 0))
        _slab(b, (46.3, y, 50), _outline(38, 40, "round"), 1.0, "M_StoneDark", bev=0.3)
    for y in (-108, 108):
        b.chamfer_box((44.5, y, 79), (3, 4, 78), "M_StoneDark", bev=0.6)
    # cross on a stand
    b.chamfer_box((-30, 0, 132), (30, 50, 6), "M_Wood", bev=1)
    b.chamfer_box((-30, 0, 236), (9, 11, 206), "M_Wood", bev=1.2)
    b.chamfer_box((-30, 0, 296), (9, 108, 11), "M_Wood", bev=1.2)
    # candlesticks
    stick = [(0, 0), (9, 0), (9, 1.5), (6, 3.5), (2.2, 6), (1.8, 14), (3.2, 16), (1.6, 18), (1.6, 34), (4.5, 36), (4.5, 38),
             (2, 38.5), (2, 44), (0, 44)]
    for y in (-80, 80):
        b.lathe(stick, "M_Metal", c=(15, y, 129), axis="Z", seg=16)
    o = b.finish(smooth=40)
    ucx("SM_Church_Altar", 0, (0, 0, 15), (260, 420, 30))
    ucx("SM_Church_Altar", 1, (0, 0, 80), (112, 244, 100))
    return o


def build_graves(rnd):
    """Gravestones in weathered limestone. GraveA: round-topped headstone on a plinth at the head of a
    kerbed plot (+X) with a cracked ledger stone sunk inside. GraveCross: Latin cross with chamfered,
    flared arms on a two-step base. GraveObelisk: stepped base, die block with raised panels, cornice,
    tapered shaft with a pyramid tip"""
    rnd = random.Random(303)
    made = []
    a = Builder("SM_Church_GraveA", ["M_Stone"])
    a.chamfer_box((0, 0, 7), (26, 74, 14), "M_Stone", bev=1.5, taper=(0.95, 0.97))
    _slab(a, (0, 0, 13), _outline(60, 82, "round", 14), 14, "M_Stone", bev=1.6, rnd=rnd, chip=0.8)
    _slab(a, (7.4, 0, 30), _outline(44, 50, "round", 12), 1.2, "M_Stone", bev=0.4)          # raised tablet
    a.chamfer_box((8.4, 0, 97), (1.2, 2.6, 16), "M_Stone", bev=0.3)                          # small cross in relief
    a.chamfer_box((8.4, 0, 100), (1.2, 10, 2.6), "M_Stone", bev=0.3)
    for k, z in enumerate((70, 62, 54, 46)):
        a.chamfer_box((8.4, 0, z), (0.8, 30 - k * 4 + rnd.uniform(-3, 3), 1.6), "M_Stone", bev=0.2)   # lettering bands
    for y in (-35, 35):
        a.chamfer_box((57, y, 6), (86, 10, 12), "M_Stone", bev=1.2, rot=(rnd.uniform(-1.5, 1.5), 0, 0))
    a.chamfer_box((100, 0, 6), (10, 80, 12), "M_Stone", bev=1.2)
    a.chamfer_box((36, 2, 2.5), (44, 56, 6), "M_Stone", bev=1, rot=(1.5, 2, -1))
    a.chamfer_box((79, -2, 1.5), (34, 56, 6), "M_Stone", bev=1, rot=(-4, -3, 2))           # cracked half, sunk
    made.append(a.finish(smooth=30))
    ucx("SM_Church_GraveA", 0, (0, 0, 60), (26, 74, 120))
    ucx("SM_Church_GraveA", 1, (57, 0, 6), (96, 80, 12))
    c = Builder("SM_Church_GraveCross", ["M_Stone"])
    c.chamfer_box((0, 0, 7), (44, 44, 14), "M_Stone", bev=1.5)
    c.chamfer_box((0, 0, 20), (32, 32, 12), "M_Stone", bev=1.5, taper=(0.9, 0.9))
    def arm(p0, p1, w0, w1, t=13):
        """flared arm from p0 to p1 in the YZ plane, chamfered"""
        pts = []
        (y0, z0), (y1, z1) = p0, p1
        L = math.hypot(y1 - y0, z1 - z0)
        uy, uz = (y1 - y0) / L, (z1 - z0) / L
        ny, nz = -uz, uy
        for (y, z), w in (((y0, z0), w0), ((y1, z1), w1)):
            for s in (-1, 1):
                for x, sh in ((t / 2, 1.2), (t / 2 - 1.2, 0), (-t / 2 + 1.2, 0), (-t / 2, 1.2)):
                    pts.append((x, y + ny * s * (w / 2 - sh), z + nz * s * (w / 2 - sh)))
        c.hull(pts, "M_Stone")
    arm((0, 26), (0, 98), 13, 13)
    arm((0, 98), (0, 140), 13, 16)
    arm((0, 104), (-36, 104), 13, 16)
    arm((0, 104), (36, 104), 13, 16)
    c.chamfer_box((0, 0, 104), (14.2, 17, 17), "M_Stone", bev=1.5)
    made.append(c.finish(smooth=30))
    ucx("SM_Church_GraveCross", 0, (0, 0, 70), (24, 74, 140))
    o = Builder("SM_Church_GraveObelisk", ["M_Stone"])
    o.chamfer_box((0, 0, 7), (70, 70, 14), "M_Stone", bev=1.5)
    o.chamfer_box((0, 0, 20), (58, 58, 12), "M_Stone", bev=1.5, taper=(0.92, 0.92))
    o.chamfer_box((0, 0, 50), (46, 46, 48), "M_Stone", bev=1.2)
    for k in range(4):
        ang = 90 * k
        dx, dy = math.cos(math.radians(ang)) * 23.6, math.sin(math.radians(ang)) * 23.6
        o.chamfer_box((dx, dy, 50), (34, 1.4, 36), "M_Stone", bev=0.4, rot=(0, ang + 90, 0))
    o.chamfer_box((0, 0, 77), (52, 52, 6), "M_Stone", bev=1.5, taper=(0.9, 0.9))
    o.chamfer_box((0, 0, 82), (40, 40, 4), "M_Stone", bev=1)
    pts = []
    for z, hw in ((84, 15), (232, 9)):
        for sx in (-1, 1):
            for sy in (-1, 1):
                pts += [(sx * hw, sy * (hw - 1), z), (sx * (hw - 1), sy * hw, z)]
    o.hull(pts, "M_Stone")
    o.hull([(9, 9, 232), (-9, 9, 232), (9, -9, 232), (-9, -9, 232), (0, 0, 252)], "M_Stone")
    made.append(o.finish(smooth=30))
    ucx("SM_Church_GraveObelisk", 0, (0, 0, 40), (70, 70, 80))
    ucx("SM_Church_GraveObelisk", 1, (0, 0, 165), (30, 30, 170))
    return made


def build_iron_fence(rnd):
    """Cemetery railing, 3 m along Y between two stone piers with pyramid caps: a low stone plinth, flat
    top and bottom rails, round pickets with spear heads (a few bent, two missing), rings under the top rail"""
    rnd = random.Random(304)
    b = Builder("SM_Church_IronFence", ["M_Metal", "M_StoneDark"])
    for y in (-150, 150):
        b.chamfer_box((0, y, 6), (30, 30, 12), "M_StoneDark", bev=1.5)
        b.chamfer_box((0, y, 72), (25, 25, 120), "M_StoneDark", bev=1.5)
        b.chamfer_box((0, y, 134), (30, 30, 5), "M_StoneDark", bev=1.2)
        b.hull([(14, 14, 136.5), (-14, 14, 136.5), (14, -14, 136.5), (-14, -14, 136.5), (0, 0, 148)], "M_StoneDark", c=(0, y, 0))
    b.chamfer_box((0, 0, 11), (20, 276, 22), "M_StoneDark", bev=1.5, taper=(0.9, 1.0))
    b.chamfer_box((0, 0, 31), (5, 276, 1.2), "M_Metal", bev=0.3)
    b.chamfer_box((0, 0, 114), (5, 276, 1.2), "M_Metal", bev=0.3)
    spear = [(0, 0), (1.3, 0), (1.3, 1.5), (3.2, 3), (1.0, 9), (0, 10)]
    y = -130
    k = 0
    while y <= 130:
        if k not in (4, 11):
            lean = rnd.uniform(-2, 2) + (rnd.choice((-14, 12)) if rnd.random() < 0.12 else 0)
            top = (0, y + math.sin(math.radians(lean)) * 108, 22 + math.cos(math.radians(lean)) * 108)
            b.tube([(0, y, 22), top], [1.1, 1.1], "M_Metal", seg=6, close_end=False)
            b.lathe(spear, "M_Metal", c=top, axis="Z", seg=6, rot=(0, 0, -lean))
        if k % 2 == 0 and y < 125:
            b.torus((0, y + 8, 104), 4.2, 0.6, "M_Metal", seg=10, ring=4, rot=(0, 0, 90))
        y += 16
        k += 1
    o = b.finish(smooth=40)
    ucx("SM_Church_IronFence", 0, (0, 0, 70), (25, 300, 140))
    return o


def build_rubble(rnd):
    """Fallen masonry and roof timbers: a low heap of lime dust and broken stone, dressed and rubble blocks
    tumbled over it, two snapped rafters and a tie beam with splintered ends, scattered roof slates"""
    rnd = random.Random(305)
    random.seed(305)
    b = Builder("SM_Church_Rubble", ["M_Stone", "M_Wood", "M_Roof"])
    hgt = b.mound((20, -30, 0), 230, 150, 32, "M_Stone", rnd, seg=24, rings=6, rough=0.2)
    for _ in range(34):
        r, a = rnd.random() ** 0.7, rnd.uniform(0, 2 * math.pi)
        x, y = 20 + 250 * r * math.cos(a), -30 + 170 * r * math.sin(a)
        s = rnd.uniform(24, 52)
        sx, sy, sz = s * rnd.uniform(1.0, 1.6), s * rnd.uniform(0.7, 1.0), s * rnd.uniform(0.5, 0.8)
        pts = [(rnd.uniform(0.75, 1) * sx / 2 * ix, rnd.uniform(0.75, 1) * sy / 2 * iy, rnd.uniform(0.75, 1) * sz / 2 * iz)
               for ix in (-1, 1) for iy in (-1, 1) for iz in (-1, 1)]
        pts += [(rnd.uniform(-sx, sx) * 0.55, rnd.uniform(-sy, sy) * 0.55, rnd.uniform(-sz, sz) * 0.55) for _ in range(4)]
        b.hull(pts, "M_Stone", c=(x, y, hgt(x, y) + sz * 0.42), rot=(rnd.uniform(-25, 25), rnd.uniform(0, 360), rnd.uniform(-25, 25)))
    for (x, y, L, yaw, pitch) in ((-60, -10, 420, 15, 12), (80, 30, 360, 160, -9), (30, -90, 300, 75, 4), (-150, 40, 200, 120, 18)):
        z = hgt(x, y) + 12
        b.chamfer_box((x, y, z), (L, 18, 22), "M_Wood", bev=2, rot=(pitch, yaw, rnd.uniform(-8, 8)))
        R = _rot((pitch, yaw, 0))
        for sgn in (-1, 1) if L < 400 else (1,):
            e = R @ Vector((sgn * L / 2, 0, 0))
            for _ in range(4):
                ln = rnd.uniform(10, 26)
                d = R @ Vector((sgn * (ln / 2 - 4), rnd.uniform(-7, 7), rnd.uniform(-8, 8)))
                b.chamfer_box((x + e.x + d.x, y + e.y + d.y, z + e.z + d.z), (ln, rnd.uniform(2, 5), rnd.uniform(2, 6)), "M_Wood",
                              bev=0.4, rot=(pitch + rnd.uniform(-10, 10), yaw + rnd.uniform(-12, 12), 0))
    for _ in range(26):
        r, a = rnd.random() ** 0.6, rnd.uniform(0, 2 * math.pi)
        x, y = 20 + 280 * r * math.cos(a), -30 + 190 * r * math.sin(a)
        b.chamfer_box((x, y, hgt(x, y) + 1), (rnd.uniform(22, 32), rnd.uniform(14, 20), 1.2), "M_Roof", bev=0.3,
                      rot=(rnd.uniform(-20, 20), rnd.uniform(0, 360), rnd.uniform(-20, 20)))
    o = b.finish(smooth=30)
    ucx("SM_Church_Rubble", 0, (20, -30, 20), (420, 270, 40))
    return o


def build_bell():
    """Fallen church bell, upright model (mouth down, pivot at the lip centre): proper bell profile, hollow,
    with sound-bow and waist mouldings, crown loops, clapper inside, oak headstock with iron straps on top"""
    b = Builder("SM_Church_Bell", ["M_Metal", "M_Wood", "M_Iron"])
    outer = [(0, 112), (18, 111.5), (27, 108), (30, 103), (31, 96), (32, 80), (34, 62), (38, 44), (44, 28), (50, 16),
             (55, 8), (58, 3), (58.5, 1), (57, 0)]
    inner = [(51, 0), (50, 5), (45, 16), (38, 32), (32, 50), (28.5, 70), (27.5, 90), (24, 101), (14, 104.5), (0, 105)]
    b.lathe(outer + inner, "M_Metal", c=(0, 0, 0), axis="Z", seg=32)
    for z, r in ((20, 47.5), (88, 31.8), (100, 30.6)):
        b.lathe([(r, z - 1), (r + 1.4, z - 0.4), (r + 1.4, z + 0.4), (r, z + 1)], "M_Metal", c=(0, 0, 0), axis="Z", seg=32, closed=True)
    for k in range(3):
        b.torus((0, 0, 118), 8, 2.6, "M_Metal", seg=12, ring=6, rot=(0, 60 * k, 90))
    b.lathe([(0, 104), (2.5, 104), (2, 60), (1.8, 40), (5, 34), (6.5, 26), (5, 18), (0, 16)], "M_Iron", c=(0, 0, 0), axis="Z", seg=12)
    b.chamfer_box((0, 0, 140), (30, 100, 24), "M_Wood", bev=2.5)
    for s in (-1, 1):
        b.cyl((0, s * 56, 140), 4.5, 12, "Y", "M_Iron", seg=12, jitter=0)          # gudgeons
        b.chamfer_box((0, s * 12, 130), (36, 3, 30), "M_Iron", bev=0.4)
    o = b.finish(smooth=35)
    ucx("SM_Church_Bell", 0, (0, 0, 60), (120, 120, 120))
    ucx("SM_Church_Bell", 1, (0, 0, 140), (30, 124, 24))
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
