# Preview only: a small point-and-stick ragdoll, to judge how a punched AltarDigger tumbles. The game uses Unreal's own physics asset instead.
import bpy, numpy as np
from mathutils import Matrix, Vector, Quaternion

REST = {
	'N': (0, -.085, .225), 'S': (0, -.010, .232), 'K': (0, -.060, .160), 'shl': (.042, -.080, .212), 'shr': (-.042, -.080, .212),
	'P': (0, .150, .222), 'Q': (0, .075, .235), 'G': (0, .120, .180), 'hpl': (.035, .145, .205), 'hpr': (-.035, .145, .205),
	'H': (0, -.125, .248), 'nose': (0, -.235, .215), 'top': (0, -.150, .330), 'el': (.060, -.140, .290), 'er': (-.060, -.140, .290),
}
for s, k in (('l', 1), ('r', -1)):
	REST.update({'elb' + s: (.084 * k, .010, .114), 'wri' + s: (.099 * k, -.062, .050), 'fin' + s: (.128 * k, -.175, .012),
		'kne' + s: (.052 * k, .115, .122), 'hoc' + s: (.049 * k, .190, .068), 'toe' + s: (.062 * k, .125, .008)})
SETS = {'front': ('N', 'S', 'K', 'shl', 'shr'), 'rear': ('P', 'Q', 'G', 'hpl', 'hpr'), 'head': ('H', 'nose', 'top', 'el', 'er')}

def fit(names, pos):
	a = np.array([REST[n] for n in names]); b = np.array([pos[n] for n in names]); ca, cb = a.mean(0), b.mean(0)
	u, _, vt = np.linalg.svd((a - ca).T @ (b - cb)); d = np.sign(np.linalg.det(vt.T @ u.T)); r = vt.T @ np.diag([1, 1, d]) @ u.T
	return Matrix(r.tolist())

def simulate(rig, start, frames, velocity, spin, fps=30, sub=16):
	"""start: bone name -> armature-space matrix of the pose the blow lands on"""
	owner = {'N': 'spine_02', 'S': 'spine_02', 'K': 'spine_02', 'P': 'pelvis', 'Q': 'pelvis', 'G': 'pelvis', 'H': 'head', 'nose': 'head', 'top': 'head', 'el': 'head', 'er': 'head'}
	for s in 'lr': owner.update({'sh' + s: 'spine_02', 'hp' + s: 'pelvis', 'elb' + s: 'lowerarm_' + s, 'wri' + s: 'hand_' + s, 'fin' + s: 'hand_' + s, 'kne' + s: 'calf_' + s, 'hoc' + s: 'foot_' + s, 'toe' + s: 'foot_' + s})
	names = list(REST); ix = {n: i for i, n in enumerate(names)}
	rest = {b.name: b.matrix_local for b in rig.data.bones}
	x = np.array([(start[owner[n]] @ rest[owner[n]].inverted() @ Vector(REST[n]))[:] for n in names]); r0 = np.array([REST[n] for n in names])
	c = x.mean(0); v = np.array(velocity) + np.cross(np.array(spin), x - c)
	rad = np.array([.045 if n in ('N', 'S', 'K', 'P', 'Q', 'G') else .030 if n in ('H', 'nose', 'shl', 'shr', 'hpl', 'hpr') else .012 for n in names])
	inv = np.array([.6 if n in owner and owner[n] in ('spine_02', 'pelvis', 'head') else 1.6 for n in names])
	con = []
	def link(a, b, k, lo=1., hi=1.):
		d = np.linalg.norm(r0[ix[a]] - r0[ix[b]]); con.append((ix[a], ix[b], d * lo, d * hi, k))
	for g in SETS.values():
		for i, a in enumerate(g):
			for b in g[i + 1:]: link(a, b, 1.)
	link('S', 'Q', 1.); link('N', 'H', 1.)
	for a in ('N', 'K', 'shl', 'shr'):
		for b in ('P', 'G', 'hpl', 'hpr'): link(a, b, .5, .88, 1.08)
	for a in ('nose', 'top', 'el', 'er'):
		for b in ('shl', 'shr', 'K', 'S'): link(a, b, .5, .72, 1.18)
	for s in 'lr':
		o = 'r' if s == 'l' else 'l'
		for a, b in (('sh', 'elb'), ('elb', 'wri'), ('wri', 'fin'), ('hp', 'kne'), ('kne', 'hoc'), ('hoc', 'toe')): link(a + s, b + s, 1.)
		link('sh' + s, 'wri' + s, .6, .75, 1.30); link('elb' + s, 'fin' + s, .6, .75, 1.08); link('hp' + s, 'hoc' + s, .6, .70, 1.25); link('kne' + s, 'toe' + s, .6, .75, 1.35)
		link('elb' + s, 'S', .3, .75, 1.6); link('elb' + s, 'sh' + o, .3, .80, 1.6); link('kne' + s, 'Q', .3, .75, 1.6); link('kne' + s, 'hp' + o, .3, .80, 1.5)
	dt = 1. / fps / sub; g = np.array([0, 0, -9.81]); out = []
	for f in range(frames):
		out.append({n: x[ix[n]].copy() for n in names})
		for _ in range(sub):
			v += g * dt; v *= 1 - .25 * dt; p = x + v * dt; hit = np.zeros(len(names), bool)
			for _ in range(10):
				for a, b, lo, hi, k in con:
					d = p[b] - p[a]; l = np.linalg.norm(d) + 1e-9; t = min(max(l, lo), hi)
					if t != l:
						q = d * ((l - t) / l * k / (inv[a] + inv[b])); p[a] += q * inv[a]; p[b] -= q * inv[b]
				low = p[:, 2] < rad; hit |= low; p[low, 2] = rad[low]
			nv = (p - x) / dt
			# ground: a little bounce, and friction that eats the slide
			vz = v[:, 2].copy(); nv[hit, 2] = np.maximum(nv[hit, 2], np.where(vz[hit] < -.8, -vz[hit] * .28, 0))
			sp = np.linalg.norm(nv[:, :2], axis=1) + 1e-9; keep = np.maximum(0, 1 - 7.5 * dt / sp); nv[hit, :2] *= keep[hit][:, None]
			x, v = p, nv
	return out

def to_rows(rig, states):
	"""Turns point positions into the per-bone transforms write_action takes"""
	rest = {b.name: b.matrix_local for b in rig.data.bones}; rows = []
	kept = [b for b in rig.data.bones if b.use_deform or b.name == 'root']
	for f, pos in enumerate(states):
		R = {'root': Matrix.Identity(3)}
		F, B, H = (fit(SETS[k], pos).to_quaternion() for k in ('front', 'rear', 'head'))
		R['pelvis'] = B.to_matrix(); R['spine_01'] = B.slerp(F, .5).to_matrix(); R['spine_02'] = F.to_matrix(); R['neck_01'] = F.slerp(H, .5).to_matrix(); R['head'] = H.to_matrix()
		R['jaw'] = R['head'] @ Matrix.Rotation(np.radians(14 + 7 * np.sin(f * 1.1) * np.exp(-f / 25)), 3, 'X')
		for s in 'lr':
			for bone, par, a, b in (('upperarm', 'spine_02', 'sh', 'elb'), ('lowerarm', 'upperarm', 'elb', 'wri'), ('hand', 'lowerarm', 'wri', 'fin'), ('thigh', 'pelvis', 'hp', 'kne'), ('calf', 'thigh', 'kne', 'hoc'), ('foot', 'calf', 'hoc', 'toe')):
				base = R[par if par in R else par + '_' + s]; want = Vector(pos[b + s] - pos[a + s]); was = base @ (Vector(REST[b + s]) - Vector(REST[a + s]))
				R[bone + '_' + s] = was.rotation_difference(want).to_matrix() @ base
		row = {}
		for b in kept:
			n = b.name; q = b.parent.name if b.parent else None
			r = R.get(n) or R[q]; R[n] = r
			if q: basis = (R[q] @ rest[q].to_3x3() @ (rest[q].inverted() @ rest[n]).to_3x3()).inverted() @ (r @ rest[n].to_3x3())
			else: basis = Matrix.Identity(3)
			m = basis.to_4x4()
			if n == 'pelvis':
				at = Vector(pos['P']) + r @ (rest[n].translation - Vector(REST['P'])); m.translation = rest[n].to_3x3().inverted() @ (at - rest[n].translation)
			row[n] = m
		rows.append(row)
	return rows
