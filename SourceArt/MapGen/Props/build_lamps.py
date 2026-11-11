"""Street lamps that act as local light sources (meshes only; the light itself is a separate light actor).

    SM_Prop_LampPole_Wood   tarred wooden utility pole, a bent steel arm with an enamel shade lamp, a cross arm
                            with glass insulators and the cut ends of the power line, climbing steps, a junction box
    SM_Prop_LampPost_Iron   old cast iron post: fluted base, tapering shaft, a curved arm ending in a cobra-head
                            lamp housing with a glass bowl underneath

Material slots (mapped in UE):
    M_Wood    pole                  -> MI_Lib_WoodDark
    M_Iron    painted iron           -> MI_Lib_Iron
    M_Rust    bolts, brackets       -> MI_Lib_Rust
    M_Paint   enamel shade outside  -> MI_Lib_PaintGreen
    M_Glass   insulators            -> MI_Lib_PaintCream
    M_Black   wire                  -> MI_Lib_Rubber
    M_Bulb    the glowing bulb/bowl -> MI_Lamp_BulbWarm (wood pole) / MI_Lamp_Sodium (iron post)

Run headless:
    blender -b --python run_mod.py -- Props/build_lamps.py out.blend export
All sizes are UE cm. Pivot is the bottom centre of the pole, the lamp hangs out towards +X.
LAMP_AT gives the bulb position of each lamp, for placing its light.
"""
import math
import random

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Props"
WOOD_H = 720.0     # wooden pole height above ground
IRON_H = 520.0     # iron post height to the top of the arm
LAMP_AT = {"SM_Prop_LampPole_Wood": (150.0, 0.0, 560.0), "SM_Prop_LampPost_Iron": (175.0, 0.0, 488.0)}


def build_wood_pole(name="SM_Prop_LampPole_Wood", seed=31):
    rnd = random.Random(seed)
    random.seed(seed)
    b = Builder(name, ["M_Wood", "M_Iron", "M_Rust", "M_Paint", "M_Glass", "M_Black", "M_Bulb"])
    lean = (rnd.uniform(-1.2, 1.2), rnd.uniform(-1.2, 1.2))   # slight lean, cm per metre

    def at(z):   # point on the pole axis at height z
        return (lean[0] * z / 100, lean[1] * z / 100, z)

    # pole: tapering, a bit out of round, with cracks of the tarred wood
    pts = [at(z) for z in (-20, 0, 200, 400, 600, WOOD_H)]
    radii = [15.5, 15, 14, 13, 12, 11]
    b.tube(pts, radii, "M_Wood", seg=14, ring_scale=lambda i, a: 1 + 0.03 * math.sin(3 * a + i) + 0.02 * math.sin(7 * a),
           cap_start=False)
    b.lathe([(0, WOOD_H), (11, WOOD_H), (10.5, WOOD_H + 2), (6, WOOD_H + 4), (0, WOOD_H + 5)], "M_Wood", c=(at(WOOD_H)[0], at(WOOD_H)[1], 0), seg=14)

    # cross arm with insulators and snapped wire ends
    top = at(WOOD_H - 40)
    b.chamfer_box((top[0], top[1], top[2]), (12, 180, 10), "M_Wood", bev=1.2)
    for s in (-1, 1):
        b.tube([(top[0], top[1] + s * 20, top[2] - 5), (top[0], top[1] + s * 70, top[2] - 50)], [2, 2], "M_Rust", seg=6)
    for y in (-80, -35, 35, 80):
        c = (top[0], top[1] + y, top[2] + 5)
        b.cyl((c[0], c[1], c[2] + 2), 1.2, 4, "Z", "M_Rust", seg=6, jitter=0.0)
        b.lathe([(0, 0), (4.5, 0), (5, 2), (3.5, 4), (5.5, 6), (5.5, 8), (3, 10), (2.5, 12), (0, 12)], "M_Glass",
                c=(c[0], c[1], c[2] + 4), seg=12)
    for y, drop in ((-80, 160), (35, 90)):   # cut wires hanging down from two insulators
        c = (top[0], top[1] + y, top[2] + 14)
        sx = rnd.uniform(-1, 1)
        b.tube([c, (c[0] + 6 * sx, c[1] + 3, c[2] - drop * 0.4), (c[0] + 14 * sx, c[1] + 8, c[2] - drop)], [0.6] * 3,
               "M_Black", seg=5)

    # lamp arm: a pipe bent out and down, held by a strap brace
    base = at(560 - 30)
    tip = (LAMP_AT[name][0], 0.0, LAMP_AT[name][2] + 26)
    arm = [(base[0] + 10, base[1], base[2]), (base[0] + 60, base[1], base[2] + 30), (tip[0] - 30, 0, tip[2] + 14),
           (tip[0] - 5, 0, tip[2] + 6), (tip[0], 0, tip[2])]
    b.tube(arm, [2.6] * len(arm), "M_Iron", seg=8)
    b.tube([(base[0] + 12, base[1], base[2] - 50), (base[0] + 70, base[1], base[2] + 33)], [1.4, 1.4], "M_Iron", seg=6)
    for z in (base[2], base[2] - 50):   # pole bands
        p = at(z)
        b.lathe([(13.6, -2.5), (14.6, -2.5), (14.6, 2.5), (13.6, 2.5)], "M_Rust", c=p, seg=14, closed=True)
    # enamel shade: a shallow cone, painted outside, the bulb inside
    lc = LAMP_AT[name]
    b.lathe([(0, 26), (5, 26), (6, 20), (10, 16), (30, 3), (31, 0), (29.5, 0.5), (9, 14.5), (4.5, 18.5), (0, 19)],
            "M_Paint", c=(lc[0], lc[1], lc[2]), seg=20)
    b.cyl((lc[0], lc[1], lc[2] + 16), 3.5, 5, "Z", "M_Rust", seg=10, jitter=0.0)   # socket
    b.lathe([(0, 13.5), (2.5, 13.2), (4.5, 10), (5.5, 6), (4.5, 2.5), (2.5, 1.2), (0, 1)], "M_Bulb", c=lc, seg=12)
    b.tube([(base[0] + 10, base[1], base[2] + 2), (base[0] + 30, base[1] + 8, base[2] - 40), at(250)], [0.8] * 3,
           "M_Black", seg=5)   # feed wire down the pole

    # junction box and climbing steps
    jb = at(250)
    b.chamfer_box((jb[0] + 16, jb[1], jb[2]), (10, 22, 30), "M_Iron", bev=1)
    b.chamfer_box((jb[0] + 21.5, jb[1], jb[2] + 14), (2, 24, 3), "M_Iron", bev=0.4)
    for i, z in enumerate(range(260, 520, 45)):
        a = math.radians(90 if i % 2 else -90)
        p = at(z)
        b.tube([(p[0] + 12 * math.cos(a), p[1] + 12 * math.sin(a), p[2]),
                (p[0] + 32 * math.cos(a), p[1] + 32 * math.sin(a), p[2] + 1),
                (p[0] + 34 * math.cos(a), p[1] + 34 * math.sin(a), p[2] + 6)], [1.3] * 3, "M_Rust", seg=6)
    o = b.finish(smooth=40)
    ucx(name, 0, (0, 0, WOOD_H / 2), (30, 30, WOOD_H))
    return o


def build_iron_post(name="SM_Prop_LampPost_Iron", seed=32):
    rnd = random.Random(seed)
    random.seed(seed)
    b = Builder(name, ["M_Iron", "M_Rust", "M_Black", "M_Bulb"])
    # fluted base: stepped plinth, a bell with ribs, a collar
    b.lathe([(0, 0), (24, 0), (24, 6), (21, 8), (21, 12), (16, 16), (13, 40), (11, 60), (12, 64), (12, 70), (8.5, 74), (0, 74)],
            "M_Iron", seg=24, ring_scale=lambda i, a: 1 + (0.06 * max(0.0, math.cos(8 * a)) if 4 <= i <= 6 else 0.0))
    for i in range(4):   # base bolts
        a = math.radians(45 + 90 * i)
        b.cyl((20 * math.cos(a), 20 * math.sin(a), 7.5), 1.6, 3, "Z", "M_Rust", seg=6, jitter=0.0)
    # shaft tapering to the top, with a collar half way and a finial
    b.lathe([(0, 74), (7.5, 74), (6.2, 300), (7.2, 304), (7.2, 312), (6, 316), (5.2, IRON_H - 30), (0, IRON_H - 30)],
            "M_Iron", seg=16)
    b.lathe([(0, IRON_H - 31), (6.5, IRON_H - 31), (7, IRON_H - 26), (4, IRON_H - 20), (2, IRON_H - 12), (0, IRON_H - 8)],
            "M_Iron", seg=12)
    # curved arm out to the head, with a scroll under it
    r0 = IRON_H - 50
    lc = LAMP_AT[name]
    arc = [(5, 0, r0), (40, 0, r0 + 18), (90, 0, r0 + 26), (130, 0, r0 + 24), (lc[0] - 30, 0, lc[2] + 18)]
    b.tube(arc, [4.2, 3.8, 3.4, 3.2, 3.0], "M_Iron", seg=10)
    # brace from the shaft up to the arm (quarter ellipse), ending at the arm 60 cm out, with a small curl inside
    scroll = [(5 + 55 * (1 - math.cos(t)), 0, r0 - 45 + 66 * math.sin(t)) for t in [i * math.pi / 16 for i in range(9)]]
    b.tube(scroll, [1.6] * len(scroll), "M_Iron", seg=6)
    curl = [(19 + 9 * math.cos(t), 0, r0 - 18 + 9 * math.sin(t)) for t in [math.pi * (0.2 + 1.5 * i / 10) for i in range(11)]]
    b.tube(curl, [1.2] * len(curl), "M_Iron", seg=6)
    # cobra head: a long rounded housing, the glass bowl underneath
    b.round_box((lc[0] - 8, 0, lc[2] + 12), (78, 34, 16), "M_Iron", r=7, steps=3,
                squash=lambda x, y, z: (x, y * (0.75 + 0.25 * (x - lc[0] + 47) / 78), z - (0.0025 * (x - lc[0] + 8) ** 2 if z > lc[2] + 12 else 0)))
    b.lathe([(0, 0), (8, 0.8), (13, 3), (15, 6), (15.5, 8), (0, 8)], "M_Bulb", c=lc, seg=16)
    b.box((lc[0] - 8, 0, lc[2] + 5), (64, 30, 2), "M_Black")   # dark rim between the housing and the bowl
    o = b.finish(smooth=35)
    ucx(name, 0, (0, 0, 37), (48, 48, 74))
    ucx(name, 1, (0, 0, IRON_H / 2), (16, 16, IRON_H))
    return o


def build_all():
    for o in [o for o in bpy.data.objects if o.name.startswith(("SM_Prop_Lamp", "UCX_SM_Prop_Lamp"))]:
        bpy.data.objects.remove(o, do_unlink=True)
    made = [build_wood_pole(), build_iron_post()]
    made[1].location = (3.0, 0, 0)
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_set(True)
    return made
