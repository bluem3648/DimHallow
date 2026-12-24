"""Builds SM_Shelter_Shell alone and exports the FBX next to this file, after a change to its floor holes or walls.
    blender.exe -b --python SourceArt/MapGen/Shelter/run_shell.py
"""
import os
import random
import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
exec(open(os.path.join(HERE, "..", "Tools", "mapgen_blender.py"), encoding="utf-8").read())
exec(open(os.path.join(HERE, "build_shelter.py"), encoding="utf-8").read())
bpy.ops.wm.read_factory_settings(use_empty=True)
ob = build_shell(random.Random(7714))
export_fbx("SM_Shelter_Shell", HERE)
ucx_n = len([o for o in bpy.data.objects if o.name.startswith("UCX_SM_Shelter_Shell_")])
print("EXPORTED SM_Shelter_Shell ucx=%d dims_cm=%s mats=%s" % (ucx_n, tuple(round(d * 100) for d in ob.dimensions), [m.name for m in ob.data.materials]))
