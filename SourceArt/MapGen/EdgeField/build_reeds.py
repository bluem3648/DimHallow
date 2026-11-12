"""Edge field reed clumps (dry common reed, 1.0~1.5 m) and their texture atlas.

Run inside Blender:
    exec(open(r"<repo>/SourceArt/MapGen/EdgeField/build_reeds.py", encoding="utf-8").read())

Makes SM_Field_Reed_{A,B,C} (UE cm, pivot on the ground at the clump centre), writes
Textures/T_Field_Reed_{BC,N,R}.png and exports one FBX per mesh next to this file.

Texture atlas (V runs from the base of a part (0) to its tip (1)):
    U 0.00~0.22  stem    straw, darker towards the base, faint node rings
    U 0.22~0.58  leaf    dry leaf, grey-brown streaks, frayed darker tip
    U 0.58~1.00  plume   pale feathery seed head, lighter at the tip
"""
import bpy, math, os, random
import numpy as np
from mathutils import Vector

REPO = r"D:\Unreal_Project\project-temp"
exec(open(os.path.join(REPO, r"SourceArt\MapGen\Tools\mapgen_blender.py"), encoding="utf-8").read())

OUT = os.path.join(REPO, r"SourceArt\MapGen\EdgeField")
TEX = os.path.join(OUT, "Textures")
MAT = "M_Reed"

U_STEM = (0.0, 0.22)
U_LEAF = (0.22, 0.58)
U_PLUME = (0.58, 1.0)

# name, seed, clump radius (cm), stem count, height range (cm), broken stem ratio
CLUMPS = [
    ("SM_Field_Reed_A", 11, 90.0, 70, (105.0, 135.0), 0.10),   # big dense stand
    ("SM_Field_Reed_B", 23, 60.0, 40, (100.0, 130.0), 0.15),   # medium
    ("SM_Field_Reed_C", 37, 45.0, 20, (95.0, 125.0), 0.35),   # thin, many broken/bent stems
]


# ---------------------------------------------------------------- geometry helpers (UE cm)
def frame(t):
    """Two unit vectors perpendicular to tangent t"""
    up = Vector((0, 0, 1)) if abs(t.z) < 0.95 else Vector((1, 0, 0))
    a = t.cross(up).normalized()
    return a, t.cross(a).normalized()


def ribbon(b, pts, widths, side, urange, twist=0.0):
    """Flat strip along pts. side: horizontal-ish direction the width spreads along (rotated by twist over the length).
    UV: U across the strip inside urange, V from 0 at the first point to 1 at the last"""
    n = len(pts)
    verts, faces, uvs = [], [], []
    for i, (p, w) in enumerate(zip(pts, widths)):
        t = (pts[min(i + 1, n - 1)] - pts[max(i - 1, 0)]).normalized()
        s = side - t * side.dot(t)
        if s.length < 1e-4:
            s = frame(t)[0]
        s.normalize()
        if twist:
            s = s * math.cos(twist * i / (n - 1)) + t.cross(s) * math.sin(twist * i / (n - 1))
        verts += [tuple(p - s * w / 2), tuple(p + s * w / 2)]
    for i in range(n - 1):
        a, c = 2 * i, 2 * (i + 1)
        faces.append((a, a + 1, c + 1, c))
        v0, v1 = i / (n - 1), (i + 1) / (n - 1)
        uvs.append([(urange[0], v0), (urange[1], v0), (urange[1], v1), (urange[0], v1)])
    b._add(verts, faces, uvs, [MAT] * len(faces), Matrix.Identity(4))


def stem_tube(b, pts, r0, r1, seg=3):
    """Thin closed-less tube (3 sides) for a stem. UV: U around inside U_STEM, V base->tip"""
    n = len(pts)
    verts, faces, uvs = [], [], []
    t0 = (pts[1] - pts[0]).normalized()
    nx, bx = frame(t0)
    for i, p in enumerate(pts):
        t = (pts[min(i + 1, n - 1)] - pts[max(i - 1, 0)]).normalized()
        nx = (nx - t * nx.dot(t)).normalized()
        bx = t.cross(nx).normalized()
        r = r0 + (r1 - r0) * i / (n - 1)
        for k in range(seg):
            a = 2 * math.pi * k / seg
            verts.append(tuple(p + (nx * math.cos(a) + bx * math.sin(a)) * r))
    du = (U_STEM[1] - U_STEM[0]) / seg
    for i in range(n - 1):
        for k in range(seg):
            k2 = (k + 1) % seg
            faces.append((i * seg + k, i * seg + k2, (i + 1) * seg + k2, (i + 1) * seg + k))
            v0, v1 = i / (n - 1), (i + 1) / (n - 1)
            u0, u1 = U_STEM[0] + du * k, U_STEM[0] + du * (k + 1)
            uvs.append([(u0, v0), (u1, v0), (u1, v1), (u0, v1)])
    b._add(verts, faces, uvs, [MAT] * len(faces), Matrix.Identity(4))


def above_ground(p, z=1.5):
    """Hanging leaves and snapped stem tops rest on the ground instead of sinking into it"""
    return Vector((p.x, p.y, max(p.z, z)))


def bend_curve(base, lean_dir, height, lean, steps, droop_from=1.0):
    """Points of a stem rising from base, leaning along lean_dir by `lean` cm at the top (quadratic bow)"""
    pts = []
    for i in range(steps + 1):
        f = i / steps
        off = lean * f * f
        pts.append(base + Vector((lean_dir.x * off, lean_dir.y * off, height * f)))
    return pts


def build_clump(name, seed, radius, count, hrange, broken_ratio):
    rnd = random.Random(seed)
    random.seed(seed)   # Builder draws random UV offsets
    b = Builder(name, [MAT])
    wind = rnd.uniform(0, 2 * math.pi)    # the whole clump leans a little the same way
    for _ in range(count):
        # denser and taller in the middle
        rr = radius * math.sqrt(rnd.random()) ** 1.3
        a = rnd.uniform(0, 2 * math.pi)
        base = Vector((rr * math.cos(a), rr * math.sin(a), -2.0))
        centre = 1.0 - 0.25 * (rr / radius)
        H = rnd.uniform(*hrange) * centre
        la = wind + rnd.uniform(-0.9, 0.9)
        lean_dir = Vector((math.cos(la), math.sin(la), 0))
        lean = H * rnd.uniform(0.03, 0.14) + rr * 0.12   # outer stems splay out
        out = Vector((base.x, base.y, 0))
        if out.length > 1:
            lean_dir = (lean_dir + out.normalized() * 0.6).normalized()
        broken = rnd.random() < broken_ratio

        if broken:
            # snapped stem: rises to a kink, the top part hangs over towards the ground, no plume
            kh = H * rnd.uniform(0.45, 0.75)
            low = bend_curve(base, lean_dir, kh, lean * 0.4, 4)
            k = low[-1]
            fall = rnd.uniform(0.9, 1.6)   # radians below horizontal-ish
            d = (lean_dir * math.cos(fall) + Vector((0, 0, 1)) * math.sin(-fall + 0.9)).normalized()
            top_len = H - kh
            top = [above_ground(k + d * (top_len * j / 3) + Vector((0, 0, -top_len * 0.15 * (j / 3) ** 2)))
                   for j in range(1, 4)]
            stem_tube(b, low + top, rnd.uniform(0.4, 0.55), 0.22)
            n_leaf = rnd.randint(1, 2)
            spine = low
        else:
            spine = bend_curve(base, lean_dir, H, lean, 6)
            stem_tube(b, spine, rnd.uniform(0.38, 0.55), 0.2)
            n_leaf = rnd.randint(2, 3)

            # plume: 5~7 feathery strands from the top, nodding to one side
            tip = spine[-1]
            t_tip = (spine[-1] - spine[-2]).normalized()
            nod = (lean_dir + Vector((0, 0, 0.15))).normalized()
            plen = rnd.uniform(18.0, 30.0)
            for s in range(rnd.randint(5, 7)):
                sa = rnd.uniform(-0.7, 0.7)
                sd = Vector((nod.x * math.cos(sa) - nod.y * math.sin(sa), nod.x * math.sin(sa) + nod.y * math.cos(sa), 0))
                start = tip - t_tip * rnd.uniform(0.0, plen * 0.35)
                L = plen * rnd.uniform(0.7, 1.0)
                droop = rnd.uniform(0.35, 0.8)
                pts = []
                for j in range(4):
                    f = j / 3
                    pts.append(start + t_tip * (L * 0.55 * f) + sd * (L * 0.45 * f) + Vector((0, 0, -L * droop * f * f)))
                w0 = rnd.uniform(2.0, 3.4)
                side = Vector((-sd.y, sd.x, 0)) if s % 2 else Vector((0, 0, 1)).cross(sd).normalized() * 0.7 + Vector((0, 0, 0.7))
                ribbon(b, pts, [w0 * 0.5, w0, w0 * 0.8, w0 * 0.25], side, U_PLUME, twist=rnd.uniform(-0.8, 0.8))

        # leaves: long narrow blades from the lower two thirds, arching out and hanging down
        for li in range(n_leaf):
            j = rnd.randint(1, max(1, len(spine) // 2 + 1))
            p0 = spine[min(j, len(spine) - 1)]
            la2 = rnd.uniform(0, 2 * math.pi)
            ld = Vector((math.cos(la2), math.sin(la2), 0))
            L = rnd.uniform(22.0, 42.0)
            up = rnd.uniform(0.6, 1.1)
            pts = []
            for k in range(5):
                f = k / 4
                pts.append(above_ground(p0 + ld * (L * 0.8 * f) + Vector((0, 0, L * up * f - L * 1.25 * f * f))))
            w = rnd.uniform(1.3, 2.1)
            ribbon(b, pts, [w * 0.7, w, w, w * 0.75, w * 0.15], Vector((-ld.y, ld.x, 0)), U_LEAF,
                   twist=rnd.uniform(-1.4, 1.4))
    return b.finish(recalc_normals=False)


# ---------------------------------------------------------------- texture atlas
def build_atlas():
    N = TEX_N
    v = np.linspace(0, 1, N)[::-1][:, None] * np.ones((1, N))   # image row 0 = top = V 1
    u = np.ones((N, 1)) * np.linspace(0, 1, N)[None, :]
    streak = noise(1.6, 1.0, 40.0, seed=3)          # long vertical fibres
    fine = noise(1.2, 1.0, 12.0, seed=5)
    blot = noise(2.6, 1.0, 1.0, seed=7)
    stem = (u < U_STEM[1])
    leaf = (u >= U_LEAF[0]) & (u < U_LEAF[1])
    plume = u >= U_PLUME[0]

    col = np.zeros((N, N, 3))
    # stem: straw, darker and greener at the base, faint node rings every ~0.2 V
    straw = np.array([0.46, 0.39, 0.26])
    base = np.array([0.16, 0.14, 0.09])
    k = sstep(0.0, 0.35, v)[..., None]
    nodes = 1 - 0.25 * np.exp(-((v * 5.0 + 0.3) % 1.0 - 0.5) ** 2 / 0.002)[..., None]
    c_stem = (base * (1 - k) + straw * k) * nodes * (1 + 0.10 * streak[..., None])
    # leaf: grey-brown dry blade with streaks and blotches, darker frayed tip
    lc = np.array([0.36, 0.32, 0.23])
    lg = np.array([0.30, 0.29, 0.25])
    m = sstep(-0.8, 0.8, blot)[..., None]
    c_leaf = (lc * (1 - m) + lg * m) * (1 + 0.16 * streak[..., None] + 0.06 * fine[..., None])
    c_leaf *= (1 - 0.35 * sstep(0.75, 1.0, v))[..., None] * (0.7 + 0.3 * sstep(0.0, 0.2, v))[..., None]
    # plume: pale buff, fluffy fine noise, lighter toward the tip
    pc = np.array([0.50, 0.45, 0.37])
    c_plume = pc * (0.8 + 0.25 * sstep(0.0, 1.0, v))[..., None] * (1 + 0.14 * fine[..., None] + 0.08 * blot[..., None])

    col = np.where(stem[..., None], c_stem, np.where(leaf[..., None], c_leaf, c_plume))
    save_png("T_Field_Reed_BC", col, TEX)

    h = 0.5 * streak + 0.3 * fine
    h = np.where(plume, 0.8 * fine, h)
    save_png("T_Field_Reed_N", normal_from_height(h, 0.6), TEX, srgb=False)
    rough = np.where(plume, 0.95, np.where(stem, 0.72, 0.85)) + 0.04 * fine
    save_png("T_Field_Reed_R", rough, TEX, srgb=False)


# ---------------------------------------------------------------- run
def run():
    ensure_material(MAT, (0.42, 0.37, 0.27), 0.85)
    build_atlas()
    preview_texture(MAT, os.path.join(TEX, "T_Field_Reed_BC.png"))
    obs = []
    for i, c in enumerate(CLUMPS):
        ob = build_clump(*c)
        ob.location = (i * 2.5, 0, 0)
        obs.append(ob)
    for ob in obs:
        export_fbx(ob.name, OUT)
        print(ob.name, len(ob.data.polygons), "faces", tuple(round(x, 2) for x in ob.dimensions))


run()
