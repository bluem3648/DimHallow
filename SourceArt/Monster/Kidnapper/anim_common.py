"""Shared helpers for the Kidnapper's procedural animations (anim_walk.py, anim_grab.py).

Poses are built in armature space (aim and rotate bones about their heads), so
the mannequin's odd local bone axes never matter. Character faces -Y, left is +X.
"""
import bpy, math
from mathutils import Matrix, Vector

arm = bpy.data.objects["root"]
body = bpy.data.objects["SK_Kidnapper"]
P = arm.pose.bones
D = arm.data.bones
scene = bpy.context.scene

REST_ANKLE = {s: D["foot_" + s].head_local.copy() for s in "lr"}
REST_FOOT = {s: D["foot_" + s].matrix_local.to_3x3() for s in "lr"}
THIGH = (D["calf_l"].head_local - D["thigh_l"].head_local).length
SHIN = (D["foot_l"].head_local - D["calf_l"].head_local).length
FOOT = (D["ball_l"].head_local - D["foot_l"].head_local).length

KEYED = ["pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01", "neck_02", "head"] + \
	[b + s for s in ("_l", "_r") for b in ("thigh", "calf", "foot", "clavicle", "upperarm", "lowerarm", "hand")]


def upd():
	bpy.context.view_layer.update()


def rx(deg): return Matrix.Rotation(math.radians(deg), 3, "X")   # + = lean forward (-Y)
def ry(deg): return Matrix.Rotation(math.radians(deg), 3, "Y")
def rz(deg): return Matrix.Rotation(math.radians(deg), 3, "Z")
def smooth(s): return s * s * (3 - 2 * s)


def rotate(name, R, pivot=None):
	pb = P[name]
	m = pb.matrix.copy()
	h = m.to_translation() if pivot is None else pivot
	pb.matrix = Matrix.Translation(h) @ R.to_4x4() @ Matrix.Translation(-h) @ m
	upd()


def aim(name, child, want_dir):
	cur = P[child].head - P[name].head
	rotate(name, cur.rotation_difference(Vector(want_dir).normalized()).to_matrix())


def reset_pose():
	for pb in P:
		pb.matrix_basis = Matrix.Identity(4)
	upd()


def move_pelvis(offset):
	pb = P["pelvis"]
	pb.matrix = Matrix.Translation(Vector(offset)) @ pb.matrix
	upd()


def leg(side, y, z, pitch, max_reach=0.97, x=0.0):
	"""Two-bone IK: ankle at its rest spot + (x, y, z), toes pitched down by `pitch` deg.

	`x` widens the stance, away from the body on each side.
	Out of reach (a long trailing step): the heel comes up and the foot rolls
	onto the toes instead of the leg locking straight in the air.
	"""
	ankle = REST_ANKLE[side] + Vector(((x if side == "l" else -x), y, z))
	hip = P["thigh_" + side].head
	d = ankle - hip
	reach_max = (THIGH + SHIN) * max_reach
	flat = Vector((d.x, d.y, 0)).length
	if d.length > reach_max and flat < reach_max:
		lift = -math.sqrt(reach_max ** 2 - flat ** 2) - d.z
		ankle.z += lift
		pitch += math.degrees(math.asin(min(1.0, lift / FOOT)))
	d = ankle - hip
	reach = min(d.length, (THIGH + SHIN) * 0.999)
	d = d.normalized() * reach
	# Knee in the plane of hip, ankle and the forward pole.
	a = (THIGH ** 2 - SHIN ** 2 + reach ** 2) / (2 * reach)
	hgt = math.sqrt(max(0.0, THIGH ** 2 - a ** 2))
	pole = Vector((0, -1, 0))
	perp = (pole - d.normalized() * pole.dot(d.normalized())).normalized()
	knee = hip + d.normalized() * a + perp * hgt
	aim("thigh_" + side, "calf_" + side, knee - hip)
	aim("calf_" + side, "foot_" + side, hip + d - knee)
	pb = P["foot_" + side]
	h = pb.head.copy()
	pb.matrix = Matrix.Translation(h) @ (rx(pitch) @ REST_FOOT[side]).to_4x4()
	upd()


def bake(name, fps, frames, pose):
	"""Key KEYED bones on frames 0..frames, pose(frame) builds each pose. Returns the action."""
	scene.render.fps = fps
	scene.frame_start, scene.frame_end = 0, frames
	for pb in P:
		pb.rotation_mode = "QUATERNION"
	arm.animation_data_create()
	act = bpy.data.actions.new(name)
	arm.animation_data.action = act
	for f in range(frames + 1):
		scene.frame_set(f)
		pose(f)
		for n in KEYED:
			P[n].keyframe_insert("rotation_quaternion", frame=f)
			P[n].keyframe_insert("location", frame=f)
	print("[anim]", name, "keyed", frames + 1, "frames", flush=True)
	return act


def export(act, blend_path, fbx_path):
	"""Save the preview .blend, then export the FBX for Unreal (centimeters baked in)."""
	bpy.ops.wm.save_as_mainfile(filepath=blend_path, copy=True)
	for o in scene.objects:
		o.select_set(o in (arm, body))
	bpy.context.view_layer.objects.active = arm
	# UE ignores the armature node's 100x unit scale on animation import, so bone
	# translations in meters play back 100x too small. Bake centimeters into the
	# rest pose and the location keys, then export without unit scaling.
	arm.scale = (100, 100, 100)
	upd()
	bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
	for fc in [f for l in act.layers for st in l.strips for cb in st.channelbags for f in cb.fcurves]:
		if fc.data_path.endswith(".location"):
			for k in fc.keyframe_points:
				k.co.y *= 100
				k.handle_left.y *= 100
				k.handle_right.y *= 100
	bpy.ops.export_scene.fbx(
		filepath=fbx_path, use_selection=True,
		object_types={"ARMATURE", "MESH"}, apply_unit_scale=False, apply_scale_options="FBX_SCALE_NONE",
		axis_forward="-Z", axis_up="Y", mesh_smooth_type="FACE", add_leaf_bones=False,
		primary_bone_axis="Y", secondary_bone_axis="X", use_armature_deform_only=False,
		bake_anim=True, bake_anim_use_all_bones=True, bake_anim_use_nla_strips=False,
		bake_anim_use_all_actions=False, bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0.0)
	print("[anim] exported", fbx_path, flush=True)
