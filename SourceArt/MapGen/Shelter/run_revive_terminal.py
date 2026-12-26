"""Builds SM_Shelter_ReviveTerminal and exports the FBX next to this file.
    D:/Blender/blender.exe -b --python SourceArt/MapGen/Shelter/run_revive_terminal.py
Set RT_PREVIEW to a .png path to also render a Workbench still.
"""
import os
import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
exec(open(os.path.join(HERE, "..", "Tools", "mapgen_blender.py"), encoding="utf-8").read())
exec(open(os.path.join(HERE, "build_revive_terminal.py"), encoding="utf-8").read())
bpy.ops.wm.read_factory_settings(use_empty=True)
ob = build_all()
export_fbx(NAME, HERE)
if os.environ.get("RT_PREVIEW"):
    render_preview(os.environ["RT_PREVIEW"])
tris = sum(len(p.vertices) - 2 for p in ob.data.polygons)
ucx_n = len([o for o in bpy.data.objects if o.name.startswith("UCX_" + NAME + "_")])
print("EXPORTED %s tris=%d ucx=%d dims_cm=%s" % (NAME, tris, ucx_n, tuple(round(d * 100) for d in ob.dimensions)))
