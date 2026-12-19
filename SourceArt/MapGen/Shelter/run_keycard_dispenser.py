"""Builds SM_Shelter_KeycardDispenser and exports the FBX next to this file.
    D:/Blender/blender.exe -b --python SourceArt/MapGen/Shelter/run_keycard_dispenser.py
Set KD_PREVIEW to a .png path to also render a Workbench still.
"""
import os
import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
exec(open(os.path.join(HERE, "..", "Tools", "mapgen_blender.py"), encoding="utf-8").read())
exec(open(os.path.join(HERE, "build_keycard_dispenser.py"), encoding="utf-8").read())
bpy.ops.wm.read_factory_settings(use_empty=True)
ob = build_all()
export_fbx(NAME, HERE)
if os.environ.get("KD_PREVIEW"):
    render_preview(os.environ["KD_PREVIEW"])
tris = sum(len(p.vertices) - 2 for p in ob.data.polygons)
ucx_n = len([o for o in bpy.data.objects if o.name.startswith("UCX_" + NAME + "_")])
print("EXPORTED %s tris=%d ucx=%d dims_cm=%s" % (NAME, tris, ucx_n, tuple(round(d * 100) for d in ob.dimensions)))
