"""Builds the landfill module meshes, exports one FBX each and saves Landfill_M01.blend next to this file.
    blender -b --python SourceArt/MapGen/Landfill/run_landfill.py
Set LF_PREVIEW_DIR to also render review stills (Workbench) into that folder.
"""
import os
import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
exec(open(os.path.join(HERE, "..", "Tools", "mapgen_blender.py"), encoding="utf-8").read())
exec(open(os.path.join(HERE, "build_landfill.py"), encoding="utf-8").read())
bpy.ops.wm.read_factory_settings(use_empty=True)
build_all()
export_all(HERE)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "Landfill_M01.blend"))
for n in NAMES:
    ob = bpy.data.objects[n]
    tris = sum(len(p.vertices) - 2 for p in ob.data.polygons)
    ucx_n = len([o for o in bpy.data.objects if o.name.startswith("UCX_" + n + "_")])
    print("EXPORTED %s tris=%d ucx=%d" % (n, tris, ucx_n))
print("EDGE_X", EDGE_X, "RAMP_TOP_X", RAMP_TOP_X)
if os.environ.get("LF_PREVIEW_DIR"):
    for p in render_previews(os.environ["LF_PREVIEW_DIR"]):
        print("RENDERED", p)
