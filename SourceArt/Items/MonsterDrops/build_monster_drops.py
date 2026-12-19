"""Builds the six monster drop items from the concept sheet.
Each item is sculpted as a dense high-poly mesh with its colours painted into vertex attributes, then decimated to a game
mesh whose BC / ORM / N (DirectX) / E textures are baked from the high-poly. Units are cm, front is -Y, pivot at the centre.

blender -b --python build_monster_drops.py -- <item ...>     build some items (default: all)
blender -b --python build_monster_drops.py -- assemble       gather the built items into MonsterDrops.blend + preview_sheet.png

Items: LightSeekerEye LightFearEye SpiderEar ShotFearAntler FaceClingerShard KidnapperHat"""
import bpy, bmesh, math, os, sys, random
import numpy as np
from mathutils import Vector, Matrix, noise

HERE = os.path.dirname(os.path.abspath(__file__))
TEX = 1024
V = Vector


# ---------------------------------------------------------------- small maths
def sst(e0, e1, x):
    t = max(0.0, min(1.0, (x - e0) / (e1 - e0)))
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def mul(a, k):
    return tuple(x * k for x in a)


def lin(c):
    return tuple(max(0.0, x) ** 2.2 for x in c)


def nz(p, s=1.0, off=(0, 0, 0)):
    return noise.noise(V(p) * s + V(off))


def fbm(p, s=1.0, octaves=4):
    return noise.fractal(V(p) * s, 0.6, 2.0, octaves) * 0.5


def ridge(p, s=1.0, warp=0.5):
    """Meandering vein-like lines: ~0 on the lines, larger away from them"""
    q = V(p) * s
    q = q + noise.noise_vector(q * 0.7) * warp
    return abs(noise.noise(q))


def vor_edge(p):
    d = noise.voronoi(V(p))[0]
    return d[1] - d[0]


def spline(ctrl, n):
    P = [V(c) for c in ctrl]
    P = [P[0] * 2 - P[1]] + P + [P[-1] * 2 - P[-2]]
    segs = len(ctrl) - 1
    out = []
    for i in range(n):
        t = i / (n - 1) * segs
        k = min(int(t), segs - 1)
        u = t - k
        p0, p1, p2, p3 = P[k], P[k + 1], P[k + 2], P[k + 3]
        out.append(0.5 * (2 * p1 + (-p0 + p2) * u + (2 * p0 - 5 * p1 + 4 * p2 - p3) * u * u + (-p0 + 3 * p1 - 3 * p2 + p3) * u ** 3))
    return out


# ---------------------------------------------------------------- mesh helpers
def tube(bm, pts, rfn, seg=24, cap_start="flat", cap_end="flat", closed=False):
    """Rings along pts (parallel transported frame). rfn(t, angle) -> radius. Caps: None, 'flat' or 'point'. Returns the rings"""
    pts = [V(p) for p in pts]
    n_pts = len(pts)
    t0 = (pts[1] - pts[0]).normalized()
    ref = V((0, 0, 1)) if abs(t0.z) < 0.9 else V((1, 0, 0))
    nrm = t0.cross(ref).normalized()
    prev = t0
    rings = []
    for i, p in enumerate(pts):
        if closed:
            t = (pts[(i + 1) % n_pts] - pts[i - 1]).normalized()
        elif i == 0:
            t = t0
        elif i == n_pts - 1:
            t = (pts[i] - pts[i - 1]).normalized()
        else:
            t = (pts[i + 1] - pts[i - 1]).normalized()
        nrm = prev.rotation_difference(t) @ nrm
        nrm = (nrm - t * nrm.dot(t)).normalized()
        b = t.cross(nrm)
        prev = t
        tt = i / (n_pts if closed else n_pts - 1)
        ring = []
        for k in range(seg):
            a = 2 * math.pi * k / seg
            r = rfn(tt, a)
            ring.append(bm.verts.new(p + nrm * math.cos(a) * r + b * math.sin(a) * r))
        rings.append(ring)
    pairs = list(zip(rings, rings[1:])) + ([(rings[-1], rings[0])] if closed else [])
    for ra, rb in pairs:
        for k in range(seg):
            bm.faces.new((ra[k], ra[(k + 1) % seg], rb[(k + 1) % seg], rb[k]))
    if not closed:
        for ring, cap, sign, end in ((rings[0], cap_start, -1, pts[0]), (rings[-1], cap_end, 1, pts[-1])):
            if cap == "flat":
                bm.faces.new(ring if sign < 0 else list(reversed(ring)))
            elif cap == "point":
                d = (pts[-1] - pts[-2]) if sign > 0 else (pts[0] - pts[1])
                r_end = (ring[0].co - end).length
                tip = bm.verts.new(end + d.normalized() * r_end * 1.2)
                for k in range(seg):
                    bm.faces.new((ring[k], ring[(k + 1) % seg], tip))
    return rings


def link(obj):
    bpy.context.scene.collection.objects.link(obj)
    return obj


def obj_from_bm(bm, name):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    return link(bpy.data.objects.new(name, me))


def activate(obj):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


def apply_mod(obj, kind, **kw):
    activate(obj)
    m = obj.modifiers.new("M", kind)
    for k, v in kw.items():
        setattr(m, k, v)
    bpy.ops.object.modifier_apply(modifier=m.name)


def remesh(obj, voxel, smooth_iter=0, smooth=0.5):
    apply_mod(obj, "REMESH", mode="VOXEL", voxel_size=voxel, adaptivity=0.0)
    if smooth_iter:
        apply_mod(obj, "SMOOTH", factor=smooth, iterations=smooth_iter)


def join(objs, name):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.join()
    objs[0].name = name
    objs[0].data.name = name
    return objs[0]


def arrays(obj):
    me = obj.data
    me.update()
    n = len(me.vertices)
    co = np.empty(n * 3, np.float32)
    nr = np.empty(n * 3, np.float32)
    me.vertices.foreach_get("co", co)
    me.vertex_normals.foreach_get("vector", nr)
    return co.reshape(-1, 3), nr.reshape(-1, 3)


def warp(obj, fn):
    """fn(co, normal, index) -> new co"""
    co, nr = arrays(obj)
    out = np.empty_like(co)
    for i in range(len(co)):
        out[i] = fn(V(co[i]), V(nr[i]), i)
    obj.data.vertices.foreach_set("co", out.ravel())
    obj.data.update()


def displace(obj, fn):
    """fn(co, normal, index) -> offset along the normal"""
    warp(obj, lambda c, n, i: c + n * fn(c, n, i))


def paint(obj, fn):
    """fn(co, normal, index) -> (base colour sRGB, roughness, metallic, emission linear). Written to bc / rm / em attributes"""
    co, nr = arrays(obj)
    n = len(co)
    bc = np.ones((n, 4), np.float32)
    rm = np.ones((n, 4), np.float32)
    em = np.ones((n, 4), np.float32)
    for i in range(n):
        c, r, m, e = fn(V(co[i]), V(nr[i]), i)
        bc[i, :3] = lin(c)
        rm[i, :3] = (r, m, 0.0)
        em[i, :3] = e
    me = obj.data
    for name, data in (("bc", bc), ("rm", rm), ("em", em)):
        if name in me.color_attributes:
            me.color_attributes.remove(me.color_attributes[name])
        me.color_attributes.new(name, "FLOAT_COLOR", "POINT").data.foreach_set("color", data.ravel())


def icosphere(name, r, subdiv=5, loc=(0, 0, 0), scale=(1, 1, 1)):
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=subdiv, radius=r)
    for v in bm.verts:
        v.co = V((v.co.x * scale[0], v.co.y * scale[1], v.co.z * scale[2])) + V(loc)
    return obj_from_bm(bm, name)


def slab(name, outline, y0, y1):
    """Extrudes an (x, z) outline between y0 (front) and y1 (back)"""
    bm = bmesh.new()
    f = [bm.verts.new((x, y0, z)) for x, z in outline]
    b = [bm.verts.new((x, y1, z)) for x, z in outline]
    bm.faces.new(f)
    bm.faces.new(list(reversed(b)))
    n = len(outline)
    for k in range(n):
        j = (k + 1) % n
        bm.faces.new((f[k], b[k], b[j], f[j]))
    bmesh.ops.triangulate(bm, faces=bm.faces)
    return obj_from_bm(bm, name)


def jagged(outline, step, amp, seed):
    """Resamples a closed outline every `step` cm and jitters it sideways to look snapped"""
    r = random.Random(seed)
    out = []
    n = len(outline)
    for k in range(n):
        a, b = V((*outline[k], 0)), V((*outline[(k + 1) % n], 0))
        d = b - a
        side = V((-d.y, d.x, 0)).normalized()
        cnt = max(1, int(d.length / step))
        for s in range(cnt):
            p = a + d * (s / cnt) + side * r.uniform(-amp, amp) * (0 if s == 0 else 1)
            out.append((p.x, p.y))
    return out


# ---------------------------------------------------------------- shared pieces
def eye_ball(name, r, warp_fn):
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=192, v_segments=128, radius=r)
    bmesh.ops.rotate(bm, verts=bm.verts, cent=(0, 0, 0), matrix=Matrix.Rotation(math.radians(90), 3, "X"))  # poles on Y, cornea at -Y
    o = obj_from_bm(bm, name)
    warp(o, warp_fn)
    return o


def nerve(name, ctrl, r0, r1, seg=40, n=110, lump=0.08):
    pts = spline(ctrl, n)
    bm = bmesh.new()
    tube(bm, pts, lambda t, a: (r0 + (r1 - r0) * t) * (1 + 0.12 * math.sin(t * 19) * (1 - t)), seg, "flat", "flat")
    o = obj_from_bm(bm, name)
    apply_mod(o, "SUBSURF", levels=1)
    displace(o, lambda c, n_, i: lump * nz(c, 1.7) + 0.03 * nz(c, 6))
    return o, pts[-1]


def paint_meat(end, base=(0.48, 0.13, 0.10), cut=(0.72, 0.36, 0.32)):
    def fn(c, n, i):
        fib = nz((c.x * 4, c.y * 0.8, c.z * 4))
        col = mix(base, (0.24, 0.04, 0.035), sst(0.1, 0.6, fib))
        col = mix(col, (0.62, 0.25, 0.20), sst(0.35, 0.7, nz(c, 3.1, (4, 1, 2))) * 0.5)
        col = mix(col, cut, sst(0.9, 0.4, (c - end).length))
        return col, 0.28, 0.0, (0, 0, 0)
    return fn


# ---------------------------------------------------------------- items
def build_light_seeker_eye():
    R = 4.0

    def w(c, n, i):
        p = c.normalized()
        d = -p.y
        c = c + V((0, -1, 0)) * 0.45 * sst(0.72, 1.0, d)
        return c + p * 0.035 * nz(c, 1.4) * (1 - sst(0.7, 0.85, d))
    ball = eye_ball("ball", R, w)

    def pb(c, n, i):
        p = c.normalized()
        d = -p.y
        x, z = p.x, p.z
        rr = math.hypot(x, z) / 0.52
        col = mix((0.90, 0.82, 0.70), (0.60, 0.40, 0.31), sst(-0.3, 0.9, p.y))
        col = mix(col, (0.86, 0.50, 0.44), sst(0.55, 0.85, d) * 0.35)
        vein = (1 - sst(0.0, 0.035, ridge(p, 2.2, 0.8))) * sst(0.88, 0.35, d)
        cap = (1 - sst(0.0, 0.03, ridge(p, 6.5, 0.6))) * sst(0.88, 0.6, d) * sst(0.0, 0.4, nz(p, 2.0)) * 0.7
        col = mix(col, (0.62, 0.06, 0.05), max(vein, cap))
        rough, em = 0.22, (0, 0, 0)
        iris = sst(0.843, 0.856, d)
        if iris > 0:
            ang = math.atan2(z, x)
            streak = noise.noise(V((math.cos(ang) * 11, math.sin(ang) * 11, rr * 2.5)))
            ic = mix((1.0, 0.85, 0.55), (1.0, 0.24, 0.07), sst(0.08, 0.45, rr))
            ic = mix(ic, (0.42, 0.03, 0.02), sst(0.55, 1.0, rr))
            ic = mul(ic, 0.82 + 0.3 * streak)
            limbal = sst(0.82, 1.0, rr)
            ic = mix(ic, (0.10, 0.01, 0.01), limbal * 0.85)
            pupil = 1 - sst(0.75, 1.15, (x / 0.055) ** 2 + (z / 0.31) ** 2)
            ic = mix(ic, (0.02, 0.0, 0.0), pupil)
            col = mix(col, ic, iris)
            rough = 0.22 + (0.06 - 0.22) * iris
            em = mul(lin(ic), iris * (1 - pupil) * (1 - limbal * 0.6))
        return col, rough, 0.0, em
    paint(ball, pb)

    nv, end = nerve("nerve", [(0, 3.0, 0), (0, 5.0, -0.3), (0.6, 7.0, -1.4), (1.8, 8.4, -3.2), (3.2, 9.0, -5.4), (4.4, 8.8, -7.0)], 1.05, 0.4, lump=0.05)
    paint(nv, paint_meat(end))
    return join([ball, nv], "LightSeekerEye"), 3000


def build_light_fear_eye():
    R = 4.0

    def w(c, n, i):
        p = c.normalized()
        d = -p.y
        c = V((c.x, c.y * 0.94, c.z * 0.9)) + V((0, -1, 0)) * 0.25 * sst(0.75, 1.0, d)
        crease = math.exp(-((p.z - 0.6) / 0.2) ** 2) * sst(-0.3, 0.5, d) * (0.7 + 0.3 * nz(c, 0.8))
        c = c - p * 0.2 * crease
        return c + p * (0.2 * nz(c, 0.35) + 0.03 * nz(c, 2.5))
    ball = eye_ball("ball", R, w)

    def pb(c, n, i):
        p = c.normalized()
        d = -p.y
        x, z = p.x, p.z
        rr = math.hypot(x, z) / 0.52
        col = mix((0.74, 0.77, 0.78), (0.36, 0.33, 0.32), sst(-0.3, 0.9, p.y))
        col = mix(col, (0.70, 0.66, 0.50), sst(0.2, 0.6, nz(p, 2.5)) * 0.4)
        vein = (1 - sst(0.0, 0.035, ridge(p, 2.6, 0.8))) * sst(0.88, 0.4, d)
        col = mix(col, (0.38, 0.24, 0.27), vein * 0.7)
        col = mix(col, (0.30, 0.27, 0.27), sst(0.9, 0.3, abs(p.z - 0.6) * 4) * sst(-0.3, 0.5, d) * 0.5)  # crease shadow
        rough = 0.36
        iris = sst(0.843, 0.856, d)
        if iris > 0:
            cloud = sst(-0.2, 0.5, fbm(p, 9))
            ang = math.atan2(z, x)
            ic = mix((0.62, 0.70, 0.72), (0.90, 0.92, 0.90), cloud)
            ic = mul(ic, 0.9 + 0.12 * noise.noise(V((math.cos(ang) * 8, math.sin(ang) * 8, rr * 2))))
            ic = mix(ic, (0.34, 0.42, 0.45), sst(0.78, 1.0, rr))
            pupil = 1 - sst(0.08, 0.12, rr)
            ic = mix(ic, (0.04, 0.04, 0.05), pupil)
            ic = mix(ic, (0.93, 0.94, 0.92), sst(0.2, 0.7, fbm(p, 5)) * 0.45)  # cataract film over everything
            col = mix(col, ic, iris)
            rough = 0.36 + (0.2 - 0.36) * iris
        return col, rough, 0.0, (0, 0, 0)
    paint(ball, pb)

    nv, end = nerve("nerve", [(0, 2.8, 0), (-0.2, 4.6, 0.4), (-1.0, 6.0, 0.2), (-2.2, 6.6, -1.0)], 1.15, 0.6)
    paint(nv, paint_meat(end, (0.32, 0.20, 0.18), (0.55, 0.36, 0.32)))
    return join([ball, nv], "LightFearEye"), 3000


def build_spider_ear():
    outline = [(0.6, 3.2), (1.6, 4.6), (3.2, 5.2), (4.6, 4.7), (5.6, 3.4), (5.9, 1.5), (5.4, -0.6), (4.4, -2.3), (3.6, -3.8),
               (3.1, -5.0), (2.2, -5.6), (1.2, -5.2), (0.8, -4.0), (0.6, -2.6), (0.3, -0.6), (0.3, 1.6)]
    parts = [slab("plate", outline, -0.05, 0.45)]
    helix = spline([(0.7, 2.0), (1.2, 4.2), (2.8, 5.0), (4.4, 4.5), (5.4, 3.2), (5.6, 1.4), (5.1, -0.6), (4.2, -2.2), (3.5, -3.6)], 120)
    bm = bmesh.new()
    tube(bm, [(x, -0.45, z) for x, z in [(p.x, p.y) for p in helix]], lambda t, a: 0.62 - 0.25 * t, 24, "point", "point")
    parts.append(obj_from_bm(bm, "helix"))
    anti = spline([(3.6, 3.9), (4.3, 2.6), (4.3, 0.8), (3.7, -1.0), (2.9, -2.1)], 80)
    bm = bmesh.new()
    tube(bm, [(p.x, -0.4, p.y) for p in anti], lambda t, a: 0.42, 20, "point", "point")
    parts.append(obj_from_bm(bm, "antihelix"))
    crus = spline([(4.3, 2.6), (3.2, 3.2), (2.2, 3.3)], 40)
    bm = bmesh.new()
    tube(bm, [(p.x, -0.35, p.y) for p in crus], lambda t, a: 0.33, 16, "point", "point")
    parts.append(obj_from_bm(bm, "crus"))
    parts.append(icosphere("tragus", 0.65, 3, (1.0, -0.45, 0.2), (0.9, 0.7, 1.2)))
    parts.append(icosphere("antitragus", 0.5, 3, (2.7, -0.4, -2.2), (1.2, 0.8, 0.9)))
    parts.append(icosphere("lobe", 1.0, 4, (2.2, 0.15, -4.1), (1.3, 0.55, 1.2)))
    C, CS, CR = V((-0.1, 0.45, -0.3)), V((0.5, 1.0, 1.7)), 1.7
    chunk = icosphere("chunk", CR, 4, tuple(C), tuple(CS))
    displace(chunk, lambda c, n, i: 0.3 * nz(c, 1.0) + 0.12 * nz(c, 2.6, (3, 1, 7)) - 0.25 * sst(-0.4, -1.0, c.x - C.x))
    parts.append(chunk)
    ear = join(parts, "SpiderEar")
    remesh(ear, 0.07, 4, 0.5)

    def flesh_of(c):
        q = V(((c.x - C.x) / CS.x, (c.y - C.y) / CS.y, (c.z - C.z) / CS.z)).length / CR
        return (1 - sst(0.9, 1.15, q + 0.12 * nz(c, 1.5))) * sst(0.8, -0.2, c.x)
    displace(ear, lambda c, n, i: (0.012 * nz(c, 9) + 0.01 * nz((c.x * 2, c.y * 2, c.z * 14))) * (1 - flesh_of(c)) + 0.04 * nz(c, 5) * flesh_of(c))

    def pe(c, n, i):
        fl = flesh_of(c)
        skin = mix((0.36, 0.25, 0.21), (0.27, 0.18, 0.15), sst(-0.4, 0.6, nz(c, 0.9)))
        skin = mix(skin, (0.40, 0.20, 0.18), sst(0.2, 0.7, nz(c, 1.6, (2, 5, 1))) * 0.5)
        skin = mix(skin, (0.24, 0.16, 0.14), sst(0.2, 0.6, c.y))
        skin = mix(skin, (0.07, 0.04, 0.03), sst(1.0, 0.3, (c - V((1.7, -0.05, -0.3))).length))
        fib = nz((c.x * 2, c.y * 2, c.z * 7))
        meat = mix((0.50, 0.08, 0.08), (0.22, 0.03, 0.03), sst(0.0, 0.5, fib))
        meat = mix(meat, (0.78, 0.40, 0.36), sst(0.45, 0.75, nz(c, 3.3, (1, 9, 2))))
        meat = mix(meat, (0.14, 0.02, 0.02), sst(0.3, 0.7, nz(c, 1.1, (7, 7, 7))) * 0.6)
        seam = sst(0.0, 0.5, fl) * (1 - sst(0.5, 1.0, fl))
        col = mix(skin, meat, fl)
        col = mix(col, (0.30, 0.04, 0.04), seam * 0.8)
        return col, 0.55 + (0.18 - 0.55) * fl, 0.0, (0, 0, 0)
    paint(ear, pe)
    return ear, 4000


def build_shot_fear_antler():
    beam_ctrl = [(0, 0, 0), (1.0, 0.5, 8), (3.5, 1.5, 18), (8, 2.5, 28), (14, 2.0, 37), (20, 0.5, 44), (25, -1.5, 50)]
    beam = spline(beam_ctrl, 220)
    parts = []
    bm = bmesh.new()
    R0 = 2.6

    def beam_r(t):
        return R0 * (1 - 0.72 * t) * (1 + 0.06 * math.sin(t * 40))
    tube(bm, beam, lambda t, a: beam_r(t) * (1 + 0.05 * math.sin(a * 5 + t * 30)), 40, "flat", "point")
    parts.append(obj_from_bm(bm, "beam"))
    tips = [beam[-1] + (beam[-1] - beam[-2]).normalized() * 0.6]
    for t, d, L, rs in ((0.10, (-1.0, -0.35, 0.35), 16, 0.75), (0.35, (-0.8, -0.3, 0.9), 16, 0.7), (0.58, (-0.35, -0.25, 1.0), 14, 0.65), (0.8, (0.25, -0.3, 1.0), 11, 0.6)):
        i0 = int(t * (len(beam) - 1))
        base = beam[i0]
        dv = V(d).normalized()
        up = (beam[i0 + 1] - beam[i0 - 1]).normalized()
        mid = base + dv * L * 0.5 + up * L * 0.15
        end = base + dv * L + up * L * 0.45
        pts = spline([base - dv * 0.5, mid, end], 80)
        r0 = beam_r(t) * rs
        bm = bmesh.new()
        tube(bm, pts, lambda tt, a, r0=r0: r0 * (1 - 0.82 * tt), 28, "flat", "point")
        parts.append(obj_from_bm(bm, "tine"))
        tips.append(end + (pts[-1] - pts[-2]).normalized() * r0 * 0.2)
    burr_pts = [V((math.cos(a) * 3.0, math.sin(a) * 3.0, 0.6)) for a in (2 * math.pi * k / 72 for k in range(72))]
    bm = bmesh.new()
    tube(bm, burr_pts, lambda t, a: 1.0, 16, closed=True)
    burr = obj_from_bm(bm, "burr")
    displace(burr, lambda c, n, i: 0.35 * nz(c, 1.3) + 0.15 * nz(c, 3.7))
    parts.append(burr)
    skull = icosphere("skull", 3.6, 4, (0.3, 0.2, -2.0), (1.35, 1.1, 0.75))
    displace(skull, lambda c, n, i: 0.7 * nz(c, 0.6) + 0.3 * nz(c, 1.9, (2, 2, 2)) - 0.6 * sst(-0.5, -2.6, c.z - 0.0) * sst(0.0, 0.7, nz(c, 0.9, (5, 1, 3))))
    parts.append(skull)
    ant = join(parts, "ShotFearAntler")
    remesh(ant, 0.13, 3, 0.5)
    displace(ant, lambda c, n, i: 0.05 * nz((c.x * 1.2, c.y * 1.2, c.z * 0.18)) + 0.025 * nz(c, 3.5) + 0.06 * sst(0.3, 0.7, nz(c, 0.5)) * (1 - sst(5, 8, c.length)))

    def pa(c, n, i):
        L = c.length
        tip = max(sst(5.5, 0.0, (c - p).length) for p in tips)
        col = mix((0.30, 0.22, 0.15), (0.60, 0.50, 0.37), sst(3, 26, L))
        col = mix(col, (0.86, 0.80, 0.66), tip ** 1.5)
        col = mul(col, 0.82 + 0.3 * fbm((c.x * 0.8, c.y * 0.8, c.z * 0.12), 1.0))
        col = mix(col, mul(col, 0.6), sst(0.25, 0.55, abs(nz((c.x * 1.5, c.y * 1.5, c.z * 0.2), 1.0, (3, 3, 3)))))
        rough = 0.62
        if c.z < 0.4:  # skull bone
            bone = mix((0.72, 0.66, 0.55), (0.45, 0.38, 0.30), sst(0.0, 0.6, nz(c, 2.2)))
            bone = mix(bone, (0.18, 0.12, 0.09), 1 - sst(0.0, 0.08, vor_edge(c * 1.4)))
            col = mix(col, bone, sst(0.4, -0.6, c.z))
        blood = sst(8.5, 3.0, L) * sst(-0.25, 0.25, nz(c, 0.45) + 0.3)
        blood = max(blood, sst(0.55, 0.72, nz((c.x * 0.9, c.y * 0.9, c.z * 0.06))) * sst(22, 5, L))
        clot = sst(0.1, 0.6, nz(c, 1.8, (4, 4, 1)))
        col = mix(col, mix((0.36, 0.04, 0.03), (0.13, 0.01, 0.01), clot), blood)
        rough = rough + (0.22 - rough) * blood
        em = mul((0.20, 1.0, 0.32), tip ** 2 * 0.9)
        return col, rough, 0.0, em
    paint(ant, pa)
    return ant, 6000


def build_face_clinger_shard():
    s = 0.85
    base = [(-7.2, 5.5), (-4.5, 7.2), (-1.0, 6.4), (0.8, 7.0), (2.6, 4.2), (1.6, 2.0), (4.2, 0.5), (3.2, -2.8), (5.2, -4.6),
            (2.0, -7.2), (-1.2, -5.6), (-3.0, -8.0), (-5.6, -5.0), (-7.8, -2.0), (-6.6, 1.2)]
    outline = jagged([(x * s, z * s) for x, z in base], 0.35, 0.12, 7)
    T = 0.55
    shard = slab("shell", outline, 0.0, T)
    remesh(shard, 0.05, 1, 0.3)
    EYE_L, EYE_R = V((-3.5 * s, 2.6 * s, 0)), V((3.5 * s, 2.6 * s, 0))

    def eye_d(x, z, e):
        u = (x - e.x) / (2.1 * s)
        if abs(u) > 1.0:
            return 9.0
        return abs(z - (e.y + 1.0 * s * (1 - u * u))) / math.sqrt(1 + (2.0 * u / (2.1 * s)) ** 2)

    def mouth(x, z):
        u = x / (4.6 * s)
        if abs(u) > 1.0:
            return 9.0, 0.0
        top = -3.4 * s - 0.7 * s * (1 - u * u)
        bot = -3.4 * s - 2.3 * s * (1 - u * u)
        line = min(abs(z - top), abs(z - bot))
        inside = 1.0 if bot < z < top else 0.0
        return line, inside

    def side(c, n):
        if c.y < 0.08 and n.y < -0.5:
            return "front"
        if c.y > T - 0.08 and n.y > 0.5:
            return "back"
        return "edge"

    sides = {}

    def classify(c, n, i):
        sides[i] = side(c, n)
        return c
    warp(shard, classify)  # before engraving moves the front verts back

    def engrave(c, n, i):
        sd = sides[i]
        if sd == "front":
            ed = min(eye_d(c.x, c.z, EYE_L), eye_d(c.x, c.z, EYE_R))
            ml, mi = mouth(c.x, c.z)
            return -0.12 * (1 - sst(0.16, 0.26, ed)) - 0.12 * max(mi, 1 - sst(0.1, 0.18, ml))
        if sd == "back":
            return 0.28 * sst(-0.3, 0.6, nz(c, 0.6)) + 0.06 * nz(c, 2.6)
        return 0.03 * nz(c, 4)
    displace(shard, engrave)

    def pm(c, n, i):
        sd = sides[i]
        if sd == "front":
            col = mix((0.94, 0.91, 0.85), (0.80, 0.76, 0.68), sst(0.1, 0.7, fbm(c, 0.4)))
            col = mix(col, (0.86, 0.58, 0.56), sst(1.8, 0.4, (V((c.x, c.z, 0)) - V((-4.8 * s, -1.0 * s, 0))).length) * 0.35)
            crack = 1 - sst(0.0, 0.018, vor_edge(V((c.x, c.z, 0.0)) * 0.22 + noise.noise_vector(V((c.x, c.z, 1.0)) * 0.6) * 0.3))
            crack *= sst(0.0, 0.3, nz(V((c.x, c.z, 0.0)), 0.25, (1, 2, 3)))
            col = mix(col, (0.28, 0.24, 0.21), crack * 0.9)
            ed = min(eye_d(c.x, c.z, EYE_L), eye_d(c.x, c.z, EYE_R))
            ml, mi = mouth(c.x, c.z)
            col = mix(col, (0.45, 0.06, 0.08), mi)
            col = mix(col, (0.05, 0.04, 0.04), max(1 - sst(0.17, 0.24, ed), 1 - sst(0.11, 0.17, ml)))
            return col, 0.12 + 0.5 * crack, 0.0, (0, 0, 0)
        if sd == "back":
            col = mix((0.55, 0.12, 0.13), (0.30, 0.04, 0.05), sst(-0.1, 0.5, nz(c, 1.2)))
            col = mix(col, (0.20, 0.03, 0.04), (1 - sst(0.0, 0.05, vor_edge(c * 0.9))) * 0.8)
            col = mix(col, (0.80, 0.45, 0.42), sst(0.45, 0.75, nz(c, 2.5, (2, 3, 4))) * 0.6)
            return col, 0.24, 0.0, (0, 0, 0)
        col = mix((0.82, 0.78, 0.71), (0.66, 0.62, 0.55), sst(-0.3, 0.6, nz(c, 3)))
        return col, 0.85, 0.0, (0, 0, 0)
    paint(shard, pm)

    def f(x, z):
        return 0.045 * x * x + 0.012 * z * z
    warp(shard, lambda c, n, i: V((c.x, c.y + f(c.x, c.z), c.z)))
    legs = []
    for k, (bx, bz, dx, dz) in enumerate(((2.6, -2.2, 1.0, -0.4), (-5.4, -3.6, -1.0, -0.5), (-4.8, 4.6, -0.7, 0.8))):
        bx, bz = bx * s, bz * s
        root = V((bx, f(bx, bz) + T, bz))
        d = V((dx, 0, dz)).normalized()
        pts = spline([root - V((0, 0.25, 0)),root + V((0, 0.9, 0)) + d * 1.2, root + V((0, 1.6, 0)) + d * 3.2, root + V((0, 1.0, 0)) + d * 5.0 + V((0, 0, -0.8))], 90)
        bm = bmesh.new()
        tube(bm, pts, lambda t, a: 0.24 * (1 - 0.6 * t) * (0.78 + 0.22 * min(1.0, abs(math.sin(t * math.pi * 3)) * 3)), 14, "flat", "point")
        leg = obj_from_bm(bm, "leg%d" % k)
        apply_mod(leg, "SUBSURF", levels=1)
        rt = V(root)

        def pl(c, n, i, rt=rt):
            col = mix((0.13, 0.09, 0.07), (0.30, 0.22, 0.15), sst(0.2, 0.7, nz(c, 4)))
            col = mix(col, (0.50, 0.10, 0.10), sst(1.2, 0.4, (c - rt).length))
            return col, 0.35, 0.0, (0, 0, 0)
        paint(leg, pl)
        legs.append(leg)
    return join([shard] + legs, "FaceClingerShard"), 3500


def build_kidnapper_hat():
    spine = spline([(0, 0, 0), (0, 0, 8), (1, 0, 15), (5, 0, 21), (11, 0, 23.5), (17, 0, 21), (21, 0, 14.5)], 200)
    TH = 0.6

    def R(t):
        return 10.0 * (1 - t) ** 0.85 + 1.0 * t

    def hat_r(t, a, inset=0.0):
        fold = 0.05 * math.sin(a * 7 + t * 4) * sst(0.05, 0.3, t)
        crease = 0.10 * math.sin(a * 13 + 1.3) * math.exp(-((t - 0.52) / 0.07) ** 2)
        ell = 1 - 0.15 * math.sin(a) ** 2
        r = R(t) * ell * (1 + fold + crease + 0.04 * noise.noise(V((math.cos(a) * 2, math.sin(a) * 2, t * 6))))
        return max(r - inset, 0.05)
    bm = bmesh.new()
    SEG = 160
    outer = tube(bm, spine, hat_r, SEG, None, "point")
    n_out = len(bm.verts)
    inner_pts = spine[:70]
    inner = tube(bm, inner_pts, lambda t, a: hat_r(t * 69 / 199, a, TH), SEG, None, "point")
    for k in range(SEG):
        j = (k + 1) % SEG
        bm.faces.new((outer[0][k], inner[0][k], inner[0][j], outer[0][j]))
    cone = obj_from_bm(bm, "cone")
    displace(cone, lambda c, n, i: 0.05 * nz(c, 0.8) + 0.015 * nz(c, 5))

    def pc(c, n, i):
        if i >= n_out:
            return mix((0.22, 0.05, 0.05), (0.12, 0.03, 0.03), sst(0, 6, c.z)), 0.9, 0.0, (0, 0, 0)
        col = mix((0.46, 0.07, 0.07), (0.56, 0.22, 0.18), sst(0.1, 0.6, fbm(c, 0.12)))
        col = mix(col, (0.26, 0.08, 0.06), sst(6, 0, c.z) * 0.6)
        col = mix(col, (0.20, 0.03, 0.03), sst(0.35, 0.6, nz(c, 0.3, (9, 1, 1))) * 0.7)
        col = mul(col, 0.9 + 0.2 * nz(c, 3))
        return col, 0.88, 0.0, (0, 0, 0)
    paint(cone, pc)
    brim_pts = [V((math.cos(a) * 10.3, math.sin(a) * 10.3 * 0.85, 1.4)) for a in (2 * math.pi * k / 180 for k in range(180))]
    bm = bmesh.new()
    tube(bm, brim_pts, lambda t, a: 2.4 * (1 + 0.08 * math.sin(a * 3 + t * 40)), 48, closed=True)
    brim = obj_from_bm(bm, "brim")
    apply_mod(brim, "SUBSURF", levels=1)
    displace(brim, lambda c, n, i: 0.35 * sst(-0.1, 0.6, nz(c, 1.6)) + 0.12 * nz(c, 5) + 0.05 * nz(c, 12))

    def pf(c, n, i):
        col = mix((0.82, 0.76, 0.62), (0.58, 0.53, 0.44), sst(-0.2, 0.6, nz(c, 0.7)))
        col = mul(col, 0.85 + 0.25 * nz(c, 6))
        blood = sst(0.3, 0.5, nz(c, 0.35, (3, 7, 1)))
        col = mix(col, mix((0.32, 0.03, 0.03), (0.14, 0.01, 0.01), sst(0, 0.6, nz(c, 2))), blood)
        return col, 0.92 + (0.4 - 0.92) * blood, 0.0, (0, 0, 0)
    paint(brim, pf)
    tip = spine[-1] + (spine[-1] - spine[-2]).normalized() * 1.2
    bell_c = tip + V((0, 0, -2.0))
    bell = icosphere("bell", 1.7, 5, tuple(bell_c))
    displace(bell, lambda c, n, i: -0.25 * (1 - sst(0.05, 0.16, abs(c.z - bell_c.z + 0.2))) * sst(0.0, -0.5, (c - bell_c).x) - 0.2 * (1 - sst(0.0, 0.35, abs(c.x - bell_c.x))) * sst(-0.3, -0.9, c.z - bell_c.z) + 0.03 * nz(c, 4))
    loop_pts = [bell_c + V((0, math.cos(a) * 0.6, 1.6 + 0.6 + math.sin(a) * 0.6)) for a in (2 * math.pi * k / 40 for k in range(40))]
    bm = bmesh.new()
    tube(bm, loop_pts, lambda t, a: 0.2, 12, closed=True)
    loop = obj_from_bm(bm, "loop")

    def pbell(c, n, i):
        rust = sst(0.0, 0.5, nz(c, 1.5) + 0.2 * nz(c, 6))
        slot = 1 - sst(0.0, 0.25, abs(c.x - bell_c.x)) if c.z < bell_c.z - 0.3 else 0.0
        slot = max(slot, (1 - sst(0.05, 0.2, abs(c.z - bell_c.z + 0.2))) * sst(0.0, -0.5, (c - bell_c).x))
        col = mix((0.62, 0.46, 0.20), (0.34, 0.16, 0.07), rust)
        col = mix(col, (0.03, 0.02, 0.01), slot)
        return col, 0.35 + 0.5 * rust, 1.0 - 0.8 * rust, (0, 0, 0)
    paint(bell, pbell)
    paint(loop, pbell)
    return join([cone, brim, bell, loop], "KidnapperHat"), 6000


# front (-Y) turned to face up (+Z); the antler's flat side (XZ) laid on the floor
LIE = {
    "SpiderEar": Matrix.Rotation(math.radians(-90), 4, "X"),
    "FaceClingerShard": Matrix.Rotation(math.radians(-90), 4, "X"),
    "ShotFearAntler": Matrix.Rotation(math.radians(-90), 4, "X"),
}

ITEMS = {
    "LightSeekerEye": build_light_seeker_eye,
    "LightFearEye": build_light_fear_eye,
    "SpiderEar": build_spider_ear,
    "ShotFearAntler": build_shot_fear_antler,
    "FaceClingerShard": build_face_clinger_shard,
    "KidnapperHat": build_kidnapper_hat,
}


# ---------------------------------------------------------------- bake / export / preview
def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.unit_settings.scale_length = 0.01
    return sc


def image(name, non_color):
    img = bpy.data.images.new(name, TEX, TEX, alpha=False)
    img.colorspace_settings.name = "Non-Color" if non_color else "sRGB"
    return img


def pixels(img):
    px = np.empty(TEX * TEX * 4, np.float32)
    img.pixels.foreach_get(px)
    return px.reshape(TEX, TEX, 4)


def save(arr, path, non_color):
    img = image(os.path.basename(path), non_color)
    img.pixels.foreach_set(np.ascontiguousarray(arr, np.float32).ravel())
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()


def center(obj):
    co, _ = arrays(obj)
    mid = (co.min(0) + co.max(0)) / 2
    obj.data.transform(Matrix.Translation(-V(mid)))
    obj.data.update()
    return float((co.max(0) - co.min(0)).max())


def build(name):
    sc = reset()
    out = os.path.join(HERE, name)
    os.makedirs(out, exist_ok=True)
    high, tris = ITEMS[name]()
    size = center(high)
    for p in high.data.polygons:
        p.use_smooth = True
    low = high.copy()
    low.data = high.data.copy()
    low.name = low.data.name = "SM_Drop_" + name
    link(low)
    n_tris = sum(len(p.vertices) - 2 for p in high.data.polygons)
    apply_mod(low, "DECIMATE", ratio=min(1.0, tris / n_tris), use_collapse_triangulate=True)
    for a in list(low.data.color_attributes):
        low.data.color_attributes.remove(a)
    activate(low)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.004)
    bpy.ops.uv.pack_islands(rotate=True, margin=0.004)
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.shade_auto_smooth(angle=math.radians(50))

    # high: emission from a vertex attribute; low: just the bake target
    hm = bpy.data.materials.new("BakeHigh")
    hm.use_nodes = True
    nt = hm.node_tree
    nt.nodes.clear()
    o = nt.nodes.new("ShaderNodeOutputMaterial")
    es = nt.nodes.new("ShaderNodeEmission")
    at = nt.nodes.new("ShaderNodeAttribute")
    nt.links.new(at.outputs["Color"], es.inputs["Color"])
    nt.links.new(es.outputs[0], o.inputs[0])
    high.data.materials.clear()
    high.data.materials.append(hm)
    lm = bpy.data.materials.new("BakeLow")
    lm.use_nodes = True
    tn = lm.node_tree.nodes.new("ShaderNodeTexImage")
    lm.node_tree.nodes.active = tn
    low.data.materials.clear()
    low.data.materials.append(lm)

    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    bk = sc.render.bake
    bk.use_selected_to_active = True
    bk.cage_extrusion = size * 0.012
    bk.max_ray_distance = size * 0.04
    bk.margin = 8
    bpy.ops.object.select_all(action="DESELECT")
    high.select_set(True)
    low.select_set(True)
    bpy.context.view_layer.objects.active = low

    def bake(kind, non_color, attr=None, samples=8):
        img = image(kind, non_color)
        tn.image = img
        if attr:
            at.attribute_name = attr
        sc.cycles.samples = samples
        bpy.ops.object.bake(type="EMIT" if attr else kind, normal_space="TANGENT")
        return pixels(img)
    bc = bake("EMIT", False, "bc")
    rm = bake("EMIT", True, "rm")
    em = bake("EMIT", False, "em")
    nm = bake("NORMAL", True, samples=4)
    ao = bake("AO", True, samples=48)
    base = os.path.join(out, "T_%s_" % name)
    save(bc, base + "BC.png", False)
    orm = np.dstack([ao[..., 0], rm[..., 0], rm[..., 1], np.ones((TEX, TEX), np.float32)])
    save(orm, base + "ORM.png", True)
    nd = nm.copy()
    nd[..., 1] = 1 - nd[..., 1]  # DirectX for Unreal
    save(nd, base + "N.png", True)
    has_em = em[..., :3].max() > 0.02
    if has_em:
        save(em, base + "E.png", False)

    bpy.data.objects.remove(high)
    activate(low)
    lm.name = "M_Drop_" + name
    # items have no physics and keep this orientation on the floor, so flat ones are exported lying face up (like the keycard).
    # Previews and icons below are taken from the upright mesh
    lie = LIE.get(name, Matrix.Identity(4))
    low.data.transform(lie)
    bpy.ops.export_scene.fbx(filepath=os.path.join(out, "SM_Drop_%s.fbx" % name), use_selection=True, object_types={"MESH"}, axis_forward="-Y", axis_up="Z",
                             apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE", bake_anim=False, mesh_smooth_type="FACE", use_tspace=True)
    low.data.transform(lie.inverted())
    low_tris = sum(len(p.vertices) - 2 for p in low.data.polygons)
    low.data.materials.clear()
    low.data.materials.append(preview_material(name, out, has_em))
    previews(sc, low, size, out, name)
    print("DROP %s high %d tris -> low %d tris, size %.1f cm, emissive %s" % (name, n_tris, low_tris, size, has_em))


def preview_material(name, folder, has_em):
    mat = bpy.data.materials.new("M_Drop_" + name)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")

    def tex(suffix, non_color):
        t = nt.nodes.new("ShaderNodeTexImage")
        t.image = bpy.data.images.load(os.path.join(folder, "T_%s_%s.png" % (name, suffix)), check_existing=True)
        if non_color:
            t.image.colorspace_settings.name = "Non-Color"
        return t
    nt.links.new(tex("BC", False).outputs["Color"], bsdf.inputs["Base Color"])
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(tex("ORM", True).outputs["Color"], sep.inputs[0])
    nt.links.new(sep.outputs[1], bsdf.inputs["Roughness"])
    nt.links.new(sep.outputs[2], bsdf.inputs["Metallic"])
    sn = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(tex("N", True).outputs["Color"], sn.inputs[0])
    inv = nt.nodes.new("ShaderNodeMath")
    inv.operation = "SUBTRACT"
    inv.inputs[0].default_value = 1.0
    nt.links.new(sn.outputs[1], inv.inputs[1])
    cn = nt.nodes.new("ShaderNodeCombineColor")
    nt.links.new(sn.outputs[0], cn.inputs[0])
    nt.links.new(inv.outputs[0], cn.inputs[1])
    nt.links.new(sn.outputs[2], cn.inputs[2])
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(cn.outputs[0], nm.inputs["Color"])
    nt.links.new(nm.outputs[0], bsdf.inputs["Normal"])
    if has_em:
        nt.links.new(tex("E", False).outputs["Color"], bsdf.inputs["Emission Color"])
        bsdf.inputs["Emission Strength"].default_value = 3.0
    return mat


def eevee(sc):
    ids = [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties["engine"].enum_items]
    sc.render.engine = "BLENDER_EEVEE_NEXT" if "BLENDER_EEVEE_NEXT" in ids else "BLENDER_EEVEE"


def previews(sc, obj, size, folder, name):
    eevee(sc)
    w = bpy.data.worlds.new("W")
    sc.world = w
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.05, 0.06, 1)
    k = size / 7.0
    for loc, e in (((20, -25, 25), 40000), ((-25, -10, 10), 12000), ((0, 25, 15), 15000)):
        ld = bpy.data.lights.new("L", "POINT")
        ld.energy = e * k * k
        lo = bpy.data.objects.new("L", ld)
        lo.location = V(loc) * k
        sc.collection.objects.link(lo)

    def shot(az, el, path, ortho=None, res=900, transparent=False):
        sc.render.resolution_x = sc.render.resolution_y = res
        sc.render.film_transparent = transparent
        sc.render.image_settings.color_mode = "RGBA" if transparent else "RGB"
        cd = bpy.data.cameras.new("C")
        co = bpy.data.objects.new("C", cd)
        sc.collection.objects.link(co)
        sc.camera = co
        cd.clip_start = size * 0.05
        cd.clip_end = size * 50
        if ortho:
            cd.type = "ORTHO"
            cd.ortho_scale = ortho
        else:
            cd.lens = 85
        a, e = math.radians(az), math.radians(el)
        dist = size * 3.3
        co.location = (dist * math.cos(e) * math.sin(a), -dist * math.cos(e) * math.cos(a), dist * math.sin(e))
        tr = co.constraints.new("TRACK_TO")
        tr.target = obj
        tr.track_axis = "TRACK_NEGATIVE_Z"
        tr.up_axis = "UP_Y"
        sc.render.filepath = os.path.join(folder, path)
        bpy.ops.render.render(write_still=True)
    shot(-30, 25, "preview_0.png")
    shot(140, 15, "preview_1.png")
    shot(-30, 30, "T_Icon_%s.png" % name.lower(), ortho=size * 1.25, res=1024, transparent=True)


def assemble():
    sc = reset()
    x = 0.0
    for name in ITEMS:
        folder = os.path.join(HERE, name)
        before = set(bpy.data.objects)
        bpy.ops.import_scene.fbx(filepath=os.path.join(folder, "SM_Drop_%s.fbx" % name))
        obj = next(o for o in bpy.data.objects if o not in before)
        co, _ = arrays(obj)
        size = float((co.max(0) - co.min(0)).max())
        obj.location = (x + size / 2, 0, (co.max(0) - co.min(0))[2] / 2)
        x += size + 8
        obj.data.materials.clear()
        obj.data.materials.append(preview_material(name, folder, os.path.exists(os.path.join(folder, "T_%s_E.png" % name))))
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "MonsterDrops.blend"), relative_remap=True)
    # contact sheet of the six icons: 3 x 2
    cell = 512
    sheet = np.zeros((cell * 2, cell * 3, 4), np.float32)
    sheet[..., :3] = 0.06
    sheet[..., 3] = 1
    for k, name in enumerate(ITEMS):
        img = bpy.data.images.load(os.path.join(HERE, name, "T_Icon_%s.png" % name.lower()))
        img.scale(cell, cell)
        px = np.empty(cell * cell * 4, np.float32)
        img.pixels.foreach_get(px)
        px = px.reshape(cell, cell, 4)
        r, c = 1 - k // 3, k % 3
        dst = sheet[r * cell:(r + 1) * cell, c * cell:(c + 1) * cell]
        dst[..., :3] = dst[..., :3] * (1 - px[..., 3:4]) + px[..., :3] * px[..., 3:4]
    out = bpy.data.images.new("sheet", cell * 3, cell * 2)
    out.pixels.foreach_set(sheet.ravel())
    out.filepath_raw = os.path.join(HERE, "preview_sheet.png")
    out.file_format = "PNG"
    out.save()
    print("DROP assemble ok")


args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
if args == ["assemble"]:
    assemble()
else:
    for item in args or list(ITEMS):
        build(item)
