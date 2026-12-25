"""Brings the sound seekers' nest into Unreal: egg meshes, their materials, the phonograph and its sounds, and puts them into the den
cave (Lv_Cave_M03). Nothing else in the level is touched. Run with the editor closed, after build_nest.py (and build_phonograph.py):
    UnrealEditor-Cmd.exe Dimhallow.uproject -run=pythonscript -script=<this file>
ue_import_cave.py rebuilds the level from scratch and runs this at its end. Safe to run again.
"""
import json
import os
import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(ROOT, "SourceArt", "MapGen", "Cave")
PH = os.path.join(ROOT, "SourceArt", "Items", "Phonograph")
DST, ITEM, AUDIO = "/Game/MapGen/Modules/Cave", "/Game/Items/Meshes/Phonograph", "/Game/Audio/Items"
LIB = "/Game/MapGen/Materials/Instances/"
MEL, EAL = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
LES = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EAS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
N = json.load(open(os.path.join(SRC, "nest_layout.json")))


def rot(yaw=0.0, pitch=0.0, roll=0.0):
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


PAINT = MEL.get_material_instance_texture_parameter_value(unreal.load_asset("/Game/MapGen/Modules/Hunter/Materials/MI_Hunter_Meat"), "BaseColor")


def make_mi(name, parent, scalars, tint):
    path = DST + "/Materials/" + name
    if not EAL.does_asset_exist(path):
        EAL.duplicate_asset(parent, path)
    mi = unreal.load_asset(path)
    for k, v in scalars.items():
        MEL.set_material_instance_scalar_parameter_value(mi, k, v)
    # the void flesh is nearly black on purpose: only its fibres are borrowed, the colour comes from the plain light paint
    MEL.set_material_instance_texture_parameter_value(mi, "BaseColor", PAINT)
    MEL.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(*tint, 1.0))
    MEL.update_material_instance(mi)
    EAL.save_loaded_asset(mi)
    return path


FLESH = LIB + "MI_Field_VoidFlesh"
WET = {"MossAmount": 0.0, "GrimeStrength": 0.0, "Wetness": 1.0, "Desaturation": 0.0}
SLOTS = {"M_EggDark": make_mi("MI_Nest_EggInside", FLESH, dict(WET, Tiling=1.5, NormalStrength=1.2), (0.07, 0.016, 0.013)),
         "M_Egg": make_mi("MI_Nest_Egg", FLESH, dict(WET, Tiling=1.2, NormalStrength=0.6), (0.24, 0.115, 0.08)),
         "M_Vein": make_mi("MI_Nest_Vein", FLESH, dict(WET, Tiling=2.0, NormalStrength=0.5), (0.07, 0.010, 0.010)),
         "M_Web": make_mi("MI_Nest_Skin", FLESH, dict(WET, Tiling=1.0, NormalStrength=1.4), (0.13, 0.066, 0.048)),
         "M_Wood": LIB + "MI_Prop_DeskWood", "M_Brass": LIB + "MI_Prop_Brass", "M_Iron": LIB + "MI_Lib_Iron", "M_Felt": LIB + "MI_Lib_PaintGreen",
         "M_Black": LIB + "MI_Lib_Rubber", "M_Label": LIB + "MI_Lib_PaintRed"}


def import_mesh(folder, name, dest, boxes=None, lods=False):
    """No Nanite: M_MapGen_Horror is not made for it and would turn into the default material"""
    t = unreal.AssetImportTask()
    t.filename, t.destination_path, t.destination_name = os.path.join(folder, name + ".fbx"), dest, name
    t.automated, t.save, t.replace_existing = True, False, True
    ui = unreal.FbxImportUI()
    ui.import_mesh, ui.import_materials, ui.import_textures, ui.import_as_skeletal = True, False, False, False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    ui.static_mesh_import_data.combine_meshes = True
    ui.static_mesh_import_data.auto_generate_collision = False
    ui.static_mesh_import_data.generate_lightmap_u_vs = False
    t.options = ui
    AT.import_asset_tasks([t])
    m = unreal.load_asset(dest + "/" + name)
    for i, s in enumerate(list(m.static_materials)):
        key = next((k for k in SLOTS if str(s.material_slot_name).startswith(k)), None)
        if key:
            m.set_material(i, unreal.load_asset(SLOTS[key]))
    ns = m.get_editor_property("nanite_settings")
    ns.set_editor_property("enabled", False)
    m.set_editor_property("nanite_settings", ns)
    if lods:
        m.set_editor_property("lod_group", "LargeProp")      # the engine's own steps; the static mesh subsystem is missing in a commandlet
    bs = m.get_editor_property("body_setup")
    if boxes is not None:
        ag = bs.get_editor_property("agg_geom")
        els = []
        for c, s, _r in boxes:
            e = unreal.KBoxElem()
            e.set_editor_property("center", unreal.Vector(*c))
            for k, v in zip("xyz", s):
                e.set_editor_property(k, v)
            els.append(e)
        ag.set_editor_property("box_elems", els)
        ag.set_editor_property("convex_elems", [])
        bs.set_editor_property("agg_geom", ag)
        bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_DEFAULT)
        m.set_editor_property("body_setup", bs)
    EAL.save_loaded_asset(m)
    b, ag = m.get_bounding_box(), m.get_editor_property("body_setup").get_editor_property("agg_geom")
    print("NESTUE mesh", name, "lods", m.get_num_lods(), "tris", [m.get_num_triangles(i) for i in range(m.get_num_lods())], "simple", len(ag.get_editor_property("box_elems")), len(ag.get_editor_property("convex_elems")), [round(v) for v in b.min.to_tuple()], [round(v) for v in b.max.to_tuple()],
          [str(s.material_slot_name) + "=" + (s.material_interface.get_name() if s.material_interface else "NONE") for s in m.static_materials])


import_mesh(SRC, "SM_Cave_EggsWall", DST + "/Meshes", [], lods=True)
import_mesh(SRC, "SM_Cave_EggsFloor", DST + "/Meshes", N["boxes"].get("SM_Cave_EggsFloor", []), lods=True)
import_mesh(PH, "SM_Item_Phonograph", ITEM, [((0, 0, 9), (34, 32, 18), 0), ((0, 16.5, 23), (5, 5, 14), 0), ((-12, 1, 33), (24, 24, 22), 0)])
import_mesh(PH, "SM_Item_Phonograph_Crank", ITEM)
import_mesh(PH, "SM_Item_Phonograph_Record", ITEM)

for name, loop in (("Phonograph_Loop", True), ("Phonograph_Needle", False)):
    t = unreal.AssetImportTask()
    t.filename, t.destination_path, t.destination_name = os.path.join(PH, name + ".wav"), AUDIO, name
    t.automated, t.save, t.replace_existing = True, False, True
    AT.import_asset_tasks([t])
    s = unreal.load_asset(AUDIO + "/" + name)
    s.set_editor_property("looping", loop)
    EAL.save_loaded_asset(s)
    print("NESTUE sound", name, round(s.get_editor_property("duration"), 2), "loop", s.get_editor_property("looping"))


# ---------------------------------------------------------------- the den
def spawn(cls, label, loc, r=None):
    a = EAS.spawn_actor_from_class(cls, unreal.Vector(*loc), r or rot())
    a.set_actor_label(label)
    a.set_folder_path("SoundNest")
    return a


def mesh(label, path, loc=(0, 0, 0), r=None, collide=True):
    a = spawn(unreal.StaticMeshActor, label, loc, r)
    c = a.static_mesh_component
    c.set_static_mesh(unreal.load_asset(path))
    c.set_editor_property("receives_decals", False)
    c.set_editor_property("ld_max_draw_distance", 6000.0)      # only ever seen from inside the cave
    if not collide:
        c.set_collision_profile_name("NoCollision")
    return a


LES.load_level(DST + "/Lv_Cave_M03")
n0 = len(EAS.get_all_level_actors())
for a in EAS.get_all_level_actors():
    if str(a.get_folder_path()) == "SoundNest":
        EAS.destroy_actor(a)
mesh("Nest_EggsWall", DST + "/Meshes/SM_Cave_EggsWall", collide=False)
mesh("Nest_EggsFloor", DST + "/Meshes/SM_Cave_EggsFloor")
x, y, z = N["nest"]
mesh("Nest_Crate", "/Game/MapGen/Props/Meshes/SM_Prop_Crate_B", (x, y, z - 1.5), rot(75))
nest = spawn(unreal.SoundSeekerNestActor, "SoundSeekerNest", (x, y, z))
# the horn looks out over the way in (+X)
point = next(c for c in nest.get_components_by_class(unreal.SceneComponent) if c.get_name() == "PhonographPoint")
point.set_editor_property("relative_location", unreal.Vector(0, 0, 45.0))
point.set_editor_property("relative_rotation", rot(75))
nest.set_editor_property("wall_spots", [unreal.Transform(location=unreal.Vector(p[0] - x, p[1] - y, p[2] - z), rotation=rot(yaw=w, pitch=e)) for p, w, e in N["walls"]])
# X out of the rock, Z the way the head points
nest.set_editor_property("decoration_spots", [unreal.Transform(location=unreal.Vector(p[0] - x, p[1] - y, p[2] - z), rotation=unreal.MathLibrary.make_rot_from_xz(unreal.Vector(*n), unreal.Vector(*h))) for p, n, h in N["show"]])
nest.set_editor_property("floor_spots", [unreal.Vector(p[0] - x, p[1] - y, p[2] - z) for p in N["floors"]])
print("NESTUE level", n0, "->", len(EAS.get_all_level_actors()), "walls", len(nest.get_editor_property("wall_spots")), "show", len(nest.get_editor_property("decoration_spots")), "floors", len(nest.get_editor_property("floor_spots")),
      "saved", LES.save_current_level())
