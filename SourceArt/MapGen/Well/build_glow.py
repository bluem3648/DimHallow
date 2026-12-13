"""Shafts of light that rise from the treasure crate and leak out of the well's mouth: nested open cones, flaring from inside the shaft
to above the rim. U runs round the cone, V from the bottom up. The pivot is the well's centre on the ground.
blender -b --python build_glow.py"""
import bpy, math, os
HERE = os.path.dirname(os.path.abspath(__file__))
RINGS = [(-250, 46), (-120, 50), (0, 54), (85, 58), (150, 72), (235, 96)]
SHELLS = [1.0, 0.72, 0.42]
SEG = 40
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.scale_length = 0.01
verts, faces, uvs = [], [], []
low, high = RINGS[0][0], RINGS[-1][0]
for n, shell in enumerate(SHELLS):
    for k in range(len(RINGS) - 1):
        for s in range(SEG):
            quad = []
            for ring, seg in ((k, s), (k, s + 1), (k + 1, s + 1), (k + 1, s)):
                z, r = RINGS[ring]
                a = 2 * math.pi * seg / SEG
                quad.append(len(verts)); verts.append((r * shell * math.cos(a), r * shell * math.sin(a), z))
                uvs.append((seg / SEG + n * 0.37, (z - low) / (high - low)))
            faces.append(quad)
m = bpy.data.meshes.new("SM_Well_GlowShaft"); m.from_pydata(verts, [], faces)
layer = m.uv_layers.new(name="UV0")
for loop in m.loops: layer.data[loop.index].uv = uvs[loop.vertex_index]
m.materials.append(bpy.data.materials.new("M_Glow"))
o = bpy.data.objects.new("SM_Well_GlowShaft", m); bpy.context.scene.collection.objects.link(o)
bpy.context.view_layer.objects.active = o; o.select_set(True)
bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.remove_doubles(threshold=0.01); bpy.ops.object.mode_set(mode="OBJECT")
bpy.ops.object.shade_smooth()
bpy.ops.export_scene.fbx(filepath=os.path.join(HERE, "SM_Well_GlowShaft.fbx"), use_selection=True, object_types={"MESH"}, axis_forward="-Y", axis_up="Z",
                         apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE", bake_anim=False, mesh_smooth_type="OFF", use_tspace=False)
print("DONE", len(m.vertices), len(m.polygons))
