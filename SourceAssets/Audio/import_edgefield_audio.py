"""Imports the edge field's two sounds into /Game/Audio.

    Monster/VoidHandCry.wav     -> /Game/Audio/Monster/SW_VoidHandCry
        The warning cry, the first 6 seconds of a whale song, down-mixed to mono so Unreal can
        place it in 3D, with a short fade on the cut. AEdgeFieldDeathZone picks it up by path.
    Monster/VoidHandImpact.wav  -> /Game/Audio/Monster/SW_VoidHandImpact
        The slam as the palm hits the ground, the first 3 seconds of a long drop with the tail
        faded off. AVoidHandStrike plays it the moment it lands.
    Environment/EdgeFieldWind.ogg -> /Game/Audio/Environment/SW_EdgeFieldWind
        Wind heard only by the player who is out in the edge field. Stereo and looping, since it
        plays flat in that player's ears rather than from a spot in the world.

Run with the editor closed:
    UnrealEditor-Cmd.exe <repo>/Dimhallow.uproject -run=pythonscript -script="<repo>/SourceAssets/Audio/import_edgefield_audio.py"
"""
import os
import unreal

SRC = os.path.join(unreal.Paths.project_dir(), "SourceAssets", "Audio")
TAG = "[ImportAudio]"

# source file, destination folder, asset name, looping
SOUNDS = [
    (os.path.join("Monster", "VoidHandCry.wav"), "/Game/Audio/Monster", "SW_VoidHandCry", False),
    (os.path.join("Monster", "VoidHandImpact.wav"), "/Game/Audio/Monster", "SW_VoidHandImpact", False),
    (os.path.join("Environment", "EdgeFieldWind.ogg"), "/Game/Audio/Environment", "SW_EdgeFieldWind", True),
]

tasks = []
for relative, folder, name, _ in SOUNDS:
    task = unreal.AssetImportTask()
    task.filename = os.path.join(SRC, relative)
    task.destination_path = folder
    task.destination_name = name
    task.replace_existing = True
    task.automated = True
    task.save = False
    tasks.append(task)

unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

looping = {name: loop for _, _, name, loop in SOUNDS}
for task in tasks:
    for path in task.imported_object_paths:
        asset = unreal.load_asset(path)
        if asset is None:
            unreal.log_error(f"{TAG} failed {path}")
            continue
        asset.set_editor_property("sound_group", unreal.SoundGroup.SOUNDGROUP_EFFECTS)
        asset.set_editor_property("looping", looping.get(asset.get_name(), False))
        unreal.EditorAssetLibrary.save_loaded_asset(asset, False)
        unreal.log(f"{TAG} {path} duration={asset.get_editor_property('duration')} looping={asset.get_editor_property('looping')}")
unreal.log(f"{TAG} done {len(tasks)}")
