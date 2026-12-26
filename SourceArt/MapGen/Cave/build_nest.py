"""Sound seekers' nest in the den cave (Lv_Cave_M03), 2026-12-25. Loads build_cave.py for the shape of the rock:
    SM_Cave_EggsWall   egg clusters and webbing grown onto the walls and the roof, a few along the tunnels in. No collision
    SM_Cave_EggsFloor  clusters standing on the floor along the walls and round the nest. Boxes on the big ones
    nest_layout.json   collision boxes, the phonograph's spot, places for spiders on the walls and the floor (module space)
    D:/Blender/blender.exe -b --python SourceArt/MapGen/Cave/build_nest.py
Set NEST_PREVIEW_DIR to also render review stills. Then ue_import_nest.py brings it into the level.
"""
import json
import math
import os
import random
import bpy
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
exec(open(os.path.join(HERE, "..", "Tools", "mapgen_blender.py"), encoding="utf-8").read())
exec(open(os.path.join(HERE, "build_cave.py"), encoding="utf-8").read())
bpy.ops.wm.read_factory_settings(use_empty=True)
random.seed(9)
R = random.Random(25)
MATS = ["M_Egg", "M_EggDark", "M_Vein", "M_Web"]
TOP = 1.0


def normal(p):
    """Out of the rock, from the slope of the field"""
    p = np.array(p, float)
    e = 14.0
    n = np.array([sample(p + e * a) - sample(p - e * a) for a in np.eye(3)])
    return n / (np.linalg.norm(n) + 1e-9)


def frame(n):
    n = np.array(n, float)
    u = np.cross(n, (0, 0, 1) if abs(n[2]) < 0.9 else (1, 0, 0))
    u /= np.linalg.norm(u)
    return u, np.cross(n, u)


def tilt(n):
    """rot that points a lathe's Z along n"""
    return (-math.degrees(math.acos(max(-1.0, min(1.0, n[2])))), math.degrees(math.atan2(n[1], n[0])), 0)


def egg(b, p, n, r, h, open_=False, veins=True):
    """One sac: foot at p in the rock, growing along n"""
    n = np.array(n, float) / np.linalg.norm(n)
    u, v = frame(n)
    k, ph, seg = 10, R.uniform(0, 6), 18 if r > 15 else 14

    def rad(t):
        # round on top, narrower at the foot: a full sac, not a fruit
        return r * math.sqrt(max(0.0, 1 - ((t - 0.46) / (0.54 if t > 0.46 else 0.66)) ** 2))
    prof = [(rad(i / k), h * (i / k) - 0.10 * h) for i in range(k + 1)]
    prof = [(rad(0.5 - 0.5 * math.cos(math.pi * (0.12 + 0.88 * i / k))), h * (0.5 - 0.5 * math.cos(math.pi * (0.12 + 0.88 * i / k))) - 0.10 * h) for i in range(k + 1)]
    prof[-1] = (0.0, h * 0.9)
    lump = [R.uniform(0.02, 0.05) for _ in range(2)]
    sc = lambda i, a: 1 + lump[0] * math.sin(3 * a + ph + 0.35 * i) + lump[1] * math.sin(5 * a - ph)
    if open_:
        # hatched: the top is torn off, the shell is empty and dark inside
        cut = 7
        outp = prof[:cut + 1]
        edge = outp[-1]
        inner = [(max(q[0] - 1.6, 0.5), q[1] + 0.8) for q in outp[2:]][::-1]
        tear = lambda i, a: sc(i, a) * (1 + (0.16 * math.sin(4 * a + ph) + 0.10 * math.sin(9 * a) if i in (cut, cut + 1) else 0))
        b.lathe([(0, outp[0][1])] + outp, "M_Egg", c=tuple(p), rot=tilt(n), seg=seg, ring_scale=tear)
        b.lathe([edge] + inner + [(0, inner[-1][1])], "M_EggDark", c=tuple(p), rot=tilt(n), seg=seg, ring_scale=lambda i, a: tear(cut if i < 2 else 0, a))
    else:
        b.lathe([(0, prof[0][1])] + prof, "M_Egg", c=tuple(p), rot=tilt(n), seg=seg, ring_scale=sc)
    if veins:
        for _ in range(R.randint(3, 5)):
            a, pts, rr = R.uniform(0, 6.28), [], []
            top = R.uniform(0.55, 0.85) * (0.6 if open_ else 1)
            for i in range(6):
                t = top * i / 5
                a += R.uniform(-0.28, 0.28)
                q = np.array(p) + n * (h * t - 0.10 * h) + (u * math.cos(a) + v * math.sin(a)) * (rad(t) * 1.03)
                pts.append(tuple(q))
                rr.append(max(0.25, r * 0.045 * (1 - 0.8 * i / 5)))
            b.tube(pts, rr, "M_Vein", seg=4)


def skin(b, p, n, reach, sacs, mat="M_Web"):
    """Flesh the sacs grow out of: a patch laid on the real rock with ragged lobes, swelling up round every sac and running out flat"""
    n = np.array(n, float)
    u, v = frame(n)
    ph = [R.uniform(0, 6.28) for _ in range(3)]
    rings, seg = 8, 36
    verts, uvs, faces = [], [], []
    for i in range(rings + 1):
        for k in range(seg):
            a = 2 * math.pi * k / seg
            rim = reach * (1 + 0.24 * math.sin(3 * a + ph[0]) + 0.17 * math.sin(7 * a + ph[1]) + 0.10 * math.sin(13 * a + ph[2]))
            d = rim * (i / rings) ** 0.9
            q = np.array(p) + (u * math.cos(a) + v * math.sin(a)) * d
            h = cast(q + n * 80, -n, 190)
            h = q if h is None else h
            up = 7.5 * (1 - i / rings) ** 0.45 + sum(0.42 * r * math.exp(-1.1 * (np.linalg.norm(h - s) / r) ** 2) for s, r in sacs) * (1 - (i / rings) ** 4)
            up += 0.9 * math.sin(9 * a + ph[1] + 0.8 * i) * (1 - i / rings)
            verts.append(tuple(h + n * (up if i < rings else -5.0)))
            uvs.append((float(np.dot(q, u)) / 100, float(np.dot(q, v)) / 100))
    for i in range(rings):
        for k in range(seg):
            m = (k + 1) % seg
            f = (i * seg + k, (i + 1) * seg + k, (i + 1) * seg + m, i * seg + m)
            faces.append(f)
    b._add(verts, faces, [[uvs[c] for c in f] for f in faces], [mat] * len(faces), b._M((0, 0, 0), None))


def strand(b, p, q, r, sag=0.0, mat="M_Web"):
    p, q = np.array(p, float), np.array(q, float)
    m = 5
    pts = [tuple(p + (q - p) * (i / m) - np.array([0, 0, sag * 4 * (i / m) * (1 - i / m)])) for i in range(m + 1)]
    b.tube(pts, [r * (1.8 - 2.4 * (i / m) * (1 - i / m) * 2) if 0 < i < m else r * 2.6 for i in range(m + 1)], mat, seg=3)


SPIDERS = []


def spider_spots():
    """Places on the hall's walls a spider can hang from: high enough to walk under, not leaning over too far, away from the tunnels"""
    cand = []
    for i in range(72):
        a = 2 * math.pi * i / 72
        for h in (235, 265, 295):
            o = (HALL[0], HALL[1], HALL[2] + h)
            p = cast(o, (math.cos(a), math.sin(a), 0))
            if p is None:
                continue
            q = math.hypot((p[0] - HALL[0]) / HALL[3], (p[1] - HALL[1]) / HALL[4])
            n = normal(p)
            if not 0.62 < q < 1.06 or n[2] < -0.62 or n[2] > 0.35:
                continue
            foot = np.array(p) + np.array([n[0], n[1], 0]) / math.hypot(n[0], n[1]) * 100
            if not is_open(foot[0], foot[1], 40):
                continue
            cand.append((p, n, a, abs(h - 265) + 200 * abs(n[2])))
    cand.sort(key=lambda c: c[3])
    out = []
    for c in cand:
        if all(np.linalg.norm(np.array(c[0]) - np.array(o[0])) > 235 for o in out):
            out.append(c)
    print("NEST spider spots", len(cand), "->", len(out), [[round(v) for v in o[0]] + [round(float(o[1][2]), 2)] for o in out])
    return out


SHOW = []


def show_spots():
    """Places for the spiders that are only for show: (point, normal, way the head points). Any height and any heading, some on the roof"""
    rnd = random.Random(61)
    out, roof = [], 0

    def far(p):
        return all(np.linalg.norm(p - np.array(s[0])) > 215 for s in SPIDERS) and all(np.linalg.norm(p - o[0]) > 215 for o in out)

    def flat(p, n, r=60):
        """The rock under the body is even enough for the hands to lie on it"""
        u, v = frame(n)
        for a in range(8):
            q = p + (u * math.cos(a * math.pi / 4) + v * math.sin(a * math.pi / 4)) * r
            h = cast(q + n * 70, -n, 140)
            if h is None or abs(np.dot(h - p, n)) > 24:
                return False
        return True
    for _ in range(1500):
        if roof >= 4:
            break
        a, q = rnd.uniform(0, 6.28), 0.8 * math.sqrt(rnd.random())
        x, y = HALL[0] + HALL[3] * q * math.cos(a), HALL[1] + HALL[4] * q * math.sin(a)
        p = cast((x, y, HALL[2] + 150), (0, 0, 1))
        if p is None or p[2] - ground(x, y) < 370:
            continue
        n = normal(p)
        if n[2] > -0.85 or not far(p) or not flat(p, n):
            continue
        out.append((p, n, np.array([math.cos(a * 7 + roof * 1.9), math.sin(a * 7 + roof * 1.9), 0.0])))
        roof += 1
    # walls: heads up, sideways and slanting in turn. The living ones hang head down
    turns = [180, 95, -60, 140, -115, 50]
    for _ in range(3000):
        k = len(out) - roof
        if k >= len(turns):
            break
        a, h = rnd.uniform(0, 6.28), rnd.uniform(200, 370)
        p = cast((HALL[0], HALL[1], HALL[2] + h), (math.cos(a), math.sin(a), rnd.uniform(0, 0.3)), 760)
        if p is None or p[2] - ground(HALL[0], HALL[1]) < 200:
            continue
        n = normal(p)
        if not -0.8 < n[2] < 0.35 or not far(p) or not flat(p, n):
            continue
        down = np.array([0, 0, -1.0]) + n * n[2]
        down /= np.linalg.norm(down)
        side = np.cross(n, down)
        t = math.radians(turns[k] + rnd.uniform(-12, 12))
        out.append((p, n, down * math.cos(t) + side * math.sin(t)))
    print("NEST for show: roof", roof, "walls", len(out) - roof, [[round(float(v)) for v in o[0]] for o in out])
    return out


def clear_of_spiders(p, d):
    return all(np.linalg.norm(np.array(p) - np.array(s[0])) > d for s in SPIDERS + SHOW)


def cluster(b, p, n, count, size, spread, floor=False):
    """A handful of sacs of different ages in one skin"""
    n = np.array(n, float)
    u, v = frame(n)
    placed = []
    for _ in range(count * 22):
        if len(placed) >= count:
            break
        r = size * (1.25 if not placed else R.uniform(0.38, 1.1))
        a, d = R.uniform(0, 6.28), spread * math.sqrt(R.random()) if placed else 0.0
        q = np.array(p) + (u * math.cos(a) + v * math.sin(a)) * d
        if any(np.linalg.norm(q - o[0]) < (r + o[1]) * 0.66 for o in placed):
            continue
        h = cast(q + n * 90, -n, 200) if not floor else np.array([q[0], q[1], ground(q[0], q[1])])
        if h is None or (floor and not is_open(q[0], q[1], 8)):
            continue
        m = normal(h) if not floor else np.array([0, 0, 1.0])
        if np.dot(m, n) < 0.3:
            continue
        lean = m * 0.75 + np.array([R.uniform(-.22, .22), R.uniform(-.22, .22), (0.0 if floor else -0.30) + R.uniform(-.1, .1)])
        placed.append((h, r))
        egg(b, h, lean, r, r * R.uniform(1.9, 2.5), open_=R.random() < 0.14)
    if placed:
        skin(b, p, n, spread + size * 1.6, placed)
    # threads from sac to sac and out onto the rock
    for h, r in placed:
        for _ in range(3 if not floor else 2):
            a = R.uniform(0, 6.28)
            q = h + (u * math.cos(a) + v * math.sin(a)) * r * R.uniform(2.2, 4.5)
            t = cast(q + n * 70, -n, 220) if not floor else np.array([q[0], q[1], ground(q[0], q[1])])
            if t is not None:
                strand(b, h + n * r * R.uniform(0.5, 1.3), t - n * 1.5, R.uniform(0.35, 0.95), R.uniform(0, 5))
    return placed


def build_wall_eggs():
    b = Builder("SM_Cave_EggsWall", MATS)
    n = sacs = 0
    spots = []
    for _ in range(4000):
        if n >= 26:
            break
        # the hall's walls, and further out only now and then
        a, h = R.uniform(0, 6.28), R.uniform(70, 330)
        p = cast((HALL[0], HALL[1], HALL[2] + h), (math.cos(a), math.sin(a), R.uniform(-0.1, 0.1)), 640)
        if p is None or p[2] < ground(HALL[0], HALL[1]) + 45:
            continue
        m = normal(p)
        if m[2] > 0.45 or not clear_of_spiders(p, 120) or any(np.linalg.norm(p - s) < 135 for s in spots):
            continue
        spots.append(p)
        sacs += len(cluster(b, p, m, R.randint(6, 13), R.uniform(14, 24), 66))
        n += 1
    # hanging from the roof of the hall, well above everyone
    k = 0
    for _ in range(600):
        if k >= 13:
            break
        a, q = R.uniform(0, 6.28), 0.85 * math.sqrt(R.random())
        x, y = HALL[0] + HALL[3] * q * math.cos(a), HALL[1] + HALL[4] * q * math.sin(a)
        p = cast((x, y, HALL[2] + 150), (0, 0, 1))
        if p is None or p[2] - ground(x, y) < 385 or not clear_of_spiders(p, 115) or any(np.linalg.norm(p - s) < 120 for s in spots):
            continue
        spots.append(p)
        for _j in range(R.randint(1, 3)):
            r = R.uniform(11, 21)
            o = np.array([p[0] + R.uniform(-26, 26), p[1] + R.uniform(-26, 26), 0])
            t = cast((o[0], o[1], HALL[2] + 150), (0, 0, 1))
            if t is None:
                continue
            L = R.uniform(12, 55)
            skin(b, t, (0, 0, -1), r * 2.2, [(t, r * 0.8)])
            e = t - np.array([0, 0, L])
            b.tube([tuple(t + (0, 0, 4)), tuple(t - (R.uniform(-3, 3), 0, L * 0.5)), tuple(e + (0, 0, -2))], [r * 0.42, r * 0.2, r * 0.5], "M_Web", seg=10)
            egg(b, e, (R.uniform(-.1, .1), R.uniform(-.1, .1), -1), r, r * 2.3)
            sacs += 1
        k += 1
    # webbing across the corners of the hall and over the way in
    s = 0
    for _ in range(900):
        if s >= 60:
            break
        a = R.uniform(0, 6.28)
        o = (HALL[0] + 380 * math.cos(a), HALL[1] + 310 * math.sin(a), HALL[2] + R.uniform(250, 340))
        if sample(o) <= 20:
            continue
        p = cast(o, (R.uniform(-1, 1), R.uniform(-1, 1), R.uniform(0.0, 1)), 420)
        q = cast(o, (R.uniform(-1, 1), R.uniform(-1, 1), R.uniform(0.0, 1)), 420)
        if p is None or q is None or not 90 < np.linalg.norm(p - q) < 420:
            continue
        mid = (p + q) / 2
        if sample(mid) < 5 or mid[2] - ground(mid[0], mid[1]) < 255:
            continue
        strand(b, p, q, R.uniform(0.25, 0.7), R.uniform(4, 22))
        s += 1
    # first signs on the way: single small clutches in the tunnels leading to the hall
    f = 0
    for (x, y), side in (((250, 70), 1), ((-60, 230), -1), ((-760, -330), 1), ((-760, -120), -1), ((-560, -870), 1), ((-930, 720), -1)):
        g = ground(x, y)
        for _ in range(30):
            a = R.uniform(0, 6.28)
            p = cast((x, y, g + R.uniform(110, 230)), (math.cos(a), math.sin(a), 0), 330)
            if p is not None and normal(p)[2] < 0.4 and all(np.linalg.norm(p - q) > 120 for q in spots):
                spots.append(p)
                sacs += len(cluster(b, p, normal(p), R.randint(3, 5), R.uniform(9, 14), 34))
                f += 1
                break
    print("NEST wall clusters", n, "roof", k, "threads", s, "tunnel", f, "sacs", sacs)
    return b.finish(smooth=60)


FLOOR = []


def build_floor_eggs():
    b = Builder("SM_Cave_EggsFloor", MATS)
    name, sacs = "SM_Cave_EggsFloor", 0
    done = []

    def put(x, y, count, size, spread, solid):
        nonlocal sacs
        p = (x, y, ground(x, y))
        pl = cluster(b, p, (0, 0, 1), count, size, spread, floor=True)
        sacs += len(pl)
        done.append((x, y))
        if solid:
            for h, r in pl:
                if r > 14:
                    _box(name, (h[0], h[1], h[2] + r * 0.8), (r * 1.5, r * 1.5, r * 1.8))
    # along the foot of the hall's walls
    n = 0
    for _ in range(3000):
        if n >= 9:
            break
        a = R.uniform(0, 6.28)
        w = cast((HALL[0], HALL[1], HALL[2] + 45), (math.cos(a), math.sin(a), 0), 640)
        if w is None or math.hypot((w[0] - HALL[0]) / HALL[3], (w[1] - HALL[1]) / HALL[4]) > 1.05:
            continue
        x, y = w[0] - 48 * math.cos(a), w[1] - 48 * math.sin(a)
        if not is_open(x, y, 15) or any(math.hypot(x - u, y - v) < 170 for u, v in done):
            continue
        # nothing where a spider drops, or in the way of the crate and the barrel
        if any(math.hypot(x - s[0][0], y - s[0][1]) < 150 for s in SPIDERS) or math.hypot(x + 380, y - 690) < 110:
            continue
        put(x, y, R.randint(6, 10), R.uniform(20, 30), 62, True)
        n += 1
    # in the straw round the phonograph, leaving the side towards the way in open
    for a, c in ((60, 3), (118, 4), (170, 3), (225, 4), (285, 3)):
        r = R.uniform(96, 112)
        put(NEST[0] + r * math.cos(math.radians(a)), NEST[1] + r * math.sin(math.radians(a)), c + 1, R.uniform(13, 19), 28, False)
    print("NEST floor clusters", len(done), "sacs", sacs, "boxes", len(BOXES.get(name, [])))
    return b.finish(smooth=60)


SPIDERS = spider_spots()
SHOW = show_spots()
OBS = [build_wall_eggs(), build_floor_eggs()]
floor_spots = []
for x, y in ((-330, 250), (-860, 230), (-560, 80), (-820, 560), (-420, 520)):
    if is_open(x, y, 45):
        floor_spots.append([x, y, ground(x, y)])
json.dump({"boxes": BOXES, "nest": [NEST[0], NEST[1], ground(*NEST)],
           "walls": [[[float(v) for v in p], math.degrees(math.atan2(n[1], n[0])), math.degrees(math.asin(n[2]))] for p, n, _a, _s in SPIDERS],
           "show": [[[float(v) for v in x] for x in o] for o in SHOW],
           "floors": floor_spots}, open(os.path.join(HERE, "nest_layout.json"), "w"), indent=1)
for o in OBS:
    export_fbx(o.name, HERE)
    print("NEST", o.name, "tris", sum(len(p.vertices) - 2 for p in o.data.polygons))

OUT = os.environ.get("NEST_PREVIEW_DIR")
if OUT:
    # the saved cave gives the rock and the nest to look at them in
    with bpy.data.libraries.load(os.path.join(HERE, "Cave_M01.blend")) as (src, dst):
        dst.objects = [n for n in ("SM_Cave_Shell", "SM_Cave_Nest", "SM_Cave_Bones", "SM_Cave_Roots") if n in src.objects]
    for o in dst.objects:
        bpy.context.scene.collection.objects.link(o)
    SC = bpy.context.scene
    for e in ("BLENDER_EEVEE", "BLENDER_EEVEE_NEXT", "CYCLES"):
        try:
            SC.render.engine = e
            break
        except TypeError:
            pass
    SC.render.resolution_x, SC.render.resolution_y = 960, 540
    for m, (c, ro) in {"M_Egg": ((.5, .3, .24), .25), "M_EggDark": ((.05, .015, .012), .4), "M_Vein": ((.2, .03, .03), .3), "M_Web": ((.42, .36, .3), .5), "M_RockIn": ((.2, .16, .12), .8),
                       "M_Floor": ((.15, .11, .08), .9), "M_Straw": ((.4, .31, .16), .9), "M_Root": ((.14, .09, .06), .9), "M_Bone": ((.6, .54, .42), .7)}.items():
        for q in [q for q in bpy.data.materials if q.name.split(".")[0] == m and q.use_nodes]:
            s = next(n for n in q.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
            s.inputs["Base Color"].default_value, s.inputs["Roughness"].default_value = (*c, 1), ro
    cam = bpy.data.objects.new("C", bpy.data.cameras.new("C"))
    cam.data.angle = math.radians(80)
    SC.collection.objects.link(cam)
    SC.camera = cam
    l = bpy.data.lights.new("L", "SPOT")
    l.energy, l.spot_size, l.spot_blend = 700, math.radians(95), 0.7
    lo = bpy.data.objects.new("L", l)
    SC.collection.objects.link(lo)
    for n, eye, at in (("in", (-90, 270, 165), (-700, 410, 150)), ("left", (-560, 480, 165), (-700, -60, 190)), ("right", (-600, 200, 165), (-560, 800, 190)), ("wall", (-700, 380, 165), (-1100, 330, 170))):
        g = ground(eye[0], eye[1])
        E = Vector((eye[0] / 100, -eye[1] / 100, (g + eye[2]) / 100))
        A = Vector((at[0] / 100, -at[1] / 100, (g + at[2]) / 100))
        cam.location = E
        cam.rotation_euler = (A - E).to_track_quat("-Z", "Y").to_euler()
        lo.location, lo.rotation_euler = E + Vector((0, 0, .15)), cam.rotation_euler
        SC.render.filepath = os.path.join(OUT, "nest_%s.png" % n)
        bpy.ops.render.render(write_still=True)
