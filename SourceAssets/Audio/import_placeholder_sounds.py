"""Imports the synthesized placeholder WAVs from SourceAssets/Audio into /Game/Audio as SoundWave assets."""
import os
import unreal

SRC = os.path.join(unreal.Paths.project_dir(), "SourceAssets", "Audio")
LOOPING = {"SW_MedkitBandage", "SW_MusicTitle", "SW_MusicLobby", "SW_AmbienceGame"}
TAG = "[ImportAudio]"

tasks = []
for folder in ("Items", "UI", "Music"):
    for name in sorted(os.listdir(os.path.join(SRC, folder))):
        if not name.lower().endswith(".wav"):
            continue
        task = unreal.AssetImportTask()
        task.filename = os.path.join(SRC, folder, name)
        task.destination_path = "/Game/Audio/" + folder
        task.destination_name = os.path.splitext(name)[0]
        task.replace_existing = True
        task.automated = True
        task.save = False
        tasks.append(task)

unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

for task in tasks:
    for path in task.imported_object_paths:
        asset = unreal.load_asset(path)
        if asset is None:
            unreal.log_error(f"{TAG} failed {path}")
            continue
        name = asset.get_name()
        if name in LOOPING:
            asset.set_editor_property("looping", True)
        if name.startswith("SW_Music") or name.startswith("SW_Ambience"):
            asset.set_editor_property("sound_group", unreal.SoundGroup.SOUNDGROUP_MUSIC)
        elif name.startswith("SW_UI"):
            asset.set_editor_property("sound_group", unreal.SoundGroup.SOUNDGROUP_UI)
        else:
            asset.set_editor_property("sound_group", unreal.SoundGroup.SOUNDGROUP_EFFECTS)
        unreal.EditorAssetLibrary.save_loaded_asset(asset, False)
        unreal.log(f"{TAG} {path} looping={asset.get_editor_property('looping')}")
unreal.log(f"{TAG} done {len(tasks)}")
