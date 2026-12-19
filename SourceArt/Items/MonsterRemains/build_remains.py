"""Builds SM_Item_MonsterRemains, the placeholder for what a dead monster leaves behind: a plain 30 cm ball.
    D:/Blender/blender.exe -b --python SourceArt/Items/MonsterRemains/build_remains.py
Writes SM_Item_MonsterRemains.fbx next to this file. Origin at the ball's centre; collision is a USP_ sphere.
In UE it uses MI_Field_VoidFlesh. Replace it with a real model later (2026-12-19, placeholder).
"""
import os
import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
NAME = "SM_Item_MonsterRemains"
RADIUS = 0.15   # m (30 cm across)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=16, radius=RADIUS)
ball = bpy.context.active_object
ball.name = NAME
bpy.ops.object.shade_smooth()
mat = bpy.data.materials.new("M_Remains")
ball.data.materials.append(mat)
bpy.ops.object.mode_set(mode="EDIT")
bpy.ops.uv.sphere_project()
bpy.ops.object.mode_set(mode="OBJECT")
bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=6, radius=RADIUS)
col = bpy.context.active_object
col.name = "USP_" + NAME + "_00"
bpy.ops.object.select_all(action="DESELECT")
ball.select_set(True)
col.select_set(True)
bpy.context.view_layer.objects.active = ball
bpy.ops.export_scene.fbx(filepath=os.path.join(HERE, NAME + ".fbx"), use_selection=True, object_types={"MESH"},
                         mesh_smooth_type="FACE", apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE",
                         axis_forward="-Z", axis_up="Y", add_leaf_bones=False)
print("EXPORTED", NAME, len(ball.data.polygons))
