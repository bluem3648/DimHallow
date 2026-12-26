"""Brings the cave into Unreal: meshes, materials, map icon, the three module levels, the module list and the Lv_Modules preview.
Run with the editor closed (or paste into its Python console):
    UnrealEditor-Cmd.exe Dimhallow.uproject -run=pythonscript -script=<this file>
Safe to run again: it replaces only what it made. Rotators are always written with names: unreal.Rotator's order is roll, pitch, yaw.
"""
import json
import os
import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(ROOT, "SourceArt", "MapGen", "Cave")
DST = "/Game/MapGen/Modules/Cave"
MI, CM = "/Game/MapGen/Materials/Instances/", DST + "/Materials/"
MEL, EAL = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
LES = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EAS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
D = json.load(open(os.path.join(SRC, "cave_layout.json")))


def rot(yaw=0.0, pitch=0.0, roll=0.0):
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


# ---------------------------------------------------------------- materials
def make_mi(name, parent, scalars, vectors, textures=None):
    path = CM + name
    if not EAL.does_asset_exist(path):
        EAL.duplicate_asset(MI + parent, path)
    mi = unreal.load_asset(path)
    for k, v in scalars.items():
        MEL.set_material_instance_scalar_parameter_value(mi, k, v)
    for k, v in vectors.items():
        MEL.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*v, 1.0))
    for k, v in (textures or {}).items():
        MEL.set_material_instance_texture_parameter_value(mi, k, unreal.load_asset(v))
    MEL.update_material_instance(mi)
    EAL.save_loaded_asset(mi)


def ground_tex(n):
    return {p: "/Game/MapGen/Ground/Textures/T_Ground_%s_%s" % (n, s) for p, s in (("BaseColor", "BC"), ("Normal", "N"), ("Roughness", "R"))}


BARE = {"MossAmount": 0.0, "GrimeHeight": 90.0}
make_mi("MI_Cave_Rock", "MI_Forest_Rock", dict(BARE, Wetness=0.7, NormalStrength=2.2, Tiling=0.3), {"Tint": (0.36, 0.34, 0.31)})
make_mi("MI_Cave_RockOut", "MI_Forest_Rock", dict(NormalStrength=1.8), {"Tint": (0.6, 0.6, 0.58)})
make_mi("MI_Cave_Drip", "MI_Forest_Rock", dict(BARE, Wetness=0.85, Tiling=0.7, NormalStrength=0.7), {"Tint": (0.6, 0.54, 0.45)})
make_mi("MI_Cave_Earth", "MI_Forest_Rock", dict(BARE, Wetness=0.4, Tiling=0.5, NormalStrength=2.0), {"Tint": (0.45, 0.37, 0.29)}, ground_tex("Dirt"))
make_mi("MI_Cave_FloorDirt", "MI_Forest_Rock", dict(BARE, GrimeStrength=0.2, Wetness=0.5, Tiling=0.5), {"Tint": (0.55, 0.51, 0.46)}, ground_tex("Dirt"))
make_mi("MI_Cave_FloorGravel", "MI_Forest_Rock", dict(BARE, GrimeStrength=0.2, Wetness=0.4, Tiling=0.5), {"Tint": (0.42, 0.4, 0.37)}, ground_tex("Gravel"))
make_mi("MI_Cave_FloorMud", "MI_Forest_Rock", dict(BARE, GrimeStrength=0.2, Wetness=0.7, Tiling=0.5), {"Tint": (0.7, 0.63, 0.55)}, ground_tex("Mud"))

SLOTS = {"M_RockOut": CM + "MI_Cave_RockOut", "M_RockIn": CM + "MI_Cave_Rock", "M_Floor": CM + "MI_Cave_FloorDirt", "M_Drip": CM + "MI_Cave_Drip",
         "M_Cloth": "/Game/MapGen/Modules/Campsite/Materials/MI_Camp_Cloth", "M_Canvas": "/Game/MapGen/Modules/Campsite/Materials/MI_Camp_CanvasDirty",
         "M_Metal": MI + "MI_Lib_Galv", "M_Rust": MI + "MI_Lib_Rust", "M_Iron": MI + "MI_Lib_Iron", "M_Rail": MI + "MI_Lib_Rust",
         "M_Leather": "/Game/MapGen/Modules/Hunter/Materials/MI_Hunter_Hide", "M_Glass": MI + "MI_Lib_PaintCream", "M_Bulb": MI + "MI_Lamp_BulbWarm",
         "M_Timber": MI + "MI_Lib_WoodDark", "M_Plank": MI + "MI_Lib_Wood", "M_Ore": MI + "MI_Lib_StoneDark", "M_Root": MI + "MI_Forest_BarkV2",
         "M_Bone": "/Game/MapGen/Modules/Hunter/Materials/MI_Hunter_Bone", "M_Dark": MI + "MI_Lib_Rubber", "M_Straw": MI + "MI_Lib_Straw",
         "M_Fur": "/Game/MapGen/Modules/Hunter/Materials/MI_Hunter_HideDark"}


# ---------------------------------------------------------------- meshes
def import_mesh(name):
    t = unreal.AssetImportTask()
    t.filename, t.destination_path, t.destination_name = os.path.join(SRC, name + ".fbx"), DST + "/Meshes", name
    t.automated, t.save, t.replace_existing = True, False, True
    ui = unreal.FbxImportUI()
    ui.import_mesh, ui.import_materials, ui.import_textures, ui.import_as_skeletal = True, False, False, False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    ui.static_mesh_import_data.combine_meshes = True
    ui.static_mesh_import_data.auto_generate_collision = False
    ui.static_mesh_import_data.generate_lightmap_u_vs = False
    t.options = ui
    AT.import_asset_tasks([t])
    m = unreal.load_asset(DST + "/Meshes/" + name)
    for i, s in enumerate(list(m.static_materials)):
        key = next((k for k in SLOTS if str(s.material_slot_name).startswith(k)), None)
        if key:
            m.set_material(i, unreal.load_asset(SLOTS[key]))
    ns = m.get_editor_property("nanite_settings")
    ns.set_editor_property("enabled", name != "SM_Cave_Core")
    # the shell collides as drawn, so its fallback keeps every triangle
    ns.set_editor_property("fallback_target", unreal.NaniteFallbackTarget.PERCENT_TRIANGLES)
    ns.set_editor_property("fallback_percent_triangles", 1.0)
    m.set_editor_property("nanite_settings", ns)      # rebuilds the mesh
    boxes = D["core"] if name == "SM_Cave_Core" else D["boxes"].get(name, [])
    bs = m.get_editor_property("body_setup")
    ag = bs.get_editor_property("agg_geom")
    els = []
    for c, s, *r in boxes:
        e = unreal.KBoxElem()
        e.set_editor_property("center", unreal.Vector(*c))
        for k, v in zip("xyz", s):
            e.set_editor_property(k, v)
        if r:
            e.set_editor_property("rotation", rot(pitch=r[0][0], yaw=r[0][1], roll=r[0][2]))
        els.append(e)
    ag.set_editor_property("box_elems", els)
    ag.set_editor_property("convex_elems", [])
    bs.set_editor_property("agg_geom", ag)
    F = unreal.CollisionTraceFlag
    bs.set_editor_property("collision_trace_flag", F.CTF_USE_COMPLEX_AS_SIMPLE if name == "SM_Cave_Shell" else F.CTF_USE_SIMPLE_AS_COMPLEX if name == "SM_Cave_Core" else F.CTF_USE_DEFAULT)
    m.set_editor_property("body_setup", bs)
    EAL.save_loaded_asset(m)
    b = m.get_bounding_box()
    print("CAVEUE mesh", name, "boxes", len(els), "min", [round(v) for v in b.min.to_tuple()], "max", [round(v) for v in b.max.to_tuple()],
          [str(s.material_slot_name) + "=" + (s.material_interface.get_name() if s.material_interface else "NONE") for s in m.static_materials])


MESHES = ["Shell", "Core", "Dripstone", "Camp", "Timber", "Rails", "Cart", "Lantern", "Roots", "Bones", "BonesFew", "Nest"]
for n in MESHES:
    import_mesh("SM_Cave_" + n)

t = unreal.AssetImportTask()
t.filename = os.path.join(ROOT, "SourceArt", "FieldMap", "Icons", "T_MapIcon_Cave.png")
t.destination_path, t.destination_name = "/Game/UI/FieldMap/Icons", "T_MapIcon_Cave"
t.automated, t.save, t.replace_existing = True, False, True
AT.import_asset_tasks([t])
tex, ref = unreal.load_asset("/Game/UI/FieldMap/Icons/T_MapIcon_Cave"), unreal.load_asset("/Game/UI/FieldMap/Icons/T_MapIcon_Junkyard")
for p in ("compression_settings", "srgb", "mip_gen_settings", "lod_group", "never_stream", "filter"):
    tex.set_editor_property(p, ref.get_editor_property(p))
EAL.save_loaded_asset(tex)


# ---------------------------------------------------------------- levels
def spawn(cls, label, folder, loc, r=None):
    a = EAS.spawn_actor_from_class(cls, unreal.Vector(*loc), r or rot())
    a.set_actor_label(label)
    a.set_folder_path(folder)
    return a


def mesh(label, folder, path, loc=(0, 0, 0), r=None, scale=1.0, collide=True):
    a = spawn(unreal.StaticMeshActor, label, folder, loc, r)
    c = a.static_mesh_component
    c.set_static_mesh(unreal.load_asset(path))
    c.set_editor_property("receives_decals", False)
    if not collide:
        c.set_collision_profile_name("NoCollision")
    a.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    return a


P, R = "/Game/MapGen/Props/Meshes/", "/Game/MapGen/Forest/Meshes/"
CA, CB, BA = (P + "SM_Prop_Crate_A", 62, (30, 20)), (P + "SM_Prop_Crate_B", 46, (22, 15)), (P + "SM_Prop_BarrelWood", 86, (18, 18))
ROCKS = [("Boulder_A", (1660, 1500), 40, 1.1), ("Boulder_B", (1560, -1480), 120, 1.0), ("Boulder_A", (-1600, 1560), 200, 1.0), ("RockPile_E", (1720, 420), 70, 0.9),
         ("RockPile_E", (-1000, -1770), 10, 0.8), ("Rock_C", (1800, -330), 30, 1.0), ("Rock_C", (-240, -1840), 160, 0.9), ("Rock_D", (1880, 330), 80, 1.0),
         ("Rock_D", (-880, -1890), 220, 1.1), ("Rock_C", (-1560, -1500), 260, 1.2)]


def level(code, floor, wall, parts, props):
    path = DST + "/Lv_Cave_" + code
    if not EAL.does_asset_exist(path):
        EAL.duplicate_asset("/Game/MapGen/Modules/Ritual/Lv_Ritual_S01", path)
    LES.load_level(path)
    for a in EAS.get_all_level_actors():
        if a.get_class().get_name() in ("StaticMeshActor", "MapGenItemArea", "DecalActor", "PointLight"):
            EAS.destroy_actor(a)
    print("CAVEUE left over", code, [(a.get_actor_label(), a.get_class().get_name()) for a in EAS.get_all_level_actors()])
    M = DST + "/Meshes/SM_Cave_"
    sh = mesh("Cave_Shell", "Cave", M + "Shell")
    for i, s in enumerate(sh.static_mesh_component.static_mesh.static_materials):
        n = str(s.material_slot_name)
        if n.startswith("M_Floor"):
            sh.static_mesh_component.set_material(i, unreal.load_asset(CM + floor))
        elif n.startswith("M_RockIn"):
            sh.static_mesh_component.set_material(i, unreal.load_asset(CM + wall))
    core = mesh("Cave_Core", "Cave", M + "Core")
    core.set_actor_hidden_in_game(True)
    for n in parts:
        if n == "Cart":
            x, y, z, yaw = D["cart"]
            mesh("Cave_Cart", "Dressing", M + n, (x, y, z), rot(yaw))
        else:
            mesh("Cave_" + n, "Dressing", M + n, collide="SM_Cave_" + n in D["boxes"])
    if "Timber" in parts:
        for i, (x, y, z, yaw) in enumerate(D["lamps"]):
            mesh("Lantern_%02d" % (i + 1), "Lights", M + "Lantern", (x, y, z), rot(yaw), collide=False)
            l = spawn(unreal.PointLight, "PL_Lantern_%02d" % (i + 1), "Lights", (x, y, z - 62))
            c = l.point_light_component
            c.set_mobility(unreal.ComponentMobility.MOVABLE)
            for k, v in (("intensity_units", unreal.LightUnits.LUMENS), ("intensity", 45.0), ("use_temperature", True), ("temperature", 2100.0),
                         ("attenuation_radius", 750.0), ("source_radius", 3.0), ("specular_scale", 0.4)):
                c.set_editor_property(k, v)
    for i, (n, (x, y), yaw, s) in enumerate(ROCKS):
        mesh("Rock_%02d" % (i + 1), "Rocks", R + "SM_Forest_" + n, (x, y, -8), rot(yaw), s)
    for i, (spot, (path_, top, ext), yaw) in enumerate(props):
        x, y, z, _ok = D["spots"][spot]
        mesh("Prop_%02d" % (i + 1), "ItemProps", path_, (x, y, z - 1.5), rot(yaw))
        a = spawn(unreal.MapGenItemArea, "ItemArea_%02d" % (i + 1), "ItemAreas", (x, y, z - 1.5 + top + 15), rot(yaw))
        a.get_component_by_class(unreal.BoxComponent).set_box_extent(unreal.Vector(ext[0], ext[1], 30))
    for lab, loc, size, mat in (("GroundDecal_Mouth", (1880, 60, 0), (80, 260, 230), "MI_GroundDecal_Dirt"), ("GroundDecal_Path", (2130, 60, 0), (80, 180, 380), "MI_GroundDecal_Trampled"),
                                ("GroundDecal_Back", (-600, -1880, 0), (80, 230, 260), "MI_GroundDecal_Dirt")):
        d = spawn(unreal.DecalActor, lab, "Ground", loc, rot(pitch=-90.0))
        d.decal.set_decal_material(unreal.load_asset(MI + mat))
        d.decal.set_editor_property("decal_size", unreal.Vector(*size))
    print("CAVEUE level", code, "actors", len(EAS.get_all_level_actors()), "saved", LES.save_current_level())
    return path


L1 = level("M01", "MI_Cave_FloorDirt", "MI_Cave_Rock", ["Dripstone", "Camp", "BonesFew"],
           [("CRATE_NOOK_A", CA, 25), ("CRATE_NOOK_B", CB, -20), ("CRATE_HALL", CA, 80), ("BARREL_LOOP", BA, 0)])
L2 = level("M02", "MI_Cave_FloorGravel", "MI_Cave_Rock", ["Timber", "Rails", "Cart"],
           [("CRATE_NOOK_A", CA, 25), ("CRATE_NOOK_B", CB, -20), ("CRATE_HALL", CA, 85), ("BARREL_LOOP", BA, 0), ("CRATE_JCT", CA, -65)])
L3 = level("M03", "MI_Cave_FloorMud", "MI_Cave_Earth", ["Roots", "Bones", "Nest"],
           [("CRATE_NOOK_A", CB, 40), ("CRATE_NOOK_B", CA, -35), ("BARREL_HALL", BA, 0), ("BARREL_LOOP", CB, 15)])

# ---------------------------------------------------------------- module list: our three entries only, the rest is left as it was
da = unreal.load_asset("/Game/MapGen/Data/DA_MapGen_Modules")
mods = list(da.get_editor_property("modules"))
before = [m.export_text() for m in mods if not str(m.get_editor_property("id")).startswith("Cave")]
mods = [m for m in mods if not str(m.get_editor_property("id")).startswith("Cave")]
for i, lv, label in (("Cave", L1, "동굴"), ("CaveMine", L2, "폐광"), ("CaveDen", L3, "짐승 굴")):
    e = unreal.MapGenModuleEntry()
    for k, v in (("id", i), ("level", unreal.load_asset(lv)), ("size", unreal.MapGenSlotSize.M), ("role", unreal.MapGenModuleRole.NORMAL), ("max_count", 1),
                 ("weight", 0.35), ("map_label", label)):
        e.set_editor_property(k, v)
    mods.append(e)
da.set_editor_property("modules", mods)
now = [m.export_text() for m in da.get_editor_property("modules")]
if now[:len(before)] != before:
    raise RuntimeError("module list changed beyond the cave entries, not saved")
print("CAVEUE modules", len(before), "->", len(now), "saved", EAL.save_loaded_asset(da))

# ---------------------------------------------------------------- previews in Lv_Modules
LES.load_level("/Game/MapGen/Level/Lv_Modules")
n0 = len(EAS.get_all_level_actors())
for a in EAS.get_all_level_actors():
    if a.get_actor_label().startswith(("LI_Cave_", "Showcase_Floor_Cave")):
        EAS.destroy_actor(a)
for lv, y in ((L1, 4500), (L2, -1500), (L3, -7500)):
    c = lv[-3:]
    li = spawn(unreal.LevelInstance, "LI_Cave_" + c, "Modules", (30000, y, 0))
    li.set_editor_property("world_asset", unreal.load_asset(lv))
    f = mesh("Showcase_Floor_Cave_" + c, "Showcase/Ground", "/Engine/BasicShapes/Cube", (30000, y, -7))
    f.static_mesh_component.set_editor_property("receives_decals", True)
    f.static_mesh_component.set_material(0, unreal.load_asset(MI + "MI_Ground_Main"))
    f.set_actor_scale3d(unreal.Vector(44, 44, 0.1))
print("CAVEUE Lv_Modules actors", n0, "->", len(EAS.get_all_level_actors()), "saved", LES.save_current_level())

# the sound seekers' nest goes back into the den, which was just rebuilt without it
exec(open(os.path.join(SRC, "ue_import_nest.py"), encoding="utf-8").read())
