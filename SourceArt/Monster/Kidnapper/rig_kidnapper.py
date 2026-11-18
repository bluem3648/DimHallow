"""Skin the Kidnapper game mesh to the UE5 mannequin skeleton (SK_Mannequin).

The mannequin armature comes from SKM_Manny_Simple.fbx next to this script
(exported from the editor: SkeletalMeshActor -> level sequence -> export_fbx). Its bones are fitted to this body by moving
and rotating whole subtrees rigidly, so every bone keeps the mannequin's local
axes and mannequin animations play on the result without retargeting.

Usage:
  blender -b Kidnapper_Meshy.blend --python rig_kidnapper.py -- SKM_Manny_Simple.fbx
Outputs next to this script:
  Kidnapper_Rigged.blend, SK_Kidnapper.fbx  (import into UE with skeleton SK_Mannequin)
"""
import bpy, os, sys, math
import numpy as np
from mathutils import Matrix, Vector

argv = sys.argv[sys.argv.index("--") + 1:]
MANNY_FBX = argv[0]
HERE = os.path.dirname(os.path.abspath(__file__))
BODY = "SM_Kidnapper_Meshy"
HEAT_SCALE = 10.0   # bone heat only converges on the scaled-up copies
HEAD_HALF_WIDTH = 0.17  # m; head, beard and hat bobble, shoulders stay out
BEARD_BOTTOM = 1.34     # m; beard tip
BEARD_FRONT = 0.03      # m; beard = this far in front of the neck
TORSO_LEG_FADE = (0.0, 0.10)   # m above the hip joints; leg weights fade out over this
TORSO_ARM_FADE = (0.10, 0.17)  # m from the centre line; chest arm weights fade in over this

def log(*a):
	print("[rig]", *a, flush=True)

body = bpy.data.objects[BODY]
assert body.matrix_world == Matrix.Identity(4), "hand_fix works in object space"
sys.path.insert(0, HERE)
import hand_fix
log("fingers relaxed", hand_fix.relax_fingers(body.data))
V = np.array([body.matrix_world @ v.co for v in body.data.vertices])

# --- import the mannequin armature ---------------------------------------
before = set(bpy.data.objects)
bpy.ops.import_scene.fbx(filepath=MANNY_FBX, automatic_bone_orientation=False, ignore_leaf_bones=False)
new = [o for o in bpy.data.objects if o not in before]
arm = next(o for o in new if o.type == "ARMATURE")
bpy.context.view_layer.update()
for o in bpy.context.scene.objects:
	o.select_set(o == arm)
bpy.context.view_layer.objects.active = arm
bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM")
for o in new:
	if o is not arm:
		bpy.data.objects.remove(o)
bpy.context.view_layer.update()
pel = arm.matrix_world @ arm.data.bones["pelvis"].head_local
arm.location.x -= pel.x
arm.location.y -= pel.y
# Bake the import's cm->m scale into the bones: object transforms are not
# reliable here (the 0.01 scale was dropped on entering edit mode), and the
# export below (FBX_SCALE_NONE, tested) imports into Unreal at 180 cm; the
# FBX_SCALE_ALL / UNITS variants came in 100x too small or too large.
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
arm.name = "root"          # exported as the root bone
arm.data.name = "SK_Kidnapper_Armature"
W = arm.matrix_world.copy()
Wi = W.inverted()
log("armature", tuple(round(v, 3) for v in arm.dimensions))

bpy.context.view_layer.objects.active = arm
for o in bpy.context.scene.objects:
	o.select_set(o == arm)
bpy.ops.object.mode_set(mode="EDIT")
eb = arm.data.edit_bones

def head(name):
	return W @ eb[name].head

def subtree(name):
	out, stack = [], [eb[name]]
	while stack:
		b = stack.pop()
		out.append(b)
		stack.extend(b.children)
	return out

def move_subtree(name, target):
	"""Translate a bone and all its descendants so its head lands on target (world)."""
	d = Wi.to_3x3() @ (Vector(target) - head(name))
	for b in subtree(name):
		b.transform(Matrix.Translation(d), scale=False, roll=False)

def rotate_subtree(name, pivot, rot):
	"""Rotate a subtree rigidly about a world pivot (keeps every bone's local axes)."""
	p = Wi @ Vector(pivot)
	r = (Wi.to_3x3() @ rot.to_3x3() @ W.to_3x3()).to_4x4()
	m = Matrix.Translation(p) @ r @ Matrix.Translation(-p)
	for b in subtree(name):
		b.transform(m, scale=False, roll=True)

def aim_subtree(name, child, target):
	"""Rotate the subtree about its head so `child`'s head points at target, then stretch to it."""
	h = head(name)
	cur = head(child) - h
	want = Vector(target) - h
	rotate_subtree(name, h, cur.rotation_difference(want).to_matrix().to_4x4())
	move_subtree(child, target)

def slice_centroid(axis, value, half, mask):
	sel = mask & (np.abs(V[:, axis] - value) < half)
	if sel.sum() < 8:
		return None
	return Vector(V[sel].mean(axis=0))

# --- spine, neck and head: follow the torso centre line ------------------
torso = np.abs(V[:, 0]) < 0.14
# Neck and head ride along with spine_05: the beard would drag a centroid forward.
for name in ["spine_01", "spine_02", "spine_03", "spine_04", "spine_05"]:
	h = head(name)
	c = slice_centroid(2, h.z, 0.015, torso)
	if c is not None:
		move_subtree(name, (0.0, c.y, h.z))
log("spine fitted")

# --- legs ------------------------------------------------------------------
for s, side in ((1, "l"), (-1, "r")):
	leg = (V[:, 0] * s > 0.01) & (V[:, 2] < 0.9)
	knee = slice_centroid(2, head("calf_" + side).z, 0.02, leg)
	ankle = slice_centroid(2, head("foot_" + side).z + 0.03, 0.02, leg)
	ankle = Vector((ankle.x, ankle.y, head("foot_" + side).z))
	aim_subtree("thigh_" + side, "calf_" + side, knee)
	aim_subtree("calf_" + side, "foot_" + side, ankle)
	log("leg", side, tuple(round(v, 3) for v in knee), tuple(round(v, 3) for v in ankle))

# --- arms: trace the sleeve centre line out to the finger tips ------------
for s, side in ((1, "l"), (-1, "r")):
	sh = head("upperarm_" + side)
	region = (V[:, 0] * s > abs(sh.x) + 0.06) & (V[:, 2] > 0.75)
	pts = V[region]
	tip_x = np.abs(pts[:, 0]).max()
	line = [sh]
	for x in np.arange(abs(sh.x) + 0.08, tip_x - 0.01, 0.02):
		c = slice_centroid(0, x * s, 0.01, region)
		if c is not None:
			line.append(c)
	seg = [(line[i + 1] - line[i]).length for i in range(len(line) - 1)]
	total = sum(seg)
	def at(dist):
		for i, l in enumerate(seg):
			if dist <= l:
				return line[i].lerp(line[i + 1], dist / l)
			dist -= l
		return line[-1]
	upper = (head("lowerarm_" + side) - sh).length
	lower = (head("hand_" + side) - head("lowerarm_" + side)).length
	hand = (W @ eb["middle_03_" + side].tail - head("hand_" + side)).length
	scale = (total - hand) / (upper + lower)
	elbow, wrist = at(upper * scale), at((upper + lower) * scale)
	aim_subtree("upperarm_" + side, "lowerarm_" + side, elbow)
	aim_subtree("lowerarm_" + side, "hand_" + side, wrist)
	# Point the hand along the rest of the centre line (towards the finger tips).
	tip = line[-1]
	cur = (W @ eb["middle_01_" + side].head) - wrist
	rotate_subtree("hand_" + side, wrist, cur.rotation_difference(tip - wrist).to_matrix().to_4x4())
	log("arm", side, "scale", round(scale, 3), tuple(round(v, 3) for v in elbow), tuple(round(v, 3) for v in wrist))

# --- IK helper bones copy their targets (as on the mannequin) -------------
def copy_frame(dst, src):
	eb[dst].matrix = eb[src].matrix.copy()
	eb[dst].length = eb[src].length if eb[dst].length == 0 else eb[dst].length
for side in ("l", "r"):
	copy_frame("ik_foot_" + side, "foot_" + side)
	copy_frame("ik_hand_" + side, "hand_" + side)
copy_frame("ik_hand_gun", "hand_r")
bpy.ops.object.mode_set(mode="OBJECT")

# --- skin ------------------------------------------------------------------
# Same as the mannequin: IK targets and the two helper bones carry no skin.
NON_DEFORM = ("ik_", "center_of_mass", "interaction")
for b in arm.data.bones:
	b.use_deform = not b.name.startswith(NON_DEFORM)

def select_only(*objs, active=None):
	for o in bpy.context.scene.objects:
		o.select_set(o in objs)
	bpy.context.view_layer.objects.active = active or objs[0]

# Bone heat finds no solution at all on a 1.8 m character (Blender's solver
# breaks down at small scales), so solve on copies scaled up HEAT_SCALE times
# and copy the weights back by vertex index (same topology).
body.parent = None
heat_body = body.copy()
heat_body.data = body.data.copy()
heat_arm = arm.copy()
heat_arm.data = arm.data.copy()
for o, src in ((heat_body, body), (heat_arm, arm)):
	bpy.context.scene.collection.objects.link(o)
	o.parent = None
	o.location = src.location * HEAT_SCALE
	o.rotation_euler = src.rotation_euler
	o.scale = src.scale * HEAT_SCALE
select_only(heat_body, heat_arm)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
bpy.context.view_layer.update()
select_only(heat_body, heat_arm, active=heat_arm)
bpy.ops.object.parent_set(type="ARMATURE_AUTO")
log("heat weighted", sum(1 for v in heat_body.data.vertices if any(g.weight > 1e-4 for g in v.groups)),
	"dims", tuple(round(x, 2) for x in heat_body.dimensions), tuple(round(x, 2) for x in heat_arm.dimensions), tuple(heat_arm.scale))

select_only(body, arm, active=arm)
bpy.ops.object.parent_set(type="ARMATURE_NAME")
dst = {g.name: g for g in body.vertex_groups}
src_names = {g.index: g.name for g in heat_body.vertex_groups}
for v in heat_body.data.vertices:
	for g in v.groups:
		if g.weight > 1e-4:
			dst[src_names[g.group]].add([v.index], g.weight, "REPLACE")
bpy.data.objects.remove(heat_body)
bpy.data.objects.remove(heat_arm)

# Anything the solver missed (tiny loose bits) takes the nearest deforming bone.
deform = [b for b in arm.data.bones if b.use_deform]
segs = [(b.name, W @ b.head_local, W @ b.tail_local) for b in deform]
fixed = 0
for v in body.data.vertices:
	if any(g.weight > 1e-4 for g in v.groups):
		continue
	p = body.matrix_world @ v.co
	best, bd = None, 1e9
	for name, a, b in segs:
		ab = b - a
		t = max(0.0, min(1.0, (p - a).dot(ab) / max(ab.length_squared, 1e-9)))
		d = (a + ab * t - p).length
		if d < bd:
			best, bd = name, d
	dst[best].add([v.index], 1.0, "REPLACE")
	fixed += 1
log("verts the heat solver missed", fixed, "of", len(body.data.vertices))

# Head, jaw and beard follow the head bone only. Heat weighting shares the
# beard and lower face with the chest and clavicles, so the jaw swung with the
# torso when walking. The neck blends neck_02 -> head; beard (in front of the
# neck, down to BEARD_BOTTOM) is rigid on the head.
bones = arm.data.bones
neck_top = (W @ bones["neck_02"].head_local).z - 0.02
head_z = (W @ bones["head"].head_local).z - 0.03
neck_y = (W @ bones["neck_02"].head_local).y
idx = {g.index: g for g in body.vertex_groups}
head_group = dst["head"]
moved = 0
for v in body.data.vertices:
	p = body.matrix_world @ v.co
	if abs(p.x) > HEAD_HALF_WIDTH:
		continue
	beard = BEARD_BOTTOM < p.z < head_z and p.y < neck_y - BEARD_FRONT
	w = 1.0 if beard else min(1.0, max(0.0, (p.z - neck_top) / (head_z - neck_top)))
	if w <= 0.0:
		continue
	for g in list(v.groups):
		if idx[g.group].name != "head":
			idx[g.group].add([v.index], g.weight * (1.0 - w), "REPLACE")
	cur = next((g.weight for g in v.groups if idx[g.group].name == "head"), 0.0)
	head_group.add([v.index], cur * (1.0 - w) + w, "REPLACE")
	moved += 1
log("verts bound to the head", moved)

# Bone heat leaks leg and arm weights into the chest (the torn coat over the
# ribs got ~22% thigh_r), so the ribs slid through the coat with every step.
# Above the hips, leg weights fade out; on the chest, arm weights fade out
# toward the centre. What is removed goes to the spine bone at that height.
LEG = ("thigh", "calf", "foot", "ball")
ARM = ("clavicle", "upperarm", "lowerarm", "hand", "thumb", "index", "middle", "ring", "pinky")
hip_z = (W @ bones["thigh_l"].head_local).z
shoulder_z = (W @ bones["upperarm_l"].head_local).z
spine = sorted(((W @ bones[n].head_local).z, n) for n in
	("pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05"))
def ramp(x, a, b):
	return min(1.0, max(0.0, (x - a) / (b - a)))
cleaned = 0
for v in body.data.vertices:
	p = body.matrix_world @ v.co
	leg_keep = 1.0 - ramp(p.z, hip_z + TORSO_LEG_FADE[0], hip_z + TORSO_LEG_FADE[1])
	arm_keep = 1.0 if p.z > shoulder_z - 0.05 else ramp(abs(p.x), *TORSO_ARM_FADE)
	removed = 0.0
	for g in list(v.groups):
		name = idx[g.group].name
		keep = leg_keep if name.startswith(LEG) else arm_keep if name.startswith(ARM) else 1.0
		if keep < 1.0 and g.weight > 0.0:
			removed += g.weight * (1.0 - keep)
			idx[g.group].add([v.index], g.weight * keep, "REPLACE")
	if removed > 1e-4:
		target = next((n for z, n in reversed(spine) if z <= p.z), "pelvis")
		cur = next((g.weight for g in v.groups if idx[g.group].name == target), 0.0)
		dst[target].add([v.index], cur + removed, "REPLACE")
		cleaned += 1
log("torso verts cleaned", cleaned)

bpy.context.view_layer.objects.active = body
for o in bpy.context.scene.objects:
	o.select_set(o == body)
bpy.ops.object.vertex_group_limit_total(group_select_mode="ALL", limit=4)
bpy.ops.object.vertex_group_normalize_all(group_select_mode="ALL", lock_active=False)
body.name = "SK_Kidnapper"
body.data.name = "SK_Kidnapper"

bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "Kidnapper_Rigged.blend"), copy=True)
for o in bpy.context.scene.objects:
	o.select_set(o in (body, arm))
bpy.ops.export_scene.fbx(
	filepath=os.path.join(HERE, "SK_Kidnapper.fbx"), use_selection=True,
	object_types={"ARMATURE", "MESH"}, apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE",
	axis_forward="-Z", axis_up="Y", mesh_smooth_type="FACE", use_tspace=True, path_mode="STRIP",
	add_leaf_bones=False, primary_bone_axis="Y", secondary_bone_axis="X",
	use_armature_deform_only=False, bake_anim=False)
log("done")
