"""Junkyard props, medium detail: scrap piles (SM_Junk_ScrapPile_A/B), car, tyre and oil drum.

The remaining junkyard meshes (container, fridge, pallet, fences) were modelled earlier in Junkyard_M01.blend
without a script. The tyre and drum are also scattered in other modules (barn, generator, exit, well, ...).

A pile is a low heap of rusty fines (Builder.mound) with recognisable junk tumbled over it: oil drums, tyres,
wheel rims, corrugated sheets, bent pipes, I-beam offcuts, car doors and bonnets, a washing machine shell,
rebar, broken pallet boards. Everything sits on the heap surface (height function from mound) and is tipped
by a random amount.

Material slots (UE instances):
    M_Rust    heap and bare steel       -> MI_Lib_Rust
    M_Paint   red painted panels/drums  -> MI_Lib_PaintRed
    M_PaintB  blue painted              -> MI_Lib_PaintBlue
    M_PaintW  white goods               -> MI_Lib_PaintWhite
    M_Rubber  tyres                     -> MI_Lib_Rubber
    M_Wood    pallet boards             -> MI_Lib_Wood
    M_Galv    corrugated sheets         -> MI_Lib_Galv

Run headless:
    blender -b --python mapgen_blender.py --python build_junk.py
All sizes are UE cm. Pivot is the bottom centre of the heap.
"""
import math
import random

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Junkyard"
MATS = ["M_Rust", "M_Paint", "M_PaintB", "M_PaintW", "M_Rubber", "M_Wood", "M_Galv"]


def _drum(b, c, rot, rnd, mat):
    """55-gallon drum: two rolling hoops, rims, dented"""
    dent = [rnd.uniform(0, 2 * math.pi) for _ in range(2)]
    prof = [(0, 0), (28, 0), (29, 1.5), (29, 2.5), (28.5, 3), (28.5, 27), (29.6, 28.5), (28.5, 30), (28.5, 58), (29.6, 59.5),
            (28.5, 61), (28.5, 85), (29, 85.5), (29, 87), (28, 88), (0, 88)]
    def rs(i, a):
        k = 1.0
        for d in dent:
            k -= 0.08 * max(0, math.cos(a - d)) ** 6 * math.sin(math.pi * prof[i][1] / 88)
        return k
    b.lathe(prof, mat, c=c, axis="Z", seg=14, rot=rot, ring_scale=rs)


def _tyre(b, c, rot, rnd, R=34, W=20):
    hw = W / 2
    prof = [(R * 0.62, -hw * 0.8), (R * 0.8, -hw * 1.02), (R * 0.97, -hw * 0.9), (R, -hw * 0.5), (R, hw * 0.5),
            (R * 0.97, hw * 0.9), (R * 0.8, hw * 1.02), (R * 0.62, hw * 0.8), (R * 0.6, 0)]
    b.lathe(prof, "M_Rubber", c=c, axis="Z", seg=16, rot=rot, closed=True,
            ring_scale=lambda i, a: 1 + (0.025 * (math.sin(a * 40) > 0) if i in (3, 4) else 0))


def _rim(b, c, rot):
    prof = [(0, -3), (14, -3), (16, -6), (18, -6), (19, -8), (21, -8), (21, 8), (19, 8), (18, 6), (16, 6), (14, 0), (0, 0)]
    b.lathe(prof, "M_Rust", c=c, axis="Z", seg=18, rot=rot)


def _ibeam(b, c, rot, L, rnd):
    b.group(c, rot, [((0, 0, 0), (L, 1.2, 18), "M_Rust", 0.2), ((0, 0, 9), (L, 10, 1.4), "M_Rust", 0.2),
                     ((0, 0, -9), (L, 10, 1.4), "M_Rust", 0.2)])


def _door(b, c, rot, mat, rnd):
    """Car door: panel with the window frame open above"""
    b.group(c, rot, [((0, 0, 0), (105, 6, 62), mat, 2.5), ((0, -1, 46), (100, 3, 4), mat, 0.8), ((-48, -1, 62), (4, 3, 36), mat, 0.8),
                     ((20, -1, 76), (64, 3, 4), mat, 0.8), ((0, -4, 18), (14, 2, 3), "M_Rust", 0.4)])


def _bonnet(b, c, rot, mat):
    """Car bonnet: a wide shallow dome"""
    pts = []
    for x in (-60, 60):
        for y in (-70, -50, 0, 50, 70):
            z = 6 * (1 - (y / 70) ** 2) * (0.7 if x > 0 else 1.0)
            pts += [(x, y, z), (x, y, z - 2.0)]
    b.hull(pts, mat, c=c, rot=rot)


def _washer(b, c, rot, rnd):
    b.group(c, rot, [((0, 0, 0), (60, 60, 85), "M_PaintW", 2), ((0, 0, 43), (62, 62, 2), "M_PaintW", 0.6),
                     ((30.5, 0, 18), (1.5, 50, 10), "M_Rust", 0.4)])
    from_ = _rot(rot) @ Vector((31, 0, 5))
    b.cyl((c[0] + from_.x, c[1] + from_.y, c[2] + from_.z), 17, 2.5, "X", "M_Rust", seg=16, jitter=0, rot=rot)


def _sheet(b, c, rot, rnd):
    """Corrugated sheet, bent or flat"""
    w, h = rnd.uniform(70, 110), rnd.uniform(150, 240)
    b.corrugated(c, w, h, "M_Galv" if rnd.random() < 0.6 else "M_Rust", amp=1.8, pitch=7.6, rot=rot, thick=0.4)


def _pipe(b, c, rot, rnd):
    L = rnd.uniform(150, 320)
    r = rnd.uniform(2.5, 8)
    bend = rnd.uniform(-0.25, 0.25)
    R = _rot(rot)
    pts = []
    for k in range(6):
        t = k / 5 - 0.5
        p = R @ Vector((t * L, 0, bend * L * (0.25 - t * t)))
        pts.append((c[0] + p.x, c[1] + p.y, c[2] + p.z))
    b.tube(pts, [r] * 6, "M_Rust", seg=8)


def _boards(b, c, rot, rnd):
    parts = []
    for k in range(rnd.randint(2, 4)):
        parts.append(((0, -40 + k * 27, 0), (rnd.uniform(70, 120), 12, 2.2), "M_Wood", 0.4))
    parts += [((-45, 0, -4), (10, 100, 7), "M_Wood", 0.8), ((45, 0, -4), (10, 100, 7), "M_Wood", 0.8)]
    b.group(c, rot, parts)


def _rebar(b, c, rot, rnd):
    R = _rot(rot)
    for k in range(rnd.randint(4, 7)):
        L = rnd.uniform(120, 260)
        o = Vector((0, rnd.uniform(-6, 6), rnd.uniform(-4, 4)))
        bend = rnd.uniform(-0.3, 0.3)
        pts = []
        for i in range(4):
            t = i / 3 - 0.5
            p = R @ (o + Vector((t * L, bend * L * (0.25 - t * t), 0)))
            pts.append((c[0] + p.x, c[1] + p.y, c[2] + p.z))
        b.tube(pts, [0.8] * 4, "M_Rust", seg=4)


ITEMS = [(_drum, 6), (_tyre, 7), (_rim, 3), (_sheet, 6), (_pipe, 6), (_ibeam, 3), (_door, 3), (_bonnet, 2), (_washer, 1),
         (_boards, 3), (_rebar, 2)]


def build_pile(name, seed, rx, ry, H, count):
    rnd = random.Random(seed)
    random.seed(seed)
    b = Builder(name, MATS)
    hgt = b.mound((0, 0, 0), rx, ry, H, "M_Rust", rnd, seg=28, rings=7, rough=0.18, power=0.9)
    bag = [f for f, n in ITEMS for _ in range(n)]
    rnd.shuffle(bag)
    bag = (bag * 3)[:count]
    for f in bag:
        r, a = rnd.random() ** 0.8, rnd.uniform(0, 2 * math.pi)
        x, y = rx * 0.95 * r * math.cos(a), ry * 0.95 * r * math.sin(a)
        z = hgt(x, y)
        # tip items roughly with the slope of the heap, plus a random tumble
        dz = (hgt(x + 20, y) - hgt(x - 20, y)) / 40
        dzy = (hgt(x, y + 20) - hgt(x, y - 20)) / 40
        yaw = rnd.uniform(0, 360)
        tumble = (rnd.uniform(-25, 25) + math.degrees(math.atan(dz)) * 0.8, yaw, rnd.uniform(-25, 25) - math.degrees(math.atan(dzy)) * 0.8)
        if f is _drum:
            if rnd.random() < 0.6:   # lying on its side
                _drum(b, (x, y, z - 6), (90 + rnd.uniform(-15, 15), yaw, rnd.uniform(-10, 10)), rnd, rnd.choice(["M_Paint", "M_PaintB", "M_Rust"]))
            else:
                _drum(b, (x, y, z - 15), (rnd.uniform(-12, 12), yaw, rnd.uniform(-12, 12)), rnd, rnd.choice(["M_Paint", "M_PaintB", "M_Rust"]))
        elif f is _tyre:
            _tyre(b, (x, y, z + 2), tumble, rnd, R=rnd.uniform(30, 40), W=rnd.uniform(16, 24))
        elif f is _rim:
            _rim(b, (x, y, z + 1), tumble)
        elif f is _sheet:
            _sheet(b, (x, y, z + 3), (90 + math.degrees(math.atan(dz)) + rnd.uniform(-20, 20), yaw, rnd.uniform(-15, 15)), rnd)   # thin axis up: lying on the heap
        elif f is _pipe:
            _pipe(b, (x, y, z + 3), tumble, rnd)
        elif f is _ibeam:
            _ibeam(b, (x, y, z + 5), tumble, rnd.uniform(140, 260), rnd)
        elif f is _door:
            _door(b, (x, y, z + 10), (rnd.uniform(-20, 20), yaw, 70 + rnd.uniform(-20, 20)), rnd.choice(["M_Paint", "M_PaintB", "M_PaintW"]), rnd)
        elif f is _bonnet:
            _bonnet(b, (x, y, z + 3), tumble, rnd.choice(["M_Paint", "M_PaintB"]))
        elif f is _washer:
            _washer(b, (x, y, z + 30), (rnd.uniform(-30, 30), yaw, rnd.uniform(-30, 30)), rnd)
        elif f is _boards:
            _boards(b, (x, y, z + 4), tumble, rnd)
        else:
            _rebar(b, (x, y, z + 2), tumble, rnd)
    # small crushed bits all over the heap so it does not read as a smooth dome
    for _ in range(count * 2):
        r, a = rnd.random() ** 0.6, rnd.uniform(0, 2 * math.pi)
        x, y = rx * r * math.cos(a), ry * r * math.sin(a)
        s = rnd.uniform(8, 26)
        pts = [(rnd.uniform(0.5, 1) * s * ix, rnd.uniform(0.4, 1) * s * iy * 0.7, rnd.uniform(0.1, 0.4) * s * iz)
               for ix in (-1, 1) for iy in (-1, 1) for iz in (-1, 1)]
        b.hull(pts, rnd.choice(["M_Rust", "M_Rust", "M_Rust", "M_Paint", "M_PaintB", "M_Galv", "M_Wood"]), c=(x, y, hgt(x, y) + 1),
               rot=(rnd.uniform(-30, 30), rnd.uniform(0, 360), rnd.uniform(-30, 30)))
    o = b.finish(smooth=40)
    ucx(name, 0, (0, 0, H * 0.3), (rx * 1.5, ry * 1.5, H * 0.6))
    ucx(name, 1, (0, 0, H * 0.75), (rx * 0.8, ry * 0.8, H * 0.5))
    return o


# ---------------------------------------------------------------------------------------------- loose props
# These keep the size, pivot and material slot order of the first versions, because the levels place them with
# per-actor override materials (index 0 = paint colour).

def build_barrel():
    """SM_Junk_Barrel: 55-gallon steel drum, r 30 x 88, pivot at the bottom centre. Slots: paint, rust."""
    rnd = random.Random(7)
    random.seed(7)
    b = Builder("SM_Junk_Barrel", ["M_Paint", "M_Rust"])
    dent = [(rnd.uniform(0, 2 * math.pi), rnd.uniform(0.25, 0.7), rnd.uniform(0.07, 0.12)) for _ in range(3)]
    # profile: bottom recessed in the chime, two rolling hoops, top chime; the bottom ring and chime rims are rust
    prof = [(0, 1.5), (27.5, 1.5), (28.6, 0), (29.6, 0.8), (29.6, 2.6), (28.6, 3.4), (28.6, 26.5), (29.8, 28), (29.8, 29.4),
            (28.6, 30.8), (28.6, 57.2), (29.8, 58.6), (29.8, 60), (28.6, 61.5), (28.6, 84.6), (29.6, 85.4), (29.6, 87.4),
            (28.6, 88), (27.5, 86.5), (0, 86.5)]
    mats = ["M_Rust"] * 5 + ["M_Paint"] * 12 + ["M_Rust", "M_Paint"]
    zs = [p[1] for p in prof]

    def rs(i, a):
        k = 1.0
        for d, h, s in dent:
            k -= s * max(0, math.cos(a - d)) ** 6 * math.exp(-((zs[i] / 88 - h) / 0.16) ** 2)
        return k
    b.lathe(prof, "M_Paint", c=(0, 0, 0), axis="Z", seg=28, ring_scale=rs, mats=mats)
    # bungs on the lid (large and small) and a rust bloom under the top chime
    b.lathe([(0, 0), (4.2, 0), (4.2, 1.6), (3.4, 2.2), (0, 2.2)], "M_Rust", c=(15, 6, 86.4), seg=10)
    b.lathe([(0, 0), (2.6, 0), (2.6, 1.4), (2.0, 1.9), (0, 1.9)], "M_Rust", c=(-17, -4, 86.4), seg=8)
    o = b.finish(smooth=35)
    ucx("SM_Junk_Barrel", 0, (0, 0, 44), (60, 60, 88))
    return o


def build_tire():
    """SM_Junk_Tire: car tyre lying flat, R 37 x 22, pivot at the bottom centre."""
    rnd = random.Random(8)
    random.seed(8)
    b = Builder("SM_Junk_Tire", ["M_Rubber"])
    R, hw = 36.5, 11
    prof = [(R * 0.64, -hw * 0.62), (R * 0.68, -hw * 0.86), (R * 0.8, -hw), (R * 0.92, -hw * 0.95), (R * 0.985, -hw * 0.72),
            (R, -hw * 0.45), (R, -hw * 0.1), (R, hw * 0.1), (R, hw * 0.45), (R * 0.985, hw * 0.72), (R * 0.92, hw * 0.95),
            (R * 0.8, hw), (R * 0.68, hw * 0.86), (R * 0.64, hw * 0.62), (R * 0.62, 0)]
    sag = rnd.uniform(0, 2 * math.pi)

    def tread(i, a):
        k = 1.0
        if i in (5, 6, 7, 8):   # tread blocks with a centre groove and zig-zag sipes
            blk = (math.sin(a * 24 + (0.9 if i in (5, 6) else 0)) > -0.2)
            k += 0.045 * blk - (0.02 if i in (6, 7) else 0)
        return k * (1 - 0.015 * math.cos(a - sag))   # slightly out of round from lying in the yard
    b.lathe(prof, "M_Rubber", c=(0, 0, hw), axis="Z", seg=48, closed=True, ring_scale=tread)
    # raised lettering band on the top sidewall
    for k in range(18):
        a = 2 * math.pi * k / 40 + 0.4
        b.chamfer_box((math.cos(a) * R * 0.86, math.sin(a) * R * 0.86, 2 * hw + 0.1), (2.2, 3.6, 0.8), "M_Rubber", bev=0.3,
                      rot=(0, math.degrees(a), 0))
    o = b.finish(smooth=40)
    ucx("SM_Junk_Tire", 0, (0, 0, hw), (74, 74, 2 * hw))
    return o


def _car_wheel(b, c, flat=0.0, rnd=None, hub=True):
    """Wheel on axis Y at c: tyre (rubber), steel rim (rust). flat squashes the bottom (flat tyre)."""
    R, hw = 32, 10.5
    prof = [(R * 0.62, -hw * 0.7), (R * 0.82, -hw), (R * 0.96, -hw * 0.8), (R, -hw * 0.4), (R, hw * 0.4), (R * 0.96, hw * 0.8),
            (R * 0.82, hw), (R * 0.62, hw * 0.7), (R * 0.6, 0)]

    def sq(i, a):
        s = 1 + 0.025 * (math.sin(a * 30) > 0) * (i in (3, 4))
        # lathe axis Y: angle 90 deg is the bottom
        return s * (1 - flat * max(0.0, math.sin(a)) ** 6)
    b.lathe(prof, "M_Rubber", c=c, axis="Y", seg=28, closed=True, ring_scale=sq)
    if hub:
        b.lathe([(0, -4), (13, -4), (16, -7), (19.6, -7), (19.6, 6), (17, 6), (13, 1), (6, 1), (5, 3), (0, 3)], "M_Rust",
                c=c, axis="Y", seg=20)


def build_car():
    """SM_Junk_Car: rusting 1980s saloon, 464 x 184 x 149, pivot at the floor centre, nose at +X.
    Slots (order fixed by the level overrides): M_Paint body colour, M_Rust bare steel/bumpers, M_Rubber tyres,
    seals and interior, M_Glass remaining window panes and lamps."""
    rnd = random.Random(9)
    random.seed(9)
    b = Builder("SM_Junk_Car", ["M_Paint", "M_Rust", "M_Rubber", "M_Glass"])
    L2, W2 = 226, 89          # half length, half width of the body
    wx = (140, -138)          # axle positions
    sill, belt = 30, 86       # body bottom, waistline
    # lower body: one hull per section between the wheel arches so the arches stay open
    def body_section(x0, x1, z0, ztop0, ztop1, w0=W2, w1=W2, nose=False):
        pts = []
        for x, zt, w in ((x0, ztop0, w0), (x1, ztop1, w1)):
            for s in (-1, 1):
                pts += [(x, s * (w - 4), z0), (x, s * w, z0 + 6), (x, s * w, zt - 5), (x, s * (w - 5), zt)]
        b.hull(pts, "M_Paint")
    # arches: the body above each wheel is a section from sill+40 up
    for xa in wx:
        body_section(xa - 40, xa + 40, sill + 34, belt - (4 if xa > 0 else 0) - (2 if xa > 0 else 0), belt - (6 if xa > 0 else 0))
    body_section(wx[1] + 40, wx[0] - 40, sill, belt, belt - 2)                                     # cabin, between arches
    body_section(wx[0] + 40, L2 - 4, sill + 8, belt - 6, belt - 10, W2, W2 - 4)                     # front overhang
    body_section(-L2 + 4, wx[1] - 40, sill + 8, belt - 2, belt - 3, W2 - 4, W2)                     # rear overhang
    # dents: a caved-in front wing and a crumpled rear corner (rust showing)
    b.hull([(wx[0] + 10 + dx, W2 + 0.5, z) for dx in (-25, 25) for z in (55, 78)] + [(wx[0] + 10, W2 - 6, 66)], "M_Rust")
    # rust-through along the sills, arch lips and lower doors (thin patches just proud of the paint)
    for k in range(9):
        s_ = rnd.choice((-1, 1))
        x = rnd.uniform(-L2 + 20, L2 - 20)
        if any(abs(x - xa) < 44 for xa in wx):
            z0, z1 = sill + 34, sill + 34 + rnd.uniform(8, 16)
        else:
            z0, z1 = sill + rnd.uniform(0, 4), sill + rnd.uniform(10, 26)
        w = rnd.uniform(14, 40)
        b.hull([(x + dx * w / 2 + rnd.uniform(-4, 4), s_ * (W2 + 0.4 + t), z) for dx in (-1, 1) for z in (z0, z1) for t in (0, 0.3)],
               "M_Rust")
    # bonnet and boot lids, slightly domed, bonnet standing a few cm proud and ajar
    def lid(x0, x1, z0, z1, mat="M_Paint", lift=0.0):
        pts = []
        for x, z in ((x0, z0), (x1, z1 + lift)):
            for y in (-W2 + 6, -W2 * 0.5, 0, W2 * 0.5, W2 - 6):
                bump = 2.5 * (1 - (y / W2) ** 2)
                pts += [(x, y, z + bump), (x, y, z + bump - 2)]
        b.hull(pts, mat)
    lid(wx[0] - 58, L2 - 10, belt + 1, belt - 7, lift=9)                   # bonnet sprung open at the front
    # greenhouse: pillars, roof and the remaining glass
    wsx, rsx = wx[0] - 60, wx[1] + 20                                       # windscreen / rear screen bases
    roof_f, roof_r, roof_z = wsx - 62, rsx + 52, 146
    lid(-L2 + 6, rsx, belt - 1, belt + 1)                                  # boot
    for s in (-1, 1):
        yb, yt = s * (W2 - 6), s * (W2 - 14)
        b.tube([(wsx, yb, belt), (roof_f, yt, roof_z - 3)], [3.2, 2.8], "M_Paint", seg=6)    # A pillar
        b.tube([(-8, yb, belt), (-8, yt, roof_z - 3)], [4, 3.6], "M_Paint", seg=6)            # B pillar
        b.tube([(rsx, yb, belt), (roof_r, yt, roof_z - 3)], [5, 4], "M_Paint", seg=6)         # C pillar
        b.tube([(wsx, yb, belt + 1), (rsx, yb, belt + 1)], [1.6, 1.6], "M_Rubber", seg=5)    # window seal
    roof = []
    for x in (roof_f, (roof_f + roof_r) / 2, roof_r):
        for y in (-W2 + 12, 0, W2 - 12):
            z = roof_z - 2 * (y / W2) ** 2 - (4 if abs(x - (roof_f + roof_r) / 2) < 1 and y == 0 else 0)  # caved centre
            roof += [(x, y, z), (x, y, z - 3)]
    b.hull(roof, "M_Paint")
    # glass: cracked windscreen (two panes meeting at a crack), rear screen gone, one side window left
    for k, (y0, y1) in enumerate(((-W2 + 10, 4), (4, W2 - 10))):
        b.hull([(wsx + 1, y0, belt + 2), (wsx + 1, y1, belt + 2), (roof_f + 1, y0 * 0.95, roof_z - 4), (roof_f + 1, y1 * 0.95, roof_z - 4)]
               + [(wsx + 2, y0, belt + 2), (roof_f + 2, y1 * 0.95, roof_z - 4)], "M_Glass")
    b.hull([(-12, W2 - 7.5, belt + 2), (wsx - 8, W2 - 7.5, belt + 2), (-12, W2 - 13, roof_z - 8), (roof_f - 4, W2 - 13, roof_z - 8),
            (-12, W2 - 8.5, belt + 2), (roof_f - 4, W2 - 14, roof_z - 8)], "M_Glass")
    b.hull([(rsx + 8, -W2 + 7.5, belt + 2), (-14, -W2 + 7.5, belt + 2), (-14, -W2 + 13, roof_z - 30), (rsx + 30, -W2 + 12, roof_z - 30),
            (-14, -W2 + 8.5, belt + 2), (rsx + 30, -W2 + 13, roof_z - 30)], "M_Glass")   # broken lower half pane
    # door shut lines and handles (thin dark strips set on the body side)
    for s in (-1, 1):
        for x in (wx[0] - 44, -8, wx[1] + 42):
            b.chamfer_box((x, s * (W2 + 0.3), sill + 30), (1.2, 0.8, 52), "M_Rubber", bev=0.2)
        for x in (wx[0] - 70, -30):
            b.chamfer_box((x, s * (W2 + 1), belt - 10), (13, 2, 3), "M_Rust", bev=0.6)
        b.chamfer_box((wx[0] - 50, s * (W2 + 7), belt + 6), (10, 12, 8), "M_Paint", bev=1.5)   # mirror
    # bumpers, grille, lamps, plate
    for x, d in ((L2 - 2, 1), (-L2 + 2, -1)):
        b.chamfer_box((x, 0, sill + 16), (10, 2 * W2 + 4, 14), "M_Rust", bev=3, rot=(0, 0, d * rnd.uniform(-3, 3)))
        b.chamfer_box((x + d * 4, 0, sill + 16), (4, 50, 12), "M_Paint", bev=0.8)   # plate
    for k in range(6):
        b.chamfer_box((L2 - 3, 0, sill + 32 + k * 5), (2.5, 70, 1.6), "M_Rust", bev=0.3)
    for s in (-1, 1):
        b.lathe([(0, 0), (9, 0), (9.5, 3), (8, 4), (0, 3.5)], "M_Glass", c=(L2 - 5, s * 58, sill + 42), axis="X", seg=14)
        b.chamfer_box((-L2 + 3, s * 66, sill + 44), (3, 30, 13), "M_Glass", bev=0.8)   # tail lamps
    b.tube([(-L2 + 30, 40, sill + 2), (-L2 - 4, 44, sill + 4)], [3.2, 3.2], "M_Rust", seg=7)   # exhaust
    # underside: floor pan and axles
    b.chamfer_box((0, 0, sill + 4), (2 * L2 - 40, 2 * W2 - 20, 6), "M_Rust", bev=1)
    for xa in wx:
        b.tube([(xa, -W2 + 10, 32), (xa, W2 - 10, 32)], [3.5, 3.5], "M_Rust", seg=6)
    # wheels: front-left tyre flat so the car sits crooked
    _car_wheel(b, (wx[0], W2 - 12, 29), flat=0.1, rnd=rnd)
    _car_wheel(b, (wx[0], -W2 + 12, 32), rnd=rnd)
    _car_wheel(b, (wx[1], W2 - 12, 32), rnd=rnd)
    _car_wheel(b, (wx[1], -W2 + 12, 32), rnd=rnd)
    # interior: bench seats, dash, steering wheel
    for x, hgt in ((-20, 52), (-90, 50)):
        b.round_box((x, 0, belt - 18), (48, 2 * W2 - 30, 16), "M_Rubber", r=5, steps=2)
        b.round_box((x - 22, 0, belt + 10), (12, 2 * W2 - 34, hgt - 10), "M_Rubber", r=4, steps=2, rot=(-14, 0, 0))
    b.round_box((wsx - 12, 0, belt + 4), (26, 2 * W2 - 24, 14), "M_Rubber", r=4, steps=2)
    b.lathe([(15, -1.6), (16.6, 0), (15, 1.6), (13.4, 0)], "M_Rubber", c=(wsx - 30, 40, belt + 14), axis="X", seg=16, closed=True,
            rot=(-25, 0, 0))
    o = b.finish(smooth=38)
    ucx("SM_Junk_Car", 0, (0, 0, (sill + belt) / 2 + 4), (2 * L2, 2 * W2, belt - sill + 8))
    ucx("SM_Junk_Car", 1, ((roof_f + roof_r) / 2 + 10, 0, (belt + roof_z) / 2), (roof_f - roof_r + 40, 2 * W2 - 12, roof_z - belt))
    ucx("SM_Junk_Car", 2, (wx[0], 0, 30), (64, 2 * W2, 60))
    ucx("SM_Junk_Car", 3, (wx[1], 0, 30), (64, 2 * W2, 60))
    return o


PROPS = {"SM_Junk_Barrel": build_barrel, "SM_Junk_Tire": build_tire, "SM_Junk_Car": build_car}


def build_all(names=None):
    """names: None for the scrap piles only (as before), or a list of names from PROPS / the scrap piles"""
    out = []
    piles = {"SM_Junk_ScrapPile_A": lambda: build_pile("SM_Junk_ScrapPile_A", 41, 360, 270, 170, 54),
             "SM_Junk_ScrapPile_B": lambda: build_pile("SM_Junk_ScrapPile_B", 42, 300, 230, 120, 40)}
    for n in names or list(piles):
        out.append((PROPS.get(n) or piles[n])())
    return out


if __name__ == "__main__" and bpy.app.background:
    for ob in list(bpy.data.objects):
        bpy.data.objects.remove(ob)
    for o in build_all(["SM_Junk_ScrapPile_A", "SM_Junk_ScrapPile_B", *PROPS]):
        export_fbx(o.name, OUT)
    print("junk props exported")
