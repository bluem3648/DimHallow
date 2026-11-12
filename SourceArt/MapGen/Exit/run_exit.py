"""Builds the exit module meshes and exports one FBX each next to this file.
    blender -b --python SourceArt/MapGen/Exit/run_exit.py
"""
import os
import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
exec(open(os.path.join(HERE, "..", "Tools", "mapgen_blender.py"), encoding="utf-8").read())
exec(open(os.path.join(HERE, "build_exit.py"), encoding="utf-8").read())
OUT = HERE
bpy.ops.wm.read_factory_settings(use_empty=True)
build_all()
export_all()
for n in NAMES:
    print("EXPORTED", n, len(bpy.data.objects[n].data.polygons))
