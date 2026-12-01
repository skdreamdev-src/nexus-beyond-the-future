"""Imports the WAVs in SourceArt/Audio that have no sound asset yet (ADR-030: the sector ambiences), without
re-importing and re-saving the existing ones the way a full `Nexus.ps1 content` run does. Names containing "Loop"
are set to loop, as in build_content.build_audio.

    .\\Scripts\\Build\\Nexus.ps1 py import_new_sounds.py
"""
import os

import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(PROJECT_DIR, "SourceArt", "Audio")
DEST = "/Game/NEXUS/Audio"
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log("NEXUS_SOUNDS " + msg)


def main():
    names = [os.path.splitext(f)[0] for f in sorted(os.listdir(SRC)) if f.lower().endswith(".wav")]
    missing = [n for n in names if not EAL.does_asset_exist(DEST + "/" + n)]
    log("{} WAVs, {} without an asset: {}".format(len(names), len(missing), ", ".join(missing) or "none"))
    if not missing:
        return
    tasks = []
    for name in missing:
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", os.path.join(SRC, name + ".wav"))
        task.set_editor_property("destination_path", DEST)
        task.set_editor_property("destination_name", name)
        task.set_editor_property("replace_existing", False)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", True)
        tasks.append(task)
    TOOLS.import_asset_tasks(tasks)
    for name in missing:
        sw = unreal.load_asset(DEST + "/" + name)
        if sw is None:
            unreal.log_error("NEXUS_SOUNDS FAILED to import " + name)
            continue
        sw.set_editor_property("looping", "Loop" in name)
        EAL.save_loaded_asset(sw)
        log("imported {} ({:.2f} s, looping {})".format(name, sw.get_editor_property("duration"), sw.get_editor_property("looping")))
    log("DONE")


main()
