# Poses the AltarDigger rig frame by frame and bakes each clip to its own action on the deform bones. 30 fps, metres, faces -Y.
# Every clip stays in place: the game moves the capsule. SPEED is how fast each moving clip should travel to keep its feet still.
import bpy, math
from math import sin, cos, pi
from mathutils import Matrix, Vector, Euler, Quaternion

RIG = 'AltarDigger_Rig'
FPS = 30
SPEED = {}

def smooth(a, b, t):
	t = max(0., min(1., (t - a) / (b - a))); return t * t * (3 - 2 * t)

def curve(keys, t):
	"""Eased value between (time, value) keys; a value is a number or a tuple"""
	if t <= keys[0][0]: return keys[0][1]
	for (t0, a), (t1, b) in zip(keys, keys[1:]):
		if t <= t1:
			k = smooth(t0, t1, t)
			return tuple(x + (y - x) * k for x, y in zip(a, b)) if isinstance(a, tuple) else a + (b - a) * k
	return keys[-1][1]

class Poser:
	def __init__(self):
		self.rig = bpy.data.objects[RIG]
		self.rest = {b.name: b.matrix_local.to_3x3() for b in self.rig.data.bones}
	def clear(self):
		for pb in self.rig.pose.bones: pb.location = (0, 0, 0); pb.rotation_quaternion = (1, 0, 0, 0); pb.scale = (1, 1, 1)
	def set(self, name, loc=(0, 0, 0), rot=(0, 0, 0)):
		"""Moves a bone from rest by loc metres and rot degrees, both about the creature's own axes. +X rot tips the nose down"""
		R = self.rest[name]; pb = self.rig.pose.bones[name]
		pb.location = R.inverted() @ Vector(loc)
		pb.rotation_quaternion = (R.inverted() @ Euler([math.radians(a) for a in rot]).to_matrix() @ R).to_quaternion()

def step(phase, stride, lift, duty):
	"""Foot path of one cycle: planted and sliding back for duty of it, then swinging forward. Returns forward offset, height and swing 0-1"""
	phase %= 1.
	if phase < duty: return stride * (phase / duty - .5), 0., 0.
	k = (phase - duty) / (1 - duty); e = k * k * (3 - 2 * k)
	return stride * (.5 - e), lift * sin(pi * k), k

def clip_idle(p, t):
	# 60 frames: shallow breaths, the head ticks towards sounds, ears twitch
	w = 2 * pi * t; b = sin(w)
	p.set('pelvis', (0, 0, -.012 + .003 * b), (1.5 * b, 0, 0))
	p.set('spine_01', rot=(-1.5 * b, 0, 0)); p.set('spine_02', rot=(2 * b, 0, 0))
	look = curve([(0, 0.), (.18, 0.), (.23, 16.), (.46, 16.), (.50, -13.), (.74, -13.), (.82, 0.), (1, 0.)], t)
	tilt = curve([(0, 0.), (.18, 0.), (.24, 12.), (.46, 12.), (.51, -8.), (.74, -8.), (.82, 0.), (1, 0.)], t)
	p.set('neck_01', rot=(3 * b, 0, look * .4)); p.set('head', rot=(2 * b, tilt, look * .6))
	chatter = max(0., sin(2 * pi * t * 12)) * smooth(.52, .56, t) * (1 - smooth(.68, .72, t))
	p.set('jaw', rot=(3 + 7 * chatter, 0, 0))
	p.set('ear_l', rot=(0, 0, 14 * math.exp(-((t - .22) / .02) ** 2))); p.set('ear_r', rot=(0, 0, -14 * math.exp(-((t - .49) / .02) ** 2)))
	p.set('rope_01', rot=(3 * sin(w - .8), 2 * cos(w), 0))
	tap = max(0., sin(2 * pi * t * 8)) * smooth(.24, .28, t) * (1 - smooth(.42, .46, t))
	p.set('fingers_l', rot=(-14 * tap, 0, 0))

def gait(p, t, stride, lift, duty, order, bob, crouch, sway, pitch):
	w = 2 * pi * t
	for name, side, ph in order:
		s = 1 if side == '_l' else -1; hand = name == 'hand'
		y, z, k = step(t + ph, stride, lift * (1.25 if hand else 1), duty)
		swing = sin(pi * k) if k else 0.
		p.set('ik_' + name + side, (s * (.006 + .012 * swing) if hand else 0, y, z), ((32 if hand else 26) * swing * (1 if k < .55 else .4), 0, 0))
		if hand: p.set('fingers' + side, rot=(-(26 * swing) if k > .5 else 20 * swing, 0, 0))
		else: p.set('ball' + side, rot=(-18 * swing, 0, 0))

def clip_crawl(p, t):
	# 18 frames: low diagonal scuttle
	gait(p, t, .150, .038, .56, (('hand', '_l', 0.), ('foot', '_r', .06), ('hand', '_r', .5), ('foot', '_l', .56)), 0, 0, 0, 0)
	w = 2 * pi * t
	p.set('pelvis', (.006 * sin(w), 0, -.030 + .005 * sin(2 * w)), (2 * sin(2 * w), 3 * sin(w), 8 * sin(w)))
	p.set('spine_01', rot=(3 * sin(2 * w + .5), 0, -7 * sin(w))); p.set('spine_02', rot=(4 * sin(2 * w + 1), -4 * sin(w), -8 * sin(w)))
	p.set('neck_01', rot=(-6, 0, 4 * sin(w + .4))); p.set('head', rot=(-4 - 4 * sin(2 * w + .6), 5 * sin(w), 5 * sin(w + .4)))
	p.set('jaw', rot=(6 + 4 * sin(2 * w), 0, 0))
	for s, e in (('_l', 1), ('_r', -1)): p.set('ear' + s, rot=(-14 + 5 * sin(2 * w - .8), 0, e * 5))
	p.set('rope_01', rot=(-14 * sin(2 * w - .6), 10 * sin(w - .5), 0))

def clip_run(p, t):
	# 12 frames: bounding gallop. Hands land together, then the hind legs swing past
	duty = .36; stride = .235; w = 2 * pi * t
	for side, s, d in (('_l', 1, 0.), ('_r', -1, .07)):
		y, z, k = step(t + d, stride, .070, duty); sw = sin(pi * k) if k else 0.
		p.set('ik_hand' + side, (s * .010 * sw, y, z), (55 * sw if k < .5 else 20 * sw, 0, 0)); p.set('fingers' + side, rot=(24 * sw if k < .5 else -28 * sw, 0, 0))
		y, z, k = step(t + d + .50, stride, .055, duty); sw = sin(pi * k) if k else 0.
		p.set('ik_foot' + side, (s * .016 * sw, y - .020, z), (40 * sw if k < .5 else -10 * sw, 0, 0)); p.set('ball' + side, rot=(-20 * sw, 0, 0))
	a = cos(w - .9)
	p.set('pelvis', (0, .004 * a, -.022 + .020 * sin(2 * w - 1.2)), (-9 * a, 0, 0))
	p.set('spine_01', rot=(9 * sin(w - .4), 0, 0)); p.set('spine_02', rot=(11 * sin(w - .2), 0, 0))
	p.set('neck_01', rot=(-6 - 6 * sin(w - .2), 0, 0)); p.set('head', rot=(-4 - 7 * sin(w), 0, 0))
	p.set('jaw', rot=(13 + 5 * sin(w), 0, 0))
	for s, e in (('_l', 1), ('_r', -1)): p.set('ear' + s, rot=(-32 + 9 * sin(w - 1), 0, e * 8))
	p.set('rope_01', rot=(-35 + 22 * sin(w - 1), 8 * sin(w), 0))

def clip_attack(p, t):
	# 27 frames, blow lands at frame 13: rears back, throws both hands up and slams them down
	f = t * 27
	body = curve([(0, (0., 0., -.012)), (6, (0., .045, -.035)), (10, (0., -.015, .035)), (13, (0., -.060, -.030)), (17, (0., -.055, -.034)), (27, (0., 0., -.012))], f)
	pit = curve([(0, 0.), (6, 7.), (10, -30.), (13, 12.), (17, 10.), (27, 0.)], f)
	p.set('pelvis', body, (pit, 0, 0))
	p.set('spine_01', rot=(curve([(0, 0.), (6, 6.), (10, -14.), (13, 10.), (17, 8.), (27, 0.)], f), 0, 0))
	p.set('spine_02', rot=(curve([(0, 0.), (6, 6.), (10, -14.), (13, 12.), (17, 9.), (27, 0.)], f), 0, 0))
	p.set('neck_01', rot=(curve([(0, 0.), (6, -8.), (10, 8.), (13, -16.), (17, -14.), (27, 0.)], f), 0, 0))
	p.set('head', rot=(curve([(0, 0.), (6, -6.), (10, 12.), (13, -18.), (17, -14.), (27, 0.)], f), 0, curve([(13, 0.), (15, 9.), (17, -8.), (19, 5.), (22, 0.)], f)))
	p.set('jaw', rot=(curve([(0, 3.), (6, 4.), (9, 20.), (12, 22.), (13, 5.), (16, 14.), (18, 4.), (27, 3.)], f), 0, 0))
	for s, e in (('_l', 1), ('_r', -1)):
		d = 0. if e > 0 else .6
		p.set('ik_hand' + s, curve([(5 + d, (0., 0., 0.)), (9 + d, (e * .020, -.020, .185)), (10.5 + d, (e * .015, -.055, .180)), (13, (e * -.018, -.075, 0.)), (18, (e * -.018, -.070, 0.)), (22, (e * -.008, -.035, .022)), (26, (0., 0., 0.))], f),
			(curve([(5, 0.), (9, -62.), (10.5, -50.), (13, 0.), (27, 0.)], f), 0, 0))
		p.set('fingers' + s, rot=(curve([(5, 0.), (9, -24.), (11, -18.), (13, 6.), (17, 10.), (22, 0.)], f), 0, 0))
		p.set('ear' + s, rot=(curve([(0, 0.), (6, -30.), (18, -26.), (27, 0.)], f), 0, e * 5))
	p.set('rope_01', rot=(curve([(0, 0.), (6, 10.), (10, -45.), (13, 30.), (16, -18.), (20, 8.), (27, 0.)], f), 0, 0))

def clip_emerge(p, t):
	# 54 frames: one hand, then the other, breaks the ground at z 0; it hauls itself out, then shakes the dirt off
	f = t * 54
	body = curve([(0, (0., .05, -.640)), (12, (0., .05, -.580)), (19, (0., .05, -.500)), (25, (0., .03, -.300)), (32, (0., 0., -.010)), (37, (0., 0., -.032)), (43, (0., 0., -.014)), (54, (0., 0., -.012))], f)
	pit = curve([(0, -55.), (19, -52.), (26, -34.), (33, -4.), (37, 6.), (43, 0.)], f)
	shake = sin(2 * pi * (f - 41) / 3.2) * smooth(40, 42, f) * (1 - smooth(47, 52, f))
	p.set('pelvis', body, (pit, 0, 3 * shake)); p.set('spine_01', rot=(0, 5 * shake, 0)); p.set('spine_02', rot=(0, 8 * shake, 3 * shake))
	p.set('neck_01', rot=(curve([(0, 24.), (18, 22.), (27, 8.), (33, -10.), (40, 0.)], f), 0, 0)); p.set('head', rot=(curve([(0, 24.), (18, 18.), (27, 6.), (33, -14.), (40, 6.), (50, 0.)], f), 16 * shake, 12 * shake))
	p.set('jaw', rot=(curve([(0, 2.), (24, 4.), (30, 20.), (36, 16.), (40, 4.), (54, 3.)], f), 0, 0))
	for s, e, d in (('_l', 1, 0.), ('_r', -1, 6.)):
		p.set('ik_hand' + s, curve([(0, (e * -.030, .060, -.330)), (5 + d, (e * -.030, .060, -.160)), (9 + d, (e * -.020, .030, .045)), (12 + d, (e * -.005, 0., 0.)), (54, (0., 0., 0.))], f), (curve([(0, -80.), (5 + d, -80.), (9 + d, -45.), (12 + d, 0.)], f), 0, 0))
		p.set('fingers' + s, rot=(curve([(0, 0.), (9 + d, -25.), (12 + d, 8.), (32, 12.), (38, 0.)], f), 0, 0))
		p.set('ik_foot' + s, curve([(0, (0., .03, -.640)), (20, (0., .03, -.500)), (28, (0., .01, -.200)), (32 + d * .4, (0., -.02, .030)), (35 + d * .4, (0., 0., 0.)), (54, (0., 0., 0.))], f), (curve([(0, 30.), (28, 30.), (35 + d * .4, 0.)], f), 0, 0))
		p.set('ear' + s, rot=(curve([(0, -40.), (28, -34.), (36, 0.)], f) + 12 * shake * e, 0, 14 * shake))
	p.set('rope_01', rot=(-20 * shake, 28 * shake, 0))

# frames at which each hand bites into the soil while burrowing; the preview throws its dirt on these
DIG = {'_l': (9, 17, 25, 33), '_r': (13, 21, 29, 37)}

def clip_burrow(p, t):
	# 72 frames: sniffs the ground, claws it open hand over hand, then dives in head first. The hind legs kick last. All of it ends below z 0
	f = t * 72
	dig = smooth(6, 10, f) * (1 - smooth(38, 44, f)); beat = sin(2 * pi * (f - 9) / 8)
	body = curve([(0, (0., 0., -.012)), (7, (0., .030, -.030)), (22, (0., -.005, -.012)), (36, (0., -.050, .010)), (43, (0., -.085, .020)), (50, (0., -.120, -.070)), (60, (0., -.140, -.330)), (72, (0., -.140, -.680))], f)
	pit = curve([(0, 0.), (7, 12.), (22, 20.), (36, 36.), (44, 58.), (52, 78.), (72, 84.)], f)
	wag = 7 * sin(2 * pi * (f - 44) / 7) * smooth(42, 46, f)
	p.set('pelvis', body, (pit, 0, 5 * beat * dig + wag))
	p.set('spine_01', rot=(curve([(0, 0.), (8, 5.), (36, 10.), (50, 4.), (72, 0.)], f), 0, -5 * beat * dig - wag)); p.set('spine_02', rot=(curve([(0, 0.), (8, 6.), (36, 12.), (50, 4.), (72, 0.)], f), 7 * beat * dig, -7 * beat * dig))
	p.set('neck_01', rot=(curve([(0, 0.), (6, 12.), (30, 6.), (40, 14.), (52, 0.)], f), 0, 5 * beat * dig)); p.set('head', rot=(curve([(0, 0.), (6, 14.), (12, -4.), (30, -6.), (40, 10.), (52, 0.)], f), 6 * beat * dig, 7 * beat * dig))
	p.set('jaw', rot=(curve([(0, 3.), (6, 4.), (14, 12.), (36, 14.), (42, 2.)], f), 0, 0))
	for s, e in (('_l', 1), ('_r', -1)):
		keys, turn, claw = [(0, (0., 0., 0.)), (5, (0., 0., 0.))], [(0, 0.), (5, 0.)], [(0, 0.), (5, 0.)]
		for n, b in enumerate(DIG[s]):
			d = .020 + .022 * n  # each stroke starts a little deeper in the hole
			keys += [(b - 2.5, (e * -.010, -.055, .075 - d * .5)), (b, (e * -.020, -.060, -d)), (b + 3, (e * .012, .055, -d - .015)), (b + 4.2, (e * .022, .075, .030))]
			turn += [(b - 2.5, -38.), (b, 10.), (b + 3, 62.), (b + 4.2, 40.)]; claw += [(b - 2.5, -26.), (b, 0.), (b + 3, 26.), (b + 4.2, -16.)]
		keys += [(46, (e * -.010, -.100, -.200)), (54, (e * .010, -.120, -.420)), (72, (e * .010, -.120, -.900))]; turn += [(46, 30.), (72, 60.)]; claw += [(46, 0.)]
		p.set('ik_hand' + s, curve(keys, f), (curve(turn, f), 0, 0)); p.set('fingers' + s, rot=(curve(claw, f), 0, 0))
		late = 0. if e > 0 else 2.5; kick = sin(2 * pi * (f - 45 - late) / 7) * smooth(45, 48, f)
		foot = curve([(0, (0., 0., 0.)), (40 + late, (0., 0., 0.)), (45 + late, (e * .010, .020, .060)), (51, (e * .010, -.020, .170)), (56, (e * .000, -.120, .080)), (61, (e * -.010, -.210, -.080)), (72, (e * -.010, -.260, -.480))], f)
		p.set('ik_foot' + s, (foot[0], foot[1] + .035 * kick, foot[2] + .030 * kick * (1 - smooth(60, 66, f))), (curve([(0, 0.), (40 + late, 0.), (45 + late, 45.), (52, 95.), (72, 120.)], f) + 22 * kick, 0, 0))
		p.set('ball' + s, rot=(curve([(34, 0.), (40 + late, -22.), (45 + late, 0.)], f) - 14 * kick, 0, 0))
		p.set('ear' + s, rot=(curve([(0, 0.), (7, -26.), (36, -34.), (46, -46.)], f) + 6 * beat * dig, 0, e * 6))
	p.set('rope_01', rot=(16 * sin(2 * pi * (f - 11) / 8) * dig, 14 * beat * dig, 0))

CLIPS = {
	'Idle': (clip_idle, 60, True), 'Crawl': (clip_crawl, 18, True), 'Run': (clip_run, 12, True),
	'Attack': (clip_attack, 27, False), 'Emerge': (clip_emerge, 54, False), 'Burrow': (clip_burrow, 72, False),
}
SPEED['Crawl'] = .150 / (.56 * 18 / FPS)
SPEED['Run'] = .235 / (.36 * 12 / FPS)

def bake_frames(rig, action_name, count, pose):
	"""Runs pose(i) for each frame, reads where the constraints put every bone and keys that as plain transforms"""
	bones = [b.name for b in rig.data.bones if b.use_deform or b.name == 'root']; parent = {n: rig.data.bones[n].parent.name if rig.data.bones[n].parent else None for n in bones}
	rest = {n: rig.data.bones[n].matrix_local.copy() for n in bones}; frames = []
	for i in range(count):
		pose(i); bpy.context.view_layer.update()
		m = {n: rig.pose.bones[n].matrix.copy() for n in bones}; row = {}
		for n in bones:
			q = parent[n]
			row[n] = (rest[q].inverted() @ rest[n]).inverted() @ (m[q].inverted() @ m[n]) if q else rest[n].inverted() @ m[n]
		frames.append(row)
	return write_action(rig, action_name, frames)

def write_action(rig, action_name, frames):
	old = bpy.data.actions.get(action_name)
	if old: bpy.data.actions.remove(old)
	act = bpy.data.actions.new(action_name); act.use_fake_user = True
	rig.animation_data_create(); rig.animation_data.action = act
	muted = [c for pb in rig.pose.bones for c in pb.constraints]
	last = {}
	for i, row in enumerate(frames):
		for n, m in row.items():
			pb = rig.pose.bones[n]; loc, q, _ = m.decompose()
			if n in last and last[n].dot(q) < 0: q.negate()
			last[n] = q; pb.location = loc; pb.rotation_quaternion = q; pb.scale = (1, 1, 1)
			pb.keyframe_insert('location', frame=i); pb.keyframe_insert('rotation_quaternion', frame=i)
	rig.animation_data.action = None
	return act

def set_constraints(rig, on):
	for pb in rig.pose.bones:
		for c in pb.constraints: c.mute = not on

def bake_all(only=None):
	"""Bakes every clip, or just the ones named in only"""
	p = Poser(); rig = p.rig; bpy.context.scene.render.fps = FPS
	if rig.animation_data: rig.animation_data.action = None
	for name, (fn, n, loop) in CLIPS.items():
		if only and name not in only: continue
		set_constraints(rig, True); p.clear(); worst = [0.]
		def pose(i):
			p.clear(); fn(p, i / n); bpy.context.view_layer.update()
			for low, tgt in (('hand', 'ik_hand'), ('foot', 'ik_foot')):
				for s in ('_l', '_r'): worst[0] = max(worst[0], (rig.pose.bones[low + s].head - rig.pose.bones[tgt + s].head).length)
		bake_frames(rig, 'A_AltarDigger_' + name, n + 1, pose)
		print(name, n, 'frames, limb falls short of its target by at most mm', round(worst[0] * 1000, 1), 'speed cm/s', round(SPEED.get(name, 0) * 100))
	p.clear(); set_constraints(rig, False)

if __name__ != 'lib':
	import os
	bake_all([n for n in os.environ.get('BAKE_ONLY', '').split(',') if n])
