"""Builds the ritual site module meshes, exports one FBX each and saves Ritual_S01.blend next to this file.
    blender -b --python SourceArt/MapGen/Ritual/run_ritual.py
Set RT_PREVIEW_DIR to also render review stills (Workbench) into that folder.
"""
import os
import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
exec(open(os.path.join(HERE, "..", "Tools", "mapgen_blender.py"), encoding="utf-8").read())
exec(open(os.path.join(HERE, "build_ritual.py"), encoding="utf-8").read())
OUT = HERE
bpy.ops.wm.read_factory_settings(use_empty=True)
build_all()
export_all()
preview_layout()
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "Ritual_S01.blend"))
for n in NAMES:
    ob = bpy.data.objects[n]
    tris = sum(len(p.vertices) - 2 for p in ob.data.polygons)
    ucx_n = len([o for o in bpy.data.objects if o.name.startswith("UCX_" + n + "_")])
    print("EXPORTED %s tris=%d ucx=%d" % (n, tris, ucx_n))
print("HANGINGS", HANG_COUNT)
print("ITEM_SPOTS", [tuple(round(v) for v in s) for s in ITEM_SPOTS])
for spot, hits in check_item_spots():
    print("ITEM_CHECK", spot, hits)
if os.environ.get("RT_PREVIEW_DIR"):
    for p in render_previews(os.environ["RT_PREVIEW_DIR"]):
        print("RENDERED", p)
