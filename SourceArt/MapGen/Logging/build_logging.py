"""Builds the logging camp module meshes (M grade, 40 m slot).

Run inside Blender after loading mapgen_blender.py:
    exec(open(r"<repo>/SourceArt/MapGen/Logging/build_logging.py", encoding="utf-8").read())
    build_all()
All sizes are UE cm.
"""
import math
import random

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Logging"


def flare_ring(rnd, flare, height):
    phase = rnd.uniform(0, 6.28)
    lobes = rnd.choice([4, 5, 6])

    def ring(i, a, pts):
        z = pts[i][2]
        return 1 + flare * math.exp(-max(z, 0) / height) * (0.35 + 0.65 * max(0, math.cos(lobes * a + phase)) ** 2)
    return ring


def stump(name, rnd, r, h, cut_tilt=0.0, splinters=0, flare=0.5):
    """Cut stump: tapered trunk from below ground to h, end grain on the cut, flared roots."""
    b = Builder(name, ["M_Bark", "M_EndGrain"])
    pts, rad = [], []
    for k in range(6):
        z = -15 + (h + 15) * k / 5
        pts.append((0, 0, z))
        rad.append(r * (1 - 0.06 * k / 5))
    if cut_tilt:
        # bend the last segment so the flat cap ends up tilted
        x, y, z = pts[-1]
        pts[-1] = (x + math.tan(math.radians(cut_tilt)) * 12, y, z)
    fr = flare_ring(rnd, flare, 30)
    b.tube(pts, rad, "M_Bark", seg=16, cap_mat="M_EndGrain", ring_scale=lambda i, a: fr(i, a, pts))
    # surface roots that hug the ground and dive in
    for k in range(rnd.randint(4, 6)):
        a = rnd.uniform(0, 2 * math.pi)
        L = rnd.uniform(r * 0.8, r * 1.6)
        c, sn = math.cos(a), math.sin(a)
        pts_r = [(c * r * 0.7, sn * r * 0.7, 10), (c * (r + L * 0.4), sn * (r + L * 0.4), 4),
                 (c * (r + L * 0.8), sn * (r + L * 0.8), -4), (c * (r + L), sn * (r + L), -20)]
        b.tube(pts_r, [r * 0.3, r * 0.2, r * 0.13, r * 0.08], "M_Bark", seg=7, close_end=False)
    # splinters left by a tree that snapped while falling
    for k in range(splinters):
        a = rnd.uniform(0, 2 * math.pi)
        d = rnd.uniform(0, r * 0.6)
        sx, sy = math.cos(a) * d, math.sin(a) * d
        hh = rnd.uniform(20, 70)
        b.tube([(sx, sy, h - 3), (sx + rnd.uniform(-5, 5), sy + rnd.uniform(-5, 5), h + hh)],
               [rnd.uniform(5, 12), 0.8], "M_EndGrain", seg=4)
    o = b.finish(recalc_normals=False)
    ucx(name, 0, (0, 0, h / 2), (r * 2, r * 2, h))
    return o


def long_log(rnd):
    b = Builder("SM_Log_Long", ["M_Bark", "M_EndGrain"])
    b.cyl((0, 0, 30), 30, 900, "X", "M_Bark", seg=14, taper=0.8, endmat="M_EndGrain", jitter=0.03)
    for k in range(4):  # trimmed branch stubs
        x = rnd.uniform(-350, 400)
        a = rnd.uniform(0, 2 * math.pi)
        p0 = (x, math.cos(a) * 25, 30 + math.sin(a) * 25)
        b.tube([p0, (x + 8, math.cos(a) * 40, 30 + math.sin(a) * 40)], [5, 4], "M_Bark", seg=5, cap_mat="M_EndGrain")
    o = b.finish()
    ucx("SM_Log_Long", 0, (0, 0, 28), (900, 56, 56))
    return o


def log_pile(rnd):
    """Pyramid stack of 4 m logs between stakes."""
    b = Builder("SM_Log_Pile", ["M_Bark", "M_EndGrain", "M_Wood"])
    rows = [6, 5, 4, 3, 2]
    r = 22
    for ri, n in enumerate(rows):
        for k in range(n):
            y = (k - (n - 1) / 2) * 2 * r * 0.98
            z = r + ri * r * 1.72
            rr = r * rnd.uniform(0.85, 1.1)
            b.cyl((rnd.uniform(-15, 15), y, z), rr, 400 + rnd.uniform(-30, 30), "X", "M_Bark", seg=12, endmat="M_EndGrain", jitter=0.03)
    for s in (-1, 1):
        for x in (-150, 150):
            b.box((x, s * 150, 90), (10, 10, 190), "M_Wood", rot=(0, 0, s * -6))
    o = b.finish()
    ucx("SM_Log_Pile", 0, (0, 0, 90), (430, 300, 180))
    return o


def sawhorse_and_block(rnd):
    sb = Builder("SM_Log_Sawhorse", ["M_Wood", "M_Bark", "M_EndGrain"])
    for x in (-80, 80):
        for s in (-1, 1):
            sb.box((x, s * 18, 45), (8, 8, 100), "M_Wood", rot=(0, 0, s * 25))
        sb.box((x, 0, 40), (8, 50, 6), "M_Wood")
    sb.box((0, 0, 82), (200, 8, 8), "M_Wood")
    sb.cyl((0, 0, 110), 22, 260, "X", "M_Bark", seg=12, endmat="M_EndGrain")
    o1 = sb.finish()
    ucx("SM_Log_Sawhorse", 0, (0, 0, 65), (260, 80, 130))

    cb = Builder("SM_Log_ChopBlock", ["M_Bark", "M_EndGrain", "M_Wood", "M_Metal"])
    cb.cyl((0, 0, 30), 32, 60, "Z", "M_Bark", seg=14, endmat="M_EndGrain")
    cb.box((5, 0, 80), (4, 4, 70), "M_Wood", rot=(-35, 0, 0))   # axe handle
    cb.box((-12, 0, 62), (18, 3, 12), "M_Metal", rot=(-35, 0, 0))  # axe head buried in the block
    for k in range(6):  # split firewood around it
        a = rnd.uniform(0, 2 * math.pi)
        d = rnd.uniform(55, 110)
        cb.box((math.cos(a) * d, math.sin(a) * d, 6), (40, 12, 10), "M_EndGrain", rot=(rnd.uniform(-8, 8), math.degrees(a) + rnd.uniform(-30, 30), rnd.uniform(-10, 10)))
    o2 = cb.finish()
    ucx("SM_Log_ChopBlock", 0, (0, 0, 30), (64, 64, 60))
    return o1, o2


def shed(rnd):
    """Open-front lean-to tool shed, 6 x 4 m, open side faces +X."""
    b = Builder("SM_Log_Shed", ["M_Wood", "M_RoofMetal", "M_Metal"])
    W, D = 600, 400
    hb, hf = 240, 300
    for y in (-W / 2, 0, W / 2):
        b.box((-D / 2, y, hb / 2), (14, 14, hb), "M_Wood")
        b.box((D / 2, y, hf / 2), (14, 14, hf), "M_Wood")
    # back wall and two side walls of rough boards, a few missing
    y = -W / 2
    while y < W / 2:
        if rnd.random() > 0.08:
            b.box((-D / 2 - 5, y + 12, hb / 2), (3, 22, hb - rnd.uniform(0, 15)), "M_Wood")
        y += 25
    for s in (-1, 1):
        x = -D / 2
        while x < D / 2 - 60:
            h = hb + (x + D / 2) / D * (hf - hb)
            if rnd.random() > 0.12:
                b.box((x + 12, s * (W / 2 + 5), h / 2), (22, 3, h), "M_Wood")
            x += 25
    # sloped roof, high at the front
    slope = math.degrees(math.atan2(hf - hb, D))
    b.box((0, 0, (hb + hf) / 2 + 8), (D + 80, W + 60, 3), "M_RoofMetal", rot=(-slope, 0, 0))
    # workbench with tools
    b.box((-D / 2 + 45, 0, 85), (70, 300, 6), "M_Wood")
    for y in (-140, 140):
        for x in (-D / 2 + 15, -D / 2 + 75):
            b.box((x, y, 42), (7, 7, 84), "M_Wood")
    for k, y in enumerate((-200, -60, 90)):  # saw blades and a crosscut saw on the back wall
        b.cyl((-D / 2 + 4, y, 170), 28 - k * 4, 2, "X", "M_Metal", seg=20, jitter=0.0)
    b.box((-D / 2 + 4, 210, 150), (2, 160, 20), "M_Metal", rot=(0, 0, 8))
    o = b.finish()
    ucx("SM_Log_Shed", 0, (-D / 2, 0, hb / 2), (20, W, hb))
    for i, s in enumerate((-1, 1)):
        ucx("SM_Log_Shed", 1 + i, (-60, s * W / 2, hb / 2), (D - 100, 20, hb))
    ucx("SM_Log_Shed", 3, (-D / 2 + 45, 0, 45), (70, 300, 90))
    return o


def saw_table(rnd):
    b = Builder("SM_Log_SawTable", ["M_Wood", "M_Metal", "M_Paint"])
    b.box((0, 0, 90), (420, 120, 10), "M_Wood")
    for x in (-190, 190):
        for y in (-50, 50):
            b.box((x, y, 45), (12, 12, 90), "M_Wood")
    b.cyl((0, 0, 110), 62, 2, "Y", "M_Metal", seg=32, jitter=0.0)      # big rusty blade
    b.cyl((0, 0, 110), 8, 30, "Y", "M_Metal", seg=10, jitter=0.0)
    b.box((0, 0, 60), (120, 60, 50), "M_Paint")                         # motor housing
    b.cyl((0, 40, 60), 15, 30, "Y", "M_Metal", seg=12)
    b.cyl((-120, 0, 120), 20, 160, "X", "M_Wood", seg=10)               # half-cut log on the table
    o = b.finish()
    ucx("SM_Log_SawTable", 0, (0, 0, 55), (420, 120, 110))
    return o


def sawdust():
    b = Builder("SM_Log_Sawdust", ["M_Sawdust"])
    b.cyl((0, 0, 18), 160, 36, "Z", "M_Sawdust", seg=14, r2=50, jitter=0.12)
    return b.finish()


def trailer(rnd):
    b = Builder("SM_Log_Trailer", ["M_Paint", "M_Rubber", "M_Metal", "M_Bark", "M_EndGrain"])
    b.box((0, 0, 85), (700, 200, 20), "M_Paint")
    b.box((420, 0, 70), (200, 20, 12), "M_Metal", rot=(10, 0, 0))     # tow bar resting on the ground
    for x in (-220, -100):
        for s in (-1, 1):
            b.torus((x, s * 95, 45), 30, 14, "M_Rubber", seg=16, ring=6, rot=(0, 0, 90))
        b.cyl((x, 0, 45), 6, 200, "Y", "M_Metal")
    for x in (-300, -50, 200):
        for s in (-1, 1):
            b.box((x, s * 100, 170), (12, 12, 170), "M_Metal")
    rows = [4, 3, 2]
    for ri, n in enumerate(rows):
        for k in range(n):
            y = (k - (n - 1) / 2) * 46
            b.cyl((rnd.uniform(-10, 10), y, 120 + ri * 40), 23, 650, "X", "M_Bark", seg=12, endmat="M_EndGrain")
    o = b.finish()
    ucx("SM_Log_Trailer", 0, (0, 0, 130), (720, 220, 200))
    return o


NAMES = ["SM_Log_StumpA", "SM_Log_StumpB", "SM_Log_StumpC", "SM_Log_Long", "SM_Log_Pile", "SM_Log_Sawhorse",
         "SM_Log_ChopBlock", "SM_Log_Shed", "SM_Log_SawTable", "SM_Log_Sawdust", "SM_Log_Trailer"]


def build_all():
    for o in [o for o in bpy.data.objects if o.name.startswith(("SM_Log_", "UCX_SM_Log_"))]:
        bpy.data.objects.remove(o, do_unlink=True)
    rnd = random.Random(404)
    random.seed(404)
    # sized to match the forest trees (trunk radius 0.85-1.1 m)
    made = [stump("SM_Log_StumpA", rnd, 80, 60),
            stump("SM_Log_StumpB", rnd, 100, 90, splinters=7, flare=0.6),
            stump("SM_Log_StumpC", rnd, 65, 55, cut_tilt=25, flare=0.4),
            long_log(rnd), log_pile(rnd), *sawhorse_and_block(rnd), shed(rnd), saw_table(rnd), sawdust(), trailer(rnd)]
    x = 0.0
    for o in made:
        o.location = (x, 0, 0)
        x += o.dimensions.x + 1.5
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_set(True)
    return made
