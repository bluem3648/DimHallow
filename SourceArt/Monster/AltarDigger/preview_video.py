# Renders preview_anim.mp4: every clip in a row, then the punched ragdoll. Nothing here is saved or exported.
#   PREVIEW_CLIP=Burrow in the environment shows only the burrowing, in preview_burrow.mp4
#   blender -b AltarDigger.blend --python preview_video.py [-- first last]   (with a range: still PNGs into the folder named by PREVIEW_DIR instead)
import bpy, math, os, random, sys
from mathutils import Vector, Quaternion, Matrix

D = os.path.dirname(os.path.abspath(bpy.data.filepath)) + '/'
A = {'__name__': 'lib'}; exec(compile(open(D + 'anim_altar_digger.py', encoding='utf-8').read(), 'anim', 'exec'), A)
R = {'__name__': 'lib'}; exec(compile(open(D + 'preview_ragdoll.py', encoding='utf-8').read(), 'rag', 'exec'), R)
S = bpy.context.scene; rig = bpy.data.objects['AltarDigger_Rig']; mesh = bpy.data.objects['SM_AltarDigger']
A['set_constraints'](rig, False)
bones = [b.name for b in rig.data.bones if b.use_deform or b.name == 'root']

def sample(clip):
	a = bpy.data.actions['A_AltarDigger_' + clip]; rig.animation_data.action = a; rig.animation_data.action_slot = a.slots[0]; out = []
	for f in range(int(a.frame_range[1]) + 1):
		S.frame_set(f); out.append({n: (rig.pose.bones[n].location.copy(), rig.pose.bones[n].rotation_quaternion.copy()) for n in bones})
	return out
clip = {n: sample(n) for n in A['CLIPS']}

burrow = os.environ.get('PREVIEW_CLIP') == 'Burrow'

# the blow lands ten frames into the second attack
a = bpy.data.actions['A_AltarDigger_Attack']; rig.animation_data.action = a; rig.animation_data.action_slot = a.slots[0]; S.frame_set(10)
start = {pb.name: pb.matrix.copy() for pb in rig.pose.bones}
fly = [{n: (m.translation.copy(), m.to_quaternion()) for n, m in row.items()} for row in (R['to_rows'](rig, R['simulate'](rig, start, 80, (.4, 4.0, 2.7), (-9, 1.5, 3))) if not burrow else [])]
rig.animation_data.action = None

plan = [('Emerge', 0, 54, 0, '땅에서 나오기'), ('Idle', 0, 40, 0, '대기'), ('Crawl', 0, 72, A['SPEED']['Crawl'], '기어가기'), ('Run', 0, 72, A['SPEED']['Run'], '달리기'),
	('Attack', 0, 27, 0, '공격'), ('Idle', 0, 8, 0, '공격'), ('Attack', 0, 10, 0, '공격'), ('Fly', 0, 79, 0, '맞고 날아가기 (레그돌)')]
if burrow: plan = [('Idle', 0, 14, 0, '땅속으로 파고들기'), ('Burrow', 0, 92, 0, '땅속으로 파고들기')]
track, y, prev = [], 0., None
for name, first, count, speed, label in plan:
	src = fly if name == 'Fly' else clip[name]; loop = len(src) - 1
	for i in range(count):
		pose = src[i % loop if name in ('Idle', 'Crawl', 'Run') else min(i, loop)]
		if prev and i < 5 and name != 'Fly':
			k = (i + 1) / 6; pose = {n: (prev[n][0].lerp(pose[n][0], k), prev[n][1].slerp(pose[n][1], k)) for n in bones}
		track.append((pose, y, label, name)); y -= speed / 30
	prev = track[-1][0]
total = len(track); print('frames', total)

for f, (pose, y, label, name) in enumerate(track):
	rig.location = (0, y, 0); rig.keyframe_insert('location', frame=f)
	for n in bones:
		pb = rig.pose.bones[n]; pb.location, pb.rotation_quaternion = pose[n]
		pb.keyframe_insert('location', frame=f); pb.keyframe_insert('rotation_quaternion', frame=f)

# scene
for o in list(S.objects):
	if o not in (rig, mesh) and o.type in ('LIGHT', 'MESH'): bpy.data.objects.remove(o)
def material(name, build):
	m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; build(nt, next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')); return m
def dirt(nt, b):
	n = nt.nodes.new('ShaderNodeTexNoise'); n.inputs['Scale'].default_value = 9; n.inputs['Detail'].default_value = 12
	c = nt.nodes.new('ShaderNodeTexCoord'); nt.links.new(c.outputs['Object'], n.inputs['Vector'])
	r = nt.nodes.new('ShaderNodeValToRGB'); r.color_ramp.elements[0].position = .35; r.color_ramp.elements[0].color = (.018, .013, .009, 1); r.color_ramp.elements[1].position = .7; r.color_ramp.elements[1].color = (.085, .062, .042, 1)
	u = nt.nodes.new('ShaderNodeBump'); u.inputs['Strength'].default_value = .6; u.inputs['Distance'].default_value = .02
	nt.links.new(n.outputs[0], r.inputs[0]); nt.links.new(r.outputs[0], b.inputs['Base Color']); nt.links.new(n.outputs[0], u.inputs['Height']); nt.links.new(u.outputs[0], b.inputs['Normal']); b.inputs['Roughness'].default_value = .95
soil = material('PreviewSoil', dirt)
bpy.ops.mesh.primitive_plane_add(size=40); ground = bpy.context.object; ground.data.materials.append(soil)
random.seed(4); pi_2 = math.pi / 2
bpy.ops.mesh.primitive_uv_sphere_add(segments=48, ring_count=24, radius=1); mound = bpy.context.object; mound.data.materials.append(soil)
for v in mound.data.vertices:
	r = math.hypot(v.co.x, v.co.y); v.co *= 1 + .18 * math.sin(v.co.x * 7 + 1) * math.cos(v.co.y * 6) ; v.co.z *= .55 + .9 * min(1, r)
mound.location = (0, -.08, -.004) if burrow else (0, -.03, -.004)
grow = ((0, 0.), (22, 0.), (30, .35), (50, .6), (62, .75), (78, .7)) if burrow else ((0, .02), (3, .1), (8, .7), (14, .9), (30, 1.))
for f, k in grow: mound.scale = (.20 * k + .02, .24 * k + .02, .020 * k); mound.keyframe_insert('scale', frame=f)
strokes = [(14 + b, s) for s, side in ((1, '_l'), (-1, '_r')) for b in A['DIG'][side]]
for i in range(190 if burrow else 70):
	t0 = random.choice((5, 6, 7, 11, 12, 13, 24, 26, 28, 30)); an = random.uniform(0, 2 * math.pi); sp = random.uniform(.25, 1.1); vz = random.uniform(.8, 2.1); r = random.uniform(.003, .011)
	bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1, radius=r); c = bpy.context.object; c.data.materials.append(soil); c.scale = (1, random.uniform(.6, 1), random.uniform(.5, .9))
	x0, y0 = random.uniform(-.08, .08), random.uniform(-.14, .06)
	if burrow:
		# each stroke throws dirt back between the hind legs; the dive and the last kicks scatter some around the hole
		if i < 150: t0, side = strokes[i % len(strokes)]; t0 += random.choice((2, 3, 4)); an = random.gauss(pi_2, .45); sp = random.uniform(.5, 1.5); vz = random.uniform(.9, 2.2); x0, y0 = side * random.uniform(.03, .08), random.uniform(-.20, -.12)
		else: t0 = random.choice((58, 60, 63, 66, 69, 72)); sp *= .6; vz *= .7; x0, y0 = random.uniform(-.07, .07), random.uniform(-.21, -.09)
	for f in range(0, 24):
		t = f / 30; land = 2 * vz / 9.81; q = min(t, land); c.location = (x0 + math.cos(an) * sp * q, y0 + math.sin(an) * sp * q, vz * q - 4.905 * q * q + r * .4 if t < land else r * .4)
		c.rotation_euler = (q * 14, q * 9, 0); c.keyframe_insert('location', frame=t0 + f); c.keyframe_insert('rotation_euler', frame=t0 + f)
	c.location = (x0, y0, -.05); c.keyframe_insert('location', frame=t0 - 1)

w = S.world or bpy.data.worlds.new('W'); S.world = w; w.use_nodes = True
bg = next(n for n in w.node_tree.nodes if n.type == 'BACKGROUND'); bg.inputs[0].default_value = (.022, .028, .040, 1); bg.inputs[1].default_value = 1.
follow = bpy.data.objects.new('Follow', None); S.collection.objects.link(follow)
def light(loc, e, size, col):
	l = bpy.data.lights.new('L', 'AREA'); l.energy = e; l.size = size; l.color = col; o = bpy.data.objects.new('L', l); S.collection.objects.link(o); o.parent = follow; o.location = loc
	o.rotation_euler = (Vector((0, 0, .1)) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
light((1.3, -1.6, 1.7), 80, .8, (1, .84, .64)); light((1.8, 1.2, 1.0), 14, 1.4, (.6, .75, 1)); light((-1.4, 1.2, 1.6), 60, .7, (.62, .78, 1))

# camera: trails the body smoothly and backs off for the flight
cam = S.camera; cam.data.lens = 50; cam.data.clip_start = .01; aim = None
body = []
for f in range(total):
	S.frame_set(f); body.append(rig.matrix_world @ rig.pose.bones['spine_01'].head)
fly_from = next((i for i, t in enumerate(track) if t[3] == 'Fly'), total + 100)
for f in range(total):
	p = body[f].copy(); p.z = max(.16, p.z * .85) if f >= fly_from else .19; p.y -= 0 if f >= fly_from else .05
	aim = p.copy() if aim is None else aim.lerp(p, .38 if f >= fly_from else .30)
	k = A['smooth'](fly_from - 10, fly_from + 12, f)
	off = Vector((1.42, -.98, .50)).lerp(Vector((2.75, -.70, .72)), k); cam.location = aim + off
	cam.rotation_mode = 'QUATERNION'; q = (-off).to_track_quat('-Z', 'Y'); cam.rotation_quaternion = q
	cam.keyframe_insert('location', frame=f); cam.keyframe_insert('rotation_quaternion', frame=f); follow.location = (aim.x, aim.y, 0); follow.keyframe_insert('location', frame=f)

# captions
font = bpy.data.fonts.load('C:/Windows/Fonts/malgunbd.ttf')
def glow(nt, b): b.inputs['Base Color'].default_value = (0, 0, 0, 1); b.inputs['Emission Color'].default_value = (1, .95, .85, 1); b.inputs['Emission Strength'].default_value = 1.
ink = material('PreviewInk', glow); runs = []
for f, t in enumerate(track):
	if not runs or runs[-1][0] != t[2]: runs.append([t[2], f, f])
	runs[-1][2] = f
for label, f0, f1 in runs:
	c = bpy.data.curves.new('T', 'FONT'); c.body = label; c.font = font; c.size = .0095; c.align_x = 'CENTER'; c.materials.append(ink)
	o = bpy.data.objects.new('T', c); S.collection.objects.link(o); o.parent = cam; o.location = (0, -.0530, -.30)
	for f, hide in ((0, f0 > 0), (f0, False), (f1 + 1, True)): o.hide_render = hide; o.keyframe_insert('hide_render', frame=f)

for e in ('BLENDER_EEVEE', 'BLENDER_EEVEE_NEXT'):
	try: S.render.engine = e; break
	except TypeError: pass
S.eevee.taa_render_samples = 24; S.render.use_motion_blur = True; S.render.motion_blur_shutter = .35
S.render.resolution_x, S.render.resolution_y, S.render.resolution_percentage, S.render.fps = 1280, 720, 100, 30
S.frame_start, S.frame_end = 0, total - 1
args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
if args:
	S.render.image_settings.file_format = 'PNG'
	for f in map(int, args): S.frame_set(f); S.render.filepath = os.path.join(os.environ['PREVIEW_DIR'], 'f%03d.png' % f); bpy.ops.render.render(write_still=True)
else:
	try: S.render.image_settings.media_type = 'VIDEO'
	except AttributeError: pass
	S.render.image_settings.file_format = 'FFMPEG'; S.render.ffmpeg.format = 'MPEG4'; S.render.ffmpeg.codec = 'H264'; S.render.ffmpeg.constant_rate_factor = 'HIGH'
	S.render.filepath = D + ('preview_burrow.mp4' if burrow else 'preview_anim.mp4'); bpy.ops.render.render(animation=True)
print('PREVIEW DONE', total)
