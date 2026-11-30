"""Builds the fallen pylon module meshes, exports one FBX each and saves Pylon_M01.blend next to this file.
    blender -b --python SourceArt/MapGen/Pylon/run_pylon.py
"""
import os
import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
exec(open(os.path.join(HERE, "..", "Tools", "mapgen_blender.py"), encoding="utf-8").read())
exec(open(os.path.join(HERE, "build_pylon.py"), encoding="utf-8").read())
OUT = HERE
bpy.ops.wm.read_factory_settings(use_empty=True)
build_all()
export_all()
preview_layout()
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "Pylon_M01.blend"))
for n in NAMES:
    print("EXPORTED", n, len(bpy.data.objects[n].data.polygons))
