"""Turn the raw Meshy Kidnapper (≈2M tris) into a game mesh.

Decimates a copy to TARGET_TRIS, gives it fresh UVs and bakes the raw model's
base color, ORM (R=AO 1, G=roughness, B=metallic) and tangent normal onto it.
Normal is baked DirectX-style (green flipped) for Unreal.

Usage:
  blender -b Kidnapper_Meshy_raw.blend --python process_meshy.py -- [--tris 60000] [--head-tris 25000] [--res 2048] [--head-texel 2.5]
Outputs next to this script:
  Kidnapper_Meshy.blend, SM_Kidnapper_Meshy.fbx, Textures/T_Kidnapper_{BaseColor,ORM,Normal}.png
"""
import bpy, os, sys, time

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
def arg(name, default):
	return type(default)(argv[argv.index(name) + 1]) if name in argv else default

TARGET_TRIS = arg("--tris", 60000)
RES = arg("--res", 2048)
HEAD_BOTTOM = arg("--head-bottom", 1.36)    # m; below the beard tip
HEAD_HALF_WIDTH = arg("--head-width", 0.22)  # m; keeps the shoulders out
HEAD_TRIS = arg("--head-tris", 25000)         # of TARGET_TRIS, spent on head + beard
HEAD_TEXEL = arg("--head-texel", 2.5)        # head UV scale vs body
SRC = "Kidnapper_Meshy"
HERE = os.path.dirname(os.path.abspath(__file__))
TEX_DIR = os.path.join(HERE, "Textures")
os.makedirs(TEX_DIR, exist_ok=True)
t0 = time.time()
def log(*a):
	print(f"[{time.time() - t0:6.1f}s]", *a, flush=True)

scene = bpy.context.scene
for ob in list(scene.objects):
	if ob.name != SRC:
		bpy.data.objects.remove(ob)
high = bpy.data.objects[SRC]
high.name = "Kidnapper_High"
tris = sum(len(p.vertices) - 2 for p in high.data.polygons)
log("high tris", tris)

# --- low poly -------------------------------------------------------------
low = high.copy()
low.data = high.data.copy()
low.name = "SM_Kidnapper_Meshy"
low.data.name = "SM_Kidnapper_Meshy"
scene.collection.objects.link(low)
# The generator splits vertices along its UV seams; weld them first or the
# decimator tears the surface open along every seam.
import bmesh
bm = bmesh.new()
bm.from_mesh(low.data)
before = len(bm.verts)
bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
bm.to_mesh(low.data)
bm.free()
log("welded verts", before, "->", len(low.data.vertices))
def head_weight(co):
	"""1 on the head and beard (face is what players see up close), 0 elsewhere."""
	if abs(co.x) > HEAD_HALF_WIDTH:
		return 0.0
	return min(1.0, max(0.0, (co.z - HEAD_BOTTOM) / 0.06))

def is_head(face):
	return head_weight(face.calc_center_median()) > 0.5

def count_tris(ob):
	return sum(len(p.vertices) - 2 for p in ob.data.polygons)

def keep_part(ob, head):
	"""Delete the faces that belong to the other part."""
	bm = bmesh.new()
	bm.from_mesh(ob.data)
	bmesh.ops.delete(bm, geom=[f for f in bm.faces if is_head(f) != head], context="FACES")
	bm.to_mesh(ob.data)
	bm.free()

def decimate(ob, target):
	dec = ob.modifiers.new("Decimate", "DECIMATE")
	dec.decimate_type = "COLLAPSE"
	dec.ratio = min(1.0, target / count_tris(ob))
	dec.use_collapse_triangulate = True
	bpy.context.view_layer.objects.active = ob
	for o in scene.objects:
		o.select_set(o == ob)
	bpy.ops.object.modifier_apply(modifier=dec.name)

# Head and body get separate triangle budgets so the face keeps its detail.
head = low.copy()
head.data = low.data.copy()
scene.collection.objects.link(head)
keep_part(head, True)
keep_part(low, False)
log("high head tris", count_tris(head), "body", count_tris(low))
decimate(head, HEAD_TRIS)
decimate(low, TARGET_TRIS - HEAD_TRIS)
for o in scene.objects:
	o.select_set(o in (low, head))
bpy.context.view_layer.objects.active = low
bpy.ops.object.join()
bm = bmesh.new()
bm.from_mesh(low.data)
bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4)
bm.to_mesh(low.data)
bm.free()
log("low tris", count_tris(low))

# Fresh UVs: decimation wrecks the generator's UV islands.
while low.data.uv_layers:
	low.data.uv_layers.remove(low.data.uv_layers[0])
low.data.uv_layers.new(name="UVMap")
bpy.ops.object.mode_set(mode="EDIT")
bpy.ops.mesh.select_all(action="SELECT")
bpy.ops.uv.smart_project(angle_limit=1.15, island_margin=0.006, area_weight=0.0)
# Enlarge the head islands so the head gets HEAD_TEXEL x the body's texel
# density; pack_islands keeps relative island sizes and re-places them.
bm = bmesh.from_edit_mesh(low.data)
uv = bm.loops.layers.uv.active
head_faces = [f for f in bm.faces if is_head(f)]
for f in head_faces:
	for l in f.loops:
		l[uv].uv *= HEAD_TEXEL
bmesh.update_edit_mesh(low.data)
bpy.ops.uv.select_all(action="SELECT")
bpy.ops.uv.pack_islands(margin=0.006, rotate=True, scale=True)
log("head faces", len(head_faces))
bpy.ops.object.mode_set(mode="OBJECT")
bpy.ops.object.shade_smooth()
log("uv done")

# --- low material with bake targets ---------------------------------------
def new_image(name, non_color):
	img = bpy.data.images.new(name, RES, RES, alpha=False, float_buffer=False)
	img.colorspace_settings.name = "Non-Color" if non_color else "sRGB"
	img.filepath_raw = os.path.join(TEX_DIR, name + ".png")
	img.file_format = "PNG"
	return img

imgs = {
	"BaseColor": new_image("T_Kidnapper_BaseColor", False),
	"ORM": new_image("T_Kidnapper_ORM", True),
	"Normal": new_image("T_Kidnapper_Normal", True),
}
low_mat = bpy.data.materials.new("M_Kidnapper")
low_mat.use_nodes = True
low.data.materials.clear()
low.data.materials.append(low_mat)
lnt = low_mat.node_tree
bake_node = lnt.nodes.new("ShaderNodeTexImage")

# --- high material: emission switch for color passes ----------------------
hmat = high.data.materials[0]
hnt = hmat.node_tree
bsdf = next(n for n in hnt.nodes if n.type == "BSDF_PRINCIPLED")
out = next(n for n in hnt.nodes if n.type == "OUTPUT_MATERIAL")
def src_socket(input_name):
	return bsdf.inputs[input_name].links[0].from_socket
base_sock = src_socket("Base Color")
rough_sock = src_socket("Roughness")
metal_sock = src_socket("Metallic")
emit = hnt.nodes.new("ShaderNodeEmission")
comb = hnt.nodes.new("ShaderNodeCombineColor")
comb.inputs[0].default_value = 1.0
hnt.links.new(rough_sock, comb.inputs[1])
hnt.links.new(metal_sock, comb.inputs[2])

# --- bake -----------------------------------------------------------------
try:
	scene.render.engine = "CYCLES"
except TypeError as e:
	log("engine", e)
cprefs = bpy.context.preferences.addons["cycles"].preferences
for dev_type in ("OPTIX", "CUDA", "HIP", "ONEAPI"):
	try:
		cprefs.compute_device_type = dev_type
		cprefs.get_devices()
		if any(d.type == dev_type for d in cprefs.devices):
			for d in cprefs.devices:
				d.use = d.type == dev_type
			scene.cycles.device = "GPU"
			log("gpu", dev_type)
			break
	except TypeError:
		continue
scene.cycles.samples = 4
bk = scene.render.bake
bk.use_selected_to_active = True
bk.cage_extrusion = 0.03
bk.max_ray_distance = 0.1
bk.margin = 16

for ob in scene.objects:
	ob.select_set(ob in (high, low))
bpy.context.view_layer.objects.active = low
lnt.nodes.active = bake_node

def bake(kind, pass_type, **kw):
	bake_node.image = imgs[kind]
	bpy.ops.object.bake(type=pass_type, **kw)
	imgs[kind].save()
	log("baked", kind)

hnt.links.new(base_sock, emit.inputs["Color"])
hnt.links.new(emit.outputs[0], out.inputs["Surface"])
bake("BaseColor", "EMIT")
hnt.links.new(comb.outputs[0], emit.inputs["Color"])
bake("ORM", "EMIT")
hnt.links.new(bsdf.outputs[0], out.inputs["Surface"])
bake("Normal", "NORMAL", normal_space="TANGENT", normal_r="POS_X", normal_g="NEG_Y", normal_b="POS_Z")

# --- final low material (Blender preview; DirectX normal shown flipped) ---
lnt.nodes.remove(bake_node)
lbsdf = next(n for n in lnt.nodes if n.type == "BSDF_PRINCIPLED")
def tex(kind):
	n = lnt.nodes.new("ShaderNodeTexImage")
	n.image = imgs[kind]
	return n
lnt.links.new(tex("BaseColor").outputs[0], lbsdf.inputs["Base Color"])
sep = lnt.nodes.new("ShaderNodeSeparateColor")
lnt.links.new(tex("ORM").outputs[0], sep.inputs[0])
lnt.links.new(sep.outputs[1], lbsdf.inputs["Roughness"])
lnt.links.new(sep.outputs[2], lbsdf.inputs["Metallic"])
# Flip the DirectX green back to OpenGL for the Blender preview only.
nsep = lnt.nodes.new("ShaderNodeSeparateColor")
lnt.links.new(tex("Normal").outputs[0], nsep.inputs[0])
inv = lnt.nodes.new("ShaderNodeMath")
inv.operation = "SUBTRACT"
inv.inputs[0].default_value = 1.0
lnt.links.new(nsep.outputs[1], inv.inputs[1])
ncomb = lnt.nodes.new("ShaderNodeCombineColor")
lnt.links.new(nsep.outputs[0], ncomb.inputs[0])
lnt.links.new(inv.outputs[0], ncomb.inputs[1])
lnt.links.new(nsep.outputs[2], ncomb.inputs[2])
nmap = lnt.nodes.new("ShaderNodeNormalMap")
lnt.links.new(ncomb.outputs[0], nmap.inputs["Color"])
lnt.links.new(nmap.outputs[0], lbsdf.inputs["Normal"])

# --- save -----------------------------------------------------------------
bpy.data.objects.remove(high)
for img in list(bpy.data.images):
	if img.users == 0:
		bpy.data.images.remove(img)
low.location = (0, 0, 0)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "Kidnapper_Meshy.blend"), copy=True)
for ob in scene.objects:
	ob.select_set(ob == low)
bpy.ops.export_scene.fbx(
	filepath=os.path.join(HERE, "SM_Kidnapper_Meshy.fbx"),
	use_selection=True, object_types={"MESH"}, apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE",
	axis_forward="-Z", axis_up="Y", mesh_smooth_type="FACE", use_tspace=True, path_mode="STRIP",
	add_leaf_bones=False)  # same settings as MapGen/Tools/mapgen_blender.py: imports at cm scale
log("done")
