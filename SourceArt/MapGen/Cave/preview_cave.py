"""Review stills of the cave (Eevee, headlamp on the camera). Runs inside run_cave.py, or on the saved Cave_M01.blend"""
import math
import os
import bpy
from mathutils import Vector

OUT = os.environ["CAVE_PREVIEW_DIR"]
SC = bpy.context.scene
for e in ("BLENDER_EEVEE", "BLENDER_EEVEE_NEXT", "CYCLES"):
    try:
        SC.render.engine = e
        break
    except TypeError:
        pass
SC.render.resolution_x, SC.render.resolution_y = 960, 540
COL = {"M_RockOut": (.23, .24, .21), "M_RockIn": (.24, .22, .2), "M_Floor": (.17, .13, .09), "M_Drip": (.36, .32, .27), "M_Timber": (.2, .13, .08),
       "M_Plank": (.27, .19, .12), "M_Rail": (.2, .1, .06), "M_Rust": (.3, .13, .06), "M_Bone": (.62, .56, .44), "M_Dark": (.02, .02, .02),
       "M_Root": (.16, .1, .06), "M_Straw": (.42, .33, .17), "M_Fur": (.14, .09, .06), "M_Cloth": (.12, .17, .2), "M_Canvas": (.3, .27, .17)}
for m in bpy.data.materials:
    if m.name in COL:
        next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED").inputs["Base Color"].default_value = (*COL[m.name], 1)
w = SC.world or bpy.data.worlds.new("W")
SC.world = w
w.use_nodes = True
BG = next(n for n in w.node_tree.nodes if n.type == "BACKGROUND")
cd = bpy.data.cameras.new("Cam")
cam = bpy.data.objects.new("Cam", cd)
SC.collection.objects.link(cam)
SC.camera = cam
ld = bpy.data.lights.new("Head", "SPOT")
ld.spot_size, ld.spot_blend, ld.energy = math.radians(85), 0.7, 900
head = bpy.data.objects.new("Head", ld)
SC.collection.objects.link(head)
sd = bpy.data.lights.new("Sun", "SUN")
sd.energy = 2.5
sun = bpy.data.objects.new("Sun", sd)
sun.rotation_euler = (0.8, 0.2, 0.9)
SC.collection.objects.link(sun)
bpy.ops.mesh.primitive_plane_add(size=80)
bpy.context.object.name = "PreviewGround"
SETS = {"M01": ["Dripstone", "Camp", "BonesFew"], "M02": ["Timber", "Rails", "Cart"], "M03": ["Roots", "Bones", "Nest"]}
# name, eye, target (UE cm; z is above the floor), outside?
SHOTS = [("overview", (3300, 2300, 2300), (0, 0, 200), True), ("mouth", (2700, 250, 170), (1300, 60, 160), True), ("back", (-300, -2900, 200), (-600, -1500, 160), True),
         ("tunnel", (1500, 90, 165), (500, 20, 120), False), ("junction", (760, 60, 165), (100, 0, 110), False), ("hall", (-60, 240, 165), (-900, 420, 110), False),
         ("hall2", (-1000, 200, 165), (-300, 420, 110), False), ("loop", (330, -560, 165), (-300, -930, 100), False), ("nook", (-820, 620, 165), (-1200, 860, 60), False)]
cart = bpy.data.objects.get("SM_Cave_Cart")
if cart and CART:
    cart.location = (CART[0] / 100, -CART[1] / 100, CART[2] / 100)
    cart.rotation_euler.z = -math.radians(CART[3])
for tag, parts in SETS.items():
    for o in bpy.data.objects:
        if o.name.startswith("SM_Cave_"):
            o.hide_render = o.name[8:] not in ["Shell"] + parts
    for name, eye, at, out in SHOTS:
        if out and tag != "M01" and name != "mouth":
            continue
        z = 0 if out else ground(eye[0], eye[1])
        zt = 0 if out else ground(at[0], at[1])
        cam.location = Vector((eye[0] / 100, -eye[1] / 100, (eye[2] + z) / 100))
        d = Vector((at[0] / 100, -at[1] / 100, (at[2] + zt) / 100)) - cam.location
        cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
        cd.lens = 20
        head.location, head.rotation_euler = cam.location + Vector((0, 0, 0.15)), cam.rotation_euler
        sun.hide_render = not out
        BG.inputs[0].default_value = (0.4, 0.45, 0.55, 1) if out else (0.02, 0.02, 0.025, 1)
        SC.render.filepath = os.path.join(OUT, "cave_%s_%s.png" % (tag, name))
        bpy.ops.render.render(write_still=True)
