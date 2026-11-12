"""MapGen Blender helpers.

Load inside Blender with:
    exec(open(r"<repo>/SourceArt/MapGen/Tools/mapgen_blender.py", encoding="utf-8").read())

All builder coordinates are in **UE space (cm, UE +Y)**. `Builder.finish()` converts to
Blender metres with UE +Y -> Blender -Y, so a default FBX export imports into UE 1:1.
"""
import bpy, bmesh, math, random, os
import numpy as np
from mathutils import Vector, Matrix


# ---------------------------------------------------------------- materials
def ensure_material(name, color=(0.5, 0.5, 0.5), rough=0.8):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    bsdf.inputs["Base Color"].default_value = (*color, 1)
    bsdf.inputs["Roughness"].default_value = rough
    return m


def preview_texture(mat_name, png_path, tint=None):
    """Hook a base-colour PNG into a Blender material for viewport checks."""
    mat = bpy.data.materials[mat_name]
    nt = mat.node_tree
    bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    for n in [n for n in nt.nodes if n.type in ("TEX_IMAGE", "MIX_RGB", "MIX")]:
        nt.nodes.remove(n)
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(png_path, check_existing=True)
    if tint:
        mix = nt.nodes.new("ShaderNodeMixRGB")
        mix.blend_type = "MULTIPLY"
        mix.inputs[0].default_value = 1
        mix.inputs[2].default_value = (*tint, 1)
        nt.links.new(tex.outputs[0], mix.inputs[1])
        nt.links.new(mix.outputs[0], bsdf.inputs["Base Color"])
    else:
        nt.links.new(tex.outputs[0], bsdf.inputs["Base Color"])


# ---------------------------------------------------------------- mesh builder
def _rot(rot):
    if rot is None:
        return Matrix.Identity(4)
    p, y, r = rot  # UE degrees: pitch (Y), yaw (Z), roll (X)
    return (Matrix.Rotation(math.radians(y), 4, "Z")
            @ Matrix.Rotation(math.radians(-p), 4, "Y")
            @ Matrix.Rotation(math.radians(r), 4, "X"))


class Builder:
    """Accumulates primitives into one bmesh with per-face materials and metre-scale UVs."""

    def __init__(self, name, mats):
        self.name, self.mats = name, list(mats)
        self.bm = bmesh.new()
        self.uv = self.bm.loops.layers.uv.new("UVMap")

    def _add(self, verts, faces, uvs, mats, M):
        vs = [self.bm.verts.new(M @ Vector(v)) for v in verts]
        for f, fu, mi in zip(faces, uvs, mats):
            try:
                face = self.bm.faces.new([vs[i] for i in f])
            except ValueError:
                continue
            face.material_index = self.mats.index(mi)
            for loop, uv in zip(face.loops, fu):
                loop[self.uv].uv = uv

    def _M(self, c, rot):
        return Matrix.Translation(Vector(c)) @ _rot(rot)

    def box(self, c, d, mat, rot=None, world_uv=False, side_mat=None):
        """Box centred at c with size d. UV grain follows the longest side.
        world_uv: UVs from the box's position in the mesh (side faces: u along the wall, v = height), with no random
        offset, so neighbouring boxes of one wall line up. Used for brick/stone wall materials; ignores rot.
        side_mat: material for the four sides and the bottom, `mat` stays on the top only. For floor materials that
        project their texture from above (world XY) and would streak on vertical faces."""
        hx, hy, hz = d[0] / 2, d[1] / 2, d[2] / 2
        v = [(-hx, -hy, -hz), (hx, -hy, -hz), (hx, hy, -hz), (-hx, hy, -hz),
             (-hx, -hy, hz), (hx, -hy, hz), (hx, hy, hz), (-hx, hy, hz)]
        f = [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]
        nax = [2, 2, 1, 0, 1, 0]
        g = max(range(3), key=lambda i: d[i])
        ou, ov = random.random() * 3, random.random() * 3   # always drawn so the random sequence stays the same
        uvs = []
        for fi, face in zip(nax, f):
            rest = [a for a in range(3) if a != fi]
            if world_uv:
                ua, va = (0, 1) if fi == 2 else (rest[0], 2)
                uvs.append([((v[i][ua] + c[ua]) / 100, (v[i][va] + c[va]) / 100) for i in face])
                continue
            if g in rest:
                ua, va = g, [a for a in rest if a != g][0]
            else:
                ua, va = rest
            uvs.append([(v[i][ua] / 100 + ou, v[i][va] / 100 + ov) for i in face])
        mats = [mat] * 6 if side_mat is None else [side_mat, mat] + [side_mat] * 4
        self._add(v, f, uvs, mats, self._M(c, rot))

    def cyl(self, c, r, L, axis, mat, seg=12, rot=None, taper=1.0, endmat=None, jitter=0.04, r2=None):
        """Cylinder along local axis X/Y/Z. Side UV: u along length, v around (metres)."""
        endmat = endmat or mat
        r2 = r if r2 is None else r2
        v = []
        for e, rr0 in ((-L / 2, r), (L / 2, r2 * taper)):
            for i in range(seg):
                a = 2 * math.pi * i / seg
                rr = rr0 * (1 + random.uniform(-jitter, jitter))
                v.append((e, rr * math.cos(a), rr * math.sin(a)))
        ou, ov = random.random() * 3, random.random() * 3
        circ = 2 * math.pi * r / 100
        f, uvs, mis = [], [], []
        for i in range(seg):
            j = i + 1
            jj = j % seg
            f.append((i, jj, seg + jj, seg + i))
            vi, vj = i / seg * circ + ov, j / seg * circ + ov
            u0, u1 = -L / 200 + ou, L / 200 + ou
            uvs.append([(u0, vi), (u0, vj), (u1, vj), (u1, vi)])
            mis.append(mat)
        for idx in (list(reversed(range(seg))), list(range(seg, 2 * seg))):
            f.append(tuple(idx))
            mis.append(endmat)
            uvs.append([(0.5 + v[k][1] / (2.1 * r), 0.5 + v[k][2] / (2.1 * r)) for k in idx])
        R = Matrix.Identity(4)
        if axis == "Y":
            R = Matrix.Rotation(math.radians(90), 4, "Z")
        if axis == "Z":
            R = Matrix.Rotation(math.radians(-90), 4, "Y")
        self._add(v, f, uvs, mis, self._M(c, rot) @ R)

    def torus(self, c, R, r, mat, seg=16, ring=8, rot=None):
        """Torus lying in the XY plane (e.g. a tyre lying flat)."""
        v, f, uvs = [], [], []
        for i in range(seg):
            a = 2 * math.pi * i / seg
            for j in range(ring):
                b = 2 * math.pi * j / ring
                rr = R + r * math.cos(b)
                v.append((rr * math.cos(a), rr * math.sin(a), r * math.sin(b)))
        for i in range(seg):
            for j in range(ring):
                i2, j2 = (i + 1) % seg, (j + 1) % ring
                f.append((i * ring + j, i2 * ring + j, i2 * ring + j2, i * ring + j2))
                u0, u1 = i / seg * 2 * math.pi * R / 100, (i + 1) / seg * 2 * math.pi * R / 100
                w0, w1 = j / ring * 2 * math.pi * r / 100, (j + 1) / ring * 2 * math.pi * r / 100
                uvs.append([(u0, w0), (u1, w0), (u1, w1), (u0, w1)])
        self._add(v, f, uvs, [mat] * len(f), self._M(c, rot))

    def corrugated(self, c, w, h, mat, amp=2.0, pitch=12.0, rot=None, thick=0.6):
        """Corrugated sheet: width w along Y, height h along Z, waves across Y, thin in X."""
        n = max(2, int(w / (pitch / 4)))
        ys = [-w / 2 + w * i / n for i in range(n + 1)]
        xs = [amp * math.sin(2 * math.pi * y / pitch) for y in ys]
        v = []
        for side in (-thick / 2, thick / 2):
            for y, x in zip(ys, xs):
                v.append((x + side, y, -h / 2))
                v.append((x + side, y, h / 2))
        f, uvs = [], []
        off = 2 * (n + 1)
        ou = random.random() * 3
        for i in range(n):
            a, b = 2 * i, 2 * (i + 1)
            for base, flip in ((0, False), (off, True)):
                q = (base + a, base + b, base + b + 1, base + a + 1)
                f.append(tuple(reversed(q)) if flip else q)
                uvs.append([(ys[i] / 100 + ou, -h / 200), (ys[i + 1] / 100 + ou, -h / 200),
                            (ys[i + 1] / 100 + ou, h / 200), (ys[i] / 100 + ou, h / 200)])
                if flip:
                    uvs[-1] = list(reversed(uvs[-1]))
        # Close the rims so the sheet is a solid. An open double sheet confuses
        # recalc_face_normals and leaves one side facing the wrong way (invisible from inside).
        for i in range(n):
            a, b = 2 * i, 2 * (i + 1)
            for z0 in (0, 1):  # bottom rim (even verts), top rim (odd verts)
                q = (a + z0, off + a + z0, off + b + z0, b + z0)
                f.append(q if z0 else tuple(reversed(q)))
                uvs.append([(0, 0), (0.01, 0), (0.01, 0.01), (0, 0.01)])
        for a in (0, 2 * n):  # side rims
            q = (a, a + 1, off + a + 1, off + a)
            f.append(q if a else tuple(reversed(q)))
            uvs.append([(0, 0), (0, 0.01), (0.01, 0.01), (0.01, 0)])
        self._add(v, f, uvs, [mat] * len(f), self._M(c, rot))

    def tube(self, points, radii, mat, seg=8, cap_mat=None, close_end=True, ring_scale=None, cap_start=False):
        """Tapered tube along a polyline (trunks, branches). UV: u around (m), v along length (m).
        points: list of (x, y, z) in UE cm, radii: one radius per point.
        ring_scale: optional fn(point_index, angle) -> radius multiplier (root flare, bark ridges).
        cap_start: also close the first ring (logs cut at both ends); caps get a disc UV for end-grain rings."""
        pts = [Vector(p) for p in points]
        n = len(pts)
        # tangents and a parallel-transported frame so rings don't twist
        tans = []
        for i in range(n):
            a = pts[max(i - 1, 0)]
            b = pts[min(i + 1, n - 1)]
            tans.append((b - a).normalized())
        up = Vector((0, 0, 1)) if abs(tans[0].z) < 0.9 else Vector((1, 0, 0))
        nrm = tans[0].cross(up).normalized()
        frames = []
        for i in range(n):
            if i > 0:
                nrm = (nrm - tans[i] * nrm.dot(tans[i])).normalized()
            frames.append((nrm.copy(), tans[i].cross(nrm).normalized()))
        circ = 2 * math.pi * max(radii[0], 1) / 100
        ou, ov = random.random() * 3, random.random() * 3
        v, vlen = [], [0.0]
        for i in range(1, n):
            vlen.append(vlen[-1] + (pts[i] - pts[i - 1]).length / 100)
        for i in range(n):
            nx, bx = frames[i]
            for k in range(seg):
                a = 2 * math.pi * k / seg
                r = radii[i] * (ring_scale(i, a) if ring_scale else 1.0)
                p = pts[i] + (nx * math.cos(a) + bx * math.sin(a)) * r
                v.append(tuple(p))
        f, uvs, mis = [], [], []
        for i in range(n - 1):
            for k in range(seg):
                k2 = (k + 1) % seg
                f.append((i * seg + k, i * seg + k2, (i + 1) * seg + k2, (i + 1) * seg + k))
                u0, u1 = k / seg * circ + ou, (k + 1) / seg * circ + ou
                uvs.append([(u0, vlen[i] + ov), (u1, vlen[i] + ov), (u1, vlen[i + 1] + ov), (u0, vlen[i + 1] + ov)])
                mis.append(mat)
        if close_end:
            last = list(range((n - 1) * seg, n * seg))
            f.append(tuple(last))
            uvs.append([(0.5 + 0.5 * math.cos(2 * math.pi * k / seg), 0.5 + 0.5 * math.sin(2 * math.pi * k / seg)) for k in range(seg)])
            mis.append(cap_mat or mat)
        if cap_start:
            f.append(tuple(reversed(range(seg))))
            uvs.append([(0.5 + 0.5 * math.cos(2 * math.pi * k / seg), 0.5 + 0.5 * math.sin(2 * math.pi * k / seg)) for k in reversed(range(seg))])
            mis.append(cap_mat or mat)
        self._add(v, f, uvs, mis, Matrix.Identity(4))

    # ------------------------------------------------------------ prop primitives (bevelled / turned shapes)
    def hull(self, pts, mat, c=(0, 0, 0), rot=None, uv_off=True):
        """Convex hull of local points (chamfered blocks, rounded hoods, wedges, lugs). Coplanar triangles are
        merged back into flat faces. UV: planar per face by its dominant axis, metres, and U runs along the
        hull's longest side so wood/strand grain follows the part."""
        tb = bmesh.new()
        for p in {tuple(round(x, 3) for x in p) for p in pts}:
            tb.verts.new(p)
        res = bmesh.ops.convex_hull(tb, input=tb.verts)
        drop = {g for g in res["geom_interior"] + res["geom_unused"] if isinstance(g, bmesh.types.BMVert)}
        if drop:
            bmesh.ops.delete(tb, geom=list(drop), context="VERTS")
        bmesh.ops.dissolve_limit(tb, angle_limit=math.radians(1.0), verts=tb.verts, edges=tb.edges)
        tb.verts.index_update()
        ext = [max(v.co[i] for v in tb.verts) - min(v.co[i] for v in tb.verts) for i in range(3)]
        ou, ov = (random.random() * 3, random.random() * 3) if uv_off else (0.0, 0.0)
        verts = [tuple(v.co) for v in tb.verts]
        faces, uvs = [], []
        for f in tb.faces:
            n = f.normal
            ax = max(range(3), key=lambda i: abs(n[i]))
            pa = [a for a in range(3) if a != ax]
            ua, va = (pa[0], pa[1]) if ext[pa[0]] >= ext[pa[1]] else (pa[1], pa[0])
            faces.append(tuple(v.index for v in f.verts))
            uvs.append([(verts[v.index][ua] / 100 + ou, verts[v.index][va] / 100 + ov) for v in f.verts])
        tb.free()
        self._add(verts, faces, uvs, [mat] * len(faces), self._M(c, rot))

    def chamfer_box(self, c, d, mat, bev=1.0, rot=None, taper=(1.0, 1.0)):
        """Box with 45-degree chamfered edges (bev cm). taper scales the top face in X and Y (wedges, plinths)."""
        hx, hy, hz = d[0] / 2, d[1] / 2, d[2] / 2
        b = min(bev, hx * 0.45, hy * 0.45, hz * 0.45)
        pts = []
        # hull of three boxes, each pulled in by the chamfer on two axes
        for ex, ey, ez in ((hx - b, hy - b, hz), (hx - b, hy, hz - b), (hx, hy - b, hz - b)):
            for sx in (-1, 1):
                for sy in (-1, 1):
                    for sz in (-1, 1):
                        z = sz * ez
                        t = (z + hz) / (2 * hz)
                        tx, ty = 1 + (taper[0] - 1) * t, 1 + (taper[1] - 1) * t
                        pts.append((sx * ex * tx, sy * ey * ty, z))
        self.hull(pts, mat, c, rot)

    def round_box(self, c, d, mat, r=5.0, steps=3, rot=None, squash=None):
        """Box with rounded edges and corners of radius r (hull of corner sphere patches).
        squash: optional fn(x, y, z) -> (x, y, z) applied to every point before the hull (bulge, sag)."""
        hx, hy, hz = d[0] / 2, d[1] / 2, d[2] / 2
        r = min(r, hx, hy, hz)
        pts = []
        for sx in (-1, 1):
            for sy in (-1, 1):
                for sz in (-1, 1):
                    for i in range(steps + 1):
                        for j in range(steps + 1):
                            a = math.pi / 2 * i / steps
                            e = math.pi / 2 * j / steps
                            p = (sx * (hx - r + r * math.cos(e) * math.cos(a)), sy * (hy - r + r * math.cos(e) * math.sin(a)),
                                 sz * (hz - r + r * math.sin(e)))
                            pts.append(squash(*p) if squash else p)
        self.hull(pts, mat, c, rot)

    def lathe(self, prof, mat, c=(0, 0, 0), axis="Z", seg=24, rot=None, closed=False, arc=None, ring_scale=None,
              mats=None, cap_mat=None):
        """Surface of revolution around local Z. prof: [(r, z), ...] in order. Open profiles should start and end
        on the axis (r = 0) to be solid; closed=True joins the last point to the first (tyre, ring).
        arc: (deg0, deg1) for a partial turn (fenders); the cut ends are capped (profile must be closed).
        ring_scale: fn(profile_index, angle) -> radius multiplier (tread, lumps). mats: per profile segment.
        UV: U around (metres at the widest radius), V along the profile (metres)."""
        full = arc is None
        a0, a1 = (0.0, 2 * math.pi) if full else (math.radians(arc[0]), math.radians(arc[1]))
        cols = seg if full else seg + 1
        n = len(prof)
        R = max(p[0] for p in prof)
        circ = (a1 - a0) * R / 100
        v = []
        for k in range(cols):
            a = a0 + (a1 - a0) * k / seg
            for i, (r, z) in enumerate(prof):
                rr = r * (ring_scale(i, a) if ring_scale else 1.0)
                v.append((rr * math.cos(a), rr * math.sin(a), z))
        plen = [0.0]
        for i in range(1, n + (1 if closed else 0)):
            p, q = prof[i - 1], prof[i % n]
            plen.append(plen[-1] + math.hypot(q[0] - p[0], q[1] - p[1]) / 100)
        ou, ov = random.random() * 3, random.random() * 3
        f, uvs, mis = [], [], []
        segs = n if closed else n - 1
        for k in range(seg):
            k2 = (k + 1) % cols
            u0, u1 = k / seg * circ + ou, (k + 1) / seg * circ + ou
            for i in range(segs):
                i2 = (i + 1) % n
                q = (k * n + i, k2 * n + i, k2 * n + i2, k * n + i2)
                f.append(q)
                uvs.append([(u0, plen[i] + ov), (u1, plen[i] + ov), (u1, plen[i + 1] + ov), (u0, plen[i + 1] + ov)])
                mis.append(mats[i] if mats else mat)
        if not full:
            for k in (0, seg):
                idx = [k * n + i for i in range(n)]
                f.append(tuple(idx if k else reversed(idx)))
                uvs.append([(prof[i][0] / 100, prof[i][1] / 100) for i in (range(n) if k else reversed(range(n)))])
                mis.append(cap_mat or mat)
        Rm = Matrix.Identity(4)
        if axis == "Y":
            Rm = Matrix.Rotation(math.radians(-90), 4, "X")
        if axis == "X":
            Rm = Matrix.Rotation(math.radians(90), 4, "Y")
        self._add(v, f, uvs, mis, self._M(c, rot) @ Rm)

    def mound(self, c, rx, ry, H, mat, rnd, seg=28, rings=7, rough=0.12, power=1.0, edge=0.15):
        """Low lumpy heap (rubble/scrap core): elliptical, wobbly outline, sunk 2 cm at the rim, closed underneath.
        Returns height(x, y) relative to c (0 outside), for setting debris on its surface. UV planar, metres."""
        cx, cy, cz = c
        ph = [rnd.uniform(0, 2 * math.pi) for _ in range(8)]
        def wob(a):
            return 1 + edge * (0.6 * math.sin(2 * a + ph[0]) + 0.3 * math.sin(3 * a + ph[1]) + 0.2 * math.sin(5 * a + ph[2]))
        def lump(t, a):
            return 1 + rough * (math.sin(3 * a + 4 * t + ph[3]) * 0.6 + math.sin(5 * a - 7 * t + ph[4]) * 0.4
                                + math.sin(9 * a + 11 * t + ph[5]) * 0.25)
        def h(t, a):
            return H * max(0.0, 1 - t * t) ** power * lump(t, a)
        v, f, uvs = [(0.0, 0.0, h(0, 0))], [], []
        for i in range(1, rings + 1):
            t = i / rings
            for k in range(seg):
                a = 2 * math.pi * k / seg
                z = h(t, a) if i < rings else -2.0
                v.append((rx * t * wob(a) * math.cos(a), ry * t * wob(a) * math.sin(a), z))
        idx = lambda i, k: 1 + (i - 1) * seg + k % seg
        for k in range(seg):
            f.append((0, idx(1, k), idx(1, k + 1)))
        for i in range(1, rings):
            for k in range(seg):
                f.append((idx(i, k), idx(i + 1, k), idx(i + 1, k + 1), idx(i, k + 1)))
        f.append(tuple(idx(rings, k) for k in reversed(range(seg))))
        for fc in f:
            uvs.append([(v[i][0] / 100, v[i][1] / 100) for i in fc])
        self._add(v, f, uvs, [mat] * len(f), self._M(c, None))

        def height(x, y):
            x, y = x - cx, y - cy
            a = math.atan2(y / ry, x / rx)
            t = math.hypot(x / rx, y / ry) / wob(a)
            return cz + (h(t, a) if t < 1 else 0.0)
        return height

    def group(self, c, rot, parts):
        """Rigid group of chamfered boxes: parts = [(local centre, size, mat, bevel), ...] turned together by rot"""
        R = _rot(rot)
        for lc, d, mat, bev in parts:
            p = R @ Vector(lc)
            self.chamfer_box((c[0] + p.x, c[1] + p.y, c[2] + p.z), d, mat, bev=bev, rot=rot)

    def finish(self, location=None, recalc_normals=True, smooth=None):
        """recalc_normals=False keeps the built winding; use it for open meshes (tubes) where
        recalc_face_normals can flip whole pieces.
        smooth: angle in degrees. Faces are shaded smooth and edges sharper than this are split, so turned and
        rounded parts look round while boxes and chamfers stay crisp."""
        S = Matrix.Diagonal((0.01, -0.01, 0.01, 1.0))
        bmesh.ops.transform(self.bm, matrix=S, verts=self.bm.verts)
        bmesh.ops.reverse_faces(self.bm, faces=self.bm.faces)
        if recalc_normals:
            bmesh.ops.recalc_face_normals(self.bm, faces=self.bm.faces)
        if smooth is not None:
            lim = math.radians(smooth)
            sharp = [e for e in self.bm.edges if len(e.link_faces) != 2 or e.calc_face_angle(math.pi) > lim
                     or e.link_faces[0].material_index != e.link_faces[1].material_index]
            bmesh.ops.split_edges(self.bm, edges=sharp)
            for fc in self.bm.faces:
                fc.smooth = True
        old = bpy.data.objects.get(self.name)
        if old:
            me = old.data
            bpy.data.objects.remove(old)
            bpy.data.meshes.remove(me)
        me = bpy.data.meshes.new(self.name)
        self.bm.to_mesh(me)
        self.bm.free()
        for m in self.mats:
            me.materials.append(bpy.data.materials.get(m) or ensure_material(m))
        ob = bpy.data.objects.new(self.name, me)
        bpy.context.scene.collection.objects.link(ob)
        if location is not None:
            ob.location = (location[0] / 100, -location[1] / 100, location[2] / 100)
        return ob


def ucx(mesh_name, idx, c, d, rot=None):
    """Simple box collision for UE (UCX_<mesh>_<nn>), in UE coordinates relative to the mesh origin."""
    b = Builder("UCX_%s_%02d" % (mesh_name, idx), ["UCX"])
    b.box(c, d, "UCX", rot=rot)
    o = b.finish()
    o.display_type = "WIRE"
    return o


def export_fbx(mesh_name, out_dir):
    """Export one mesh + its UCX_ collision objects, with the mesh temporarily at the origin."""
    ob = bpy.data.objects[mesh_name]
    loc, rot = ob.location.copy(), ob.rotation_euler.copy()
    ob.location, ob.rotation_euler = (0, 0, 0), (0, 0, 0)
    for o in bpy.data.objects:
        o.hide_set(False)
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    for u in bpy.data.objects:
        if u.name.startswith("UCX_" + mesh_name + "_"):
            u.select_set(True)
    bpy.context.view_layer.objects.active = ob
    os.makedirs(out_dir, exist_ok=True)
    bpy.ops.export_scene.fbx(filepath=os.path.join(out_dir, mesh_name + ".fbx"), use_selection=True,
                             object_types={"MESH"}, mesh_smooth_type="FACE", apply_unit_scale=True,
                             apply_scale_options="FBX_SCALE_NONE", axis_forward="-Z", axis_up="Y",
                             add_leaf_bones=False)
    ob.location, ob.rotation_euler = loc, rot


# ---------------------------------------------------------------- texture generation (tileable, numpy)
TEX_N = 1024
_fy = np.fft.fftfreq(TEX_N)[:, None]
_fx = np.fft.fftfreq(TEX_N)[None, :]


def noise(beta=2.0, sx=1.0, sy=1.0, seed=0):
    """Tileable 1/f^beta noise; sx>1 stretches features along image X."""
    w = np.random.default_rng(seed).standard_normal((TEX_N, TEX_N))
    k = np.sqrt((_fx * sx) ** 2 + (_fy * sy) ** 2)
    k[0, 0] = 1
    F = np.fft.fft2(w) / k ** (beta / 2)
    F[0, 0] = 0
    n = np.real(np.fft.ifft2(F))
    return (n - n.mean()) / (n.std() + 1e-8)


def norm01(a):
    return (a - a.min()) / (a.max() - a.min() + 1e-8)


def sstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)


def normal_from_height(h, strength):
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5 * strength
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5 * strength
    n = np.dstack([-dx, dy, np.ones_like(h)])  # DirectX-style for UE
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    return n * 0.5 + 0.5


def save_png(name, rgb, out_dir, srgb=True):
    """Write an RGB (or grey) float array to <out_dir>/<name>.png. Colour space is set BEFORE pixels."""
    old = bpy.data.images.get(name)
    if old:
        bpy.data.images.remove(old)
    img = bpy.data.images.new(name, TEX_N, TEX_N, alpha=False)
    img.colorspace_settings.name = "sRGB" if srgb else "Non-Color"
    a = np.ones((TEX_N, TEX_N, 4), np.float32)
    if rgb.ndim == 2:
        rgb = np.dstack([rgb] * 3)
    a[:, :, :3] = np.clip(rgb, 0, 1)
    img.pixels.foreach_set(np.ascontiguousarray(a[::-1]).ravel())
    os.makedirs(out_dir, exist_ok=True)
    img.filepath_raw = os.path.join(out_dir, name + ".png")
    img.file_format = "PNG"
    img.save()
    return img


print("mapgen_blender helpers loaded")
