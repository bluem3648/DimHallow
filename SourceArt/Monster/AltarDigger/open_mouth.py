# Cuts the generated mesh along the tooth line, so the jaw can open instead of stretching the fused teeth.
# Run once on SM_AltarDigger before rig_altar_digger.py. Leaves a face attribute 'lower_jaw' (1: belongs to the lower jaw).
import bpy, bmesh
from mathutils import Vector

FRONT, BEND, HINGE = -.236, -.205, -.168
Z_FRONT, Z_BEND = .2025, .2170

def tooth_line(y):
	return Z_BEND if y > BEND else Z_FRONT + (y - FRONT) / (BEND - FRONT) * (Z_BEND - Z_FRONT)

def cut(name='SM_AltarDigger'):
	me = bpy.data.objects[name].data
	if 'lower_jaw' in me.attributes: print('already cut'); return
	bm = bmesh.new(); bm.from_mesh(me)
	uv = bm.loops.layers.uv.active
	def near(lo, hi):
		f = [f for f in bm.faces if lo < f.calc_center_median().y < hi and .185 < f.calc_center_median().z < .24]
		return list({e for q in f for e in q.edges} | {v for q in f for v in q.verts} | set(f))
	def bisect(geom, co, no):
		bmesh.ops.bisect_plane(bm, geom=geom, dist=1e-6, plane_co=co, plane_no=no)
	for y in (BEND, HINGE): bisect(near(y - .02, y + .02), (0, y, 0), (0, 1, 0))
	slope = Vector((0, BEND - FRONT, Z_BEND - Z_FRONT)).normalized()
	bisect(near(-1, BEND), (0, BEND, Z_BEND), (0, -slope.z, slope.y))
	bisect(near(BEND, HINGE), (0, 0, Z_BEND), (0, 0, 1))
	mark = bm.faces.layers.int.new('mouth_cap'); layer = bm.faces.layers.int.new('lower_jaw')
	layer = bm.faces.layers.int['lower_jaw']; mark = bm.faces.layers.int['mouth_cap']
	for f in bm.faces:
		c = f.calc_center_median()
		f[layer] = int(c.y < HINGE and .18 < c.z < tooth_line(c.y))
	seam = [e for e in bm.edges if len(e.link_faces) == 2 and e.link_faces[0][layer] != e.link_faces[1][layer] and all(v.co.y < HINGE + 1e-5 for v in e.verts)
		and all(abs(v.co.z - tooth_line(v.co.y)) < 2e-4 for v in e.verts)]
	print('seam edges', len(seam))
	bmesh.ops.split_edges(bm, edges=seam)
	# cap each half so the cut teeth look solid
	before = set(bm.faces)
	bmesh.ops.holes_fill(bm, edges=[e for e in bm.edges if e.is_boundary], sides=0)
	caps = [f for f in bm.faces if f not in before]; capset = set(caps)
	def sides(v): return {f[layer] for f in v.link_faces if f not in capset}
	# a loop that runs into the hinge holds both jaws: close the upper and the lower run of it separately
	for f in list(caps):
		vs = list(f.verts); s = [sides(v) for v in vs]
		if not (any(q == {0} for q in s) and any(q == {1} for q in s)): continue
		k = next(i for i, q in enumerate(s) if len(q) == 2); vs = vs[k:] + vs[:k]; s = s[k:] + s[:k]
		runs, run = [], [vs[0]]
		for v, q in zip(vs[1:] + vs[:1], s[1:] + s[:1]):
			run.append(v)
			if len(q) == 2: runs.append(run); run = [v]
		caps.remove(f); capset.discard(f); bm.faces.remove(f)
		for r in runs:
			r = list(dict.fromkeys(r))
			if len(r) > 2:
				try: g = bm.faces.new(r); caps.append(g); capset.add(g)
				except ValueError as e: print('skipped a run', e)
	# every cap wears the scorched black of the eye sockets
	nose = min((l for f in bm.faces if f not in capset for l in f.loops), key=lambda l: (l.vert.co - Vector((.013, -.165, .253))).length)[uv].uv.copy()
	for f in caps:
		q = [sides(v) for v in f.verts]
		f[layer] = int(sum(x == {1} for x in q) > sum(x == {0} for x in q)); f[mark] = 1; f.smooth = False
		for l in f.loops: l[uv].uv = nose
	tri = bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 3])
	print('caps', len(caps), 'boundary left', sum(e.is_boundary for e in bm.edges), 'tris', len(bm.faces))
	bm.to_mesh(me); bm.free(); me.update()
	# caps are new faces: give their corners the face's own normal and keep every other corner as it was
	n = [c.vector.copy() for c in me.corner_normals]; mark = me.attributes['mouth_cap'].data
	for p in me.polygons:
		if mark[p.index].value:
			for i in p.loop_indices: n[i] = p.normal.copy()
	me.normals_split_custom_set(n)

cut()
