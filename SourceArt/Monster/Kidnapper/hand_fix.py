"""Relax the Kidnapper's splayed, straight fingers (mesh edit, no bones needed).

The generated model holds its fingers fanned out and stiff. Each finger (the
mesh pieces below the finger web, found by connectivity) is turned toward the
hand's mean finger direction and then bent along a smooth arc toward the body.
Used by rig_kidnapper.py before the bones are fitted, so the bones and skin
weights follow the new hand shape.
"""
import math
import numpy as np

HAND_X = 0.5         # m; |x| beyond this is the hand (A-pose, hands hang low)
FINGER_WEB = 0.95    # m; fingers separate below this height
FINGER_CLOSE = 0.8   # 0..1 share of each finger's splay that is removed
FINGER_CURL = 30.0   # deg; curl over the finger length, toward the body


def _rot(axis, rad):
	a = np.asarray(axis, float)
	n = np.linalg.norm(a)
	if n < 1e-9:
		return np.eye(3)
	a = a / n
	k = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]])
	return np.eye(3) + math.sin(rad) * k + (1 - math.cos(rad)) * k @ k


def _components(mesh, verts):
	adj = {i: [] for i in verts}
	for e in mesh.edges:
		a, b = e.vertices
		if a in adj and b in adj:
			adj[a].append(b)
			adj[b].append(a)
	seen, out = set(), []
	for i in verts:
		if i in seen:
			continue
		stack, comp = [i], []
		seen.add(i)
		while stack:
			j = stack.pop()
			comp.append(j)
			for k in adj[j]:
				if k not in seen:
					seen.add(k)
					stack.append(k)
		out.append(np.array(comp))
	return [c for c in out if len(c) >= 10]


def _arc(points, axis, length, bend, angle):
	"""Bend points (relative to the knuckle) along a uniform arc of `angle` rad."""
	u = np.clip(points @ axis / length, 0, None)
	off = points - np.outer(u * length, axis)
	out = np.empty_like(points)
	for i in range(len(points)):
		th = angle * u[i]
		steps = (np.arange(16) + 0.5) / 16 * th
		centre = sum(_rot(bend, t) @ axis for t in steps) * (u[i] * length / 16)
		out[i] = centre + _rot(bend, th) @ off[i]
	return out


def relax_fingers(mesh, close=FINGER_CLOSE, curl=FINGER_CURL, web=FINGER_WEB):
	"""Edit mesh vertex positions in place (object space = world, Z up, front -Y)."""
	co = np.array([v.co[:] for v in mesh.vertices])
	new = co.copy()
	count = 0
	for s in (1, -1):
		fingers = _components(mesh, set(np.where((co[:, 0] * s > HAND_X) & (co[:, 2] < web))[0].tolist()))
		info = []
		for c in fingers:
			p = co[c]
			knuckle = p[p[:, 2] > p[:, 2].max() - 0.012].mean(0)
			tip = p[p[:, 2].argmin()]
			length = np.linalg.norm(tip - knuckle)
			info.append((c, knuckle, (tip - knuckle) / length, length))
		mean = np.mean([d for _, _, d, _ in info], 0)
		mean /= np.linalg.norm(mean)
		for c, knuckle, d, length in info:
			splay = math.acos(max(-1.0, min(1.0, float(d @ mean))))
			r = _rot(np.cross(d, mean), splay * close)
			p = (co[c] - knuckle) @ r.T
			# Arms hang with the thumbs forward, so the palms face the body:
			# curl about the front-back axis toward -x on the left, +x on the right.
			new[c] = _arc(p, r @ d, length, (0.0, 1.0, 0.0), math.radians(s * curl)) + knuckle
		count += len(fingers)
	for v, p in zip(mesh.vertices, new):
		v.co = p
	mesh.update()
	return count
