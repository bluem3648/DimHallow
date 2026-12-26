# Builds the AltarDigger armature and skin weights on SM_AltarDigger. Run inside AltarDigger.blend (metres, faces -Y).
import bpy, numpy as np
from mathutils import Vector
from mathutils.kdtree import KDTree

MESH, UNCUT, RIG = 'SM_AltarDigger', 'AltarDigger_Uncut', 'AltarDigger_Rig'

# name: (head, tail, parent, deforms). Left side is +X; _r is mirrored
MID = {
	'root': ((0, 0, 0), (0, -.06, 0), None, False),
	'pelvis': ((0, .150, .222), (0, .075, .235), 'root', True),
	'spine_01': ((0, .075, .235), (0, -.010, .232), 'pelvis', True),
	'spine_02': ((0, -.010, .232), (0, -.085, .225), 'spine_01', True),
	'neck_01': ((0, -.085, .225), (0, -.125, .248), 'spine_02', True),
	'head': ((0, -.125, .248), (0, -.235, .225), 'neck_01', True),
	'jaw': ((0, -.150, .212), (0, -.235, .196), 'head', True),
	'rope_01': ((.016, -.116, .192), (.031, -.125, .142), 'neck_01', True),
}
SIDE = {
	'ear': ((.034, -.135, .288), (.080, -.140, .345), 'head', True),
	'upperarm': ((.042, -.080, .212), (.084, .010, .114), 'spine_02', True),
	'lowerarm': ((.084, .010, .114), (.099, -.062, .050), 'upperarm', True),
	'hand': ((.099, -.062, .050), (.113, -.125, .020), 'lowerarm', True),
	'fingers': ((.113, -.125, .020), (.130, -.185, .006), 'hand', True),
	'thigh': ((.035, .145, .205), (.052, .115, .122), 'pelvis', True),
	'calf': ((.052, .115, .122), (.049, .190, .068), 'thigh', True),
	'foot': ((.049, .190, .068), (.053, .160, .014), 'calf', True),
	'ball': ((.053, .160, .014), (.066, .115, .005), 'foot', True),
	'ik_hand': ((.099, -.062, .050), (.113, -.125, .020), 'root', False),
	'ik_foot': ((.049, .190, .068), (.053, .160, .014), 'root', False),
	'pole_arm': ((.120, .200, .130), (.120, .230, .130), 'root', False),
	'pole_leg': ((.060, -.080, .130), (.060, -.110, .130), 'root', False),
}

def build():
	for n in (RIG,):
		o = bpy.data.objects.get(n)
		if o: bpy.data.objects.remove(o)
	mesh = bpy.data.objects[MESH]
	for m in list(mesh.modifiers): mesh.modifiers.remove(m)
	mesh.vertex_groups.clear()
	arm = bpy.data.armatures.new(RIG); rig = bpy.data.objects.new(RIG, arm)
	bpy.context.scene.collection.objects.link(rig)
	bpy.ops.object.select_all(action='DESELECT'); rig.select_set(True); bpy.context.view_layer.objects.active = rig
	bpy.ops.object.mode_set(mode='EDIT')
	table = dict(MID)
	for n, (h, t, p, d) in SIDE.items():
		for s, k in (('_l', 1), ('_r', -1)):
			par = p + s if p in SIDE else p
			table[n + s] = ((h[0] * k, h[1], h[2]), (t[0] * k, t[1], t[2]), par, d)
	for n, (h, t, p, d) in table.items():
		b = arm.edit_bones.new(n); b.head = h; b.tail = t; b.use_deform = d
	for n, (h, t, p, d) in table.items():
		if p: arm.edit_bones[n].parent = arm.edit_bones[p]
		b = arm.edit_bones[n]
		b.align_roll(Vector((0, 0, 1)) if abs(b.vector.normalized().z) < .8 else Vector((0, -1, 0)))
	bpy.ops.object.mode_set(mode='OBJECT')

	# bone heat fails on small meshes: solve on copies ten times the size, then copy the weights back by index
	# the mouth cut leaves open edges that heat cannot solve either, so it runs on the uncut mesh
	src = bpy.data.objects[UNCUT]; mc = src.copy(); mc.data = src.data.copy(); mc.hide_set(False) if mc.name in bpy.context.view_layer.objects else None; rc = rig.copy(); rc.data = rig.data.copy()
	for o in (mc, rc): bpy.context.scene.collection.objects.link(o); o.scale = (10, 10, 10)
	bpy.ops.object.select_all(action='DESELECT'); mc.select_set(True); rc.select_set(True); bpy.context.view_layer.objects.active = rc
	bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
	bpy.ops.object.parent_set(type='ARMATURE_AUTO')
	names = [b.name for b in arm.bones if b.use_deform]; ix = {n: i for i, n in enumerate(names)}
	W = np.zeros((len(mc.data.vertices), len(names)))
	gn = {g.index: g.name for g in mc.vertex_groups}
	for v in mc.data.vertices:
		for g in v.groups:
			if gn[g.group] in ix: W[v.index, ix[gn[g.group]]] = g.weight
	for o in (mc, rc): bpy.data.objects.remove(o)
	tree = KDTree(len(src.data.vertices))
	for v in src.data.vertices: tree.insert(v.co, v.index)
	tree.balance(); W = W[[tree.find(v.co)[1] for v in mesh.data.vertices]]
	print('vertices heat left empty', int((W.sum(1) < 1e-4).sum()))

	P = np.array([v.co[:] for v in mesh.data.vertices]); x, y, z = P.T
	def ss(a, b, t):
		t = np.clip((t - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
	def pin(mask, bone):
		"""Moves the masked share of every weight onto one bone"""
		W[:] = W * (1 - mask)[:, None]; W[:, ix[bone]] += mask
	# fallback for anything heat missed: nearest bone
	for i in np.where(W.sum(1) < 1e-4)[0]:
		d = []
		for n in names:
			b = arm.bones[n]; a, e = np.array(b.head_local), np.array(b.tail_local); q = P[i]
			t = np.clip(np.dot(q - a, e - a) / np.dot(e - a, e - a), 0, 1); d.append(np.linalg.norm(q - a - t * (e - a)))
		W[i, int(np.argmin(d))] = 1
	W /= W.sum(1, keepdims=True)
	# left bones never pull the right side, and back again
	for n in names:
		if n.endswith('_l'): W[:, ix[n]] *= ss(-.006, .006, x)
		if n.endswith('_r'): W[:, ix[n]] *= ss(-.006, .006, -x)
	# limbs do not drag the ribs or the skull along
	for n in ('upperarm', 'thigh'):
		for s in ('_l', '_r'): W[:, ix[n + s]] *= 1 - .75 * ss(.215, .245, z)
	W /= np.maximum(W.sum(1, keepdims=True), 1e-6)
	# the skull, candle and burned eyes are bone: rigid. The knot of rope hangs lower and is left alone
	rope = ((z < .200) & (y > -.140)).astype(float)
	skull = (1 - ss(-.146, -.128, y)) * ss(.186, .196, z) * (1 - rope)
	skull = np.maximum(skull, ss(.262, .280, z) * (1 - ss(-.110, -.095, y)))
	pin(skull, 'head')
	# lower jaw: the side of the cut open_mouth.py marked, fading out behind the hinge
	low = np.zeros(len(P)); att = mesh.data.attributes['lower_jaw'].data
	for f in mesh.data.polygons:
		if att[f.index].value: low[list(f.vertices)] = 1
	behind = (y >= -.1681)
	low[behind] = ((1 - ss(.211, .220, z)) * (1 - ss(-.168, -.150, y)) * (z > .18))[behind]
	pin(low, 'jaw')
	for s, k in (('_l', 1), ('_r', -1)):
		pin(ss(.034, .050, x * k) * ss(.276, .292, z), 'ear' + s)
	# loose end of the rope
	hang = (1 - ss(.182, .196, z)) * (x > .014) * (x < .046) * (y < -.106) * (z > .130)
	pin(hang.astype(float), 'rope_01')
	# four influences, normalised
	order = np.argsort(-W, axis=1)[:, 4:]
	np.put_along_axis(W, order, 0, axis=1); W[W < .01] = 0; W /= W.sum(1, keepdims=True)
	for n in names:
		g = mesh.vertex_groups.new(name=n)
		for i in np.where(W[:, ix[n]] > 0)[0]: g.add([int(i)], float(W[i, ix[n]]), 'REPLACE')
	mesh.parent = rig; m = mesh.modifiers.new('Armature', 'ARMATURE'); m.object = rig

	# hands and feet follow targets, so planted ones stay on the ground
	for s in ('_l', '_r'):
		for low, end, tgt, pole in (('lowerarm', 'hand', 'ik_hand', 'pole_arm'), ('calf', 'foot', 'ik_foot', 'pole_leg')):
			c = rig.pose.bones[low + s].constraints.new('IK'); c.target = rig; c.subtarget = tgt + s; c.chain_count = 2
			c.pole_target = rig; c.pole_subtarget = pole + s
			# pick the pole angle that keeps the rest pose where it was
			best = None
			for deg in range(-180, 180, 3):
				c.pole_angle = np.radians(deg); bpy.context.view_layer.update()
				e = (rig.pose.bones[low + s].head - arm.bones[low + s].head_local).length
				if best is None or e < best[0]: best = (e, c.pole_angle)
			c.pole_angle = best[1]; print(low + s, 'rest error mm', round(best[0] * 1000, 2))
			r = rig.pose.bones[end + s].constraints.new('COPY_ROTATION'); r.target = rig; r.subtarget = tgt + s
	for pb in rig.pose.bones: pb.rotation_mode = 'QUATERNION'
	bpy.context.view_layer.update()
	return rig

build()
