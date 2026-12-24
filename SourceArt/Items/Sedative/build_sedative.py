"""Builds SM_Item_Sedative: an amber pill bottle with a ridged white cap and a paper label, standing on +Z, pivot at its centre.
UVs follow make_sedative_textures.py. blender -b --python build_sedative.py"""
import bpy, bmesh, math, os
HERE = os.path.dirname(os.path.abspath(__file__))
SEG = 32
RB, H = 2.7, 9.0            # cm, body radius and height (1.5x a real bottle so it can be found on the ground)
RN, HN = 2.35, 0.8          # neck
RC, HC, RIDGE = 2.9, 2.4, 0.12  # cap
RL, L0, L1 = RB + 0.03, 1.4, 7.6  # label
TOTAL = H + HN + HC - 0.3
Z0 = -TOTAL / 2
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.scale_length = 0.01
bm = bmesh.new(); uv = bm.loops.layers.uv.new("UVMap")
def ring(rad, z, n=SEG, ridge=0.0):
    return [bm.verts.new(((rad + (ridge if i % 2 else 0)) * math.cos(2 * math.pi * i / n), (rad + (ridge if i % 2 else 0)) * math.sin(2 * math.pi * i / n), Z0 + z)) for i in range(n)]
def band(a, b, rect, wrap=True):
    """Quads between two rings; rect = (u0, v0, u1, v1) in image space (v from top)"""
    u0, v0, u1, v1 = rect; n = len(a)
    for i in range(n):
        j = (i + 1) % n; f = bm.faces.new((a[i], a[j], b[j], b[i]))
        s0, s1 = i / n, (i + 1) / n
        for l, (s, t) in zip(f.loops, ((s0, 0), (s1, 0), (s1, 1), (s0, 1))):
            l[uv].uv = (u0 + s * (u1 - u0), 1 - (v0 + (1 - t) * (v1 - v0)))
def cap_disc(ringv, centre_z, rect, up):
    c = bm.verts.new((0, 0, Z0 + centre_z)); n = len(ringv); u0, v0, u1, v1 = rect
    for i in range(n):
        j = (i + 1) % n; vs = (c, ringv[i], ringv[j]) if up else (c, ringv[j], ringv[i])
        f = bm.faces.new(vs)
        for l in f.loops:
            x, y = l.vert.co.x / (RC * 2) + 0.5, l.vert.co.y / (RC * 2) + 0.5
            l[uv].uv = (u0 + x * (u1 - u0), 1 - (v0 + y * (v1 - v0)))
AMBER = (0.0, 0.5, 0.5, 1.0); CAP = (0.5, 0.5, 1.0, 1.0); LABEL = (0.0, 0.0, 1.0, 0.5)
# 몸통: 바닥 모서리 둥글게, 라벨 아래·위는 호박색
b0 = ring(RB - 0.4, 0.0); b1 = ring(RB, 0.4); b2 = ring(RB, L0)
cap_disc(b0, 0.0, AMBER, False); band(b0, b1, AMBER); band(b1, b2, AMBER)
b3 = ring(RB, L1); band(b2, b3, AMBER)          # 라벨 밑 몸통(라벨이 살짝 떠서 덮음)
b4 = ring(RB, H - 0.4); band(b3, b4, AMBER)
b5 = ring(RN + 0.1, H); band(b4, b5, AMBER)
n0 = ring(RN, H + 0.05); band(b5, n0, AMBER)
# 뚜껑: 아래 테, 세로 홈, 윗면
c0 = ring(RN, H + HN - 0.3); band(n0, c0, AMBER)
c1 = ring(RC, H + HN - 0.3, ridge=RIDGE); band(c0, c1, CAP)
c2 = ring(RC, H + HN + HC - 0.6, ridge=RIDGE); band(c1, c2, CAP)
c3 = ring(RC - 0.25, TOTAL); band(c2, c3, CAP)
cap_disc(c3, TOTAL, CAP, True)
# 라벨: 몸통보다 살짝 큰 고리. 안쪽 면 없이 바깥만
l0 = ring(RL, L0); l1 = ring(RL, L1); band(l0, l1, LABEL)
bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
me = bpy.data.meshes.new("SM_Item_Sedative"); bm.to_mesh(me); bm.free()
o = bpy.data.objects.new("SM_Item_Sedative", me); bpy.context.scene.collection.objects.link(o)
for p in me.polygons: p.use_smooth = True
bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
bpy.ops.object.shade_auto_smooth(angle=math.radians(40))
bpy.ops.export_scene.fbx(filepath=os.path.join(HERE, "SM_Item_Sedative.fbx"), use_selection=True, object_types={"MESH"}, axis_forward="-Y", axis_up="Z",
                         apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE", bake_anim=False, mesh_smooth_type="FACE", use_tspace=False, use_mesh_modifiers=True)
print("SEDATIVE tris", sum(len(p.vertices) - 2 for p in me.polygons), "height", TOTAL)
# 미리보기 렌더
mat = bpy.data.materials.new("M"); mat.use_nodes = True; nt = mat.node_tree; bsdf = nt.nodes["Principled BSDF"]
tex = nt.nodes.new("ShaderNodeTexImage"); tex.image = bpy.data.images.load(os.path.join(HERE, "T_Sedative_BC.png"))
nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"]); bsdf.inputs["Roughness"].default_value = 0.5
me.materials.append(mat)
sc = bpy.context.scene; sc.render.engine = "BLENDER_EEVEE_NEXT" if "BLENDER_EEVEE_NEXT" in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties["engine"].enum_items] else "BLENDER_EEVEE"
sc.render.resolution_x, sc.render.resolution_y = 900, 900
w = bpy.data.worlds.new("W"); sc.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.05, 0.06, 1)
for loc, e in (((20, -25, 25), 40000), ((-25, -10, 10), 12000), ((0, 25, 15), 15000)):
    ld = bpy.data.lights.new("L", "POINT"); ld.energy = e; lo = bpy.data.objects.new("L", ld); lo.location = loc; sc.collection.objects.link(lo)
for k, (az, el) in enumerate(((-75, 8), (35, 8), (-75, 45))):
    cd = bpy.data.cameras.new("C"); cd.lens = 85; co = bpy.data.objects.new("C", cd); sc.collection.objects.link(co); sc.camera = co
    a, e = math.radians(az), math.radians(el); dist = 55
    co.location = (dist * math.cos(e) * math.sin(a), -dist * math.cos(e) * math.cos(a), dist * math.sin(e))
    tr = co.constraints.new("TRACK_TO"); tr.target = o; tr.track_axis = "TRACK_NEGATIVE_Z"; tr.up_axis = "UP_Y"
    sc.render.filepath = os.path.join(HERE, "preview_%d.png" % k); bpy.ops.render.render(write_still=True)
# 인벤토리 아이콘: 투명 배경, 라벨 앞면이 보이게 살짝 기울여 꽉 채웁니다
sc.render.film_transparent = True; sc.render.image_settings.color_mode = "RGBA"; sc.render.resolution_x = sc.render.resolution_y = 1024
cd = bpy.data.cameras.new("I"); cd.type = "ORTHO"; cd.ortho_scale = 15.5; co = bpy.data.objects.new("I", cd); sc.collection.objects.link(co); sc.camera = co
a, e = math.radians(-75), math.radians(18); co.location = (60 * math.cos(e) * math.sin(a), -60 * math.cos(e) * math.cos(a), 60 * math.sin(e))
tr = co.constraints.new("TRACK_TO"); tr.target = o; tr.track_axis = "TRACK_NEGATIVE_Z"; tr.up_axis = "UP_Y"
o.rotation_euler = (0, math.radians(-14), 0)
sc.render.filepath = os.path.join(HERE, "T_Icon_sedative.png"); bpy.ops.render.render(write_still=True)
