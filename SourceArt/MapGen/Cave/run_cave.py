"""Builds the cave meshes, exports one FBX each, writes cave_layout.json (collision boxes, floor heights) and saves Cave_M01.blend.
    D:/Blender/blender.exe -b --python SourceArt/MapGen/Cave/run_cave.py
Set CAVE_PREVIEW_DIR to also render review stills.
"""
import os
import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
exec(open(os.path.join(HERE, "..", "Tools", "mapgen_blender.py"), encoding="utf-8").read())
exec(open(os.path.join(HERE, "build_cave.py"), encoding="utf-8").read())
bpy.ops.wm.read_factory_settings(use_empty=True)
build_all()
export_all(HERE)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "Cave_M01.blend"), compress=True)
for n in NAMES:
    me = bpy.data.objects[n].data
    xs = [v.co for v in me.vertices]
    print("EXPORTED %s tris=%d boxes=%d min=(%.0f %.0f %.0f) max=(%.0f %.0f %.0f)" % (
        n, sum(len(p.vertices) - 2 for p in me.polygons), len(BOXES.get(n, [])),
        min(c.x for c in xs) * 100, min(-c.y for c in xs) * 100, min(c.z for c in xs) * 100,
        max(c.x for c in xs) * 100, max(-c.y for c in xs) * 100, max(c.z for c in xs) * 100))
if os.environ.get("CAVE_PREVIEW_DIR"):
    exec(open(os.path.join(HERE, "preview_cave.py"), encoding="utf-8").read())
