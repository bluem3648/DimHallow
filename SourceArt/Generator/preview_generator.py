"""Renders the assembled generator parts for a quick look (not exported).
    blender -b SourceArt/Generator/Generator.blend --python SourceArt/Generator/preview_generator.py -- <out_dir>
"""
import math, os, sys
import bpy
from mathutils import Vector

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else os.path.dirname(os.path.abspath(__file__))
HERE = os.path.dirname(os.path.abspath(bpy.data.filepath))
exec(open(os.path.join(HERE, "build_generator.py"), encoding="utf-8").read().split("MATS = [")[0])


def ue(x, y, z):
    return Vector((x / 100, -y / 100, z / 100))


COLORS = {"M_Olive": (0.20, 0.23, 0.11), "M_Blue": (0.09, 0.13, 0.17), "M_Iron": (0.32, 0.32, 0.31), "M_Rust": (0.30, 0.13, 0.06),
          "M_Rubber": (0.03, 0.03, 0.03), "M_Hazard": (0.75, 0.55, 0.05), "M_Black": (0.01, 0.01, 0.01), "M_Gauge": (0.8, 0.78, 0.7),
          "M_Bulb": (0.9, 0.85, 0.7)}
for m in bpy.data.materials:
    if m.name in COLORS and m.use_nodes:
        bsdf = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
        bsdf.inputs["Base Color"].default_value = (*COLORS[m.name], 1)
        bsdf.inputs["Roughness"].default_value = 0.7
        bsdf.inputs["Metallic"].default_value = 0.4 if m.name in ("M_Iron", "M_Rust") else 0.0

objs = bpy.data.objects
for o in objs:
    if o.name.startswith("UCX_"):
        o.hide_render = True
place = {"SM_Gen_Skid": ue(0, 0, 0), "SM_Gen_Body": ue(0, 0, 0), "SM_Gen_Flywheel": ue(FLY_X, 0, FLY_Z),
         "SM_Gen_ExhaustCap": ue(EXH_X - 7.0, EXH_Y, EXH_TOP), "SM_Gen_Bulb": ue(LAMP_X, LAMP_Y, LAMP_Z)}
for n, p in place.items():
    objs[n].location = p
rocker = objs["SM_Gen_Rocker"]
rocker.location = ue(ROCKER_XS[0], 0, ROCKER_Z)
for x in ROCKER_XS[1:]:
    c = rocker.copy()
    bpy.context.scene.collection.objects.link(c)
    c.location = ue(x, 0, ROCKER_Z)

scene = bpy.context.scene
scene.render.engine = "BLENDER_EEVEE" if "BLENDER_EEVEE" in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties["engine"].enum_items] else "BLENDER_EEVEE_NEXT"
scene.render.resolution_x, scene.render.resolution_y = 1280, 900
world = bpy.data.worlds.new("W") if not scene.world else scene.world
scene.world = world
world.use_nodes = True
world.node_tree.nodes["Background"].inputs[0].default_value = (0.35, 0.36, 0.38, 1)
world.node_tree.nodes["Background"].inputs[1].default_value = 0.8
bpy.ops.mesh.primitive_plane_add(size=20, location=(0, 0, 0))
sun = bpy.data.lights.new("Sun", "SUN")
sun.energy = 3.0
so = bpy.data.objects.new("Sun", sun)
so.rotation_euler = (math.radians(50), 0, math.radians(30))
scene.collection.objects.link(so)
cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
scene.collection.objects.link(cam)
scene.camera = cam
target = ue(0, 0, 100)
for tag, pos in (("threequarter", ue(-330, -300, 230)), ("side", ue(0, -420, 120)), ("back", ue(260, 330, 260))):
    cam.location = pos
    d = target - pos
    cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
    cam.data.lens = 35
    scene.render.filepath = os.path.join(OUT, "gen_%s.png" % tag)
    bpy.ops.render.render(write_still=True)
    print("RENDERED", scene.render.filepath)
