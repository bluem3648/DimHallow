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
# back (-X) man door opening in wall coordinates: (y0, y1, z0, z1). The collision below leaves the same hole.
BACK_DOOR = (-375, -235, 0, 250)


def profile(y):
    """Gambrel gable height at |y| (top of the gable wall)."""
    a = abs(y)
    if a >= KNEE_Y:
        return EAVE + (HY - a) / (HY - KNEE_Y) * (KNEE_Z - EAVE)
    return KNEE_Z + (KNEE_Y - a) / KNEE_Y * (RIDGE - KNEE_Z)


DMG = random.Random(9)   # damage details; kept apart from `rnd` so the other barn meshes keep their random sequence


def plank_piece(b, axis, fixed, c, wd, z0, z1, bot_jag=None, top_jag=None, lean=0.0):
    """One plank between z0 and z1. A jagged end is drawn as two half-width hulls whose ends sit at different
    heights and slope across the half, so the break reads as splintered teeth instead of a clean cut.
    bot_jag/top_jag: (dz_left, dz_right) height offsets of the two halves at that end."""
    def put(cc, ww, a0, a1, b0, b1):
        # a half plank: bottom edge from a0 (left) to a1 (right), top edge from b0 to b1
        pts = []
        for u, zb, zt in ((cc - ww / 2, a0, b0), (cc + ww / 2, a1, b1)):
            for t in (-2, 2):
                pts += [(u, t, zb), (u, t, zt)]
        if axis == "x":
            pts = [(u, fixed + t, z) for u, t, z in pts]
        else:
            pts = [(fixed + t, u, z) for u, t, z in pts]
        b.hull(pts, "M_BarnWall", rot=None)
    if not bot_jag and not top_jag:
        if axis == "x":
            b.box((c, fixed, (z0 + z1) / 2), (wd, 4, z1 - z0), "M_BarnWall", rot=(lean, 0, 0) if lean else None)
        else:
            b.box((fixed, c, (z0 + z1) / 2), (4, wd, z1 - z0), "M_BarnWall", rot=(0, lean, 0) if lean else None)
        return
    bl, br = bot_jag or (0, 0)
    tl, tr = top_jag or (0, 0)
    h = wd / 2
    # left half slopes between its outer edge and the middle, right half the other way: a V or a tooth
    put(c - h / 2, h, z0 + bl, z0 + (bl + br) / 2 if bot_jag else z0, z1 + tl, z1 + (tl + tr) / 2 if top_jag else z1)
    put(c + h / 2, h, z0 + (bl + br) / 2 if bot_jag else z0, z0 + br, z1 + (tl + tr) / 2 if top_jag else z1, z1 + tr)


def _jag():
    """random splintered end: two teeth heights (cm), one clearly longer than the other"""
    a, bb = DMG.uniform(4, 22), DMG.uniform(-6, 6)
    return (a, bb) if DMG.random() < 0.5 else (bb, a)


def frame_opening(b, axis, fixed, o0, o1, z0, z1, sill=True):
    """trim boards round a window or door opening, standing proud of the planks on the outside"""
    out = 4 if fixed > 0 else -4
    t = 9
    for zc, hh in (((z1 + t / 2), t),) + ((((z0 - t / 2), t),) if sill and z0 > FLOOR else ()):
        if axis == "x":
            b.box(((o0 + o1) / 2, fixed + out, zc), (o1 - o0 + 2 * t + 6, 3, hh), "M_BarnTrim")
        else:
            b.box((fixed + out, (o0 + o1) / 2, zc), (3, o1 - o0 + 2 * t + 6, hh), "M_BarnTrim")
    for a in (o0 - t / 2, o1 + t / 2):
        zc, hh = (max(z0, FLOOR) + z1) / 2, z1 - max(z0, FLOOR)
        if axis == "x":
            b.box((a, fixed + out, zc), (t, 3, hh), "M_BarnTrim")
        else:
            b.box((fixed + out, a, zc), (3, t, hh), "M_BarnTrim")


def plank_run(b, axis, fixed, lo, hi, top_fn, openings, rnd, missing=0.06):
    """Vertical board-and-batten planks along one wall.
    axis 'x': wall runs along X at y=fixed; 'y': wall runs along Y at x=fixed.
    openings: list of (a0, a1, z0, z1) holes in wall coordinates.
    Damage (2026-11-12): a damaged plank is rarely gone whole. Usually it is broken: the lower part kicked in
    (a short splintered stub stays on the sill), a piece missing from the middle, or the top torn off under the
    eaves, each with splintered ends. Openings get trim boards. `rnd` is drawn exactly as before."""
    w = 30
    a = lo
    for o in openings:
        if o[1] - o[0] < 300:          # the big sliding-door opening has its own posts and header
            frame_opening(b, axis, fixed, *o)
    while a < hi:
        a1 = min(a + w, hi)
        c = (a + a1) / 2
        top = top_fn(c)
        damaged = rnd.random() < missing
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
        wd = a1 - a - 1.5

        def piece(z0, z1, bj=None, tj=None):
            if z1 - z0 < 8:
                return
            plank_piece(b, axis, fixed, c, wd, z0, z1, bj, tj)
            # the batten over the joint keeps to the solid part of the plank
            zb0, zb1 = z0 + (max(bj) if bj else 0), z1 + (min(tj) if tj else 0)
            if zb1 - zb0 < 8:
                return
            zc, h = (zb0 + zb1) / 2, zb1 - zb0
            if axis == "x":
                b.box((a1, fixed + (3 if fixed > 0 else -3), zc), (7, 3, h), "M_BarnWall")
            else:
                b.box((fixed + (3 if fixed > 0 else -3), a1, zc), (3, 7, h), "M_BarnWall")

        if damaged:
            # the old version left the whole plank out here and drew nothing from `rnd`; details come from DMG
            for k, (s0, s1) in enumerate(segs):
                L = s1 - s0
                mode = DMG.random()
                if L < 70:
                    continue                                           # short bits (under a window) just go
                if mode < 0.55 and s0 == FLOOR:                        # lower part kicked in, stub on the sill
                    zb = s0 + DMG.uniform(50, min(170, L - 40))
                    piece(s0, s0 + DMG.uniform(10, 35), tj=_jag())
                    piece(zb, s1, bj=_jag())
                elif mode < 0.85 and L > 200:                          # a piece out of the middle
                    g0 = DMG.uniform(s0 + 40, s1 - 150)
                    g1 = g0 + DMG.uniform(35, 120)
                    piece(s0, g0, tj=_jag())
                    piece(g1, s1, bj=_jag())
                elif s1 == top:                                        # top torn off under the eaves
                    piece(s0, s1 - DMG.uniform(50, min(180, L - 30)), tj=_jag())
                else:
                    piece(s0, s1 - DMG.uniform(20, L * 0.5), tj=_jag())
            a += w
            continue
        for s0, s1 in segs:
            if rnd.random() < 0.05 and s0 == FLOOR:
                s0 += rnd.uniform(30, 90)  # rotted bottom: ragged, not cut straight
                piece(s0, s1, bj=_jag())
                continue
            piece(s0, s1)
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
    # M_ConcreteSide (UV-mapped concrete) on the slab's edges: the floor material projects from above and streaks
    # down vertical faces. Appended last so Barn_01's slot 3 override (M_Concrete) still lines up.
    b = Builder("SM_Barn_Main", ["M_BarnWall", "M_BarnTrim", "M_RoofMetal", "M_Concrete", "M_ConcreteSide"])
    b.box((0, 0, FLOOR / 2), (2 * HX + 40, 2 * HY + 40, FLOOR), "M_Concrete", side_mat="M_ConcreteSide")
    # side walls with two small windows each
    win = [(-500, -420, 280, 360), (300, 380, 280, 360)]
    plank_run(b, "x", HY, -HX, HX, lambda c: EAVE, win, rnd)
    plank_run(b, "x", -HY, -HX, HX, lambda c: EAVE, win, rnd)
    # front gable (+X): big door and a hay door above it
    plank_run(b, "y", HX, -HY, HY, profile, [(-210, 210, 0, 460), (-90, 90, 600, 780)], rnd, missing=0.04)
    # back gable (-X): man door, 1.4 x 2.5 m so a player walks through it (2026-11-16, was 1.1 x 2.2 m).
    # The edges stay between the same plank centres, so `rnd` is drawn exactly as before.
    plank_run(b, "y", -HX, -HY, HY, profile, [BACK_DOOR], rnd, missing=0.08)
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
    gates = []
    for x in range(-700, 451, 300):
        for s in (-1, 1):
            ang = rnd.choice([0, 0, 35, 70])
            off = 75
            cx = x + off * math.cos(math.radians(ang))
            cy = s * 250 + s * off * math.sin(math.radians(ang))
            for z in (60, 110):
                b.box((cx, cy, z), (150, 5, 14), "M_BarnTrim", rot=(0, s * ang, 0))
            gates.append(((cx, cy, 70), (150, 8, 100), (0, s * ang, 0)))
    o = b.finish()
    # collision
    ucx("SM_Barn_Main", 0, (0, 0, FLOOR / 2), (2 * HX + 40, 2 * HY + 40, FLOOR))
    ucx("SM_Barn_Main", 1, (0, HY, 260), (2 * HX, 20, 500))
    ucx("SM_Barn_Main", 2, (0, -HY, 260), (2 * HX, 20, 500))
    # back wall: three boxes around the man door so the player can walk out (2026-11-16)
    dy0, dy1, _, dz1 = BACK_DOOR
    ucx("SM_Barn_Main", 3, (-HX, (-HY + dy0) / 2, 480), (20, dy0 + HY, 960))
    ucx("SM_Barn_Main", 40, (-HX, (dy1 + HY) / 2, 480), (20, HY - dy1, 960))
    ucx("SM_Barn_Main", 41, (-HX, (dy0 + dy1) / 2, (dz1 + 960) / 2), (20, dy1 - dy0, 960 - dz1))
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
    # stall gates and the posts at the aisle end of each partition (they had no collision before 2026-11-12)
    for c, d, r in gates:
        ucx("SM_Barn_Main", n, c, d, rot=r)
        n += 1
    for x in range(-850, 451, 300):
        for s in (-1, 1):
            ucx("SM_Barn_Main", n, (x, s * 250, 80), (14, 14, 160))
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


# ---------------------------------------------------------------- props (medium detail, shared material library)
# Slots map to the MI_Lib_* instances in UE (see docs/MAP_GENERATION.md, "소품 재질 라이브러리").

def _wobble(rnd, n, amp):
    """Smooth random radius multiplier around a turn: fn(angle) -> 1 +- amp"""
    ph = [rnd.uniform(0, 2 * math.pi) for _ in range(n)]
    am = [rnd.uniform(0.3, 1.0) * amp / (k + 1) ** 0.6 for k in range(n)]
    return lambda a: 1 + sum(m * math.sin((k + 2) * a + p) for k, (m, p) in enumerate(zip(am, ph)))


def _bale_square(b, c, rnd, yaw=0.0, L=90.0, W=45.0, H=40.0):
    """Small square bale built from the compressed flakes the baler packs (about 9 cm each, every one a little
    different in size), two twine loops round it, and straw slivers sticking out of the cut ends"""
    cx, cy, cz = c
    ca, sa = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    tilt = (rnd.uniform(-1.5, 1.5), rnd.uniform(-1.5, 1.5))
    def at(x, y, z):
        return (cx + x * ca - y * sa, cy + x * sa + y * ca, cz + z)
    n = 10
    fl = L / n
    for k in range(n):
        x = -L / 2 + fl * (k + 0.5)
        end = k in (0, n - 1)
        w, h = W + rnd.uniform(-0.9, 0.6) - (1.5 if end else 0), H + rnd.uniform(-0.8, 0.4) - (1.0 if end else 0)
        ln = fl + 5 if not end else fl + 2.5
        x += 0 if not end else (1.25 if k == 0 else -1.25)
        b.chamfer_box(at(x, rnd.uniform(-0.4, 0.4), rnd.uniform(-0.3, 0.2) + (h - H) / 2), (ln, w, h), "M_Hay",
                      bev=2.5, rot=(tilt[0] + rnd.uniform(-2, 2), yaw + rnd.uniform(-1.5, 1.5), tilt[1] + rnd.uniform(-1, 1)))
    # twine: a closed loop round the bale's cross-section, pressed into the corners
    for tx in (-L * 0.27, L * 0.27):
        hw, hh, r = W / 2 + 0.4, H / 2 + 0.4, 3.0
        pts = []
        for qy, qz, a0 in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)):
            for k in range(4):
                a = math.radians(a0 + 90 * k / 3)
                pts.append(at(tx, qy * (hw - r) + r * math.cos(a), qz * (hh - r) + r * math.sin(a)))
        pts.append(pts[0])
        b.tube(pts, [0.45] * len(pts), "M_Twine", seg=4, close_end=False)
    # loose straw slivers at the cut ends, in a few bunches
    for _ in range(rnd.randint(3, 5)):
        s = rnd.choice((-1, 1))
        y0, z0 = rnd.uniform(-W * 0.4, W * 0.4), rnd.uniform(-H * 0.4, H * 0.4)
        for _ in range(rnd.randint(3, 6)):
            ln = rnd.uniform(6, 14)
            b.box(at(s * (L / 2 + ln / 2 - 3), y0 + rnd.uniform(-2, 2), z0 + rnd.uniform(-2, 2)), (ln, 0.7, 0.3), "M_Hay",
                  rot=(rnd.uniform(-35, 35), yaw + rnd.uniform(-35, 35), 0))


def build_hay():
    rnd = random.Random(31)
    # round bale lying on its side (axis Y), 1.5 m across, 1.2 m wide, the bottom pressed flat by its weight
    rb = Builder("SM_Barn_HayRound", ["M_Hay", "M_Twine"])
    R, HW, SAG = 75.0, 60.0, 69.0
    prof = [(0, -HW), (40, -HW - 0.5), (60, -HW + 0.5), (69, -HW + 3), (74, -HW + 9), (76, -30), (76.5, 0),
            (76, 30), (74, HW - 9), (69, HW - 3), (60, HW - 0.5), (40, HW + 0.5), (0, HW)]
    prof = [(r * R / 76.5, z) for r, z in prof]
    wob = _wobble(rnd, 6, 0.03)
    def flat(i, a):
        # local angle a: world z = -r sin(a), so a = 90 deg is the bottom
        k = wob(a) * (1 + 0.014 * math.sin(5 * a + 1.7 * i) + 0.008 * math.sin(11 * a - 2.3 * i))
        s = math.sin(a)
        r = prof[i][0] * k
        if s > 0 and r * s > SAG:
            k *= SAG / (r * s)
        return k
    rb.lathe(prof, "M_Hay", c=(0, 0, SAG), axis="Y", seg=40, ring_scale=flat)
    for z in (-30, 0, 30):
        i0 = min(range(len(prof)), key=lambda i: abs(prof[i][1] - z))
        r0 = prof[i0][0]
        tw = [(r0 - 0.3, z - 0.5), (r0 + 0.5, z), (r0 - 0.3, z + 0.5), (r0 - 1.5, z)]
        rb.lathe(tw, "M_Twine", c=(0, 0, SAG), axis="Y", seg=40, closed=True, ring_scale=lambda i, a, i0=i0: flat(i0, a))
    o1 = rb.finish(smooth=50)
    ucx("SM_Barn_HayRound", 0, (0, 0, 71), (140, 120, 142))
    sb = Builder("SM_Barn_HaySquare", ["M_Hay", "M_Twine"])
    _bale_square(sb, (0, 0, 20), rnd)
    o2 = sb.finish(smooth=40)
    ucx("SM_Barn_HaySquare", 0, (0, 0, 20), (90, 45, 40))
    return o1, o2


def build_fence(rnd):
    """Split-rail fence section, 3 m along Y: two hewn posts and three rails split from logs (rough
    wedge-shaped sections that wander a little), rails through mortises in the posts"""
    rnd = random.Random(77)
    b = Builder("SM_Barn_FenceRail", ["M_Wood"])
    for y in (-150, 150):
        lean = (rnd.uniform(-3, 3), 0, rnd.uniform(-2, 2))
        pts = []
        sides = 7
        for z, sc in ((0, 1.08), (40, 1.0), (128, 0.96)):
            for k in range(sides):
                a = 2 * math.pi * (k + rnd.uniform(-0.2, 0.2)) / sides
                r = 8.5 * sc * rnd.uniform(0.85, 1.1)
                zz = z + (rnd.uniform(-3, 3) if z > 100 else 0)
                pts.append((r * math.cos(a), r * math.sin(a), zz))
        b.hull(pts, "M_Wood", c=(0, y, 0), rot=lean)
    for z in (40, 80, 115):
        zc = z + rnd.uniform(-4, 4)
        tilt = (rnd.uniform(-1, 1), 0, rnd.uniform(-2, 2))
        # wedge from a quarter-split log: two flat split faces and the rounded bark side
        pts = []
        for y in (-150, -50, 50, 150):
            dx, dz = rnd.uniform(-1.5, 1.5), rnd.uniform(-1.2, 1.2)
            s = rnd.uniform(0.85, 1.12)
            for a in (0, 30, 60, 90):
                r = 12 * s * rnd.uniform(0.9, 1.08)
                pts.append((dx + r * math.cos(math.radians(a)) - 5, y, dz + r * math.sin(math.radians(a)) - 5))
            pts.append((dx - 5, y, dz - 5))
        rot = (rnd.choice((0, 90, 180, 270)) + rnd.uniform(-15, 15), tilt[0], tilt[2])   # turn the section about Y
        b.hull(pts, "M_Wood", c=(0, 0, zc), rot=rot)
    o = b.finish(smooth=20)
    ucx("SM_Barn_FenceRail", 0, (0, 0, 65), (18, 300, 130))
    return o


# ---------------------------------------------------------------- tractor

def _tyre(b, c, R, W, lug=True, ribs=0, seg=36, rnd=None):
    """Tyre on an axle along Y, centre c. R outer radius, W width. Rear tyres get chevron lugs, front tyres
    circumferential ribs (`ribs`)."""
    cx, cy, cz = c
    bead = R * 0.63
    hw = W / 2
    prof = [(bead, -hw * 0.82), (bead + (R - bead) * 0.45, -hw * 1.02), (R * 0.93, -hw * 0.98), (R * 0.985, -hw * 0.78),
            (R * 0.985, hw * 0.78), (R * 0.93, hw * 0.98), (bead + (R - bead) * 0.45, hw * 1.02), (bead, hw * 0.82)]
    if ribs:
        top = []
        n = ribs * 2 + 1
        for k in range(n):
            z = -hw * 0.78 + 1.56 * hw * k / (n - 1)
            top.append((R if k % 2 else R * 0.965, z))
        prof = prof[:3] + top + prof[5:]
    prof.append((bead * 0.98, 0))
    b.lathe(prof, "M_Rubber", c=c, axis="Y", seg=seg, closed=True)
    if not lug:
        return
    n = 22
    for k in range(n):
        for s in (-1, 1):
            a0 = 2 * math.pi * k / n + (math.pi / n if s > 0 else 0)
            pts = []
            for w_, da in ((0.05, 0.0), (0.98, 0.28)):
                w = s * hw * w_
                a = a0 + s * da * 0 + da
                for dr in (R * 0.97, R + 3.8):
                    for dd in (-0.045, 0.045):
                        aa = a + dd * (1.0 if dr > R else 1.25)
                        pts.append((cx + dr * math.cos(aa), cy + w, cz + dr * math.sin(aa)))
            b.hull(pts, "M_Rubber", uv_off=True)


def _rim(b, c, R, W, dish, mat="M_Rim", bolts=8, side=1):
    """Pressed steel wheel: rim band with lips, a dished centre disc, hub and wheel nuts. side: +1 = outside +Y"""
    cx, cy, cz = c
    hw = W / 2
    band = [(R - 1.8, -hw), (R + 1.5, -hw - 0.5), (R + 1.5, -hw + 1.0), (R, -hw + 1.5), (R, hw - 1.5),
            (R + 1.5, hw - 1.0), (R + 1.5, hw + 0.5), (R - 1.8, hw)]
    b.lathe(band, mat, c=c, axis="Y", seg=32, closed=True)
    d = side * dish
    disc = [(0, d - 1.2), (R * 0.32, d - 1.2), (R * 0.55, d * 0.4 - 1.2), (R * 0.98, -1.2), (R * 0.98, 1.2),
            (R * 0.55, d * 0.4 + 1.2), (R * 0.32, d + 1.2), (0, d + 1.2)]
    b.lathe(disc, mat, c=c, axis="Y", seg=28)
    hub = [(0, d), (R * 0.22, d), (R * 0.2, d + side * 6), (R * 0.12, d + side * 8), (0, d + side * 8.5)]
    hub = [(r, z) for r, z in hub]
    if side < 0:
        hub = list(reversed(hub))
    b.lathe(hub, "M_Metal", c=c, axis="Y", seg=16)
    for k in range(bolts):
        a = 2 * math.pi * k / bolts
        rr = R * 0.27
        b.cyl((cx + rr * math.cos(a), cy + d + side * 1.5, cz + rr * math.sin(a)), 1.3, 3.2, "Y", "M_Metal", seg=6, jitter=0)


def build_tractor():
    """Small 1950s-style utility tractor, front +X: rounded hood over an exposed engine, cast grille, big
    rear tyres with chevron lugs under round fenders, pan seat on a spring bar, upright exhaust, drawbar
    and three-point linkage. Paint red, wheels cream, cast and bare parts rusty iron."""
    rnd = random.Random(55)
    b = Builder("SM_Barn_Tractor", ["M_Paint", "M_Rim", "M_Rubber", "M_Metal", "M_Rust"])
    RX, RY, RR = -90.0, 82.0, 72.0        # rear wheel centre x, |y|, radius
    FX, FY, FR = 108.0, 58.0, 37.0        # front
    # rear wheels
    for s in (-1, 1):
        c = (RX, s * RY, RR)
        _tyre(b, c, RR - 4, 34)
        b.cyl((RX, s * (RY - 22), RR), 6, 30, "Y", "M_Metal", seg=10, jitter=0)      # half shaft
        _rim(b, c, RR * 0.62, 30, dish=-8, side=s)
    # front wheels
    for s in (-1, 1):
        c = (FX, s * FY, FR)
        _tyre(b, c, FR, 13, lug=False, ribs=3, seg=28)
        _rim(b, c, FR * 0.6, 11, dish=3, side=s, bolts=5)
    # front axle beam, kingpins, radius rods
    b.chamfer_box((FX, 0, FR + 4), (12, 2 * FY - 18, 11), "M_Rust", bev=1.5)
    for s in (-1, 1):
        b.cyl((FX, s * (FY - 8), FR + 4), 4, 16, "Z", "M_Rust", seg=10, jitter=0)
        b.cyl((FX, s * (FY - 4), FR), 2.6, 10, "Y", "M_Rust", seg=8, jitter=0)
        b.tube([(FX - 5, s * (FY - 14), FR + 2), (40, s * 16, 52)], [2.0, 2.0], "M_Rust", seg=6)
    # engine: block, head, sump, generator, starter
    b.chamfer_box((62, 0, 72), (118, 38, 38), "M_Metal", bev=3)
    b.chamfer_box((62, 0, 95), (110, 32, 10), "M_Metal", bev=2)
    b.chamfer_box((62, 0, 50), (100, 30, 12), "M_Metal", bev=2.5, taper=(1.06, 1.15))
    b.cyl((95, 22, 82), 7, 26, "X", "M_Metal", seg=12, jitter=0)
    b.cyl((40, -22, 60), 5.5, 24, "X", "M_Metal", seg=12, jitter=0)
    for x in (30, 52, 74, 96):
        b.cyl((x, 19, 90), 1.8, 10, "Y", "M_Rust", seg=6, jitter=0, rot=(0, 0, 0))      # manifold ports
    b.tube([(30, 23, 90), (60, 26, 91), (96, 26, 92), (122, 22, 118), (124, 18, 135)], [3.5, 3.6, 3.6, 3.8, 3.8], "M_Rust", seg=8)
    # hood: rounded section narrowing to the grille, hinge line down the middle
    pts = []
    for x, w, top, bot in ((-12, 30, 140, 104), (132, 27, 134, 100)):
        r = 12
        for k in range(7):
            a = math.pi / 2 * k / 6
            for s in (-1, 1):
                pts.append((x, s * (w - r + r * math.cos(a)), top - r + r * math.sin(a)))
        for s in (-1, 1):
            pts.append((x, s * w, bot))
    b.hull(pts, "M_Paint")
    b.chamfer_box((60, 0, 140.5), (138, 2.5, 1.2), "M_Rust", bev=0.4)
    # louvres pressed into both hood sides
    for s in (-1, 1):
        for k in range(6):
            x = 95 + k * 6
            w = 30 - 3 * (x + 12) / 144
            b.chamfer_box((x, s * (w + 0.4), 118), (2.2, 1.6, 14), "M_Paint", bev=0.5)
    # grille: cast surround, bars and a crank hole
    b.chamfer_box((140, 0, 92), (14, 60, 86), "M_Paint", bev=4, taper=(0.95, 0.92))
    b.chamfer_box((147.5, 0, 92), (2, 46, 68), "M_Metal", bev=0.5)
    for k in range(11):
        b.chamfer_box((148.5, 0, 63 + k * 6), (2.4, 44, 1.6), "M_Paint", bev=0.4)
    b.chamfer_box((148.8, 0, 92), (2.6, 2, 70), "M_Paint", bev=0.4)
    b.cyl((150, 0, 54), 3, 6, "X", "M_Rust", seg=10, jitter=0)
    b.cyl((128, 0, 137), 4, 5, "Z", "M_Rust", seg=12, jitter=0)                   # radiator cap
    # headlights on brackets at the grille sides, cups facing +X
    for s in (-1, 1):
        cup = [(0, -8), (7.5, -8), (9, -4), (9.5, 0), (8.5, 0.6), (0, 0.6)]
        b.lathe(cup, "M_Paint", c=(141, s * 37, 122), axis="X", seg=16)
        b.cyl((133.5, s * 37, 122), 1.8, 7, "X", "M_Rust", seg=6, jitter=0)
        b.chamfer_box((132, s * 33, 118), (4, 8, 3), "M_Rust", bev=0.5)
    # fuel tank and dash cowl behind the hood
    b.round_box((-26, 0, 128), (34, 58, 28), "M_Paint", r=6, steps=2)
    b.chamfer_box((-44, 0, 112), (6, 54, 62), "M_Paint", bev=2, taper=(1.0, 0.85))
    for y in (-12, 0, 12):
        b.cyl((-47.5, y, 128), 3.4, 1.6, "X", "M_Metal", seg=12, jitter=0)       # gauges
    b.cyl((-26, 14, 143), 3.5, 3, "Z", "M_Rust", seg=12, jitter=0)               # filler cap
    # transmission and differential, axle trumpets to the rear wheels, final drives
    b.chamfer_box((-30, 0, 66), (60, 40, 42), "M_Paint", bev=5)
    b.round_box((RX, 0, RR + 2), (62, 64, 70), "M_Paint", r=14, steps=3)
    for s in (-1, 1):
        b.cyl((RX, s * 46, RR), 13, 26, "Y", "M_Paint", seg=16, jitter=0, r2=9)
        b.chamfer_box((RX + 4, s * 58, RR - 16), (34, 10, 44), "M_Paint", bev=3)
    # footplates and steps
    for s in (-1, 1):
        b.chamfer_box((-30, s * 38, 50), (70, 26, 2.5), "M_Rust", bev=0.6)
        for x in (-50, -15):
            b.cyl((x, s * 38, 46), 1.5, 6, "Z", "M_Rust", seg=6, jitter=0)
        for k in range(5):
            b.chamfer_box((-30 + (k - 2) * 13, s * 38, 51.5), (2.5, 24, 1), "M_Rust", bev=0.3)
    # rear fenders: round shells over the tyres with a flat outer skirt, mounted to the axle housing
    for s in (-1, 1):
        sh = [(RR + 8, -20), (RR + 10.5, -20), (RR + 10.5, 18), (RR + 4, 22), (RR + 3, 20.5), (RR + 8, 17)]
        sh = [(r, s * z) for r, z in sh] if s > 0 else [(r, s * z) for r, z in reversed(sh)]
        b.lathe(sh, "M_Paint", c=(RX, s * RY, RR), axis="Y", seg=20, arc=(-165, -15))
        b.lathe([(RR - 4, -1), (RR + 10.5, -1), (RR + 10.5, 1), (RR - 4, 1)], "M_Paint", c=(RX, s * (RY - 21), RR), axis="Y",
                seg=20, arc=(-165, -15), closed=True)
        b.chamfer_box((RX - 6, s * (RY - 26), RR + 76), (20, 6, 2), "M_Rust", bev=0.5)     # grab handle base
        b.tube([(RX - 14, s * (RY - 26), RR + 77), (RX - 10, s * (RY - 26), RR + 90), (RX + 2, s * (RY - 26), RR + 90),
                (RX + 4, s * (RY - 26), RR + 77)], [1.4] * 4, "M_Rust", seg=6)
    # seat: pressed pan on a sprung bar
    b.tube([(-72, 0, 100), (-98, 0, 128), (-116, 0, 136)], [3.2, 3.0, 3.0], "M_Rust", seg=8)
    pan = [(0, 0), (19, 0), (23, 3), (24.5, 9), (23.5, 10.5), (21, 6), (16, 3.5), (0, 3.5)]
    b.lathe(pan, "M_Rust", c=(-122, 0, 135), axis="Z", seg=20, rot=(-8, 0, 0))
    for k in range(6):
        a = 2 * math.pi * k / 6
        b.cyl((-122 + 12 * math.cos(a), 12 * math.sin(a), 137.6), 1.5, 0.6, "Z", "M_Rust", seg=6, jitter=0)   # drain holes rim
    # steering: column from the dash, three-spoke wheel
    col_top = (-66, 0, 170)
    b.tube([(-40, 0, 128), (-52, 0, 150), col_top], [2.6, 2.5, 2.4], "M_Metal", seg=8)
    tilt = (-38, 0, 0)
    b.torus(col_top, 21, 1.6, "M_Metal", seg=24, ring=6, rot=tilt)
    for k in range(3):
        a = 2 * math.pi * k / 3 + 0.4
        e = _rot(tilt) @ Vector((20 * math.cos(a), 20 * math.sin(a), 0))
        b.tube([col_top, (col_top[0] + e.x, col_top[1] + e.y, col_top[2] + e.z)], [1.0, 0.9], "M_Metal", seg=6)
    b.cyl(col_top, 3.2, 3, "Z", "M_Metal", seg=10, jitter=0, rot=tilt)
    # upright exhaust with muffler and rain cap; air intake pre-cleaner on the other side
    b.tube([(124, 18, 135), (124, 18, 150)], [3.8, 3.8], "M_Rust", seg=10, close_end=False)
    b.cyl((124, 18, 166), 6.5, 32, "Z", "M_Rust", seg=12, jitter=0)
    b.tube([(124, 18, 182), (124, 18, 205)], [3.6, 3.4], "M_Rust", seg=10)
    b.chamfer_box((127, 18, 207), (9, 8.5, 0.8), "M_Rust", bev=0.2, rot=(-25, 0, 0))
    b.tube([(112, -18, 135), (112, -18, 160)], [3.2, 3.2], "M_Paint", seg=10)
    bowl = [(0, 0), (5, 0), (8, 3), (8, 14), (6, 17), (0, 17)]
    b.lathe(bowl, "M_Metal", c=(112, -18, 160), axis="Z", seg=14)
    # drawbar, PTO stub, three-point linkage
    b.chamfer_box((-150, 0, 38), (60, 14, 4), "M_Rust", bev=0.8)
    b.cyl((-178, 0, 40), 2.2, 8, "Z", "M_Rust", seg=8, jitter=0)
    b.cyl((-128, 0, 60), 2.6, 14, "X", "M_Metal", seg=8, jitter=0)
    for s in (-1, 1):
        lo0, lo1 = (-112, s * 24, 52), (-178, s * 34, 36)                  # lower links
        b.tube([lo0, lo1], [2.4, 2.2], "M_Rust", seg=6)
        b.torus((lo1[0] - 2, lo1[1], lo1[2]), 3.2, 1.0, "M_Rust", seg=8, ring=4, rot=(0, 0, 90))
        up0, up1 = (-112, s * 22, 104), (-150, s * 24, 98)                 # lift arms
        b.tube([up0, up1], [2.2, 2.0], "M_Rust", seg=6)
        mid = (-150, s * 29, 44)
        b.tube([up1, mid], [1.5, 1.5], "M_Rust", seg=6)                   # lift rods
    b.tube([(-118, 0, 104), (-170, 0, 92)], [2.4, 2.2], "M_Rust", seg=6)    # top link
    b.cyl((-112, 0, 104), 3.5, 50, "Y", "M_Rust", seg=8, jitter=0)         # rock shaft
    o = b.finish(smooth=40)
    ucx("SM_Barn_Tractor", 0, (RX, 0, RR + 10), (150, 2 * RY + 36, 2 * RR + 20))
    ucx("SM_Barn_Tractor", 1, (55, 0, 85), (200, 2 * FY + 16, 130))
    return o


# ---------------------------------------------------------------- wagon

def _spoke_wheel(b, c, R, rnd, spokes=12):
    """Wooden wheel on an axle along Y: iron tyre, felloe, turned hub with iron bands, spokes"""
    cx, cy, cz = c
    b.lathe([(R - 2.2, -4), (R, -3.6), (R, 3.6), (R - 2.2, 4)], "M_Metal", c=c, axis="Y", seg=36, closed=True)
    b.lathe([(R - 9, -3.5), (R - 2.2, -3.5), (R - 2.2, 3.5), (R - 9, 3.5)], "M_Wood", c=c, axis="Y", seg=36, closed=True)
    hub = [(0, -12), (6, -12), (8.5, -8), (9.5, 0), (8.5, 8), (6, 12), (0, 12)]
    b.lathe(hub, "M_Wood", c=c, axis="Y", seg=16)
    for w in (-9, 9):
        b.lathe([(8.6, w - 1), (9.3, w - 1), (9.3, w + 1), (8.6, w + 1)], "M_Metal", c=c, axis="Y", seg=16, closed=True)
    off = rnd.uniform(0, 30)
    for k in range(spokes):
        a = math.radians(off + 360 * k / spokes)
        rm = (9 + R - 8) / 2
        L = R - 8 - 8
        b.chamfer_box((cx + rm * math.cos(a), cy + rnd.uniform(-0.5, 0.5), cz + rm * math.sin(a)), (L, 3.4, 5.2), "M_Wood",
                      bev=0.8, rot=(math.degrees(a), 0, 0))
    b.cyl((cx, cy, cz), 2.2, 30, "Y", "M_Metal", seg=8, jitter=0)


def build_wagon(rnd):
    """Old flatbed hay wagon: plank deck on two beams, low side boards held by stakes, wooden spoked wheels with
    iron tyres, the tongue dropped to the ground, three square bales left on the deck"""
    rnd = random.Random(66)
    b = Builder("SM_Barn_Wagon", ["M_Wood", "M_Metal", "M_Hay", "M_Twine"])
    DZ = 85.0
    # wheels and axles
    for x in (-120, 120):
        b.chamfer_box((x, 0, 52), (10, 186, 10), "M_Wood", bev=1.5)
        for s in (-1, 1):
            _spoke_wheel(b, (x + rnd.uniform(-1, 1), s * 100, 46), 46, rnd)
        b.chamfer_box((x, 0, 64), (14, 140, 14), "M_Wood", bev=2)              # bolster
    # frame beams and deck bearers
    for y in (-55, 55):
        b.chamfer_box((0, y, 74), (390, 10, 12), "M_Wood", bev=1.5)
    for x in range(-180, 181, 60):
        b.chamfer_box((x, 0, DZ - 7), (8, 176, 6), "M_Wood", bev=1)
    # deck planks along X with gaps; one is broken short, one missing
    y = -86.0
    k = 0
    while y < 86:
        w = rnd.uniform(16, 21)
        if k != 5:
            L = 384 if k != 2 else 250
            x0 = -192 + L / 2 if k != 2 else -192 + L / 2 + rnd.uniform(0, 3)
            b.chamfer_box((x0, y + w / 2, DZ - 2 + rnd.uniform(-0.4, 0.4)), (L + rnd.uniform(-3, 3), w - 1.2, 3.5), "M_Wood",
                          bev=0.6, rot=(0, rnd.uniform(-0.3, 0.3), 0))
        y += w
        k += 1
    # side boards and stakes; the rear end is open
    for s in (-1, 1):
        for z in (DZ + 8, DZ + 28):
            b.chamfer_box((0, s * 89, z + rnd.uniform(-1, 1)), (384, 3, 17), "M_Wood", bev=0.6)
        for x in range(-180, 181, 90):
            b.chamfer_box((x, s * 92.5, DZ + 12), (7, 4.5, 50), "M_Wood", bev=1, taper=(0.9, 0.9))
            b.chamfer_box((x, s * 92, DZ - 3), (9, 5.5, 6), "M_Metal", bev=0.5)
    for z in (DZ + 8, DZ + 28, DZ + 46):
        b.chamfer_box((191, 0, z), (3, 182, 15), "M_Wood", bev=0.6)
    for y in (-60, 0, 60):
        b.chamfer_box((193, y, DZ + 22), (4, 6, 58), "M_Wood", bev=1)
    # corner straps
    for x in (-188, 188):
        for s in (-1, 1):
            b.chamfer_box((x, s * 91, DZ + 18), (10, 0.8, 40), "M_Metal", bev=0.2)
    # front axle turntable and the tongue lying on the ground
    b.cyl((120, 0, 60), 22, 5, "Z", "M_Metal", seg=20, jitter=0)
    b.chamfer_box((270, 0, 34), (200, 9, 9), "M_Wood", bev=1.5, rot=(-15, 0, 0))
    b.chamfer_box((368, 0, 6), (10, 100, 8), "M_Wood", bev=1.5)
    for y in (-45, 45):
        b.torus((372, y, 6), 4, 0.9, "M_Metal", seg=8, ring=4, rot=(0, 0, 90))
    for s in (-1, 1):
        b.tube([(150, s * 40, 58), (265, s * 4, 36)], [1.6, 1.6], "M_Metal", seg=6)
    # load: three bales on the deck, one tipped, loose hay scattered
    for (x, y, z, yaw) in ((-110, -40, DZ + 21, 2), (-110, 40, DZ + 21, -3), (-25, 0, DZ + 61, 88)):
        _bale_square(b, (x, y, z), rnd, yaw=yaw)
    _bale_square(b, (40, 30, DZ + 23), rnd, yaw=30)
    for _ in range(14):
        x, y = rnd.uniform(-160, 170), rnd.uniform(-80, 80)
        a0 = rnd.uniform(0, 180)
        for _ in range(rnd.randint(4, 9)):
            b.box((x + rnd.uniform(-6, 6), y + rnd.uniform(-6, 6), DZ + 0.3), (rnd.uniform(8, 22), 0.7, 0.3), "M_Hay",
                  rot=(0, a0 + rnd.uniform(-30, 30), 0))
    o = b.finish(smooth=40)
    ucx("SM_Barn_Wagon", 0, (0, 0, 70), (390, 200, 140))
    ucx("SM_Barn_Wagon", 1, (280, 0, 25), (200, 100, 50))
    return o


# ---------------------------------------------------------------- trough

def build_trough():
    """Galvanised stock tank, 2 m x 0.7 m, round ends: thin walls with a rolled top rim, pressed ribs,
    a drain plug and two skids. Hollow so it reads as a tank from above."""
    b = Builder("SM_Barn_Trough", ["M_Metal"])
    L, R, H, T = 130.0, 35.0, 55.0, 0.8          # straight length, end radius, height, wall
    for s in (-1, 1):
        x = s * L / 2
        arc = (-90, 90) if s > 0 else (90, 270)
        b.lathe([(R - T, 2), (R, 2), (R, H), (R - T, H)], "M_Metal", c=(x, 0, 0), axis="Z", seg=16, arc=arc, closed=True)
        rim = [(R + 1.6 * math.cos(t) - 0.4, H + 1.6 * math.sin(t)) for t in [2 * math.pi * k / 8 for k in range(8)]]
        b.lathe(rim, "M_Metal", c=(x, 0, 0), axis="Z", seg=16, arc=arc, closed=True)
        for z in (14, 34):
            b.lathe([(R, z - 2), (R + 0.9, z - 1), (R + 0.9, z + 1), (R, z + 2)], "M_Metal", c=(x, 0, 0), axis="Z", seg=16,
                    arc=arc, closed=True)
        b.lathe([(0, 0), (R, 0), (R, 2), (0, 2)], "M_Metal", c=(x, 0, 0), axis="Z", seg=16, arc=arc, closed=True)
    for s in (-1, 1):
        b.box((0, s * (R - T / 2), H / 2 + 1), (L, T, H - 2), "M_Metal")
        b.cyl((0, s * (R - 0.4), H), 1.6, L, "X", "M_Metal", seg=8, jitter=0)
        for z in (14, 34):
            b.chamfer_box((0, s * (R + 0.2), z), (L, 1.4, 4), "M_Metal", bev=0.5)
        b.chamfer_box((s * 50, 0, 1.5), (8, 2 * R - 6, 3), "M_Metal", bev=0.6)
    b.box((0, 0, 1), (L, 2 * R, 2), "M_Metal")
    b.cyl((L / 2 + R - 2, 0, 6), 2.4, 5, "X", "M_Metal", seg=8, jitter=0)
    o = b.finish(smooth=40)
    ucx("SM_Barn_Trough", 0, (0, 0, 28), (L + 2 * R, 2 * R, 56))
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
