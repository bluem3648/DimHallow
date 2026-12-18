"""Builds SM_Item_Crowbar: a red hexagonal wrecking bar. The shaft runs along +Z with the pivot where the hand grips it,
the gooseneck hook at the top curls toward +X (away from the holder) and ends in a flat claw; the bottom ends in a flat chisel.
blender -b --python build_crowbar.py"""
import bpy, bmesh, math, os
from mathutils import Vector
HERE = os.path.dirname(os.path.abspath(__file__))
R = 1.3                     # cm, hexagon corner radius (about 2.3 cm across the flats)
BOTTOM, TOP = -13.0, 46.0    # cm, straight shaft from the grip
HOOK_R = 2.6                 # cm, radius of the tight bend at the top
bpy.ops.wm.read_factory_settings(use_empty=True); bpy.context.scene.unit_settings.scale_length = 0.01

# centre line from the chisel tip to the claw tip, with how flat the bar is at each point (1 = hexagon)
pts = []
def add(p, flat=1.0, wide=1.0, size=1.0):
    pts.append((Vector(p), flat, wide, size))
CH = 6.0; bend = math.radians(24)
for k in range(6, 0, -1):     # 끌 모양 아래 끝: 뒤로 살짝 꺾이고 납작해짐
    t = k / 6; d = CH * t
    add((-math.sin(bend) * d, 0, BOTTOM - math.cos(bend) * d), 1 - 0.7 * t, 1 + 0.6 * t, 1 - 0.1 * t)
for z in (BOTTOM, BOTTOM + 6, 0.0, 15, 30, TOP - 4, TOP):
    add((0, 0, z))
cx = HOOK_R
ARC = 140                    # 짧고 급하게 꺾인 목
for k in range(1, 13):
    a = math.radians(180 - k * (ARC / 12)); add((cx + HOOK_R * math.cos(a), 0, TOP + HOOK_R * math.sin(a)))
tip = pts[-1][0]; tang = (pts[-1][0] - pts[-2][0]).normalized()
for k in range(1, 4):        # 꺾인 뒤 곧게 뻗는 짧은 목
    add(tip + tang * (2.0 * k))
tip = pts[-1][0]
for k in range(1, 3):        # 넓고 납작해지기 시작하는 노루발 뿌리
    t = k / 6; add(tip + tang * (4.5 * t), 1 - 0.7 * t, 1 + 0.9 * t, 1 - 0.05 * t)
B = Vector((0, 1, 0)); SEG = 6
split = pts[-1]; root = split[0]; sflat, swide = split[1], split[2]
# V자로 갈라진 두 갈래: 뿌리 안쪽에서 시작해 바깥으로 살짝 벌어지며 끝이 얇아짐
prongs = []
for side in (-1, 1):
    pp = []
    for k in range(0, 6):
        t = k / 5; c = root + tang * (-0.4 + 3.9 * t) + B * side * (R * swide * (0.5 + 0.25 * t))
        pp.append((c, sflat * (1 - 0.45 * t), swide * 0.42 * (1 - 0.35 * t), 1.0))
    prongs.append(pp)

bm = bmesh.new(); uv = bm.loops.layers.uv.new("UVMap")
def sweep(path, v_from, v_to):
    L = [0.0]
    for i in range(1, len(path)): L.append(L[-1] + (path[i][0] - path[i - 1][0]).length)
    rings = []
    for i, (p, flat, wide, size) in enumerate(path):
        a = path[max(i - 1, 0)][0]; b = path[min(i + 1, len(path) - 1)][0]; T = (b - a).normalized(); N = B.cross(T).normalized()
        rings.append([bm.verts.new(p + N * (math.cos(math.radians(30 + 60 * k)) * R * flat * size) + B * (math.sin(math.radians(30 + 60 * k)) * R * wide * size)) for k in range(SEG)])
    vv = [v_from + (v_to - v_from) * (l / L[-1]) for l in L]
    for i in range(len(rings) - 1):
        for k in range(SEG):
            j = (k + 1) % SEG; f = bm.faces.new((rings[i][k], rings[i][j], rings[i + 1][j], rings[i + 1][k]))
            for l, (u, v) in zip(f.loops, ((k / SEG, vv[i]), ((k + 1) / SEG, vv[i]), ((k + 1) / SEG, vv[i + 1]), (k / SEG, vv[i + 1]))): l[uv].uv = (u, v)
    for ring, v, rev in ((rings[0], vv[0], True), (rings[-1], vv[-1], False)):
        f = bm.faces.new(list(reversed(ring)) if rev else ring)
        for l in f.loops: l[uv].uv = (0.5, v)
sweep(pts, 0.995, 0.03)
for pp in prongs: sweep(pp, 0.03, 0.003)
bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
me = bpy.data.meshes.new("SM_Item_Crowbar"); bm.to_mesh(me); bm.free()
o = bpy.data.objects.new("SM_Item_Crowbar", me); bpy.context.scene.collection.objects.link(o)
bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
bpy.ops.object.shade_auto_smooth(angle=math.radians(40))
bpy.ops.export_scene.fbx(filepath=os.path.join(HERE, "SM_Item_Crowbar.fbx"), use_selection=True, object_types={"MESH"}, axis_forward="-Y", axis_up="Z",
                         apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE", bake_anim=False, mesh_smooth_type="FACE", use_tspace=False)
xs = [v.co.x for v in me.vertices]; zs = [v.co.z for v in me.vertices]
print("CROWBAR tris", sum(len(p.vertices) - 2 for p in me.polygons), "x", round(min(xs), 1), round(max(xs), 1), "z", round(min(zs), 1), round(max(zs), 1))

mat = bpy.data.materials.new("M"); mat.use_nodes = True; nt = mat.node_tree; bsdf = nt.nodes["Principled BSDF"]
tex = nt.nodes.new("ShaderNodeTexImage"); tex.image = bpy.data.images.load(os.path.join(HERE, "T_Crowbar_BC.png")); nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
orm = nt.nodes.new("ShaderNodeTexImage"); orm.image = bpy.data.images.load(os.path.join(HERE, "T_Crowbar_ORM.png")); orm.image.colorspace_settings.name = "Non-Color"
sep = nt.nodes.new("ShaderNodeSeparateColor"); nt.links.new(orm.outputs["Color"], sep.inputs[0])
nt.links.new(sep.outputs[1], bsdf.inputs["Roughness"]); nt.links.new(sep.outputs[2], bsdf.inputs["Metallic"]); me.materials.append(mat)
sc = bpy.context.scene; sc.render.engine = "BLENDER_EEVEE_NEXT" if "BLENDER_EEVEE_NEXT" in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties["engine"].enum_items] else "BLENDER_EEVEE"
w = bpy.data.worlds.new("W"); sc.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (0.25, 0.25, 0.28, 1)
for loc, e in (((60, -70, 80), 300000), ((-70, -30, 30), 90000), ((0, 70, 50), 110000)):
    ld = bpy.data.lights.new("L", "POINT"); ld.energy = e; lo = bpy.data.objects.new("L", ld); lo.location = loc; sc.collection.objects.link(lo)
centre = bpy.data.objects.new("Centre", None); centre.location = ((min(xs) + max(xs)) / 2, 0, (min(zs) + max(zs)) / 2); sc.collection.objects.link(centre)
def shot(az, el, path, ortho=None, res=900, transparent=False, dist=170):
    sc.render.resolution_x = sc.render.resolution_y = res; sc.render.film_transparent = transparent; sc.render.image_settings.color_mode = "RGBA" if transparent else "RGB"
    cd = bpy.data.cameras.new("C"); co = bpy.data.objects.new("C", cd); sc.collection.objects.link(co); sc.camera = co
    if ortho: cd.type = "ORTHO"; cd.ortho_scale = ortho
    else: cd.lens = 50
    a, e = math.radians(az), math.radians(el); c = centre.location
    co.location = (c.x + dist * math.cos(e) * math.sin(a), c.y - dist * math.cos(e) * math.cos(a), c.z + dist * math.sin(e))
    tr = co.constraints.new("TRACK_TO"); tr.target = centre; tr.track_axis = "TRACK_NEGATIVE_Z"; tr.up_axis = "UP_Y"
    sc.render.filepath = os.path.join(HERE, path); bpy.ops.render.render(write_still=True)
shot(-20, 15, "preview_0.png"); shot(75, 25, "preview_1.png"); centre.location = (HOOK_R, 0, TOP); shot(-50, 20, "preview_2.png", dist=45)
# 아이콘: 대각선으로 눕혀 칸을 꽉 채움
o.rotation_euler = (0, math.radians(-45), 0); centre.location = Vector((0, 0, 0)); bpy.context.view_layer.update()
ws = [o.matrix_world @ v.co for v in me.vertices]; centre.location = ((min(v.x for v in ws) + max(v.x for v in ws)) / 2, 0, (min(v.z for v in ws) + max(v.z for v in ws)) / 2)
w.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.05, 0.06, 1)
shot(-12, 18, "T_Icon_crowbar.png", ortho=58, res=1024, transparent=True)
