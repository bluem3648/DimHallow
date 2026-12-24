"""Builds SM_Item_Bandage: a rolled bandage (axis +Z, pivot at its centre) with a short loose tail.
blender -b --python build_bandage.py"""
import bpy, bmesh, math, os
HERE = os.path.dirname(os.path.abspath(__file__))
SEG = 32; RO, RI, H = 3.0, 0.45, 5.6      # cm: 1.5x a real roll
bpy.ops.wm.read_factory_settings(use_empty=True); bpy.context.scene.unit_settings.scale_length = 0.01
bm = bmesh.new(); uv = bm.loops.layers.uv.new("UVMap")
def ring(rad, z): return [bm.verts.new((rad * math.cos(2 * math.pi * i / SEG), rad * math.sin(2 * math.pi * i / SEG), z)) for i in range(SEG)]
def band(a, b, u0, u1, v0, v1):
    for i in range(SEG):
        j = (i + 1) % SEG; f = bm.faces.new((a[i], a[j], b[j], b[i])); s0, s1 = i / SEG, (i + 1) / SEG
        for l, (s, t) in zip(f.loops, ((s0, 0), (s1, 0), (s1, 1), (s0, 1))): l[uv].uv = (u0 + s * (u1 - u0), v0 + t * (v1 - v0))
o0, o1 = ring(RO, -H / 2), ring(RO, H / 2); i0, i1 = ring(RI, -H / 2), ring(RI, H / 2)
band(o0, o1, 0.0, 0.5, 0.0, 1.0)            # 바깥 거즈
# 가운데 종이띠: 살짝 떠 있는 고리
b0, b1 = ring(RO + 0.04, -1.1), ring(RO + 0.04, 1.1); band(b0, b1, 0.5, 1.0, 1 - 900 / 1024, 1 - 640 / 1024)
band(i1, i0, 0.0, 0.5, 0.0, 0.3)            # 안쪽 구멍
# 위·아래 옆면: 감긴 줄이 반지름 방향으로 보이게 v를 반지름에 맞춤
for a, b, flip in ((o1, i1, False), (i0, o0, False)):
    for i in range(SEG):
        j = (i + 1) % SEG; f = bm.faces.new((a[i], a[j], b[j], b[i]))
        for l in f.loops:
            rad = math.hypot(l.vert.co.x, l.vert.co.y); l[uv].uv = (0.5 + 0.5 * (i / SEG), 1 - 0.6 * (rad - RI) / (RO - RI))
# 풀린 끝자락: 바깥에서 살짝 늘어진 띠
# 풀린 끝자락: 롤에서 떨어져 나와 물결치며 아래로 늘어짐
N = 10
def tail_side(off):
    out = []
    for k in range(N + 1):
        t = k / N; a = -0.2 - t * 0.35; rad = RO + 0.03 + off + t * 1.2
        z = -t * 5.0 + 0.4 * math.sin(t * 8.0); hw = H * 0.42
        x, y = rad * math.cos(a), rad * math.sin(a)
        out.append((bm.verts.new((x, y, z - hw)), bm.verts.new((x, y, z + hw))))
    return out
outer, inner = tail_side(0.05), tail_side(0.0)
for k in range(N):
    f = bm.faces.new((outer[k][1], outer[k + 1][1], outer[k + 1][0], outer[k][0]))
    for l, (s_, t) in zip(f.loops, ((k / N, 1), ((k + 1) / N, 1), ((k + 1) / N, 0), (k / N, 0))): l[uv].uv = (s_ * 0.45, t)
    f2 = bm.faces.new((inner[k][0], inner[k + 1][0], inner[k + 1][1], inner[k][1]))
    for l, (s_, t) in zip(f2.loops, ((k / N, 0), ((k + 1) / N, 0), ((k + 1) / N, 1), (k / N, 1))): l[uv].uv = (s_ * 0.45, t)
# 금속 고정 클립: 끝자락 끝에 납작한 상자
cx, cy, cz = [(outer[N][0].co[i] + outer[N][1].co[i]) / 2 for i in range(3)]
res = bmesh.ops.create_cube(bm, size=1.0)
for v in res["verts"]:
    v.co.x = cx + v.co.x * 0.25; v.co.y = cy + v.co.y * 1.2; v.co.z = cz + 0.5 + v.co.z * 0.6
    v.co.x += 0.1
for f in {f for v in res["verts"] for f in v.link_faces}:
    for l in f.loops: l[uv].uv = (0.75, 0.05)
me = bpy.data.meshes.new("SM_Item_Bandage"); bm.to_mesh(me); bm.free()
o = bpy.data.objects.new("SM_Item_Bandage", me); bpy.context.scene.collection.objects.link(o)
bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
bpy.ops.object.shade_auto_smooth(angle=math.radians(40))
bpy.ops.export_scene.fbx(filepath=os.path.join(HERE, "SM_Item_Bandage.fbx"), use_selection=True, object_types={"MESH"}, axis_forward="-Y", axis_up="Z",
                         apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE", bake_anim=False, mesh_smooth_type="FACE", use_tspace=False)
print("BANDAGE tris", sum(len(p.vertices) - 2 for p in me.polygons))
mat = bpy.data.materials.new("M"); mat.use_nodes = True; nt = mat.node_tree; bsdf = nt.nodes["Principled BSDF"]
tex = nt.nodes.new("ShaderNodeTexImage"); tex.image = bpy.data.images.load(os.path.join(HERE, "T_Bandage_BC.png")); nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
bsdf.inputs["Roughness"].default_value = 0.9; me.materials.append(mat)
sc = bpy.context.scene; sc.render.engine = "BLENDER_EEVEE_NEXT" if "BLENDER_EEVEE_NEXT" in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties["engine"].enum_items] else "BLENDER_EEVEE"
w = bpy.data.worlds.new("W"); sc.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.05, 0.06, 1)
for loc, e in (((20, -25, 25), 40000), ((-25, -10, 10), 12000), ((0, 25, 15), 15000)):
    ld = bpy.data.lights.new("L", "POINT"); ld.energy = e; lo = bpy.data.objects.new("L", ld); lo.location = loc; sc.collection.objects.link(lo)
def shot(az, el, path, ortho=None, res=900, transparent=False):
    sc.render.resolution_x = sc.render.resolution_y = res; sc.render.film_transparent = transparent; sc.render.image_settings.color_mode = "RGBA" if transparent else "RGB"
    cd = bpy.data.cameras.new("C"); co = bpy.data.objects.new("C", cd); sc.collection.objects.link(co); sc.camera = co
    if ortho: cd.type = "ORTHO"; cd.ortho_scale = ortho
    else: cd.lens = 85
    a, e = math.radians(az), math.radians(el); co.location = (55 * math.cos(e) * math.sin(a), -55 * math.cos(e) * math.cos(a), 55 * math.sin(e))
    tr = co.constraints.new("TRACK_TO"); tr.target = o; tr.track_axis = "TRACK_NEGATIVE_Z"; tr.up_axis = "UP_Y"
    sc.render.filepath = os.path.join(HERE, path); bpy.ops.render.render(write_still=True)
shot(-30, 30, "preview_0.png"); shot(120, 15, "preview_1.png")
shot(-30, 35, "T_Icon_bandage.png", ortho=10.5, res=1024, transparent=True)
