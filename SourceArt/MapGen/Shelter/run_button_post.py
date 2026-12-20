"""Builds SM_Shelter_LiftButtonPost, the free-standing post carrying a lift's call button, and exports the FBX next to this file.
    D:/Blender/blender.exe -b --python SourceArt/MapGen/Shelter/run_button_post.py
The lifts themselves carry no button any more (2026-12-20): the shelter's sell button stands on this post in front of the
lift's front railing, and the lobby's start button stands on one between the map terminal and the lift.
Origin = the post's foot on the floor. The call box faces +X; SM_Exit_LiftButton sits at POST_BUTTON_AT, pressed in along -X.
Materials are the lift's (M_Rust, M_PaintYellow, M_PaintBlack), so they map to the same instances in UE.
Set BP_PREVIEW to a .png path to also render a Workbench still.
"""
import os
import random
import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
NAME = "SM_Shelter_LiftButtonPost"
BUTTON_Z = 120          # height of the button's centre above the floor
POST_BUTTON_AT = (8, 0, BUTTON_Z)   # AStartLiftActor / ALobbyLiftActor put SM_Exit_LiftButton here, from the post's origin
exec(open(os.path.join(HERE, "..", "Tools", "mapgen_blender.py"), encoding="utf-8").read())
bpy.ops.wm.read_factory_settings(use_empty=True)


def build_button_post(rnd):
    b = Builder(NAME, ["M_Rust", "M_PaintYellow", "M_PaintBlack"])
    # foot plate with four bolts
    b.box((0, 0, 2), (34, 34, 4), "M_Rust")
    for x in (-12, 12):
        for y in (-12, 12):
            b.cyl((x, y, 4.8), 1.6, 1.6, "Z", "M_Rust", seg=6, jitter=0.0)
    # post in hazard bands, so it reads as part of the lift from across the room
    top = BUTTON_Z - 8
    band = 16
    z = 4
    i = 0
    while z < top:
        h = min(band, top - z)
        b.box((0, 0, z + h / 2), (8, 8, h), "M_PaintYellow" if i % 2 == 0 else "M_PaintBlack")
        z += h
        i += 1
    # call box facing +X, the black face plate the button sits on, and a rain hood over it
    b.box((0, 0, BUTTON_Z), (14, 20, 16), "M_PaintYellow")
    b.box((7.5, 0, BUTTON_Z), (1, 16, 12), "M_PaintBlack")
    b.box((2, 0, BUTTON_Z + 9.5), (20, 24, 2), "M_Rust", rot=(0, -8, 0))
    # conduit from the box down the back of the post into the floor
    b.cyl((-6.5, 0, (BUTTON_Z - 8) / 2 + 2), 1.8, BUTTON_Z - 6, "Z", "M_PaintBlack", seg=8, jitter=0.0)
    o = b.finish()
    ucx(NAME, 0, (0, 0, (BUTTON_Z + 10) / 2), (16, 22, BUTTON_Z + 10))
    return o


ob = build_button_post(random.Random(7))
export_fbx(NAME, HERE)
if os.environ.get("BP_PREVIEW"):
    exec(open(os.path.join(HERE, "..", "Exit", "build_exit.py"), encoding="utf-8").read())
    btn = build_lift_button(random.Random(1))
    btn.location = (POST_BUTTON_AT[0] / 100, POST_BUTTON_AT[1] / 100, POST_BUTTON_AT[2] / 100)
    for o in bpy.data.objects:
        if o.name.startswith("UCX_"):
            o.hide_render = True
    from mathutils import Vector
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    bpy.context.scene.collection.objects.link(cam)
    cam.location = (1.4, -1.0, 1.5)
    d = Vector((0, 0, 0.8)) - cam.location
    cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.camera = cam
    sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
    bpy.context.scene.collection.objects.link(sun)
    sun.rotation_euler = (0.7, 0.2, 0.9)
    sc = bpy.context.scene
    sc.render.engine = "BLENDER_WORKBENCH"
    sc.display.shading.color_type = "MATERIAL"
    sc.render.resolution_x, sc.render.resolution_y = 500, 640
    sc.render.filepath = os.environ["BP_PREVIEW"]
    bpy.ops.render.render(write_still=True)
tris = sum(len(p.vertices) - 2 for p in ob.data.polygons)
print("EXPORTED %s tris=%d dims_cm=%s button_at=%s" % (NAME, tris, tuple(round(d * 100) for d in ob.dimensions), POST_BUTTON_AT))
