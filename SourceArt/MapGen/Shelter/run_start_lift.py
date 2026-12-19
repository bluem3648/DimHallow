"""Builds SM_Shelter_StartLift, the shelter's start lift platform, and exports the FBX next to this file.
    D:/Blender/blender.exe -b --python SourceArt/MapGen/Shelter/run_start_lift.py
It is the exit's lift platform (build_lift_platform in Exit/build_exit.py) with no chain and no button post inside:
the open side (+X, towards the door) is railed too, with a walk-on gap of GAP cm in the middle, and the call
button sits in a box on that front railing beside the gap, facing out. Players press it from outside, so they
do not have to ride down to sell (2026-12-19). AStartLiftActor puts SM_Exit_LiftButton at front_button_at(GAP).
Set SL_PREVIEW to a .png path to also render a Workbench still.
"""
import os
import random
import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
NAME = "SM_Shelter_StartLift"
GAP = 130   # AStartLiftActor front gap: wide enough for a player or the shopping cart (58 cm)
exec(open(os.path.join(HERE, "..", "Tools", "mapgen_blender.py"), encoding="utf-8").read())
exec(open(os.path.join(HERE, "..", "Exit", "build_exit.py"), encoding="utf-8").read())
bpy.ops.wm.read_factory_settings(use_empty=True)
ob = build_lift_platform(random.Random(51), name=NAME, chain=False, button=False, front_gap=GAP, front_button=True)
export_fbx(NAME, HERE)
if os.environ.get("SL_PREVIEW"):
    btn = build_lift_button(random.Random(1))
    bx, by, bz = front_button_at(GAP)
    btn.location = (bx / 100, by / 100, bz / 100)
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_render = True
    import math
    from mathutils import Vector
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    bpy.context.scene.collection.objects.link(cam)
    cam.location = (5.2, -3.6, 2.6)
    d = Vector((0.3, 0, 0.4)) - cam.location
    cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.camera = cam
    sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
    bpy.context.scene.collection.objects.link(sun)
    sun.rotation_euler = (0.7, 0.2, 0.9)
    sc = bpy.context.scene
    sc.render.engine = "BLENDER_WORKBENCH"
    sc.display.shading.color_type = "MATERIAL"
    sc.render.resolution_x, sc.render.resolution_y = 900, 640
    sc.render.filepath = os.environ["SL_PREVIEW"]
    bpy.ops.render.render(write_still=True)
tris = sum(len(p.vertices) - 2 for p in ob.data.polygons)
ucx_n = len([o for o in bpy.data.objects if o.name.startswith("UCX_" + NAME + "_")])
print("EXPORTED %s tris=%d ucx=%d dims_cm=%s button_at=%s" % (NAME, tris, ucx_n, tuple(round(d * 100) for d in ob.dimensions), front_button_at(GAP)))
