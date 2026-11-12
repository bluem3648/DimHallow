"""Sample wall panel for the wall material gallery in Lv_Modules (SM_Wall_SamplePanel).

A plain 4 m x 3 m slab, 30 cm thick, with metre-scale UVs (U along the wall, V up), so a wall material
shows at real size. One material slot, M_Wall.

Run headless:
    blender -b --python mapgen_blender.py --python build_panel.py
All sizes are UE cm. Pivot is the bottom centre, the show face looks towards -Y.
"""
import random

OUT = r"D:\Unreal_Project\project-temp\SourceArt\MapGen\Walls"
W, T, H = 400.0, 30.0, 300.0


def build_panel(name="SM_Wall_SamplePanel"):
    random.seed(1)
    b = Builder(name, ["M_Wall"])
    b.box((0, 0, H / 2), (W, T, H), "M_Wall")
    o = b.finish()
    for p in o.data.polygons:
        p.use_smooth = False
    ucx(name, 0, (0, 0, H / 2), (W, T, H))
    return o


if __name__ == "__main__" and bpy.app.background:
    for ob in list(bpy.data.objects):
        bpy.data.objects.remove(ob)
    build_panel()
    export_fbx("SM_Wall_SamplePanel", OUT)
    print("wall panel exported")
