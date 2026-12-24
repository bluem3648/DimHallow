"""Renders the quota terminal with the real library textures, on a mock of the shelter workbench (not exported).
    blender -b SourceArt/Interaction/QuotaTerminal/QuotaTerminal.blend --python SourceArt/Interaction/QuotaTerminal/preview_quota_terminal.py -- <out_dir>
"""
import math, os, sys
import bpy
from mathutils import Vector

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else os.path.dirname(os.path.abspath(__file__))
HERE = os.path.dirname(os.path.abspath(bpy.data.filepath))
ART = os.path.join(HERE, "..", "..")
exec(open(os.path.join(ART, "MapGen", "Tools", "mapgen_blender.py"), encoding="utf-8").read())
exec(open(os.path.join(HERE, "build_quota_terminal.py"), encoding="utf-8").read())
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
lamp.inputs["Base Color"].default_value = (1.0, 0.35, 0.08, 1)
lamp.inputs["Emission Color"].default_value = (1.0, 0.35, 0.08, 1)
lamp.inputs["Emission Strength"].default_value = 6.0
scr = next(x for x in bpy.data.materials["M_Screen"].node_tree.nodes if x.type == "BSDF_PRINCIPLED")
scr.inputs["Base Color"].default_value = (0.004, 0.012, 0.006, 1)
scr.inputs["Roughness"].default_value = 0.4
for o in bpy.data.objects:
    if o.name.startswith("UCX_"):
        o.hide_render = True
term = bpy.data.objects["SM_QuotaTerminal"]

# ---- shelter mock: workbench 160 x 102 top at 92, wall 42 cm behind it. The terminal stands on the bench, screen to the player
BENCH = 92.0
term.location = (0.0, 0.0, BENCH / 100)
term.rotation_euler = (0, 0, math.radians(-90))       # UE +X (screen) -> Blender -Y, towards the camera


def ue_to_world(p):
    """Mesh-space UE cm -> world metres for the placed terminal"""
    return term.matrix_world @ Vector((p[0] / 100, -p[1] / 100, p[2] / 100))


bpy.context.view_layer.update()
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


wood = flat("bench", (0.5, 0.5, 0.46))
# terminal base runs from X -28 to +50 cm: centre the bench under it, back of the bench 42 cm from the wall
mid_y = -(BASE_X0 + BASE_X1) / 2 / 100
cube((1.6, 1.02, 0.05), (0, mid_y, BENCH / 100 - 0.025), wood)
for sx in (-1, 1):
    for sy in (-1, 1):
        cube((0.06, 0.06, 0.87), (sx * 0.74, mid_y + sy * 0.45, 0.435), wood)
cube((1.5, 0.9, 0.03), (0, mid_y, 0.18), wood)
wall_y = mid_y + 0.51 + 0.42
cube((8, 0.1, 3.3), (0, wall_y + 0.05, 1.65), flat("wall", (0.36, 0.38, 0.36), 0.95))
cube((8, 8, 0.02), (0, 0, -0.01), flat("floor", (0.3, 0.3, 0.29), 0.9))

# ---- mock of the quota widget on the glass (preview only)
c, n = glass_centre()
gc = ue_to_world(c)
ink = flat("phosphor", (0.42, 1.0, 0.52), 0.5, (0.42, 1.0, 0.52), 5.0)
dim = flat("phosphor_dim", (0.16, 0.45, 0.22), 0.5, (0.16, 0.45, 0.22), 3.0)
tilt = math.radians(TILT)
rot = (math.pi / 2 - tilt, 0, 0)
right = Vector((1, 0, 0))
up = Vector((0, math.sin(tilt), math.cos(tilt)))
out = Vector((0, -math.cos(tilt), math.sin(tilt)))
w, h = SCR_W / 100, SCR_H / 100


def at(x, z):
    return gc + right * (x * w) + up * (z * h) + out * 0.004


def text(s, x, z, size, m=ink, align="LEFT"):
    cu = bpy.data.curves.new("t", "FONT")
    cu.body, cu.size, cu.align_x = s, size * h, align
    o = bpy.data.objects.new("txt", cu)
    bpy.context.scene.collection.objects.link(o)
    o.location, o.rotation_euler = at(x, z), rot
    o.data.materials.append(m)


def bar(x, z, bw, bh, m):
    o = cube((bw * w, 0.002, bh * h), at(x + bw / 2, z + bh / 2), m, rot=(-tilt, 0, 0))


text("QUOTA", -0.44, 0.36, 0.075)
bar(-0.44, 0.31, 0.88, 0.008, dim)
text("$1,840", -0.44, 0.10, 0.17)
text("/ $3,000", 0.44, 0.12, 0.10, ink, "RIGHT")
bar(-0.44, -0.02, 0.88, 0.07, dim)
bar(-0.43, -0.01, 0.86 * 0.61, 0.05, ink)
text("LEFT  $1,160", -0.44, -0.16, 0.085)
text("SEND TREASURE DOWN THE LIFT", -0.44, -0.27, 0.05)
bar(-0.44, -0.33, 0.88, 0.006, dim)
text("TIME 07:42", -0.44, -0.44, 0.065)
text("SWARM 04:18", 0.44, -0.44, 0.065, ink, "RIGHT")

# ---- lighting: dim shelter, the screen's green spill, one cold work light from above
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


light("AREA", (1.2, -2.2, 2.9), 70, (1.0, 0.95, 0.88), 2.2, (0, 0, 1.3))
light("AREA", (-2.2, -1.2, 1.6), 18, (0.75, 0.85, 1.0), 3.0, (0, 0, 1.2))
light("AREA", (0.0, wall_y - 0.3, 2.6), 60, (1.0, 0.9, 0.8), 1.5, (0, 0, 1.2))
light("POINT", tuple(gc + out * 0.35 - Vector((0, 0, 0.55))), 25, (0.42, 1.0, 0.52), 0.4)

cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
scene.collection.objects.link(cam)
scene.camera = cam
tgt = Vector((0, 0.05, 1.45))
deck = ue_to_world(D(14, 0, 2))
shots = {"hero": ((1.7, -2.4, 1.85), tgt, 30), "player": ((0.0, -2.1, 1.65), tgt, 34),
         "side": ((2.6, -0.4, 1.6), tgt, 32), "back": ((-1.5, wall_y - 0.15, 2.2), tgt, 24),
         "deck": ((0.55, -1.05, 1.55), deck, 40), "bezel": ((-0.9, -1.0, 1.95), ue_to_world(H(4, -46, 84)), 45)}
only = sys.argv[sys.argv.index("--") + 2].split(",") if "--" in sys.argv and len(sys.argv) > sys.argv.index("--") + 2 else None
for tag, (pos, target, lens) in shots.items():
    if only and tag not in only:
        continue
    cam.location = pos
    cam.rotation_euler = (Vector(target) - Vector(pos)).to_track_quat("-Z", "Y").to_euler()
    cam.data.lens = lens
    scene.render.filepath = os.path.join(OUT, "qt_%s.png" % tag)
    bpy.ops.render.render(write_still=True)
    print("RENDERED", scene.render.filepath)
