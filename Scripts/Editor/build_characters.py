"""Rebuilds only the Blender character setup (ADR-028), without regenerating the rest of the content:
mask textures, M_Nexus_CharBaked and its instances, slot assignment on SKM_Nexus_Hero / SKM_Nexus_Robot, level
of detail, and the character fields of DA_NexusGame. (A full `Nexus.ps1 content` run does the same as part of
build_content.main.)

Run after import_characters.py:  .\\Scripts\\Build\\Nexus.ps1 py build_characters.py
"""
import os
import sys

import unreal

os.environ["NEXUS_CONTENT_LIB"] = "1"
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_content as bc  # noqa: E402

ROOT = bc.ROOT
EAL = unreal.EditorAssetLibrary


def lod(path, count=3):
    """Generated LODs (LOD1 50 %, LOD2 25 % of the triangles by the engine's default reduction settings)."""
    mesh = unreal.load_asset(path)
    try:
        sub = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
        ok = sub.regenerate_lod(mesh, count, False, False)
        EAL.save_loaded_asset(mesh)
        bc.log("{}: LODs regenerated ({}), now {}".format(path.rsplit("/", 1)[1], ok, mesh.get_lod_num() if hasattr(mesh, "get_lod_num") else "?"))
    except Exception as exc:  # noqa: BLE001
        bc.log("{}: LOD generation not available: {}".format(path, exc))


def main():
    inst = ROOT + "/Materials/Instances/"
    det = ROOT + "/Textures/Detail/"
    m = {"energy_azure": unreal.load_asset(inst + "MI_Energy_Azure"), "energy_red": unreal.load_asset(inst + "MI_Energy_Red")}
    dt = {k: unreal.load_asset(det + n) for k, n in (("panel_n", "T_Detail_ArmorPanel_N"), ("fabric_n", "T_Detail_Fabric_N"),
                                                     ("brushed_n", "T_Detail_BrushedMetal_N"), ("masks", "T_Detail_Masks"))}
    if not bc.build_blender_characters(m, dt):
        bc.log("FAILED: import the characters first (import_characters.py)")
        return
    lod(bc.BLENDER_HERO)
    lod(bc.BLENDER_ROBOT)
    for p in (bc.BLENDER_HERO, bc.BLENDER_ROBOT):
        got = [m.get_editor_property("material_interface").get_name() if m.get_editor_property("material_interface") else None
               for m in unreal.load_asset(p).get_editor_property("materials")]
        bc.log("after LODs {}: {}".format(p.rsplit("/", 1)[1], got))
    da = unreal.load_asset(ROOT + "/Data/DA_NexusGame")
    da.set_editor_property("hero_mesh", unreal.load_asset(bc.BLENDER_HERO))
    da.set_editor_property("hero_body_materials", [])
    da.set_editor_property("hero_armor", [])
    da.set_editor_property("robot_mesh", unreal.load_asset(bc.BLENDER_ROBOT))
    da.set_editor_property("robot_body_materials", [])
    da.set_editor_property("robot_armor", [])
    EAL.save_loaded_asset(da)
    bc.log("DA_NexusGame: hero and robot now use the Blender meshes")
    # The menu warm-up still shows the hero: re-import it after a new capture (ADR-022)
    bc.build_ui_textures()
    bc.log("DONE")


main()
