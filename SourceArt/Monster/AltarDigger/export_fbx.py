# Writes SK_AltarDigger.fbx and one FBX per clip for Unreal, in centimetres with unscaled bones.
#   blender -b AltarDigger.blend --python export_fbx.py
import bpy, os
D = os.path.dirname(os.path.abspath(bpy.data.filepath)) + '/'
S = bpy.context.scene; rig = bpy.data.objects['AltarDigger_Rig']; mesh = bpy.data.objects['SM_AltarDigger']
S.unit_settings.system = 'METRIC'; S.unit_settings.scale_length = .01; S.render.fps = 30
if rig.animation_data: rig.animation_data.action = None
for pb in rig.pose.bones:
	for c in list(pb.constraints): pb.constraints.remove(c)
	pb.location = (0, 0, 0); pb.rotation_quaternion = (1, 0, 0, 0)
bpy.ops.object.select_all(action='DESELECT'); rig.select_set(True); bpy.context.view_layer.objects.active = rig
bpy.ops.object.mode_set(mode='EDIT')
for b in list(rig.data.edit_bones):
	if b.name.startswith(('ik_', 'pole_')): rig.data.edit_bones.remove(b)
bpy.ops.object.mode_set(mode='OBJECT')
mesh.select_set(True); rig.scale = (100,) * 3; bpy.context.view_layer.update()
bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
if mesh.dimensions.z < 1: mesh.data.transform(__import__('mathutils').Matrix.Scale(100, 4)); mesh.scale = (1, 1, 1)
for a in bpy.data.actions:
	for layer in a.layers:
		for strip in layer.strips:
			for bag in strip.channelbags:
				for fc in bag.fcurves:
					if fc.data_path.endswith('location'):
						for k in fc.keyframe_points: k.co.y *= 100; k.handle_left.y *= 100; k.handle_right.y *= 100
rig.name = 'Armature'  # Unreal drops a node of this name instead of adding it as an extra root bone
common = dict(use_selection=True, apply_unit_scale=True, apply_scale_options='FBX_SCALE_NONE', axis_forward='-Z', axis_up='Y', add_leaf_bones=False, use_armature_deform_only=False, path_mode='STRIP')
bpy.ops.export_scene.fbx(filepath=D + 'SK_AltarDigger.fbx', object_types={'ARMATURE', 'MESH'}, bake_anim=False, mesh_smooth_type='FACE', **common)
# Unreal's importer only recognises the skeleton when the skinned mesh comes along with the clip
for a in list(bpy.data.actions):
	if not a.name.startswith('A_AltarDigger_'): continue
	rig.animation_data.action = a; rig.animation_data.action_slot = a.slots[0]; S.frame_start, S.frame_end = (int(v) for v in a.frame_range)
	bpy.ops.export_scene.fbx(filepath=D + a.name + '.fbx', object_types={'ARMATURE', 'MESH'}, bake_anim=True, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False, bake_anim_simplify_factor=0, **common)
# read everything back
bpy.ops.wm.read_factory_settings(use_empty=True)
for f in sorted(os.listdir(D)):
	if f.endswith('.fbx') and f.startswith(('SK_', 'A_')):
		have = set(bpy.data.objects); acts = set(bpy.data.actions); bpy.ops.import_scene.fbx(filepath=D + f)
		for o in set(bpy.data.objects) - have:
			print('CHECK', f, o.name, o.type, [round(v, 3) for v in o.dimensions], 'scale', [round(v, 3) for v in o.scale], len(o.data.bones) if o.type == 'ARMATURE' else len(o.data.polygons), [tuple(a.frame_range) for a in set(bpy.data.actions) - acts])
