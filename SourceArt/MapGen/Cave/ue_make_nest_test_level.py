"""Makes /Game/Levels/Commission_Phonograph_test: the shelter with the den cave in front of it, for playing the phonograph commission.
A copy of Commission_Ritual_test (never changed itself) with the altar swapped for Lv_Cave_M03. If the level is there already only its game mode is set.
Run with the editor closed:  UnrealEditor-Cmd.exe Dimhallow.uproject -run=pythonscript -script=<this file>
"""
import unreal

SRC, DST = "/Game/Levels/Commission_Ritual_test", "/Game/Levels/Commission_Phonograph_test"
EAL = unreal.EditorAssetLibrary
LES = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EAS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

if EAL.does_asset_exist(DST):
    print("NESTLV exists already", LES.load_level(DST))
else:
    print("NESTLV new level", LES.new_level_from_template(DST, SRC))
    li = next(a for a in EAS.get_all_level_actors() if a.get_actor_label() == "LI_Altar_S01")
    li.set_editor_property("world_asset", unreal.load_asset("/Game/MapGen/Modules/Cave/Lv_Cave_M03"))
    li.set_actor_label("LI_Cave_M03")
    # the main mouth is on the module's +X side: turned to look at the shelter's trench
    li.set_actor_location_and_rotation(unreal.Vector(5500, 0, 0), unreal.Rotator(roll=0, pitch=0, yaw=180), False, True)
    print("NESTLV", [(a.get_actor_label(), [round(v) for v in a.get_actor_location().to_tuple()], str(a.get_editor_property("world_asset").get_name())) for a in EAS.get_all_level_actors() if isinstance(a, unreal.LevelInstance)],
          )
# the same as the real map (Lv_MapGen_Main): without it the default game mode gives another character
mode = EAL.load_blueprint_class("/Game/Maps/MultiplayerTest/BP_MultiplayerTestGameMode")
settings = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_world_settings()
settings.set_editor_property("default_game_mode", mode)
print("NESTLV game mode", settings.get_editor_property("default_game_mode").get_name(), "saved", LES.save_current_level())
