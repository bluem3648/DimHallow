"""Builds SM_Item_Keycard: a flat card with rounded corners, lying in XY with its front facing +Z, pivot at its centre.
UVs follow the atlas from make_keycard_textures.py (front at the top, back below it, edges on the plain corner).
blender -b --python build_keycard.py"""
import bpy, bmesh, math, os
HERE = os.path.dirname(os.path.abspath(__file__))
W, H, T, R, SEG = 12.8, 8.1, 0.25, 0.7, 6          # cm: 1.5x a real card so it can be found on the ground
FRONT = (0.0, 0.0, 1.0, 646 / 1024)               # u0, v0(top, from the image top), u1, v1
BACK = (0.0, 660 / 1024, 549 / 1024, 1006 / 1024)
EDGE = (0.9, 0.95)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.scale_length = 0.01
outline = []
for cx, cy, a0 in ((W/2-R, H/2-R, 0), (-W/2+R, H/2-R, 90), (-W/2+R, -H/2+R, 180), (W/2-R, -H/2+R, 270)):
    for i in range(SEG + 1):
        a = math.radians(a0 + 90 * i / SEG)
        outline.append((cx + R * math.cos(a), cy + R * math.sin(a)))
me = bpy.data.meshes.new("SM_Item_Keycard"); bm = bmesh.new()
top = [bm.verts.new((x, y, T/2)) for x, y in outline]
bot = [bm.verts.new((x, y, -T/2)) for x, y in outline]
ftop = bm.faces.new(top); fbot = bm.faces.new(list(reversed(bot)))
sides = [bm.faces.new((bot[i], bot[(i+1) % len(bot)], top[(i+1) % len(top)], top[i])) for i in range(len(top))]
uv = bm.loops.layers.uv.new("UVMap")
def map_uv(face, rect, mirror):
    u0, v0, u1, v1 = rect
    for l in face.loops:
        x, y = l.vert.co.x, l.vert.co.y
        s = (x / W + 0.5); s = 1 - s if mirror else s
        t = (0.5 - y / H)                         # 0 at the card's top edge
        l[uv].uv = (u0 + s * (u1 - u0), 1 - (v0 + t * (v1 - v0)))
map_uv(ftop, FRONT, False); map_uv(fbot, BACK, True)
for f in sides:
    for l in f.loops: l[uv].uv = (EDGE[0], 1 - EDGE[1])
bmesh.ops.triangulate(bm, faces=[ftop, fbot])
bm.to_mesh(me); bm.free()
o = bpy.data.objects.new("SM_Item_Keycard", me); bpy.context.scene.collection.objects.link(o)
for p in me.polygons: p.use_smooth = False
bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
bpy.ops.export_scene.fbx(filepath=os.path.join(HERE, "SM_Item_Keycard.fbx"), use_selection=True, object_types={"MESH"}, axis_forward="-Y", axis_up="Z",
                         apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE", bake_anim=False, mesh_smooth_type="FACE", use_tspace=False)
print("KEYCARD tris", sum(len(p.vertices) - 2 for p in me.polygons))
