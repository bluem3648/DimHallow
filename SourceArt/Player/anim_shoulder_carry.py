"""Player shoulder carry: a heavy load (an offering, a sack, a downed teammate)
slung over the left shoulder. Upper body only, spine_01 and up; the game lays it
over the walking legs, so the legs here stay in the rest pose.

The left arm hooks over the front half of the load, the right hand steadies it
from across the chest, the trunk hunches and leans away from the weight. A slow
breathing heave makes it a 2 s loop.

Run in a Blender session that has SKM_Manny_Simple.fbx imported as armature
"root" (rest offset baked, pelvis over the origin) with its mesh "Body":
  exec(open(r"...\\SourceArt\\Player\\anim_shoulder_carry.py", encoding="utf-8").read())
Set EXPORT = True (or pass -- --export on the command line) to write
A_Player_ShoulderCarry.fbx next to this script.
Character faces -Y, left is +X. Poses are built in armature space.
"""
import bpy, math, os, sys
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__)) if "__file__" in globals() else r"D:\Unreal_Project\project-temp\SourceArt\Player"
EXPORT = globals().get("EXPORT", "--export" in sys.argv)

FPS = 30
CYCLE = 2.0            # s per breath
HUNCH = 12.0           # deg forward lean spread over the spine
LEAN = 7.0             # deg; trunk tips away from the loaded left shoulder
LOAD_TWIST = 5.0       # deg; the loaded shoulder rides a little back
SHRUG = 9.0            # deg; left clavicle lifts under the load
BREATH = 1.6           # deg of spine heave per breath
HEAD_TILT = 14.0        # deg; head tips away from the load
L_HAND = (0.22, -0.24, 1.60)   # m; left hand on top of the load's front half, near the neck
L_WRIST_BEND = 25.0            # deg; how far the top hand tips from the forearm over the load
R_HAND = (0.16, -0.30, 1.42)   # m; right hand steadying it from across the chest
LOAD_AT = (0.25, 0.0, 1.50)   # m; preview prop centre, on the left shoulder

arm = bpy.data.objects["root"]
P = arm.pose.bones
B = arm.data.bones
scene = bpy.context.scene

KEYED = ["spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01", "neck_02", "head"] + \
	[b + s for s in ("_l", "_r") for b in ("clavicle", "upperarm", "lowerarm", "hand")]
SPINE = ["spine_01", "spine_02", "spine_03", "spine_04", "spine_05"]


def upd():
	bpy.context.view_layer.update()


def rx(deg): return Matrix.Rotation(math.radians(deg), 3, "X")   # + = lean forward (-Y)
def ry(deg): return Matrix.Rotation(math.radians(deg), 3, "Y")   # + = tip toward -X (right)
def rz(deg): return Matrix.Rotation(math.radians(deg), 3, "Z")


def rotate(name, R, pivot=None):
	pb = P[name]
	m = pb.matrix.copy()
	h = m.to_translation() if pivot is None else Vector(pivot)
	pb.matrix = Matrix.Translation(h) @ R.to_4x4() @ Matrix.Translation(-h) @ m
	upd()


def aim(name, child, want_dir):
	cur = P[child].head - P[name].head
	rotate(name, cur.rotation_difference(Vector(want_dir).normalized()).to_matrix())


def reset_pose():
	for pb in P:
		pb.matrix_basis = Matrix.Identity(4)
	upd()


def arm_ik(side, target, pole):
	"""Two-bone IK: wrist on `target`, elbow bent toward `pole` (a direction)."""
	up = (B["lowerarm_" + side].head_local - B["upperarm_" + side].head_local).length
	fo = (B["hand_" + side].head_local - B["lowerarm_" + side].head_local).length
	sh = P["upperarm_" + side].head
	d = Vector(target) - sh
	reach = min(d.length, (up + fo) * 0.999)
	n = d.normalized()
	a = (up ** 2 - fo ** 2 + reach ** 2) / (2 * reach)
	h = math.sqrt(max(0.0, up ** 2 - a ** 2))
	pv = Vector(pole).normalized()
	perp = (pv - n * pv.dot(n)).normalized()
	elbow = sh + n * a + perp * h
	aim("upperarm_" + side, "lowerarm_" + side, elbow - sh)
	aim("lowerarm_" + side, "hand_" + side, sh + n * reach - elbow)


def hand(side, fingers, palm):
	"""Point the hand's fingers along `fingers` and turn the palm toward `palm`."""
	aim("hand_" + side, "middle_metacarpal_" + side, fingers)
	pb = P["hand_" + side]
	f = (P["middle_metacarpal_" + side].head - pb.head).normalized()
	# Palm normal from the hand's side axis: index knuckle minus pinky knuckle
	across = (P["index_metacarpal_" + side].head - P["pinky_metacarpal_" + side].head).normalized()
	cur = f.cross(across) if side == "l" else across.cross(f)
	want = Vector(palm)
	want = (want - f * want.dot(f)).normalized()
	cur = (cur - f * cur.dot(f)).normalized()
	ang = cur.angle(want)
	if cur.cross(want).dot(f) < 0:
		ang = -ang
	rotate("hand_" + side, Matrix.Rotation(ang, 3, f))


def curl(side, deg):
	"""Close the fingers round the load."""
	for fng in ("index", "middle", "ring", "pinky"):
		for i in ("01", "02", "03"):
			n = "%s_%s_%s" % (fng, i, side)
			if n in P:
				# Mannequin finger bones close toward the palm about their local +Z
				P[n].matrix_basis = Matrix.Rotation(math.radians(deg), 4, "Z")
	upd()


def pose(frame):
	reset_pose()
	t = (frame / FPS) / CYCLE * 2 * math.pi
	breath = (1 - math.cos(t)) * 0.5
	for i, n in enumerate(SPINE):
		w = 1.0 / len(SPINE)
		rotate(n, rx(HUNCH * w + BREATH * w * (1 - breath)) @ ry(LEAN * w) @ rz(-LOAD_TWIST * w))
	rotate("clavicle_l", ry(-SHRUG - 1.5 * breath))
	rotate("neck_01", rx(-HUNCH * 0.6))
	rotate("head", ry(HEAD_TILT) @ rx(-4.0))
	heave = Vector((0, 0, 0.012 * breath))
	arm_ik("l", Vector(L_HAND) + heave, (1.0, -0.3, -0.2))
	# The forearm hooks over the load from the outside; the hand carries on along it and only tips a little over the top,
	# so the wrist stays nearly straight; the palm lies on the load below it
	fore = (P["hand_l"].head - P["lowerarm_l"].head).normalized()
	over = Vector((-1.0, 0.0, -0.6)).normalized()
	fingers = fore.slerp(over, L_WRIST_BEND / max(1.0, math.degrees(fore.angle(over))))
	hand("l", fingers, (0.2, 0.0, -1.0))
	arm_ik("r", Vector(R_HAND) + heave, (-1.0, 0.2, -0.6))
	hand("r", (0.9, -0.2, 0.25), (0.3, 1.0, 0.1))
	curl("l", 45)
	curl("r", 30)


def place_preview_load():
	o = bpy.data.objects.get("SM_Item_Offering")
	if not o:
		return
	o.rotation_euler = (0, math.radians(-12), math.radians(90))
	o.location = LOAD_AT


def bake(name, frames):
	scene.render.fps = FPS
	scene.frame_start, scene.frame_end = 0, frames
	for pb in P:
		pb.rotation_mode = "QUATERNION"
	arm.animation_data_create()
	act = bpy.data.actions.get(name) or bpy.data.actions.new(name)
	arm.animation_data.action = act
	for f in range(frames + 1):
		scene.frame_set(f)
		pose(f)
		for n in KEYED + [b for b in P.keys() if any(b.startswith(x) for x in ("index_", "middle_", "ring_", "pinky_"))]:
			P[n].keyframe_insert("rotation_quaternion", frame=f)
			P[n].keyframe_insert("location", frame=f)
	print("[anim]", name, "keyed", frames + 1, "frames", flush=True)
	return act


def export(act, blend_path, fbx_path):
	"""Save the preview .blend, then export the FBX for Unreal (centimeters baked in).
	Leaves the armature scaled to centimeters: reopen the saved .blend to keep posing."""
	bpy.ops.wm.save_as_mainfile(filepath=blend_path, copy=True)
	body = bpy.data.objects["Body"]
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


place_preview_load()
act = bake("A_Player_ShoulderCarry", int(CYCLE * FPS))
scene.frame_set(0)
if EXPORT:
	export(act, os.path.join(HERE, "Player_ShoulderCarry.blend"), os.path.join(HERE, "A_Player_ShoulderCarry.fbx"))
