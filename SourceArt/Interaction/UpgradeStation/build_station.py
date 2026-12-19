"""Builds SM_UpgradeStation: an industrial upgrade machine, front facing -Y (UE +X after export), pivot on the floor at its centre.
blender -b --python build_station.py"""
import bpy, bmesh, math, os
from mathutils import Vector, Matrix
HERE = os.path.dirname(os.path.abspath(__file__))
bpy.ops.wm.read_factory_settings(use_empty=True); bpy.context.scene.unit_settings.scale_length = 0.01
bm = bmesh.new(); uv = bm.loops.layers.uv.new("UVMap")
def cellrect(cx, cy, inset=8): return ((cx * 256 + inset) / 1024, 1 - (cy * 256 + 256 - inset) / 1024, (cx * 256 + 256 - inset) / 1024, 1 - (cy * 256 + inset) / 1024)
def box_uv(faces, cell, scale=None, whole=False):
    u0, v0, u1, v1 = cellrect(*cell)
    for f in faces:
        n = f.normal; ax = max(range(3), key=lambda i: abs(n[i])); a, b = [i for i in range(3) if i != ax]
        cs = [l.vert.co for l in f.loops]
        if whole:
            mn = [min(c[a] for c in cs), min(c[b] for c in cs)]; mx = [max(c[a] for c in cs), max(c[b] for c in cs)]
        for l in f.loops:
            c = l.vert.co
            if whole: s, t = (c[a] - mn[0]) / max(mx[0] - mn[0], 1e-4), (c[b] - mn[1]) / max(mx[1] - mn[1], 1e-4)
            else: s, t = (c[a] / (scale or 60.0)) % 1.0, (c[b] / (scale or 60.0)) % 1.0
            l[uv].uv = (u0 + s * (u1 - u0), v0 + t * (v1 - v0))
def cube(cx, cy, cz, sx, sy, sz, cell, whole=False, scale=None):
    r = bmesh.ops.create_cube(bm, size=1.0); vs = r["verts"]
    for v in vs: v.co = Vector((cx + v.co.x * sx, cy + v.co.y * sy, cz + v.co.z * sz))
    fs = list({f for v in vs for f in v.link_faces}); bmesh.ops.recalc_face_normals(bm, faces=fs); box_uv(fs, cell, scale, whole); return fs
def cyl(cx, cy, cz, rad, depth, axis, cell, seg=16, whole=False):
    r = bmesh.ops.create_cone(bm, cap_ends=True, segments=seg, radius1=rad, radius2=rad, depth=depth)
    rot = {"x": Matrix.Rotation(math.radians(90), 3, "Y"), "y": Matrix.Rotation(math.radians(90), 3, "X"), "z": Matrix.Identity(3)}[axis]
    for v in r["verts"]: v.co = rot @ v.co + Vector((cx, cy, cz))
    fs = list({f for v in r["verts"] for f in v.link_faces}); bmesh.ops.recalc_face_normals(bm, faces=fs); box_uv(fs, cell, whole=whole); return fs
# 몸통(받침 캐비닛) 110 x 70 x 95
cube(0, 0, 47.5, 110, 70, 95, (0, 0))
cube(0, 0, 3, 116, 76, 6, (0, 2))                     # 고무 바닥
cube(0, -35.6, 12, 108, 1, 14, (2, 0), whole=True)     # 앞 아래 경고 줄무늬
cube(-30, -35.6, 55, 34, 1, 40, (3, 2), whole=True)    # 환풍구
cube(25, -35.6, 55, 40, 1, 46, (2, 2), whole=True)     # 화살표 판
# 작업대 윗판(아이템 올리는 곳)
cube(0, -8, 97, 118, 86, 4, (1, 0))
cube(0, -38, 100, 50, 22, 2, (2, 1))                   # 황동 받침판
# 뒤쪽 위 덮개(후드) + 유리창
cube(0, 18, 135, 100, 34, 72, (0, 0))
cube(0, 0.8, 140, 70, 1, 40, (1, 1), whole=True)
cube(0, 2, 162, 76, 4, 4, (1, 0)); cube(0, 2, 118, 76, 4, 4, (1, 0)); cube(-37, 2, 140, 4, 4, 44, (1, 0)); cube(37, 2, 140, 4, 4, 44, (1, 0))
# 게이지(앞 위 오른쪽)
cyl(38, 0.3, 158, 9, 3, "y", (1, 0)); cube(38, -1.4, 158, 16, 0.5, 16, (3, 0), whole=True)
# 위로 올라온 압착 헤드(아이템 위)
cyl(0, -20, 128, 6, 16, "z", (2, 1)); cube(0, -20, 119, 24, 18, 6, (1, 0)); cube(0, -6, 135, 10, 28, 8, (1, 0))
# 옆 레버
cyl(58, 0, 110, 6, 6, "x", (1, 0)); cube(62, -10, 125, 3, 3, 34, (1, 0)); cyl(62, -10, 144, 4.5, 10, "z", (1, 2))
# 위 배관과 경고등
cyl(-30, 24, 180, 4, 22, "z", (0, 1)); cube(-30, 24, 192, 24, 8, 4, (0, 1)); cyl(-42, 24, 182, 4, 22, "z", (0, 1))
cyl(0, 18, 175, 9, 6, "z", (1, 0)); cyl(0, 18, 184, 7, 12, "z", (3, 1), whole=True)
for a in range(4):
    x, y = 7.5 * math.cos(a * math.pi / 2), 7.5 * math.sin(a * math.pi / 2); cube(x, 18 + y, 184, 1, 1, 13, (1, 0))
# 리벳
for x in (-50, 50):
    for z in (10, 88): cyl(x, -35.8, z, 1.6, 1.2, "y", (1, 0), seg=8)
me = bpy.data.meshes.new("SM_UpgradeStation"); bm.to_mesh(me); bm.free()
o = bpy.data.objects.new("SM_UpgradeStation", me); bpy.context.scene.collection.objects.link(o)
bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
bpy.ops.object.shade_auto_smooth(angle=math.radians(35))
bpy.ops.export_scene.fbx(filepath=os.path.join(HERE, "SM_UpgradeStation.fbx"), use_selection=True, object_types={"MESH"}, axis_forward="-Y", axis_up="Z",
                         apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE", bake_anim=False, mesh_smooth_type="FACE", use_tspace=False)
print("STATION tris", sum(len(p.vertices) - 2 for p in me.polygons))
mat = bpy.data.materials.new("M"); mat.use_nodes = True; nt = mat.node_tree; bsdf = nt.nodes["Principled BSDF"]
tex = nt.nodes.new("ShaderNodeTexImage"); tex.image = bpy.data.images.load(os.path.join(HERE, "T_UpgradeStation_BC.png")); nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
bsdf.inputs["Roughness"].default_value = 0.6; bsdf.inputs["Metallic"].default_value = 0.3; me.materials.append(mat)
sc = bpy.context.scene; sc.render.engine = "BLENDER_EEVEE_NEXT" if "BLENDER_EEVEE_NEXT" in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties["engine"].enum_items] else "BLENDER_EEVEE"
sc.render.resolution_x = sc.render.resolution_y = 900
w = bpy.data.worlds.new("W"); sc.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (0.06, 0.06, 0.07, 1)
for loc, e in (((300, -400, 400), 9e6), ((-400, -200, 200), 3e6), ((0, 400, 300), 3e6)):
    ld = bpy.data.lights.new("L", "POINT"); ld.energy = e; lo = bpy.data.objects.new("L", ld); lo.location = loc; sc.collection.objects.link(lo)
tgt = bpy.data.objects.new("T", None); tgt.location = (0, 0, 95); sc.collection.objects.link(tgt)
for k, (az, el) in enumerate(((-30, 15), (35, 25))):
    cd = bpy.data.cameras.new("C"); cd.lens = 50; co = bpy.data.objects.new("C", cd); sc.collection.objects.link(co); sc.camera = co
    a, e = math.radians(az), math.radians(el); co.location = (420 * math.cos(e) * math.sin(a), -420 * math.cos(e) * math.cos(a), 95 + 420 * math.sin(e))
    tr = co.constraints.new("TRACK_TO"); tr.target = tgt; tr.track_axis = "TRACK_NEGATIVE_Z"; tr.up_axis = "UP_Y"
    sc.render.filepath = os.path.join(HERE, "preview_%d.png" % k); bpy.ops.render.render(write_still=True)
