"""Renders the quota board with the real library textures, on a mock of the shelter wall above the workbench (not exported).
    blender -b SourceArt/Interaction/QuotaBoard/QuotaBoard.blend --python SourceArt/Interaction/QuotaBoard/preview_quota_board.py -- <out_dir> [shots]
"""
import math, os, sys
import bpy
from mathutils import Vector

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else os.path.dirname(os.path.abspath(__file__))
HERE = os.path.dirname(os.path.abspath(bpy.data.filepath))
ART = os.path.join(HERE, "..", "..")
exec(open(os.path.join(ART, "MapGen", "Tools", "mapgen_blender.py"), encoding="utf-8").read())
exec(open(os.path.join(HERE, "build_quota_board.py"), encoding="utf-8").read())
LIB = os.path.join(ART, "MapGen", "Props", "Library")
JUNK = os.path.join(ART, "MapGen", "Junkyard", "Textures")

# slot -> (textures, UE MI tint, metallic) as in the UE instances
LOOK = {"M_Paint": (JUNK, "T_Junk_Paint", (0.055, 0.062, 0.032), 0.0), "M_Iron": (LIB, "T_Lib_Iron", (1, 1, 1), 0.3),
        "M_Rust": (LIB, "T_Lib_Rust", (0.7, 0.64, 0.6), 0.0), "M_Rubber": (LIB, "T_Lib_Rubber", (1, 1, 1), 0.0),
        "M_Black": (LIB, "T_Lib_Rubber", (0.5, 0.5, 0.5), 0.0), "M_Hazard": (JUNK, "T_Junk_Paint", (0.62, 0.42, 0.04), 0.0),
        "M_Gauge": (LIB, "T_Lib_Paint", (0.55, 0.47, 0.32), 0.0), "M_Tape": (LIB, "T_Lib_Rubber", (2.2, 2.2, 2.1), 0.0)}


def hook(name, folder, base, tint, metal):
    m = bpy.data.materials[name]
    nt = m.node_tree
    bsdf = next(x for x in nt.nodes if x.type == "BSDF_PRINCIPLED")

    def img(suffix, non_color):
        t = nt.nodes.new("ShaderNodeTexImage")
        t.image = bpy.data.images.load(os.path.join(folder, base + suffix + ".png"), check_existing=True)
        if non_color:
            t.image.colorspace_settings.name = "Non-Color"
        return t
    mx = nt.nodes.new("ShaderNodeMixRGB")
    mx.blend_type = "MULTIPLY"
    mx.inputs[0].default_value = 1
    mx.inputs[2].default_value = (*tint, 1)
    nt.links.new(img("_BC", False).outputs[0], mx.inputs[1])
    nt.links.new(mx.outputs[0], bsdf.inputs["Base Color"])
    nt.links.new(img("_R", True).outputs[0], bsdf.inputs["Roughness"])
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(img("_N", True).outputs[0], nm.inputs["Color"])
    nt.links.new(nm.outputs[0], bsdf.inputs["Normal"])
    bsdf.inputs["Metallic"].default_value = metal


for k, v in LOOK.items():
    hook(k, *v)
lamp = next(x for x in bpy.data.materials["M_Lamp"].node_tree.nodes if x.type == "BSDF_PRINCIPLED")
lamp.inputs["Base Color"].default_value = (1.0, 0.92, 0.75, 1)
lamp.inputs["Emission Color"].default_value = (1.0, 0.92, 0.75, 1)
lamp.inputs["Emission Strength"].default_value = 4.0
scr = next(x for x in bpy.data.materials["M_Screen"].node_tree.nodes if x.type == "BSDF_PRINCIPLED")
scr.inputs["Base Color"].default_value = (0.006, 0.01, 0.008, 1)
scr.inputs["Roughness"].default_value = 0.35
for o in bpy.data.objects:
    if o.name.startswith("UCX_"):
        o.hide_render = True
board = bpy.data.objects["SM_QuotaBoard"]

# ---- shelter mock: back wall at y = 0, floor-standing machine back on the wall at Z = 0
MOUNT = 0.0
board.location = (0.0, 0.0, MOUNT / 100)
board.rotation_euler = (0, 0, math.radians(-90))      # UE +X (screen) -> Blender -Y, towards the camera
bpy.context.view_layer.update()


def ue_to_world(p):
    """Mesh-space UE cm -> world metres for the placed board"""
    return board.matrix_world @ Vector((p[0] / 100, -p[1] / 100, p[2] / 100))


mats = {}


def flat(name, color, rough=0.85, emit=None, strength=0.0):
    if name in mats:
        return mats[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = next(x for x in m.node_tree.nodes if x.type == "BSDF_PRINCIPLED")
    p.inputs["Base Color"].default_value = (*color, 1)
    p.inputs["Roughness"].default_value = rough
    if emit:
        p.inputs["Emission Color"].default_value = (*emit, 1)
        p.inputs["Emission Strength"].default_value = strength
    mats[name] = m
    return m


def cube(size, loc, m, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=rot)
    o = bpy.context.active_object
    o.scale = size
    o.data.materials.append(m)
    return o


cube((8, 0.1, 3.4), (0, 0.05, 1.7), flat("wall", (0.36, 0.38, 0.36), 0.95))
cube((8, 8, 0.02), (0, -3, -0.01), flat("floor", (0.3, 0.3, 0.29), 0.9))

# ---- mock of the widget laid out like draft B (preview only): grid table, status lamps on the right
c, n = glass_centre()
gc = ue_to_world(c)
ink = flat("ink", (0.86, 0.95, 0.86), 0.5, (0.86, 0.95, 0.86), 3.0)
line = flat("line", (0.5, 0.62, 0.52), 0.5, (0.5, 0.62, 0.52), 0.9)
red = flat("red", (1.0, 0.3, 0.2), 0.5, (1.0, 0.3, 0.2), 6.0)
amber = flat("amber", (1.0, 0.7, 0.15), 0.5, (1.0, 0.7, 0.15), 6.0)
green = flat("green", (0.25, 1.0, 0.35), 0.5, (0.25, 1.0, 0.35), 5.0)
off = flat("off", (0.06, 0.06, 0.05), 0.6)
w, h = SCR_W / 100, SCR_H / 100
right, up, out = Vector((1, 0, 0)), Vector((0, 0, 1)), Vector((0, -1, 0))
rot = (math.pi / 2, 0, 0)


def at(x, z, d=0.004):
    return gc + right * (x * w) + up * (z * h) + out * d


def text(s, x, z, size, m=ink, align="LEFT"):
    cu = bpy.data.curves.new("t", "FONT")
    cu.body, cu.size, cu.align_x = s, size * h, align
    o = bpy.data.objects.new("txt", cu)
    bpy.context.scene.collection.objects.link(o)
    o.location, o.rotation_euler = at(x, z), rot
    o.data.materials.append(m)


def bar(x, z, bw, bh, m):
    cube((bw * w, 0.002, bh * h), at(x + bw / 2, z + bh / 2), m)


def dot(x, z, m):
    bpy.ops.mesh.primitive_cylinder_add(radius=0.022 * h, depth=0.004, location=at(x, z, 0.006), rotation=rot)
    bpy.context.active_object.data.materials.append(m)


L, R, S = -0.46, 0.46, 0.22          # table edges; status column starts at S
rows = [0.44, 0.27, 0.10, -0.02, -0.15, -0.30, -0.44]
for z in rows:
    bar(L, z, R - L, 0.004, line)
for x in (L, S, R):
    bar(x, rows[-1], 0.0025, rows[0] - rows[-1], line)
text("QUOTA", L + 0.02, 0.33, 0.075)
text("STATUS", (S + R) / 2, 0.33, 0.06, ink, "CENTER")
text("$1,240", L + 0.02, 0.135, 0.13)
text("/ $2,000", S - 0.02, 0.15, 0.07, ink, "RIGHT")
bar(L + 0.02, 0.02, (S - L - 0.04), 0.05, line)
bar(L + 0.025, 0.026, (S - L - 0.05) * 0.62, 0.038, ink)
text("LEFT $760  -  SEND TREASURE DOWN THE LIFT", L + 0.02, -0.11, 0.05)
text("[x] GENERATOR 2/2      [ ] SAMPLES 1/3", L + 0.02, -0.255, 0.05)
text("TIME 07:42", L + 0.02, -0.40, 0.055)
text("HOSTILE+ 02:18", S - 0.02, -0.40, 0.055, red, "RIGHT")
for (z, m, s) in ((0.165, amber, "SELLING"), (0.025, off, "KEYCARD"), (-0.105, off, "EXIT"), (-0.245, green, "POWER"),
                  (-0.385, red, "ALERT")):
    dot(S + 0.05, z + 0.012, m)
    text(s, S + 0.09, z, 0.05)

# ---- lighting: dim shelter, the valance strip washing the board, one cold work light
scene = bpy.context.scene
engines = [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties["engine"].enum_items]
scene.render.engine = "BLENDER_EEVEE_NEXT" if "BLENDER_EEVEE_NEXT" in engines else "BLENDER_EEVEE"
scene.render.resolution_x, scene.render.resolution_y = 1400, 1000
scene.view_settings.view_transform = "AgX"
world = bpy.data.worlds.new("W")
scene.world = world
world.use_nodes = True
world.node_tree.nodes["Background"].inputs[0].default_value = (0.03, 0.034, 0.034, 1)
world.node_tree.nodes["Background"].inputs[1].default_value = 0.5


def light(kind, loc, e, color=(1, 1, 1), size=1.0, target=None):
    l = bpy.data.lights.new("L", kind)
    l.energy, l.color = e, color
    if kind == "AREA":
        l.size = size
    else:
        l.shadow_soft_size = size
    o = bpy.data.objects.new("L", l)
    scene.collection.objects.link(o)
    o.location = loc
    if target is not None:
        o.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    return o


strip = ue_to_world((VAL_D - 10, 0, VAL_Z0 - 3))
ls = light("AREA", tuple(strip), 80, (1.0, 0.92, 0.75), 1.0, tuple(gc + Vector((0, 0.1, -0.3))))
ls.data.shape, ls.data.size, ls.data.size_y = "RECTANGLE", 2.5, 0.06
light("AREA", (1.4, -2.6, 2.9), 45, (1.0, 0.95, 0.88), 2.2, (0, 0, 1.5))
light("AREA", (-2.4, -1.4, 1.6), 14, (0.75, 0.85, 1.0), 3.0, (0, 0, 1.4))
light("POINT", tuple(gc + out * 0.5 - Vector((0, 0, 0.4))), 18, (0.85, 1.0, 0.88), 0.6)

cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
scene.collection.objects.link(cam)
scene.camera = cam
tgt = Vector((0, 0, 1.45))
shots = {"hero": ((2.4, -4.0, 1.75), tgt, 26), "player": ((0.0, -3.5, 1.65), tgt, 28),
         "side": ((3.0, -1.6, 1.4), tgt, 28)}
only = sys.argv[sys.argv.index("--") + 2].split(",") if "--" in sys.argv and len(sys.argv) > sys.argv.index("--") + 2 else None
for tag, (pos, target, lens) in shots.items():
    if only and tag not in only:
        continue
    cam.location = pos
    cam.rotation_euler = (Vector(target) - Vector(pos)).to_track_quat("-Z", "Y").to_euler()
    cam.data.lens = lens
    scene.render.filepath = os.path.join(OUT, "qb_%s.png" % tag)
    bpy.ops.render.render(write_still=True)
    print("RENDERED", scene.render.filepath)
