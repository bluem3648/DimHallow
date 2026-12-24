"""Builds the two waste items of the landfill commission (2026-12-19):
    SM_Item_WasteSack  black rubbish sack tied at the neck, about 38 cm tall. Held in one hand
    SM_Item_WasteDrum  sealed yellow drum of heavy waste, 36 cm across and 48 cm tall, rolling hoops, hazard band, bung.
                       Carried in both arms
    D:/Blender/blender.exe -b --python SourceArt/Items/Waste/build_waste.py
Writes the FBX files next to this file. Origins at the middle of each item; collision is UCX convex pieces.
Material slots (UE):  M_Bag -> MI_Landfill_Bag   M_Tie -> MI_Lib_Twine
                      M_Drum -> MI_Exit_PaintYellow   M_Rim -> MI_Lib_Rust   M_Band -> MI_Lib_PaintRed
"""
import math
import os
import random
import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
exec(open(os.path.join(HERE, "..", "..", "MapGen", "Tools", "mapgen_blender.py"), encoding="utf-8").read())

bpy.ops.wm.read_factory_settings(use_empty=True)
random.seed(7)


def sack():
    """Lumpy bag: a lathe with uneven bulges, gathered neck and a twist tie, slumped a little to one side."""
    b = Builder("SM_Item_WasteSack", ["M_Bag", "M_Tie"])
    # profile (radius, z) from the bottom to the neck, z from -19 to +19
    prof = [(0.0, -19.0), (10.0, -18.5), (16.0, -15.0), (18.5, -9.0), (18.0, -1.0), (16.5, 6.0), (12.0, 11.0),
            (6.0, 14.0), (3.0, 15.0), (3.0, 16.0)]
    b.lathe(prof, "M_Bag", c=(0, 0, 0), axis="Z", seg=20)
    # crumpled ears above the tie
    for k in range(3):
        a = k * 2 * math.pi / 3 + 0.4
        b.chamfer_box((math.cos(a) * 2.5, math.sin(a) * 2.5, 19.0), (5.0, 1.2, 6.0), "M_Bag", bev=0.4, rot=(15, math.degrees(a), 10))
    b.torus((0, 0, 15.6), 3.4, 0.7, "M_Tie", seg=12, ring=6)
    ob = b.finish(smooth=50)
    # squash and dent the bag so it is not a perfect turned shape
    me = ob.data
    for v in me.vertices:
        x, y, z = v.co
        bump = 1.0 + 0.08 * math.sin(3 * math.atan2(y, x) + z * 18) + 0.05 * math.sin(5 * math.atan2(y, x) - z * 25)
        if z < 0.15:
            v.co.x, v.co.y = x * bump * 1.06, y * bump * 0.94
    ucx_b = Builder("UCX_SM_Item_WasteSack_00", ["UCX"])
    ucx_b.cyl((0, 0, -2), 17.5, 34, "Z", "UCX", seg=8, jitter=0.0)
    ucx_b.finish().display_type = "WIRE"
    return ob


def drum():
    """Small steel drum: straight body with two rolling hoops, top and bottom chimes, a bung and a hazard band."""
    b = Builder("SM_Item_WasteDrum", ["M_Drum", "M_Rim", "M_Band"])
    R, Hh = 18.0, 24.0
    b.cyl((0, 0, 0), R, 2 * Hh - 2, "Z", "M_Drum", seg=24, jitter=0.0)
    for z in (-Hh + 1.2, Hh - 1.2):
        b.torus((0, 0, z), R + 0.2, 1.3, "M_Rim", seg=24, ring=6)
    for z in (-8.0, 8.0):
        b.torus((0, 0, z), R + 0.3, 0.9, "M_Drum", seg=24, ring=6)
    b.cyl((0, 0, 0), R + 0.15, 7.0, "Z", "M_Band", seg=24, jitter=0.0)
    b.cyl((8.0, 3.0, Hh + 0.6), 2.6, 1.6, "Z", "M_Rim", seg=10, jitter=0.0)
    b.cyl((-9.0, -4.0, Hh + 0.4), 1.6, 1.2, "Z", "M_Rim", seg=8, jitter=0.0)
    ob = b.finish(smooth=40)
    ucx_b = Builder("UCX_SM_Item_WasteDrum_00", ["UCX"])
    ucx_b.cyl((0, 0, 0), R + 1.0, 2 * Hh, "Z", "UCX", seg=10, jitter=0.0)
    ucx_b.finish().display_type = "WIRE"
    return ob


for make in (sack, drum):
    ob = make()
    export_fbx(ob.name, HERE)
    tris = sum(len(p.vertices) - 2 for p in ob.data.polygons)
    dims = [round(d * 100, 1) for d in ob.dimensions]
    print("EXPORTED", ob.name, "tris", tris, "size_cm", dims)
