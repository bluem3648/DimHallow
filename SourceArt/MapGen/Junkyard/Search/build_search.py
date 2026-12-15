"""Turns the generated GLB models of the junkyard search and the church relic into game meshes: size, polygon count, pivot, textures.
The rat also gets run poses: the same mesh with its legs, body and tail bent by code.
blender -b --python build_search.py -- <folder with the m_*.glb files> [mesh names, or all]"""
import bpy, math, os, sys
from mathutils import Vector
ARGS = sys.argv[sys.argv.index("--") + 1:]
SRC, ONLY = ARGS[0], ARGS[1:]
HERE = os.path.dirname(os.path.abspath(__file__))
RELIC = os.path.join(HERE, "..", "..", "..", "Items", "Relic")
# name: (file, longest side in cm, triangles, texture size, pivot at the bottom)
JOBS = {
    "SM_Trash_Pile_A": ("m_trash1", 230, 7000, 1024, True), "SM_Trash_Pile_B": ("m_trash2", 220, 7000, 1024, True),
    "SM_Trash_Pile_C": ("m_trash3", 230, 7000, 1024, True), "SM_Trash_Pile_D": ("m_trash4", 240, 7000, 1024, True),
    "SM_Trash_Pile_E": ("m_trash5", 240, 7000, 1024, True),
    "SM_Trash_Can": ("m_can", 15, 500, 512, False), "SM_Trash_Bag": ("m_bag", 48, 900, 512, False),
    "SM_Trash_Bottle": ("m_bottle", 28, 500, 512, False), "SM_Trash_Toaster": ("m_toaster", 32, 900, 512, False),
    "SM_Trash_Drawer": ("m_drawer", 46, 800, 512, False), "SM_Trash_OilCan": ("m_oilcan", 34, 900, 512, False),
    "SM_Rat": ("m_rat", 40, 1600, 512, True), "SM_Item_Relic": ("m_urn", 18, 6000, 1024, True),
}
POSES = 6

def ss(a, b, x):
    t = min(max((x - a) / (b - a), 0.0), 1.0)
    return t * t * (3 - 2 * t)

def export(o, path):
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"}, axis_forward="-Y", axis_up="Z",
                             apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE", bake_anim=False, mesh_smooth_type="FACE", use_tspace=False)

for name, (file, size, tris, tex, bottom) in JOBS.items():
    if ONLY and name not in ONLY: continue
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = 0.01
    bpy.ops.import_scene.gltf(filepath=os.path.join(SRC, file + ".glb"))
    o = [x for x in bpy.data.objects if x.type == "MESH"][0]
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM"); bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    n = sum(len(p.vertices) - 2 for p in o.data.polygons)
    if n > tris:
        m = o.modifiers.new("d", "DECIMATE"); m.ratio = tris / n; bpy.ops.object.modifier_apply(modifier="d")
    vs = [v.co.copy() for v in o.data.vertices]
    lo = Vector([min(v[i] for v in vs) for i in range(3)]); hi = Vector([max(v[i] for v in vs) for i in range(3)])
    k = size / max(hi - lo); c = (lo + hi) / 2
    if bottom: c.z = lo.z
    for v in o.data.vertices: v.co = (v.co - c) * k
    o.name = o.data.name = name
    out = RELIC if name == "SM_Item_Relic" else HERE
    imgs = {}
    nt = o.data.materials[0].node_tree
    def src(sock):
        while sock.is_linked:
            nd = sock.links[0].from_node
            if nd.type == "TEX_IMAGE": return nd.image
            sock = next((s for s in nd.inputs if s.is_linked), None)
            if sock is None: return None
    bsdf = next(x for x in nt.nodes if x.type == "BSDF_PRINCIPLED")
    imgs = {"BC": src(bsdf.inputs["Base Color"]), "ORM": src(bsdf.inputs["Roughness"]), "N": src(bsdf.inputs["Normal"])}
    for s, im in imgs.items():
        if not im: print("MISSING", name, s); continue
        im.scale(tex, tex); im.filepath_raw = os.path.join(out, "T_%s_%s.png" % (name[3:], s)); im.file_format = "PNG"; im.save()
    o.data.materials[0].name = "M_" + name[3:]
    if name == "SM_Rat":
        # the model looks along one end of Y; the tail is the thin end. Turn it so it runs toward +X
        ys = [v.co.y for v in o.data.vertices]; a, b = min(ys), max(ys)
        wide = lambda l, h: max([abs(v.co.x) for v in o.data.vertices if l <= v.co.y <= h] or [0])
        head = 1 if wide(b - (b - a) * .2, b) > wide(a, a + (b - a) * .2) else -1
        for v in o.data.vertices: v.co = Vector((v.co.y * head, -v.co.x * head, v.co.z))
        base = [v.co.copy() for v in o.data.vertices]; H = max(v.z for v in base); xs = [v.x for v in base]; x0, x1 = min(xs), max(xs)
        legs = [v for v in base if v.z < H * .12]; mid = sum(v.x for v in legs) / len(legs)
        fr = sum(v.x for v in legs if v.x > mid) / max(1, sum(1 for v in legs if v.x > mid)); bk = sum(v.x for v in legs if v.x <= mid) / max(1, sum(1 for v in legs if v.x <= mid))
        print("RAT head", head, "H", round(H, 1), "legs", round(fr, 1), round(bk, 1), "x", round(x0, 1), round(x1, 1))
        hip = H * .42
        for p in range(POSES):
            t = p / POSES * 2 * math.pi
            for v, r in zip(o.data.vertices, base):
                q = r.copy(); front = r.x > mid; hx = fr if front else bk
                w = (1 - ss(hip * .55, hip, r.z)) * (1 - ss(5, 9, abs(r.x - hx)))
                # a bounding gallop: front and hind pairs swing against each other, left and right a little apart
                a = (math.sin(t + (0 if front else math.pi * .8) + (.5 if r.y > 0 else 0)) * .85) * w
                dx, dz = r.x - hx, r.z - hip
                q.x = hx + dx * math.cos(a) - dz * math.sin(a); q.z = hip + dx * math.sin(a) + dz * math.cos(a)
                q.z += (math.sin(t) * .9 + math.sin(t + math.pi * .5) * (r.x - mid) * .05)
                tail = ss(bk - 2, x0, r.x)
                q.y += math.sin(t + r.x * .25) * 2.2 * tail; q.z += 2.0 * tail
                q.z = max(q.z, 0)
                v.co = q
            o.data.update(); o.name = o.data.name = "SM_Rat_Run%d" % p; export(o, os.path.join(HERE, o.name + ".fbx"))
    else:
        export(o, os.path.join(out, name + ".fbx"))
    print("DONE", name, len(o.data.polygons), [round(x, 1) for x in (hi - lo) * k])
