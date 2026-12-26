# Editor Python: gives SK_AltarDigger its ragdoll bodies and lighter LODs. Run again after re-importing the mesh.
#   UnrealEditor-Cmd.exe Dimhallow.uproject -run=pythonscript -script="<this file>"
import unreal

F = '/Game/Monster/AltarDigger/'
mesh = unreal.load_asset(F + 'SK_AltarDigger')
physics = unreal.load_asset(F + 'SK_AltarDigger_PhysicsAsset')
# bone, bone its capsule reaches to (None: a ball), radius in cm
parts = [('pelvis', 'spine_01', 4.5), ('spine_01', 'spine_02', 4.5), ('spine_02', 'neck_01', 5.0), ('head', None, 5.0)]
for s in ('_l', '_r'):
	parts += [('upperarm' + s, 'lowerarm' + s, 1.7), ('lowerarm' + s, 'hand' + s, 1.6), ('hand' + s, 'fingers' + s, 1.8),
		('thigh' + s, 'calf' + s, 2.2), ('calf' + s, 'foot' + s, 1.6), ('foot' + s, 'ball' + s, 1.4)]
made = unreal.RagdollAssetTools.build_ragdoll(mesh, [p[0] for p in parts], [p[1] or 'None' for p in parts], [p[2] for p in parts], 70.0, 40.0)
pairs = unreal.RagdollAssetTools.disable_self_collision(physics)
unreal.log('SETUP bodies %d of %d, pairs off %d' % (made, len(parts), pairs))
for line in unreal.RagdollAssetTools.describe_bodies(physics): unreal.log('SETUP ' + line)
if unreal.EditorSkeletalMeshLibrary.get_lod_count(mesh) < 3:
	unreal.log('SETUP lods made: %s' % unreal.EditorSkeletalMeshLibrary.regenerate_lod(mesh, 3))
unreal.log('SETUP lods %d vertices %s' % (unreal.EditorSkeletalMeshLibrary.get_lod_count(mesh), [unreal.EditorSkeletalMeshLibrary.get_num_verts(mesh, i) for i in range(unreal.EditorSkeletalMeshLibrary.get_lod_count(mesh))]))
unreal.EditorAssetLibrary.save_loaded_asset(physics); unreal.EditorAssetLibrary.save_loaded_asset(mesh)
