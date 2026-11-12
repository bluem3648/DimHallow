"""Builds the logging camp module meshes (M grade, 40 m slot), medium detail.

Run inside Blender after loading mapgen_blender.py:
    exec(open(r"<repo>/SourceArt/MapGen/Logging/build_logging.py", encoding="utf-8").read())
    build_all()
All sizes are UE cm. Each mesh keeps the size and pivot of the first version so the level placement still fits.

Material slots (UE instances):
    M_Bark      -> MI_Forest_Bark          M_EndGrain -> MI_Forest_EndGrain
    M_Wood      -> MI_Lib_Wood (sawn/hewn timber, tool handles)
    M_Metal     -> MI_Lib_Rust / MI_Lib_Iron (see ue_prop_swap groups)
    M_RoofMetal -> MI_Lib_Rust             M_Paint -> MI_Lib_PaintGreen
    M_Rubber    -> MI_Lib_Rubber           M_Sawdust -> MI_Log_Sawdust
Bark UV runs along the log (tube V), end grain caps get a disc UV so the ring texture is centred.
"""
import math
import random

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Logging"
if "make_stump" not in globals():      # detailed stumps shared with the forest
    exec(open(OUT + r"\..\Forest\build_stumps.py", encoding="utf-8").read())


# ----------------------------------------------------------------------------------------------- shared parts
def bark_ring(rnd, ridge=0.035, oval=0.04):
    """ring_scale for bark: furrows that drift slightly along the trunk and a little ovality"""
    n = rnd.randint(11, 15)
    ph = [rnd.uniform(0, 2 * math.pi) for _ in range(3)]

    def f(i, a):
        return 1 + ridge * (abs(math.sin(n * a / 2 + ph[0] + 0.35 * i)) - 0.6) + oval * math.sin(2 * a + ph[1])
    return f


def log(b, rnd, p0, p1, r0, r1, seg=12, bend=0.0, n=4, caps=(True, True)):
    """Bark log between p0 and p1 (sagging by bend cm at the middle), radius r0 -> r1, end grain caps."""
    P0, P1 = Vector(p0), Vector(p1)
    side = (P1 - P0).cross(Vector((0, 0, 1)))
    side = side.normalized() if side.length > 1e-3 else Vector((1, 0, 0))
    pts, rad = [], []
    for k in range(n + 1):
        t = k / n
        p = P0.lerp(P1, t) + side * bend * math.sin(math.pi * t)
        pts.append(tuple(p))
        rad.append(r0 + (r1 - r0) * t)
    b.tube(pts, rad, "M_Bark", seg=seg, cap_mat="M_EndGrain", close_end=caps[1], cap_start=caps[0], ring_scale=bark_ring(rnd))


def splinters(b, rnd, c, r, n, hmin, hmax, side=None, mat="M_EndGrain"):
    """Jagged wood fibres standing up from a broken end: thin tapering slivers (hulls) inside radius r of c"""
    for _ in range(n):
        a = side + rnd.uniform(-1.1, 1.1) if side is not None else rnd.uniform(0, 2 * math.pi)
        d = r * math.sqrt(rnd.uniform(0.05, 1))
        x, y = c[0] + math.cos(a) * d, c[1] + math.sin(a) * d
        w, t, h = rnd.uniform(4, 11), rnd.uniform(1.5, 4), rnd.uniform(hmin, hmax)
        lean = (rnd.uniform(-6, 6), rnd.uniform(-6, 6))
        tx = math.cos(a + math.pi / 2)
        ty = math.sin(a + math.pi / 2)
        base = [(x + tx * w / 2 * s + math.cos(a) * t / 2 * q, y + ty * w / 2 * s + math.sin(a) * t / 2 * q, c[2] - 2)
                for s in (-1, 1) for q in (-1, 1)]
        tip = [(x + lean[0] + tx * w * 0.12 * s, y + lean[1] + ty * w * 0.12 * s, c[2] + h) for s in (-1, 1)]
        b.hull(base + tip, mat)


def hewn_post(b, c, w, h, mat="M_Wood", rot=None, point=0.0):
    """Squared post with chamfered edges; point > 0 adds a pyramid tip of that height"""
    b.chamfer_box(c, (w, w, h), mat, bev=w * 0.12, rot=rot)
    if point:
        R = _rot(rot)
        top = R @ Vector((0, 0, h / 2))
        tc = (c[0] + top.x, c[1] + top.y, c[2] + top.z)
        pts = [(sx * w / 2 * 0.9, sy * w / 2 * 0.9, 0) for sx in (-1, 1) for sy in (-1, 1)] + [(0, 0, point)]
        b.hull(pts, mat, c=tc, rot=rot)


def blade(b, c, r, mat, axis="Y", teeth=40, t=0.6, hole=3.0):
    """Circular saw blade: thin disc with hooked teeth"""
    prof = [(hole, -t / 2), (r, -t / 2), (r, t / 2), (hole, t / 2)]

    def rs(i, a):
        if i in (1, 2):
            ph = (a * teeth / (2 * math.pi)) % 1.0
            return 1 - 0.06 * ph
        return 1.0
    b.lathe(prof, mat, c=c, axis=axis, seg=teeth * 2, closed=True, ring_scale=rs)


def split_wood(b, c, rot, L, R, arc, rnd):
    """Split firewood quarter: bark on the round side, end grain at the ends, bright split faces"""
    a0 = rnd.uniform(0, 360)
    prof = [(1.5, -L / 2), (R, -L / 2), (R, L / 2), (1.5, L / 2)]
    b.lathe(prof, "M_Bark", c=c, axis="X", seg=5, rot=rot, closed=True, arc=(a0, a0 + arc),
            mats=["M_EndGrain", "M_Bark", "M_EndGrain", "M_Wood"], cap_mat="M_Wood")


# ----------------------------------------------------------------------------------------------- stumps
def stump(name, rnd, r, h, kind="flat", flare=0.5, seed=0):
    """Detailed stump from build_stumps.make_stump (2026-11-12). The first version (stump_v1) still runs first and is
    thrown away, only so `rnd` advances exactly as before and the other logging meshes come out unchanged."""
    stump_v1(name, rnd, r, h, kind, flare)
    for o in [o for o in bpy.data.objects if o.name == name or o.name.startswith("UCX_" + name + "_")]:
        bpy.data.objects.remove(o, do_unlink=True)
    return make_stump(name, seed, r, h, kind=kind, bark="M_Bark", wood="M_EndGrain", flare=flare,
                      fungus=1 if kind == "flat" else 0)


def stump_v1(name, rnd, r, h, kind="flat", flare=0.5):
    """First version. Cut stump: furrowed trunk from below ground to h, flared root lobes and surface roots.
    kind: flat (chainsaw cut with a torn hinge strip), snap (broken while falling, tall splinters),
    slant (cut at an angle)."""
    b = Builder(name, ["M_Bark", "M_EndGrain"])
    phase, lobes = rnd.uniform(0, 6.28), rnd.choice([4, 5, 6])
    bark = bark_ring(rnd, ridge=0.05)
    n = 7
    top = h if kind != "slant" else h - r * 0.45
    pts = [(0, 0, -15 + (top + 15) * k / n) for k in range(n + 1)]
    rad = [r * (1 - 0.06 * k / n) for k in range(n + 1)]

    def ring(i, a):
        z = pts[i][2]
        fl = 1 + flare * math.exp(-max(z, 0) / 28) * (0.3 + 0.7 * max(0, math.cos(lobes * a + phase)) ** 2)
        return fl * bark(i, a)
    b.tube(pts, rad, "M_Bark", seg=22, cap_mat="M_EndGrain", close_end=(kind != "slant"), ring_scale=ring)
    rt = rad[-1]
    if kind == "flat":
        # hinge: a strip of torn fibres across the cut where the tree tipped over
        hx = rt * rnd.uniform(0.1, 0.25)
        for k in range(14):
            y = -rt * 0.75 + rt * 1.5 * k / 13
            b.hull([(hx + dx, y + dy, h - 1) for dx in (-3, 3) for dy in (-4, 4)]
                   + [(hx + rnd.uniform(-1, 1), y + rnd.uniform(-2, 2), h + rnd.uniform(2, 9))], "M_EndGrain")
    elif kind == "snap":
        splinters(b, rnd, (0, 0, h), rt * 0.9, 16, 12, 70, side=rnd.uniform(0, 6.28))
        splinters(b, rnd, (0, 0, h), rt * 0.95, 8, 4, 18)
        for k in range(5):     # bark-covered shards on the rim
            a = rnd.uniform(0, 2 * math.pi)
            x, y = math.cos(a) * rt, math.sin(a) * rt
            hh = rnd.uniform(15, 45)
            b.hull([(x + math.sin(a) * s * 7 - math.cos(a) * q * 3, y - math.cos(a) * s * 7 - math.sin(a) * q * 3, h - 4)
                    for s in (-1, 1) for q in (0, 1)] + [(x * 0.97, y * 0.97, h + hh)], "M_Bark")
    else:
        # slanted cut: the top is a hull from the last ring up to a tilted plane, with a thin end grain face on it
        tilt = math.radians(28)
        ringpts, cap = [], []
        for k in range(22):
            a = 2 * math.pi * k / 22
            rr = rt * ring(n, a)
            x, y = rr * math.cos(a), rr * math.sin(a)
            z = top + (x + rt) * math.tan(tilt) * 0.5
            ringpts += [(x, y, top - 0.5), (x, y, z)]
            cap.append((x * 0.97, y * 0.97, z + 0.3))
        b.hull(ringpts, "M_Bark")
        b.hull(cap + [(x, y, z + 0.9) for x, y, z in cap], "M_EndGrain")
    # surface roots that hug the ground and dive in
    for k in range(rnd.randint(5, 7)):
        a = phase / lobes + 2 * math.pi * k / lobes + rnd.uniform(-0.3, 0.3)
        L = rnd.uniform(r * 0.8, r * 1.6)
        c, sn = math.cos(a), math.sin(a)
        pr = [(c * r * 0.75, sn * r * 0.75, 8), (c * (r + L * 0.35), sn * (r + L * 0.35), 1),
              (c * (r + L * 0.7) - sn * 8, sn * (r + L * 0.7) + c * 8, -5), (c * (r + L), sn * (r + L), -25)]
        b.tube(pr, [r * 0.3, r * 0.2, r * 0.13, r * 0.07], "M_Bark", seg=8, close_end=False, ring_scale=bark_ring(rnd, 0.08, 0.15))
    o = b.finish(recalc_normals=False, smooth=50)
    ucx(name, 0, (0, 0, h / 2), (r * 2, r * 2, h))
    return o


# ----------------------------------------------------------------------------------------------- logs
def long_log(rnd):
    b = Builder("SM_Log_Long", ["M_Bark", "M_EndGrain"])
    log(b, rnd, (-450, 0, 30), (450, 0, 26), 30, 24, seg=18, bend=6, n=8)
    for k in range(5):  # trimmed branch stubs, cut flush or snapped
        x = rnd.uniform(-350, 400)
        a = rnd.uniform(0.3, math.pi - 0.3) * rnd.choice((1, -1))
        p0 = (x, math.cos(a) * 22, 30 + math.sin(a) * 22)
        Lb = rnd.uniform(8, 22)
        b.tube([p0, (x + 6, math.cos(a) * (28 + Lb), 30 + math.sin(a) * (28 + Lb))], [6, 4.5], "M_Bark", seg=7, cap_mat="M_EndGrain")
    o = b.finish(recalc_normals=False, smooth=50)
    ucx("SM_Log_Long", 0, (0, 0, 28), (900, 56, 56))
    return o


def log_pile(rnd):
    """Pyramid stack of 4 m logs between leaning stakes"""
    b = Builder("SM_Log_Pile", ["M_Bark", "M_EndGrain", "M_Wood"])
    rows = [6, 5, 4, 3, 2]
    r = 22
    for ri, n in enumerate(rows):
        for k in range(n):
            y = (k - (n - 1) / 2) * 2 * r * 0.98
            z = r + ri * r * 1.72
            rr = r * rnd.uniform(0.85, 1.08)
            L = 400 + rnd.uniform(-30, 30)
            x = rnd.uniform(-15, 15)
            log(b, rnd, (x - L / 2, y, z), (x + L / 2, y + rnd.uniform(-3, 3), z), rr, rr * 0.9, seg=12, bend=rnd.uniform(-3, 3), n=3)
    for s in (-1, 1):
        for x in (-150, 150):
            hewn_post(b, (x, s * 152, 95), 11, 190, rot=(0, 0, s * -6), point=10)
    # a cross tie between the stake pairs (over the top) and two bearers underneath
    for x in (-150, 150):
        b.chamfer_box((x, 0, 4), (16, 300, 8), "M_Wood", bev=1.2)
    o = b.finish(recalc_normals=False, smooth=50)
    ucx("SM_Log_Pile", 0, (0, 0, 90), (430, 300, 180))
    return o


# ----------------------------------------------------------------------------------------------- tools and benches
def sawhorse(rnd):
    """Two X-trestles holding a log, a bow saw left in a half-finished cut"""
    b = Builder("SM_Log_Sawhorse", ["M_Wood", "M_Bark", "M_EndGrain", "M_Metal"])
    for x in (-80, 80):
        for s in (-1, 1):
            b.chamfer_box((x + s * 4, 0, 58), (8, 9, 124), "M_Wood", bev=1, rot=(0, 0, s * 26))
        b.chamfer_box((x, 0, 30), (6, 66, 7), "M_Wood", bev=0.8)                 # spreader
    b.chamfer_box((0, 0, 46), (172, 7, 8), "M_Wood", bev=0.8, rot=(0, 0, 0))     # stretcher between the trestles
    for s in (-1, 1):
        b.chamfer_box((s * 40, 0, 60), (95, 5, 6), "M_Wood", bev=0.6, rot=(s * 18, 0, 0))   # diagonal braces
    # log resting in the crotches
    log(b, rnd, (-130, 0, 112), (130, 0, 110), 22, 20, seg=14, n=3)
    # bow saw: steel blade in the kerf, bent wooden bow above it
    kx = 35
    b.chamfer_box((kx, 0, 96), (0.4, 62, 6), "M_Metal", bev=0.1)
    bow = [(kx, -31, 99), (kx, -30, 120), (kx, -20, 136), (kx, 0, 141), (kx, 20, 136), (kx, 30, 120), (kx, 31, 99)]
    b.tube(bow, [1.6] * len(bow), "M_Wood", seg=6)
    o = b.finish(recalc_normals=False, smooth=40)
    ucx("SM_Log_Sawhorse", 0, (0, 0, 65), (260, 80, 130))
    return o


def chop_block(rnd):
    b = Builder("SM_Log_ChopBlock", ["M_Bark", "M_EndGrain", "M_Wood", "M_Metal"])
    log(b, rnd, (0, 0, 0), (0, 0, 60), 32, 31, seg=18, n=2)
    # axe buried in the top: curved hickory handle and a wedge head
    hp = [(4, 0, 62), (14, 2, 78), (26, 3, 96), (36, 3, 112)]
    b.tube(hp, [2.2, 2.0, 1.9, 2.3], "M_Wood", seg=7)
    b.hull([(-6, -1.2, 50), (6, -1.2, 50), (-6, 1.2, 50), (6, 1.2, 50), (-9, -2.5, 66), (9, -2.5, 66), (-9, 2.5, 66),
            (9, 2.5, 66), (-3, -2.8, 71), (5, -2.8, 71), (-3, 2.8, 71), (5, 2.8, 71)], "M_Metal", rot=(-32, 0, 0), c=(2, 0, 4))
    # split firewood thrown around it and two unsplit rounds
    for k in range(9):
        a = rnd.uniform(0, 2 * math.pi)
        d = rnd.uniform(55, 95)
        R = rnd.uniform(11, 17)
        split_wood(b, (math.cos(a) * d, math.sin(a) * d, R * 0.45), (rnd.uniform(-6, 6), math.degrees(a) + rnd.uniform(-40, 40), rnd.uniform(-180, 180)),
                   rnd.uniform(34, 42), R, rnd.choice((90, 110, 140)), rnd)
    for k in range(2):
        a = rnd.uniform(0, 2 * math.pi)
        x, y = math.cos(a) * 70, math.sin(a) * 70
        log(b, rnd, (x, y, 0), (x + rnd.uniform(-3, 3), y, 38), 15, 15, seg=12, n=1)
    o = b.finish(recalc_normals=False, smooth=45)
    ucx("SM_Log_ChopBlock", 0, (0, 0, 30), (64, 64, 60))
    return o


def shed(rnd):
    """Open-front lean-to tool shed, 6 x 4 m, open side faces +X. Corrugated roof, board walls with battens."""
    b = Builder("SM_Log_Shed", ["M_Wood", "M_RoofMetal", "M_Metal"])
    W, D = 600, 400
    hb, hf = 240, 300
    slope = math.degrees(math.atan2(hf - hb, D))
    roof_z = lambda x: hb + (x + D / 2) / D * (hf - hb)
    for y in (-W / 2, 0, W / 2):
        hewn_post(b, (-D / 2, y, hb / 2), 15, hb)
        hewn_post(b, (D / 2, y, hf / 2), 15, hf)
        b.chamfer_box((D / 2 - 20, y, hf - 28), (60, 8, 9), "M_Wood", bev=1, rot=(45, 0, 0))   # knee brace
    for x, hh in ((-D / 2, hb), (D / 2, hf)):
        b.chamfer_box((x, 0, hh - 8), (17, W + 20, 16), "M_Wood", bev=1.5)      # wall plates
    for y in (-W / 2, -W / 4, 0, W / 4, W / 2):                                  # rafters
        b.chamfer_box((0, y, (hb + hf) / 2 + 4), (D + 50, 7, 14), "M_Wood", bev=1, rot=(slope, 0, 0))
    for x in (-150, -50, 50, 150):                                               # purlins
        b.chamfer_box((x, 0, roof_z(x) + 15), (8, W + 40, 6), "M_Wood", bev=0.8)
    # corrugated sheets: one missing, one slid down at the front
    sh = 92
    y = -W / 2 - 25
    k = 0
    while y < W / 2 + 25:
        if k != 4:
            dx = 22 if k == 2 else 0
            yaw = 3 if k == 2 else rnd.uniform(-0.6, 0.6)
            b.corrugated((dx, y + sh / 2, (hb + hf) / 2 + 22 + dx * math.tan(math.radians(slope))), sh, D + 70, "M_RoofMetal", amp=1.8,
                         pitch=7.6, rot=(slope - 90, yaw, 0), thick=0.4)
        y += sh - 8
        k += 1
    # back wall and side walls: vertical boards with battens over the joints, a few missing or short
    y = -W / 2 + 12
    while y < W / 2:
        if rnd.random() > 0.08:
            hh = hb - rnd.uniform(0, 12)
            b.chamfer_box((-D / 2 - 9, y, hh / 2), (2.5, 23, hh), "M_Wood", bev=0.4)
            b.chamfer_box((-D / 2 - 11, y + 12.5, hh / 2), (2, 6, hh - 4), "M_Wood", bev=0.4)
        y += 25
    for s in (-1, 1):
        x = -D / 2 + 12
        while x < D / 2 - 60:
            hh = roof_z(x)
            if rnd.random() > 0.12:
                b.chamfer_box((x, s * (W / 2 + 9), hh / 2), (23, 2.5, hh), "M_Wood", bev=0.4)
            x += 25
        for z in (40, 200):
            b.chamfer_box((0, s * (W / 2 + 6), z), (D - 20, 4, 10), "M_Wood", bev=0.8)    # girts
    for z in (40, 200):
        b.chamfer_box((-D / 2 - 6, 0, z), (4, W - 20, 10), "M_Wood", bev=0.8)
    # workbench with a vice, shelf and tools
    bx = -D / 2 + 50
    for k in range(4):
        b.chamfer_box((bx - 26 + k * 17.5, 0, 88), (16, 320, 5), "M_Wood", bev=0.6)
    for yy in (-150, 150):
        for xx in (bx - 30, bx + 30):
            hewn_post(b, (xx, yy, 43), 8, 86)
        b.chamfer_box((bx, yy, 25), (70, 6, 7), "M_Wood", bev=0.6)
    b.chamfer_box((bx, 0, 25), (60, 310, 3), "M_Wood", bev=0.4)                  # bottom shelf
    b.chamfer_box((bx + 34, -110, 95), (12, 18, 10), "M_Metal", bev=1)              # vice
    b.tube([(bx + 41, -122, 96), (bx + 41, -98, 96)], [1, 1], "M_Metal", seg=5)
    # on the back wall: three blades, a crosscut saw, an axe
    for k, (yy, rr) in enumerate(((-210, 30), (-140, 24), (-80, 20))):
        blade(b, (-D / 2 + 3, yy, 175), rr, "M_Metal", axis="X", teeth=36 - k * 6)
    saw = [(0, -75, 0), (0, 75, 0), (0, -75, 9), (0, 75, 6), (0, -50, 14), (0, 50, 12)]
    b.hull([(x + dx, y, z) for x, y, z in saw for dx in (0, 0.5)], "M_Metal", c=(-D / 2 + 3, 80, 150), rot=(0, 0, 8))
    for yy in (0, 160):
        b.chamfer_box((-D / 2 + 5, yy, 158), (4, 6, 16), "M_Wood", bev=0.6)
    b.tube([(-D / 2 + 20, 230, 0), (-D / 2 + 8, 233, 85)], [2, 2], "M_Wood", seg=6)  # axe leaning on the wall
    b.hull([(-D / 2 + 4 + dx, 233 + dy, 85 + dz) for dx in (-1, 1) for dy in (-3, 3) for dz in (-6, 6)] + [(-D / 2 + 16, 233, 85)], "M_Metal")
    # jerry can and a couple of oil tins under the bench
    b.round_box((bx, 90, 46 / 2 + 28), (18, 35, 46), "M_Metal", r=3, steps=1)
    for yy in (-40, -20):
        b.lathe([(0, 0), (8, 0), (8, 18), (6, 20), (0, 20)], "M_Metal", c=(bx + 5, yy, 28), seg=12)
    o = b.finish(smooth=35)
    ucx("SM_Log_Shed", 0, (-D / 2, 0, hb / 2), (20, W, hb))
    for i, s in enumerate((-1, 1)):
        ucx("SM_Log_Shed", 1 + i, (-60, s * W / 2, hb / 2), (D - 100, 20, hb))
    ucx("SM_Log_Shed", 3, (-D / 2 + 50, 0, 45), (70, 320, 90))
    return o


def saw_table(rnd):
    """Rusty bench saw: plank top on a timber frame, big blade, green motor driving it by belt, a half-cut log"""
    b = Builder("SM_Log_SawTable", ["M_Wood", "M_Metal", "M_Paint", "M_Bark", "M_EndGrain"])
    for k in range(5):                                       # top planks, a gap for the blade
        y = -48 + k * 24
        if abs(y) > 5:
            b.chamfer_box((0, y, 90), (420, 22, 8), "M_Wood", bev=0.8)
    for x in (-190, 190, -60, 60):
        for y in (-50, 50):
            hewn_post(b, (x, y, 43), 12, 86)
        b.chamfer_box((x, 0, 30), (10, 100, 10), "M_Wood", bev=1)
    for y in (-50, 50):
        b.chamfer_box((0, y, 80), (400, 9, 12), "M_Wood", bev=1)
    blade(b, (0, 0, 110), 62, "M_Metal", axis="Y", teeth=48, t=0.8, hole=6)
    b.lathe([(0, -10), (6, -10), (6, 10), (0, 10)], "M_Metal", c=(0, 0, 110), axis="Y", seg=10)          # arbor
    b.lathe([(0, 50), (11, 50), (11, 62), (0, 62)], "M_Metal", c=(0, 0, 110), axis="Y", seg=14)          # pulley
    b.lathe([(64, -3), (70, -3), (70, 3), (64, 3)], "M_Paint", c=(0, 0, 110), axis="Y", seg=16, closed=True,
            arc=(200, 340), cap_mat="M_Paint")                                                           # guard
    # motor under the table: finned drum with end bells on two feet
    mc = (-110, 0, 45)
    b.lathe([(0, -30), (14, -30), (17, -26), (17, 26), (14, 30), (0, 30)], "M_Paint", c=mc, axis="Y", seg=20,
            ring_scale=lambda i, a: 1 + 0.08 * (i in (2, 3)) * (math.sin(a * 10) > 0.3))
    b.lathe([(0, 30), (5, 30), (5, 46), (0, 46)], "M_Metal", c=mc, axis="Y", seg=8)
    b.lathe([(0, 46), (9, 46), (9, 58), (0, 58)], "M_Metal", c=mc, axis="Y", seg=12)
    for x in (-22, 22):
        b.chamfer_box((mc[0] + x, 0, 24), (8, 52, 8), "M_Paint", bev=1)
    # belt from the motor pulley up to the blade pulley
    p0, p1 = Vector((mc[0], 0, mc[2])), Vector((0, 0, 110))
    d = (p1 - p0).normalized()
    nrm = Vector((-d.z, 0, d.x))
    for s, r in ((1, 9), (-1, 11)):
        a, c_ = p0 + nrm * 9 * s, p1 + nrm * 11 * s
        b.tube([(a.x, 52, a.z), (c_.x, 56, c_.z)], [1.2, 1.2], "M_Metal", seg=5)
    # half-cut log on the table, pushed up to the blade
    log(b, rnd, (-200, 0, 116), (-40, 0, 116), 21, 20, seg=14, n=2)
    o = b.finish(recalc_normals=False, smooth=40)
    ucx("SM_Log_SawTable", 0, (0, 0, 55), (420, 120, 110))
    return o


def sawdust(rnd):
    b = Builder("SM_Log_Sawdust", ["M_Sawdust"])
    hgt = b.mound((0, 0, 0), 150, 155, 34, "M_Sawdust", rnd, seg=24, rings=6, rough=0.15, power=1.4, edge=0.08)
    for _ in range(40):          # chips and offcuts on the heap
        r, a = rnd.random() ** 0.7, rnd.uniform(0, 2 * math.pi)
        x, y = 140 * r * math.cos(a), 145 * r * math.sin(a)
        s = rnd.uniform(3, 9)
        b.chamfer_box((x, y, hgt(x, y) + s * 0.1), (s * 2.2, s, s * 0.35), "M_Sawdust", bev=0.3,
                      rot=(rnd.uniform(-15, 15), rnd.uniform(0, 360), rnd.uniform(-15, 15)))
    return b.finish(smooth=40)


def trailer(rnd):
    """Tandem-axle log trailer loaded with logs, drawbar resting on a jack stand. Front (hitch) at +X."""
    b = Builder("SM_Log_Trailer", ["M_Paint", "M_Rubber", "M_Metal", "M_Bark", "M_EndGrain"])
    # chassis: two I-beam rails and cross members
    for y in (-60, 60):
        b.group((-10, y, 82), None, [((0, 0, 0), (680, 1.4, 20), "M_Paint", 0.3), ((0, 0, 9.3), (680, 10, 1.4), "M_Paint", 0.3),
                                      ((0, 0, -9.3), (680, 10, 1.4), "M_Paint", 0.3)])
    for x in (-330, -160, 0, 160, 320):
        b.chamfer_box((x, 0, 82), (10, 120, 14), "M_Paint", bev=1)
    # bolsters with stakes
    for x in (-300, -50, 200):
        b.chamfer_box((x, 0, 98), (18, 214, 14), "M_Paint", bev=1.5)
        for s in (-1, 1):
            b.chamfer_box((x, s * 100, 175), (10, 10, 150), "M_Paint", bev=1, rot=(0, 0, s * -4))
    # tandem axle on leaf springs, four wheels
    for x in (-220, -120):
        b.tube([(x, -100, 40), (x, 100, 40)], [5, 5], "M_Metal", seg=8)
        for s in (-1, 1):
            for k in range(4):
                b.chamfer_box((x, s * 60, 52 + k * 2.4), (90 - k * 18, 7, 2.2), "M_Metal", bev=0.3)
            _wheel(b, (x, s * 92, 40), rnd)
    # A-frame drawbar, hitch ring, jack stand down to the ground
    for s in (-1, 1):
        b.tube([(320, s * 60, 82), (500, 0, 66)], [5, 5], "M_Paint", seg=8)
    b.lathe([(6, -1.5), (9, -1.5), (9, 1.5), (6, 1.5)], "M_Metal", c=(512, 0, 64), axis="Z", seg=14, closed=True)
    b.tube([(450, 0, 70), (450, 0, 8)], [3.5, 3.5], "M_Metal", seg=8)
    b.chamfer_box((450, 0, 2), (24, 24, 4), "M_Metal", bev=0.5)
    b.tube([(450, -4, 78), (450, -14, 84)], [1, 1], "M_Metal", seg=5)
    # logs, and two binder chains over the load
    rows = [4, 3, 2]
    top = 0
    for ri, n in enumerate(rows):
        for k in range(n):
            y = (k - (n - 1) / 2) * 46
            z = 128 + ri * 40
            top = max(top, z + 23)
            x0 = rnd.uniform(-10, 10)
            log(b, rnd, (x0 - 330, y, z), (x0 + 320, y, z), 23, 20, seg=12, n=3)
    for x in (-180, 120):
        ch = [(x, -100, 110), (x, -88, 168), (x, -60, top + 4), (x, 0, top + 6), (x, 60, top + 4), (x, 88, 168), (x, 100, 110)]
        b.tube(ch, [1.4] * len(ch), "M_Metal", seg=5)
    o = b.finish(recalc_normals=False, smooth=40)
    ucx("SM_Log_Trailer", 0, (0, 0, 130), (720, 220, 200))
    return o


def _wheel(b, c, rnd):
    R, hw = 36, 11
    prof = [(R * 0.6, -hw * 0.75), (R * 0.82, -hw), (R * 0.97, -hw * 0.82), (R, -hw * 0.4), (R, hw * 0.4), (R * 0.97, hw * 0.82),
            (R * 0.82, hw), (R * 0.6, hw * 0.75), (R * 0.58, 0)]
    b.lathe(prof, "M_Rubber", c=c, axis="Y", seg=24, closed=True,
            ring_scale=lambda i, a: 1 + 0.03 * (math.sin(a * 22) > 0) * (i in (3, 4)))
    b.lathe([(0, -4), (17, -4), (20, -8), (21.5, -8), (21.5, 8), (20, 8), (17, 3), (5, 3), (0, 5)], "M_Paint", c=c, axis="Y", seg=16)


NAMES = ["SM_Log_StumpA", "SM_Log_StumpB", "SM_Log_StumpC", "SM_Log_Long", "SM_Log_Pile", "SM_Log_Sawhorse",
         "SM_Log_ChopBlock", "SM_Log_Shed", "SM_Log_SawTable", "SM_Log_Sawdust", "SM_Log_Trailer"]


def build_all():
    for o in [o for o in bpy.data.objects if o.name.startswith(("SM_Log_", "UCX_SM_Log_"))]:
        bpy.data.objects.remove(o, do_unlink=True)
    rnd = random.Random(404)
    random.seed(404)
    # sized to match the forest trees (trunk radius 0.85-1.1 m)
    made = [stump("SM_Log_StumpA", rnd, 80, 60, seed=1),
            stump("SM_Log_StumpB", rnd, 100, 90, kind="snap", flare=0.6, seed=2),
            stump("SM_Log_StumpC", rnd, 65, 70, kind="slant", flare=0.4, seed=3),
            long_log(rnd), log_pile(rnd), sawhorse(rnd), chop_block(rnd), shed(rnd), saw_table(rnd), sawdust(rnd), trailer(rnd)]
    x = 0.0
    for o in made:
        o.location = (x, 0, 0)
        x += o.dimensions.x + 1.5
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_set(True)
    return made
