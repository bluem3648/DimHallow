"""Builds the forest rock set (boulders, rocks, a rock pile) and its tileable rock texture.

Run inside Blender (after loading mapgen_blender.py):
    exec(open(r"<repo>/SourceArt/MapGen/Forest/build_rocks.py", encoding="utf-8").read())
    build_all()          # meshes + UCX hulls, laid out in a row
    build_textures()     # T_Forest_Rock_BC/N/R into Forest/Textures
    export_all()         # one FBX per rock into Forest/

Sizes are UE cm. The mesh origin is ground level: every rock is sunk a little (SINK) so it
reads as settled, not placed. Shapes come from a lumpy ellipsoid cut by a few random planes,
which leaves the flat fractured faces of split granite.
"""
import math
import os
import random
import bmesh
import bpy
from mathutils import Vector
from mathutils import noise as mnoise  # keep mapgen_blender's texture noise() usable

REPO = r"D:\Unreal_Project\project-temp"
OUT_FBX = os.path.join(REPO, "SourceArt", "MapGen", "Forest")
OUT_TEX = os.path.join(OUT_FBX, "Textures")
SHARP_DEG = 38.0  # edges sharper than this get a hard normal split (fractured faces stay crisp)


def _fbm(p, octaves, seed):
    off = Vector((seed * 17.31, seed * 5.77, seed * 11.13))
    s, amp, f, tot = 0.0, 1.0, 1.0, 0.0
    for _ in range(octaves):
        s += amp * mnoise.noise(p * f + off)
        tot += amp
        amp *= 0.5
        f *= 2.03
    return s / tot


def _shape_fn(seed, size, lump=0.12, detail=0.06, cuts=6, cut_depth=(0.68, 0.92), flat_top=0.0):
    """Returns (surface fn, cut planes). surface(unit_dir) -> point in cm on the lumpy ellipsoid.
    Each plane is (point, normal) in the same cm space; everything beyond it gets sliced off."""
    rnd = random.Random(seed)
    unit_planes = []
    for _ in range(cuts):
        n = Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), rnd.uniform(-0.4, 1.0))).normalized()
        unit_planes.append((n, rnd.uniform(*cut_depth)))
    unit_planes.append((Vector((0, 0, -1)), 0.55))          # settled, flatter underside
    if flat_top:
        unit_planes.append((Vector((0, 0, 1)), 1.0 - flat_top))
    half = Vector((size[0] / 2, size[1] / 2, size[2] / 2))

    def scale(p):
        return Vector((p.x * half.x, p.y * half.y, p.z * half.z))

    # a plane n.p = k in unit space becomes a plane through scale(n*k) with normal n / half
    planes = [(scale(n * k), Vector((n.x / half.x, n.y / half.y, n.z / half.z)).normalized())
              for n, k in unit_planes]

    def surface(d):
        r = 1.0 + lump * _fbm(d * 1.3, 3, seed) + detail * _fbm(d * 6.0, 3, seed + 7)
        return scale(d * r)
    return surface, planes


def _rock_bm(bm, shape, subdiv, offset, yaw, sink, uv_layer, rnd):
    """Adds one rock to bm. offset is in cm (UE axes, Y flipped later), yaw in degrees.
    The rough surface is sliced by real plane cuts and each hole is capped with one flat face,
    which gives clean split faces (projecting verts onto the plane folded triangles over)."""
    surface, planes = shape
    tmp = bmesh.new()
    bmesh.ops.create_icosphere(tmp, subdivisions=subdiv + 1, radius=1.0)
    for v in tmp.verts:
        v.co = surface(v.co.normalized())
    for co, no in planes:
        res = bmesh.ops.bisect_plane(tmp, geom=tmp.verts[:] + tmp.edges[:] + tmp.faces[:],
                                     plane_co=co, plane_no=no, clear_outer=True, dist=1e-4)
        cut_edges = [e for e in res["geom_cut"] if isinstance(e, bmesh.types.BMEdge)]
        if cut_edges:
            bmesh.ops.holes_fill(tmp, edges=[e for e in cut_edges if e.is_boundary], sides=0)
    bmesh.ops.triangulate(tmp, faces=tmp.faces[:], quad_method="BEAUTY", ngon_method="BEAUTY")
    ca, sa = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    pts = [Vector((v.co.x * ca - v.co.y * sa, v.co.x * sa + v.co.y * ca, v.co.z)) for v in tmp.verts]
    zmin = min(p.z for p in pts)
    # lift so the lowest point is `sink` cm below the ground, then convert to Blender metres
    for v, p in zip(tmp.verts, pts):
        q = p + Vector((offset[0], offset[1], offset[2] - zmin - sink))
        v.co = Vector((q.x / 100, -q.y / 100, q.z / 100))
    m = bpy.data.meshes.new("_tmp")
    tmp.to_mesh(m)
    tmp.free()
    bm.from_mesh(m)
    bpy.data.meshes.remove(m)


def _planar_uv(bm, uv_layer, rnd):
    """Box projection in metres: each face takes the plane of its dominant normal axis."""
    ou, ov = rnd.uniform(0, 3), rnd.uniform(0, 3)
    for face in bm.faces:
        n = face.normal
        ax = max(range(3), key=lambda i: abs(n[i]))
        a, b = [(1, 2), (0, 2), (0, 1)][ax]
        for loop in face.loops:
            co = loop.vert.co
            loop[uv_layer].uv = (co[a] + ou, co[b] + ov)


def _finish(name, bm):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    bm.normal_update()
    uv = bm.loops.layers.uv.verify()
    _planar_uv(bm, uv, random.Random(hash(name) & 0xFFFF))
    for face in bm.faces:
        face.smooth = True
    lim = math.radians(SHARP_DEG)
    for e in bm.edges:
        if len(e.link_faces) == 2 and e.calc_face_angle(0) > lim:
            e.smooth = False
    old = bpy.data.objects.get(name)
    if old:
        me = old.data
        bpy.data.objects.remove(old)
        bpy.data.meshes.remove(me)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    me.materials.append(bpy.data.materials.get("M_Rock") or ensure_material("M_Rock", (0.32, 0.32, 0.31), 0.85))
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def _hull(name, idx, f, offset, yaw, sink):
    """Convex UCX hull from a coarse version of the same shape (UE accepts any convex UCX mesh)."""
    bm = bmesh.new()
    _rock_bm(bm, f, 1, offset, yaw, sink, None, None)
    bmesh.ops.convex_hull(bm, input=bm.verts[:])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    hname = "UCX_%s_%02d" % (name, idx)
    old = bpy.data.objects.get(hname)
    if old:
        me = old.data
        bpy.data.objects.remove(old)
        bpy.data.meshes.remove(me)
    me = bpy.data.meshes.new(hname)
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(hname, me)
    bpy.context.scene.collection.objects.link(ob)
    ob.display_type = "WIRE"
    return ob


def make_rock(name, seed, size, subdiv=5, sink=25, **shape):
    f = _shape_fn(seed, size, **shape)
    bm = bmesh.new()
    _rock_bm(bm, f, subdiv, (0, 0, 0), 0, sink, None, None)
    ob = _finish(name, bm)
    _hull(name, 0, f, (0, 0, 0), 0, sink)
    return ob


def make_pile(name, seed, parts):
    """parts: list of (size, offset_xy_cm, yaw, sink, shape-kwargs). One mesh, one hull per stone."""
    bm = bmesh.new()
    rnd = random.Random(seed)
    hulls = []
    for i, (size, off, yaw, sink, kw) in enumerate(parts):
        f = _shape_fn(seed * 31 + i, size, **kw)
        sub = 5 if max(size) > 120 else 4
        _rock_bm(bm, f, sub, (off[0], off[1], 0), yaw, sink, None, rnd)
        hulls.append((f, (off[0], off[1], 0), yaw, sink))
    ob = _finish(name, bm)
    for i, (f, off, yaw, sink) in enumerate(hulls):
        _hull(name, i, f, off, yaw, sink)
    return ob


# name, seed, size (x, y, z cm above-ground before sinking), extra shape settings
ROCKS = [
    ("SM_Forest_Boulder_A", 101, dict(size=(340, 290, 250), sink=35, cuts=7)),
    ("SM_Forest_Boulder_B", 212, dict(size=(440, 290, 190), sink=30, lump=0.18, detail=0.08, cuts=8, cut_depth=(0.6, 0.88), flat_top=0.25)),
    ("SM_Forest_Rock_C", 303, dict(size=(150, 125, 115), subdiv=4, sink=20, cuts=6)),
    ("SM_Forest_Rock_D", 404, dict(size=(60, 50, 45), subdiv=4, sink=10, cuts=5)),
]

PILE = ("SM_Forest_RockPile_E", 505, [
    ((170, 145, 135), (0, 0), 0, 25, dict(cuts=6)),
    ((95, 85, 75), (100, 35), 40, 15, dict(cuts=5)),
    ((75, 65, 60), (-80, 65), 110, 12, dict(cuts=5)),
    ((60, 50, 45), (45, -85), 200, 10, dict(cuts=5)),
    ((45, 40, 35), (-60, -60), 300, 8, dict(cuts=4)),
])

NAMES = [r[0] for r in ROCKS] + [PILE[0]]


def build_all():
    for o in [o for o in bpy.data.objects if o.name.startswith(("SM_Forest_Boulder", "SM_Forest_Rock",
                                                                  "UCX_SM_Forest_Boulder", "UCX_SM_Forest_Rock"))]:
        bpy.data.objects.remove(o, do_unlink=True)
    made = [make_rock(n, s, **kw) for n, s, kw in ROCKS]
    made.append(make_pile(*PILE))
    x = 0.0
    for o in made:
        w = o.dimensions.x
        x += w / 2
        o.location = (x, 0, 0)
        for u in bpy.data.objects:
            if u.name.startswith("UCX_" + o.name + "_"):
                u.location = o.location
                u.hide_set(True)
        x += w / 2 + 1.5
    return made


def build_textures():
    """Tileable granite: grey grains, dark hairline cracks, pale lichen blotches. Tile = 2 m (MI Tiling 0.5)."""
    base = noise(2.2, seed=1)
    grains = noise(0.4, seed=2)                    # near-white noise: mineral grains
    mottling = noise(2.4, seed=3)
    # ridged noise: thin dark lines where the field crosses zero, two scales of cracks
    cracks = np.zeros_like(base)
    for seed, sx, w in ((4, 1.0, 0.035), (9, 1.6, 0.02)):
        n = noise(1.7, sx=sx, seed=seed)
        cracks = np.maximum(cracks, sstep(w, 0.0, np.abs(n) / (n.std() * 3)))
    cracks *= sstep(-0.6, 0.4, noise(2.5, seed=10))  # cracks fade in and out instead of a uniform net
    lichen = sstep(0.9, 1.4, noise(2.6, seed=5) + 0.35 * noise(1.2, seed=6))
    lichen_dots = sstep(1.8, 2.3, noise(1.0, seed=7)) * sstep(0.2, 0.8, noise(2.4, seed=8))

    grey = 0.34 + 0.025 * mottling + 0.03 * grains
    col = np.dstack([grey * 1.00, grey * 0.99, grey * 0.96])
    col *= (1 - 0.35 * sstep(1.3, 2.0, grains))[..., None]          # dark mica specks
    col += (0.08 * sstep(1.6, 2.4, -grains))[..., None]             # pale feldspar specks
    lich_col = np.array([0.42, 0.44, 0.36])
    lich = np.clip(lichen * 0.7 + lichen_dots * 0.6, 0, 1)[..., None]
    col = col * (1 - lich) + lich_col * lich
    col *= (1 - 0.7 * cracks)[..., None]

    h = 0.5 * base + 0.2 * mottling + 0.08 * grains - 1.2 * cracks + 0.2 * lich[..., 0]
    rough = np.clip(0.82 + 0.04 * mottling + 0.08 * lich[..., 0] + 0.06 * cracks, 0, 1)
    save_png("T_Forest_Rock_BC", col, OUT_TEX)
    save_png("T_Forest_Rock_N", normal_from_height(norm01(h), 6), OUT_TEX, False)
    save_png("T_Forest_Rock_R", rough, OUT_TEX, False)
    preview_texture("M_Rock", os.path.join(OUT_TEX, "T_Forest_Rock_BC.png"))


def export_all():
    for n in NAMES:
        export_fbx(n, OUT_FBX)
