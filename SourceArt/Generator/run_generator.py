"""Builds the generator parts and exports one FBX per part next to this file.
    blender -b --python SourceArt/Generator/run_generator.py
"""
import os, sys
import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(HERE, "..", "MapGen", "Tools", "mapgen_blender.py")
exec(open(TOOLS, encoding="utf-8").read())
exec(open(os.path.join(HERE, "build_generator.py"), encoding="utf-8").read())

bpy.ops.wm.read_factory_settings(use_empty=True)
made = build_all()
for o in made:
    export_fbx(o.name, HERE)
    print("EXPORTED", o.name, len(o.data.polygons), "faces")
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "Generator.blend"))
