"""Builds the quota terminal and exports SM_QuotaTerminal.fbx next to this file.
    blender -b --python SourceArt/Interaction/QuotaTerminal/run_quota_terminal.py
"""
import os
import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(HERE, "..", "..", "MapGen", "Tools", "mapgen_blender.py")
exec(open(TOOLS, encoding="utf-8").read())
exec(open(os.path.join(HERE, "build_quota_terminal.py"), encoding="utf-8").read())

bpy.ops.wm.read_factory_settings(use_empty=True)
made = build_all()
for o in made:
    export_fbx(o.name, HERE)
    dims = o.dimensions
    print("EXPORTED", o.name, len(o.data.polygons), "faces", "size cm X%.1f Y%.1f Z%.1f" % (dims.y * 100, dims.x * 100, dims.z * 100))
c, n = glass_centre()
print("GLASS centre cm", tuple(round(v, 2) for v in c), "normal", tuple(round(v, 3) for v in n), "size", SCR_W, SCR_H)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "QuotaTerminal.blend"))
