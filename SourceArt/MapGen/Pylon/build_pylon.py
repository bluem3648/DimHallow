"""Builds the fallen pylon module meshes (M grade, 40 m slot), concept 2 "folded".

A 154 kV class lattice tower (body 36.5 m, three crossarm levels, earth-wire peak) has buckled at 9 m: the stub still
stands on its footings, leaning a little, and the upper body folded over its front legs and came down as a long steel
ramp with its peak dug into the ground. Players can walk under the ramp. Conductors snapped or run off along the
ground to the slot edge.

Tower space: origin = tower centre on the ground, the tower falls toward +X, crossarms point along Y.
Module placement (see the docs): tower origin at (-1200, -1200, 0), yaw 45, so it falls along the slot diagonal.
SM_Pylon_Base, SM_Pylon_Upper and SM_Pylon_Cables share that origin: place all three with the same transform.
    SM_Pylon_Base      four concrete piers (the back two torn up by the lean), the 9 m stub with torn and buckled top,
                       anti-climb guard, step bolts, number and danger plates
    SM_Pylon_Upper     folded upper body, crossarms, earth-wire peak, porcelain insulator strings hanging by gravity
    SM_Pylon_Cables    conductors and earth wires. Laid out for the module placement so every line ends inside
                       the slot (sunk a little into the ground). No collision
    SM_Pylon_Debris    loose bent angles, a torn gusset, broken insulator discs. Origin = centre on the ground
    SM_Prop_CableDrum  wooden cable drum lying flat, part-wound. Top flange is flat at DRUM_H (item area surface)

Run inside Blender after loading mapgen_blender.py:
    exec(open(r"<repo>/SourceArt/MapGen/Pylon/build_pylon.py", encoding="utf-8").read())
    build_all()
    export_all()
All sizes are UE cm (UE +Y), converted by Builder.finish().

Material slots (UE instances):
    M_Galv -> MI_Lib_Galv          M_Rust -> MI_Lib_Rust          M_Concrete -> MI_Exit_Concrete
    M_Porcelain -> MI_Pylon_Porcelain (new, brown glaze)          M_Cable -> MI_Lib_Iron
    M_PaintWhite -> MI_Lib_PaintWhite                             M_PaintRed -> MI_Lib_PaintRed
    M_Wood -> MI_Lib_Wood          M_Iron -> MI_Lib_Iron
"""
import math
import os
import random
from mathutils import Vector, Matrix

_REPOS = [r"C:\Users\USER\Documents\GitHub\project-temp", r"D:\Unreal_Project\project-temp"]
REPO = next((p for p in _REPOS if os.path.isdir(p)), _REPOS[0])
OUT = os.path.join(REPO, "SourceArt", "MapGen", "Pylon")

H_BREAK = 900            # the tower buckled at this height (a panel level)
LEAN = 4.0               # the stub leans toward +X by this much (degrees), tearing up the back piers
PLACE = ((-1200, -1200, 0), 45)    # tower origin and yaw in the module
SLOT_EDGE = 1940         # lines end this far from the module centre
LEVELS = [0, 350, 700, 900, 1050, 1400, 1700, 2000, 2200, 2450, 2650, 2900, 3100, 3350, 3650]
ARMS = [(2200, 650), (2650, 800), (3100, 600)]   # crossarm (height, reach from the tower axis)
PEAK = 3950              # top of the earth-wire peak
DRUM_H = 96              # cable drum height when lying flat
NAMES = ["SM_Pylon_Base", "SM_Pylon_Upper", "SM_Pylon_Cables", "SM_Pylon_Debris", "SM_Prop_CableDrum"]
COLORS = {"M_Galv": ((0.46, 0.48, 0.48), 0.5), "M_Rust": ((0.33, 0.16, 0.08), 0.85),
          "M_Concrete": ((0.48, 0.47, 0.44), 0.9), "M_Porcelain": ((0.36, 0.2, 0.12), 0.25),
          "M_Cable": ((0.12, 0.12, 0.12), 0.45), "M_PaintWhite": ((0.75, 0.74, 0.7), 0.6),
          "M_PaintRed": ((0.5, 0.06, 0.04), 0.6), "M_Wood": ((0.36, 0.27, 0.18), 0.9),
          "M_Iron": ((0.15, 0.14, 0.13), 0.7)}
TOWER_MATS = ["M_Galv", "M_Rust", "M_Concrete", "M_Porcelain", "M_PaintWhite", "M_PaintRed"]
C4 = [(1, 1), (-1, 1), (-1, -1), (1, -1)]


def hw(z):
    """Half width of the tower body at height z"""
    if z <= 3000:
        return 350 - 250 * z / 3000
    if z <= 3650:
        return 100 - (z - 3000) / 650 * 50
    return 50 - (z - 3650) / 300 * 20


def P(z, c):
    return Vector((c[0] * hw(z), c[1] * hw(z), z))


# ---------------------------------------------------------------- affine transforms (R, t): p -> R p + t
def about(pivot, R):
    pv = Vector(pivot)
    return (R, pv - R @ pv)


def compose(*xs):
    """compose(a, b) applies a first, then b"""
    R, t = Matrix.Identity(3), Vector((0, 0, 0))
    for R2, t2 in xs:
        R, t = R2 @ R, R2 @ t + t2
    return (R, t)


def ap(x, p):
    return x[0] @ Vector(p) + x[1]


def ry(deg):
    return Matrix.Rotation(math.radians(deg), 3, "Y")


IDENT = (Matrix.Identity(3), Vector((0, 0, 0)))


def to_module(p):
    """Tower space -> module space (UE yaw rotates +X toward +Y)"""
    (bx, by, bz), yaw = PLACE
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    return Vector((bx + p[0] * c - p[1] * s, by + p[0] * s + p[1] * c, bz + p[2]))


# ---------------------------------------------------------------- members
def rot_from(xd, zd):
    """UE (pitch, yaw, roll) for a box whose local X follows xd and local Z leans toward zd"""
    x = Vector(xd).normalized()
    yaw = math.degrees(math.atan2(x.y, x.x))
    pitch = math.degrees(math.atan2(x.z, math.hypot(x.x, x.y)))
    R0 = _rot((pitch, yaw, 0)).to_3x3()
    y0, z0 = R0 @ Vector((0, 1, 0)), R0 @ Vector((0, 0, 1))
    n = Vector(zd) - x * Vector(zd).dot(x)
    if n.length < 1e-4:
        return (pitch, yaw, 0.0)
    n.normalize()
    return (pitch, yaw, math.degrees(math.atan2(-n.dot(y0), n.dot(z0))))


class Member:
    """One steel part in tower space. kind: angle (L-section), plate (flat bar/gusset), rod (round bar)"""

    def __init__(s, kind, a, b, w, t, mat, n, c):
        s.kind, s.a, s.b, s.w, s.t, s.mat = kind, Vector(a), Vector(b), w, t, mat
        s.n, s.c = Vector(n).normalized(), Vector(c)

    def moved(s, x):
        m = Member(s.kind, ap(x, s.a), ap(x, s.b), s.w, s.t, s.mat, x[0] @ s.n, ap(x, s.c))
        return m

    def emit(s, b):
        d = s.b - s.a
        L = d.length
        if L < 2:
            return
        mid = (s.a + s.b) / 2
        if s.kind == "rod":
            b.cyl(tuple(mid), s.w / 2, L, "X", s.mat, seg=6, rot=rot_from(d, s.n), jitter=0.0)
            return
        rot = rot_from(d, s.n)
        R = _rot(rot).to_3x3()
        if s.kind == "plate":
            b.box(tuple(mid + R @ Vector((0, 0, -s.t / 2))), (L, s.w, s.t), s.mat, rot=rot)
            return
        # L-section: the heel runs along the member line, both flanges point toward the tower inside (s.c)
        sy = 1 if (R @ Vector((0, 1, 0))).dot(s.c - mid) >= 0 else -1
        b.box(tuple(mid + R @ Vector((0, sy * s.w / 2, -s.t / 2))), (L, s.w, s.t), s.mat, rot=rot)
        b.box(tuple(mid + R @ Vector((0, sy * s.t / 2, -s.w / 2))), (L, s.t, s.w), s.mat, rot=rot)


def bent(m, rnd, amp):
    """Split a member in two with the middle pushed sideways (a buckled brace)"""
    d = (m.b - m.a).normalized()
    side = d.cross(m.n)
    if side.length < 1e-3:
        side = d.orthogonal()
    side.normalize()
    k = rnd.uniform(0.35, 0.65)
    mid = m.a.lerp(m.b, k) + side * amp * rnd.choice((-1, 1)) + m.n * amp * rnd.uniform(-0.5, 0.5)
    return [Member(m.kind, m.a, mid, m.w, m.t, m.mat, m.n, m.c), Member(m.kind, mid, m.b, m.w, m.t, m.mat, m.n, m.c)]


def tower_members(rnd):
    """Whole standing tower in tower space. Returns (members, arm attach points, earth-wire attach points)"""
    mem = []
    ax = lambda z: (0, 0, z)
    leg_w = lambda z: 20 - 8 * min(z, 3650) / 3650

    def brace_mat():
        return "M_Rust" if rnd.random() < 0.15 else "M_Galv"

    for i in range(len(LEVELS) - 1):
        z0, z1 = LEVELS[i], LEVELS[i + 1]
        zm = (z0 + z1) / 2
        bw = 9 if z1 <= 2000 else 7
        for c in C4:
            mem.append(Member("angle", P(z0, c), P(z1, c), leg_w(zm), 1.6, "M_Galv", (c[0], 0, 0), ax(zm)))
        for k in range(4):
            a, b = C4[k], C4[(k + 1) % 4]
            fn = Vector(((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, 0)).normalized()
            if rnd.random() > 0.04:
                mem.append(Member("angle", P(z0, a), P(z1, b), bw, 0.8, brace_mat(), fn, ax(zm)))
            if rnd.random() > 0.04:
                mem.append(Member("angle", P(z0, b), P(z1, a), bw, 0.8, brace_mat(), fn, ax(zm)))
            mem.append(Member("angle", P(z1, a), P(z1, b), bw + 1, 0.8, "M_Galv", fn, ax(z1)))
            if z1 - z0 >= 300:      # redundant members from the X crossing to the leg midpoints
                x = (P(z0, a) + P(z1, b) + P(z0, b) + P(z1, a)) / 4
                for cc in (a, b):
                    mem.append(Member("angle", x, P(zm, cc), 5, 0.6, brace_mat(), fn, ax(zm)))
            for cc, zz in ((a, z0), (b, z0), (a, z1), (b, z1)):     # gusset plates at the brace joints
                hd = (P(zz, b) - P(zz, a)).normalized() * (1 if cc == a else -1)
                p = P(zz, cc) + hd * 18
                mem.append(Member("plate", p - hd * 16, p + hd * 16, 30, 1.0, "M_Galv", fn, ax(zz)))
        if z1 in (900, 1400, 2200, 2650, 3100, 3650):     # plan bracing across the inside
            mem.append(Member("angle", P(z1, C4[0]), P(z1, C4[2]), 7, 0.7, "M_Galv", (0, 0, 1), ax(z1 - 50)))
            mem.append(Member("angle", P(z1, C4[1]), P(z1, C4[3]), 7, 0.7, "M_Galv", (0, 0, 1), ax(z1 - 50)))
    # earth-wire peak above the body
    for c in C4:
        mem.append(Member("angle", P(3650, c), P(PEAK, c), 8, 0.8, "M_Galv", (c[0], 0, 0), ax(3800)))
    for k in range(4):
        a, b = C4[k], C4[(k + 1) % 4]
        fn = Vector(((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, 0)).normalized()
        mem.append(Member("angle", P(3650, a), P(PEAK, b), 5, 0.6, "M_Galv", fn, ax(3800)))
        mem.append(Member("angle", P(PEAK, a), P(PEAK, b), 6, 0.6, "M_Galv", fn, ax(PEAK)))
    earth = []
    for sy in (1, -1):
        tip = Vector((0, sy * 260, PEAK + 40))
        for cx in (1, -1):
            mem.append(Member("angle", P(PEAK, (cx, sy)), tip, 7, 0.7, "M_Galv", (0, 0, 1), ax(PEAK)))
        mem.append(Member("angle", P(PEAK - 150, (1, sy)), tip, 5, 0.6, "M_Galv", (1, 0, 0), ax(PEAK)))
        earth.append(tip + Vector((0, 0, -12)))
    # crossarms: triangular trusses along +-Y
    tips = []
    for z, L in ARMS:
        h, h2 = hw(z), hw(z + 200)
        for sy in (1, -1):
            tip = Vector((0, sy * L, z))
            roots = [Vector((cx * h, sy * h, z)) for cx in (1, -1)]
            top = [Vector((cx * h2, sy * h2, z + 200)) for cx in (1, -1)]
            for r in roots:
                mem.append(Member("angle", r, tip, 12, 1.0, "M_Galv", (0, 0, -1), ax(z + 100)))
            for r in top:
                mem.append(Member("angle", r, tip, 10, 0.9, "M_Galv", (0, 0, 1), ax(z + 100)))
            for f in (0.3, 0.55, 0.78):       # lacing: bottom cross ties and side diagonals
                pb = [r.lerp(tip, f) for r in roots]
                pt = [r.lerp(tip, f) for r in top]
                pb_prev = [r.lerp(tip, f - 0.25) for r in roots]
                mem.append(Member("angle", pb[0], pb[1], 6, 0.6, "M_Galv", (0, 0, -1), ax(z + 100)))
                for s_ in range(2):
                    mem.append(Member("angle", pb_prev[s_], pt[s_], 5, 0.6, "M_Galv", (1 if s_ == 0 else -1, 0, 0), ax(z + 100)))
                    mem.append(Member("angle", pt[s_], pb[s_], 5, 0.6, "M_Galv", (1 if s_ == 0 else -1, 0, 0), ax(z + 100)))
            mem.append(Member("plate", tip + Vector((-22, 0, -4)), tip + Vector((22, 0, -4)), 30, 1.2, "M_Galv", (0, 0, 1), ax(z)))
            tips.append(tip + Vector((0, 0, -10)))
    return mem, tips, earth


# ---------------------------------------------------------------- fold
def fold_transforms():
    lean = about((350, 0, 0), ry(LEAN))
    pivot = (hw(H_BREAK), 0, H_BREAK)
    return lean, pivot


def solve_fold(upper, lean, pivot):
    """Fold angle at which the lowest point of the upper body just digs into the ground"""
    pts = [m.a for m in upper] + [m.b for m in upper]
    best = None
    for i in range(0, 600):
        deg = 80 + i * 0.1
        x = compose(about(pivot, ry(deg)), lean)
        mz = min(ap(x, p).z for p in pts[::3])
        if best is None or abs(mz + 15) < best[0]:
            best = (abs(mz + 15), deg)
    return best[1]


def crush(p, span, amp):
    """Crumple near the break: a smooth displacement field (same point -> same offset, so joints stay joined) that
    grows toward the break and fades to nothing on the hinge line (front edge at H_BREAK)."""
    dz = abs(p.z - H_BREAK)
    if dz >= span:
        return p
    f = (1 - dz / span) ** 2
    hinge = 1 - math.exp(-math.hypot(p.x - hw(H_BREAK), p.z - H_BREAK) / 90)
    n1 = math.sin(p.x * 0.021 + p.y * 0.013 + 1.7) + 0.6 * math.sin(p.y * 0.031 - p.z * 0.017)
    n2 = math.sin(p.y * 0.019 - p.x * 0.027 + 0.4) + 0.6 * math.sin(p.x * 0.033 + p.z * 0.011)
    n3 = math.sin(p.x * 0.015 + p.y * 0.024 + p.z * 0.02)
    k = f * hinge * amp
    return Vector((p.x + n1 * k, p.y + n2 * k * 0.8, p.z - abs(n3) * k * 0.6 * (1 if p.z > H_BREAK else -1)))


def crushed(m, span, amp):
    return Member(m.kind, crush(m.a, span, amp), crush(m.b, span, amp), m.w, m.t, m.mat, m.n, crush(m.c, span, amp))


def split_tower(rnd):
    mem, tips, earth = tower_members(rnd)
    stub, upper = [], []
    for m in mem:
        (stub if max(m.a.z, m.b.z) <= H_BREAK + 1 else upper).append(m)
    out_s, out_u = [], []
    for m in stub:
        zc = (m.a.z + m.b.z) / 2
        top = max(m.a.z, m.b.z) >= H_BREAK - 1
        if top and m.kind == "angle" and m.a.z == m.b.z:
            if rnd.random() < 0.35:
                continue                      # torn-off horizontal at the break
            out_s += bent(m, rnd, rnd.uniform(15, 40))
            continue
        if m.kind == "angle" and m.w >= 14 and top and m.c.z > 0 and (m.a.x < 0 or m.b.x < 0):
            # back leg: torn short of the break, with a bent flap
            lo, hi = (m.a, m.b) if m.a.z < m.b.z else (m.b, m.a)
            end = lo.lerp(hi, rnd.uniform(0.82, 0.92))
            out_s.append(Member("angle", lo, end, m.w, m.t, m.mat, m.n, m.c))
            flap = end + Vector((rnd.uniform(-30, 10), rnd.uniform(-25, 25), rnd.uniform(20, 45)))
            out_s.append(Member("plate", end, flap, m.w * 0.9, m.t, "M_Rust", m.n, m.c))
            continue
        p = 0.04 + 0.3 * math.exp(-abs(zc - H_BREAK) / 200)
        if m.kind == "angle" and m.w < 12 and rnd.random() < p:
            out_s += bent(m, rnd, rnd.uniform(10, 35))
        else:
            out_s.append(m)
    for m in upper:
        zc = (m.a.z + m.b.z) / 2
        lo_z = min(m.a.z, m.b.z)
        if m.kind == "angle" and m.w >= 14 and lo_z <= H_BREAK + 1 and (m.a.x < 0 or m.b.x < 0):
            lo, hi = (m.a, m.b) if m.a.z < m.b.z else (m.b, m.a)
            start = lo.lerp(hi, rnd.uniform(0.15, 0.3))
            out_u.append(Member("angle", start, hi, m.w, m.t, m.mat, m.n, m.c))
            flap = start + Vector((rnd.uniform(-20, 20), rnd.uniform(-25, 25), -rnd.uniform(25, 45)))
            out_u.append(Member("plate", start, flap, m.w * 0.9, m.t, "M_Rust", m.n, m.c))
            continue
        if lo_z <= H_BREAK + 1 and m.kind != "plate" and m.a.x < 0 and m.b.x < 0 and rnd.random() < 0.5:
            continue                          # back face bracing ripped out at the fold
        p = 0.04 + 0.35 * math.exp(-abs(zc - H_BREAK) / 250)
        if m.kind == "angle" and m.w < 12 and rnd.random() < p:
            out_u += bent(m, rnd, rnd.uniform(10, 45))
        else:
            out_u.append(m)
    # crumple both sides of the break (the upper side more, it took the impact of the fold)
    out_s = [crushed(m, 300, 28) for m in out_s]
    out_u = [crushed(m, 520, 55) for m in out_u]
    lean, pivot = fold_transforms()
    deg = solve_fold(out_u, lean, pivot)
    xu = compose(about(pivot, ry(deg)), lean)
    return [m.moved(lean) for m in out_s], [m.moved(xu) for m in out_u], [ap(xu, t) for t in tips], \
        [ap(xu, e) for e in earth], lean, xu, deg


# ---------------------------------------------------------------- insulators and lines
def disc(b, c, axis_rot):
    """One porcelain suspension disc (25 cm), bell opening along -local Z"""
    prof = [(0, 7), (3.2, 7), (3.6, 4.5), (6, 2.5), (12.5, 0.2), (12.3, -1.3), (9, -1.6), (7.5, -3.8),
            (5.6, -3.2), (4.4, -5.5), (2.4, -5.2), (0, -5.2)]
    b.lathe(prof, "M_Porcelain", c=tuple(c), seg=14, rot=axis_rot)


def string_path(A, outward):
    """Points of a hanging insulator string from attach point A: straight down, lying on the ground if too low"""
    L = 175
    if A.z - L > 14:
        return [A, A + Vector((0, 0, -L))], [None]
    knee = Vector((A.x, A.y, 14))
    rest = L - max(0.0, A.z - 14)
    o = Vector((outward.x, outward.y, 0)).normalized()
    if A.z <= 14:
        return [A, A + o * L], ["flat"]
    return [A, knee, knee + o * rest], [None, "flat"]


def insulator_string(b, A, outward):
    pts, modes = string_path(A, outward)
    yaw = math.degrees(math.atan2(outward.y, outward.x))
    b.box(tuple(A + Vector((0, 0, -4))), (6, 22, 8), "M_Galv")                 # yoke plate
    acc = 14.0
    for (p, q), mode in zip(zip(pts, pts[1:]), modes):
        d = q - p
        L = d.length
        if L < 1:
            continue
        b.cyl(tuple((p + q) / 2), 1.3, L, "X", "M_Galv", seg=6, rot=rot_from(d, (0, 0, 1)), jitter=0.0)
        rot = None if mode is None else (-90, yaw, 0)
        while acc < L - 8:
            c = p + d.normalized() * acc
            disc(b, c + (Vector((0, 0, 6)) if mode == "flat" else Vector()), rot)
            acc += 14.6
        acc -= L
    end = pts[-1]
    b.box(tuple(end + Vector((0, 0, 4 if modes[-1] == "flat" else -4))), (14, 8, 10), "M_Galv")   # suspension clamp
    return end + Vector((0, 0, 3 if modes[-1] == "flat" else -8))


def line_path(rnd, E, d, back=False):
    """A conductor from end point E: drops to the ground, then runs along it (to the slot edge, or a short snapped
    tail when back=True). Points in tower space."""
    d = Vector((d[0], d[1], 0)).normalized()
    side = Vector((-d.y, d.x, 0))
    pts = [E.copy()]
    drop = 260 + E.z * 1.1
    s, ph = 0.0, rnd.uniform(0, 6.28)
    limit = rnd.uniform(350, 750) if back else 1e9
    while True:
        s += 60 if s < drop else 160
        g = max(0.0, 1 - s / drop) ** 2
        p = E + d * s + side * (math.sin(s / 420 + ph) * 35 * min(1.0, s / drop))
        p.z = max(1.6, E.z * g)
        m = to_module(p)
        if back and s >= limit:
            # snapped end curls up on itself
            for k in range(1, 5):
                a = k * 1.1
                pts.append(p + d * (math.sin(a) * 30) + side * ((1 - math.cos(a)) * 30) + Vector((0, 0, 0)))
            break
        if max(abs(m.x), abs(m.y)) >= SLOT_EDGE:
            p.z = -8
            pts.append(p)
            break
        pts.append(p)
        if s > 6000:
            break
    return pts


# ---------------------------------------------------------------- meshes
def build_base(rnd, stub, lean):
    b = Builder("SM_Pylon_Base", TOWER_MATS)
    for m in stub:
        m.emit(b)
    # concrete piers: front two stay put, back two are pulled up with the leaning stub
    for c in C4:
        x = lean if c[0] < 0 else IDENT
        cc = ap(x, (c[0] * 350, c[1] * 350, -15))
        R = x[0]
        b.chamfer_box(tuple(cc), (120, 120, 130), "M_Concrete", bev=6, rot=rot_from(R @ Vector((1, 0, 0)), R @ Vector((0, 0, 1))),
                      taper=(0.8, 0.8))
        if c[0] < 0:      # broken-off lump of the pier foot and torn soil edge
            for k in range(5):
                q = cc + Vector((rnd.uniform(-70, 70), rnd.uniform(-70, 70), -rnd.uniform(70, 95)))
                b.chamfer_box(tuple(q), (rnd.uniform(25, 50), rnd.uniform(25, 50), rnd.uniform(20, 35)), "M_Concrete", bev=4,
                              rot=(rnd.uniform(-25, 25), rnd.uniform(0, 360), rnd.uniform(-25, 25)))
    # anti-climb guard at 4 m: outrigger frame with spikes and two strands of wire
    zc = 400
    ring = []
    for c in C4:
        ring.append(ap(lean, P(zc, c) + Vector((c[0] * 35, c[1] * 35, 0))))
    for k in range(4):
        p, q = ring[k], ring[(k + 1) % 4]
        out = Vector(((C4[k][0] + C4[(k + 1) % 4][0]) / 2, (C4[k][1] + C4[(k + 1) % 4][1]) / 2, 0)).normalized()
        Member("angle", p, q, 5, 0.5, "M_Galv", (0, 0, 1), ap(lean, (0, 0, zc))).emit(b)
        n = int((q - p).length / 25)
        for i in range(1, n):
            s0 = p.lerp(q, i / n)
            if rnd.random() < 0.12:
                continue
            tip = s0 + out * 22 + Vector((0, 0, 16))
            b.cyl(tuple((s0 + tip) / 2), 0.6, (tip - s0).length, "X", "M_Rust", seg=4, rot=rot_from(tip - s0, (0, 0, 1)), jitter=0)
        for h in (8, 16):
            a2, b2 = p + out * 11 * h / 8 + Vector((0, 0, h)), q + out * 11 * h / 8 + Vector((0, 0, h))
            if not (k == 2 and h == 16):
                b.cyl(tuple((a2 + b2) / 2), 0.4, (b2 - a2).length, "X", "M_Rust", seg=4, rot=rot_from(b2 - a2, (0, 0, 1)), jitter=0)
            else:      # one strand cut, hanging down
                hang = a2 + Vector((0, 0, -70))
                b.cyl(tuple((a2 + hang) / 2), 0.4, 70, "X", "M_Rust", seg=4, rot=rot_from(hang - a2, (1, 0, 0)), jitter=0)
    for c in C4:      # outrigger brackets
        Member("angle", ap(lean, P(zc, c)), ring[C4.index(c)], 5, 0.5, "M_Galv", (0, 0, 1), ap(lean, (0, 0, zc))).emit(b)
    # step bolts up the back-left leg, from above the guard
    c = (-1, 1)
    for z in range(470, H_BREAK - 120, 38):
        side = 1 if (z // 38) % 2 else -1
        p = P(z, c)
        out = Vector((side * 0.0, 1, 0)) if side > 0 else Vector((-1, 0, 0))
        a = ap(lean, p)
        tip = ap(lean, p + out * 20)
        b.cyl(tuple((a + tip) / 2), 1.0, 20, "X", "M_Galv", seg=6, rot=rot_from(tip - a, (0, 0, 1)), jitter=0)
    # number plate and danger plate bolted to the two front legs, about 2 m up, facing +X
    fn = lean[0] @ Vector((1, 0, 0))
    for (sy, w, h, z) in ((-1, 46, 32, 210), (1, 40, 52, 200)):
        y = sy * (hw(z) - w / 2 + 6)
        cp = ap(lean, (hw(z) + 3, y, z))
        rot = rot_from(lean[0] @ Vector((0, 1, 0)), fn)
        b.box(tuple(cp), (w, h, 1.0), "M_PaintWhite", rot=rot)
        R = _rot(rot).to_3x3()
        for (dy, dz, sw, sh) in ((0, h / 2 - 2.5, w, 5), (0, -h / 2 + 2.5, w, 5), (w / 2 - 2.5, 0, 5, h), (-w / 2 + 2.5, 0, 5, h)):
            b.box(tuple(cp + R @ Vector((dy, dz, 0.6))), (sw, sh, 0.4), "M_PaintRed", rot=rot)
        if sy > 0:      # danger plate: a red lightning bolt
            for (dy, dz, ang) in ((3, 10, -62), (-1, 0, 0), (-3, -10, -62)):
                b.box(tuple(cp + R @ Vector((dy, dz, 0.8))), (16 if ang else 9, 3, 0.4), "M_PaintRed",
                      rot=rot_from(R @ Vector((math.cos(math.radians(ang)), math.sin(math.radians(ang)), 0)), fn))
    o = b.finish(smooth=None)
    # collision: piers and four legs up to the break
    for i, c in enumerate(C4):
        x = lean if c[0] < 0 else IDENT
        ucx("SM_Pylon_Base", i, tuple(ap(x, (c[0] * 350, c[1] * 350, -15))), (120, 120, 130),
            rot=rot_from(x[0] @ Vector((1, 0, 0)), x[0] @ Vector((0, 0, 1))))
        a, e = ap(lean, P(50, c)), ap(lean, P(H_BREAK - 30, c))
        ucx("SM_Pylon_Base", 4 + i, tuple((a + e) / 2), ((e - a).length, 40, 40), rot=rot_from(e - a, (0, 0, 1)))
    return o


def build_upper(rnd, upper, tips, earth, xu):
    b = Builder("SM_Pylon_Upper", TOWER_MATS)
    for m in upper:
        m.emit(b)
    ends = []
    axis_dir = xu[0] @ Vector((0, 0, 1))
    for t in tips:
        out = Vector((axis_dir.x, axis_dir.y, 0)) * 0.6 + Vector((0, 1 if t.y > 0 else -1, 0))
        ends.append(insulator_string(b, t, out))
    for e in earth:      # earth-wire suspension clamp
        b.box(tuple(e + Vector((0, 0, -6))), (12, 6, 10), "M_Galv")
    o = b.finish(smooth=None)
    # collision: one box per body panel (lets players walk under the ramp but not into the lattice), one per arm
    k = 0
    zs = [z for z in LEVELS if z >= H_BREAK] + [PEAK]
    for z0, z1 in zip(zs, zs[1:]):
        a, e = ap(xu, (0, 0, z0)), ap(xu, (0, 0, z1))
        w = hw(z0) + hw(z1)
        ucx("SM_Pylon_Upper", k, tuple((a + e) / 2), ((e - a).length, w, w), rot=rot_from(e - a, xu[0] @ Vector((1, 0, 0))))
        k += 1
    for z, L in ARMS:
        for sy in (1, -1):
            h = hw(z)
            a, e = ap(xu, (0, sy * h, z + 100)), ap(xu, (0, sy * L, z + 100))
            ucx("SM_Pylon_Upper", k, tuple((a + e) / 2), ((e - a).length, 2 * h * 0.7, 160),
                rot=rot_from(e - a, xu[0] @ Vector((0, 0, 1))))
            k += 1
    return o, ends


def build_cables(rnd, ends, earth, xu):
    b = Builder("SM_Pylon_Cables", ["M_Cable", "M_Galv"])
    fwd = Vector((1, 0, 0))
    for i, E in enumerate(ends):
        sy = 1 if E.y > 0 else -1
        spread = 0.12 + 0.12 * (i // 2)
        pts = line_path(rnd, E, (1, sy * spread))
        b.tube([tuple(p) for p in pts], [1.4] * len(pts), "M_Cable", seg=6, close_end=True)
        if i % 2 == 0 or rnd.random() < 0.5:      # snapped tail on the other side of the clamp
            tail = line_path(rnd, E, (-1, sy * rnd.uniform(0.2, 0.9)), back=True)
            b.tube([tuple(p) for p in tail], [1.4] * len(tail), "M_Cable", seg=6, close_end=True)
        b.cyl(tuple(E + Vector((8, 0, 0))), 2.4, 18, "X", "M_Galv", seg=6, jitter=0)     # armour rods at the clamp
    for e in earth:
        E = e + Vector((0, 0, -8))
        pts = line_path(rnd, E, (1, (0.35 if e.y > 0 else -0.35)))
        b.tube([tuple(p) for p in pts], [0.9] * len(pts), "M_Cable", seg=5, close_end=True)
    return b.finish(recalc_normals=False, smooth=60)


def build_debris(rnd):
    """Loose steel from the fold: bent angles, a torn gusset, broken insulator discs, a spill of bolts"""
    b = Builder("SM_Pylon_Debris", ["M_Galv", "M_Rust", "M_Porcelain"])
    for k in range(5):
        L = rnd.uniform(140, 320)
        a = Vector((rnd.uniform(-140, 140), rnd.uniform(-90, 90), 0))
        d = Vector((math.cos(rnd.uniform(0, 6.28)), math.sin(rnd.uniform(0, 6.28)), 0))
        kink = a + d * L * rnd.uniform(0.4, 0.7) + Vector((0, 0, rnd.uniform(8, 30)))
        d2 = (d + Vector((rnd.uniform(-0.6, 0.6), rnd.uniform(-0.6, 0.6), -0.1))).normalized()
        end = kink + d2 * L * 0.5
        end.z = max(end.z, 4)
        mat = "M_Rust" if k % 2 else "M_Galv"
        w = rnd.choice((7, 9, 12))
        for p, q in ((a + Vector((0, 0, w / 2)), kink), (kink, end)):
            Member("angle", p, q, w, 0.8, mat, (0, 0, 1), p + Vector((0, 0, 50))).emit(b)
    b.box((60, -40, 0.8), (44, 30, 1.6), "M_Galv", rot=(4, 30, 3))
    for k in range(6):      # broken porcelain discs: half shells lying about
        c = (rnd.uniform(-160, 160), rnd.uniform(-110, 110), 4)
        prof = [(0, 7), (3.2, 7), (3.6, 4.5), (6, 2.5), (12.5, 0.2), (12.3, -1.3), (9, -1.6), (7.5, -3.8), (0, -3.8)]
        b.lathe(prof, "M_Porcelain", c=c, seg=10, arc=(0, rnd.uniform(150, 260)), rot=(rnd.uniform(60, 110), rnd.uniform(0, 360), 0))
    for k in range(14):
        b.cyl((rnd.uniform(-80, 80), rnd.uniform(-60, 60), 1.0), 1.0, rnd.uniform(6, 10), "X", "M_Rust", seg=6,
              rot=(0, rnd.uniform(0, 360), 0), jitter=0)
    o = b.finish(smooth=None)
    ucx("SM_Pylon_Debris", 0, (0, 0, 15), (320, 220, 30))
    return o


def build_drum(rnd):
    """Wooden cable drum lying flat: plank flanges with steel hub plates, part-wound with conductor"""
    b = Builder("SM_Prop_CableDrum", ["M_Wood", "M_Iron", "M_Cable"])
    R, FL, CORE = 92, 7, 38
    CW = DRUM_H - 2 * FL
    for z0 in (0, DRUM_H - FL):
        b.lathe([(0, 0), (R, 0), (R, FL), (0, FL)], "M_Wood", c=(0, 0, z0), seg=24)
        b.cyl((0, 0, z0 + (FL if z0 else 0)), 20, 0.6, "Z", "M_Iron", seg=12, jitter=0)       # hub plate (flush)
        for k in range(6):      # plank seams and cleats on the outside faces
            a = math.pi * k / 6
            zz = z0 + (FL + 0.3 if z0 else -0.3)
            b.box((0, 0, zz), (2 * R * 0.97, 1.2, 0.6), "M_Iron" if k == 0 else "M_Wood", rot=(0, math.degrees(a), 0))
    b.cyl((0, 0, FL + CW / 2), CORE, CW, "Z", "M_Wood", seg=18, jitter=0)
    layers = 6
    r = CORE + 2 + (layers - 1) * 3.2
    b.cyl((0, 0, FL + CW / 2), r - 1.5, CW - 0.5, "Z", "M_Cable", seg=18, jitter=0)    # full inner layers
    turns = int(CW / 3.2)
    for j in range(int(turns * 0.55)):      # outer layer, partly unwound: one ring per turn
        b.lathe([(r - 1.5, -1.5), (r + 1.5, -1.5), (r + 1.5, 1.5), (r - 1.5, 1.5)], "M_Cable", c=(0, 0, FL + 1.6 + j * 3.2), seg=18,
                closed=True)
    tail = [(r * 0.7, -r * 0.7, FL + 50), (R + 10, -R * 0.4, 30), (R + 60, -R * 0.2, 2), (R + 140, 10, 2), (R + 190, 70, 2)]
    b.tube(tail, [1.4] * len(tail), "M_Cable", seg=6)
    o = b.finish(smooth=40)
    for i, yaw in enumerate((0, 45)):
        ucx("SM_Prop_CableDrum", i, (0, 0, DRUM_H / 2), (2 * R * 0.93, 2 * R * 0.93, DRUM_H), rot=(0, yaw, 0))
    return o


def ensure_mats():
    for n, (c, r) in COLORS.items():
        ensure_material(n, c, r)


def build_all():
    for o in [o for o in bpy.data.objects if o.name.startswith(tuple(NAMES)) or o.name.startswith(tuple("UCX_" + n for n in NAMES))]:
        bpy.data.objects.remove(o, do_unlink=True)
    ensure_mats()
    rnd = random.Random(1547)
    random.seed(1547)
    stub, upper, tips, earth, lean, xu, deg = split_tower(rnd)
    base = build_base(rnd, stub, lean)
    up, ends = build_upper(rnd, upper, tips, earth, xu)
    cables = build_cables(rnd, ends, earth, xu)
    debris = build_debris(rnd)
    drum = build_drum(rnd)
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_set(True)
            o.hide_render = True
    print("fold angle %.1f deg" % deg)
    return [base, up, cables, debris, drum]


LAYOUT = {   # module placement (UE cm, yaw deg) used by preview_layout and the UE level
    "SM_Pylon_Base": (PLACE[0], PLACE[1]),
    "SM_Pylon_Upper": (PLACE[0], PLACE[1]),
    "SM_Pylon_Cables": (PLACE[0], PLACE[1]),
    "SM_Pylon_Debris": ((-420, -980, 0), 20),
    "SM_Prop_CableDrum": ((-1480, 260, 0), 0),
}


def preview_layout():
    """Puts the meshes where the module level places them, on a 40 m ground plate with the slot outline.
    The plate and outline live in the Pylon_Preview collection and are never exported."""
    for n, (loc, yaw) in LAYOUT.items():
        o = bpy.data.objects[n]
        o.location = (loc[0] / 100, -loc[1] / 100, loc[2] / 100)
        o.rotation_euler = (0, 0, math.radians(-yaw))
    col = bpy.data.collections.get("Pylon_Preview")
    if not col:
        col = bpy.data.collections.new("Pylon_Preview")
        bpy.context.scene.collection.children.link(col)
    for o in list(col.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    g = ensure_material("Preview_Ground", (0.09, 0.08, 0.06), 1.0)
    e = ensure_material("Preview_SlotEdge", (0.9, 0.7, 0.1), 0.6)
    bpy.ops.mesh.primitive_plane_add(size=56, location=(0, 0, -0.01))
    p = bpy.context.active_object
    p.name = "Preview_Ground"
    p.data.materials.append(g)
    for (x, y, sx, sy) in ((0, 20, 20, 0.08), (0, -20, 20, 0.08), (20, 0, 0.08, 20), (-20, 0, 0.08, 20)):
        bpy.ops.mesh.primitive_cube_add(location=(x, y, 0.02))
        c = bpy.context.active_object
        c.scale = (sx, sy, 0.02)
        c.name = "Preview_SlotEdge"
        c.data.materials.append(e)
    for o in list(bpy.context.scene.collection.objects):
        if o.name.startswith("Preview_"):
            bpy.context.scene.collection.objects.unlink(o)
            col.objects.link(o)


def export_all():
    for n in NAMES:
        export_fbx(n, OUT)
