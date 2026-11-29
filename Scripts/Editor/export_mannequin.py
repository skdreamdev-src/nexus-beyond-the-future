"""Exports the UE5 mannequin (mesh, skeleton) and the hero's key animations to FBX for the Blender character
pipeline (ADR-028), plus a text dump of the reference pose for the round-trip check.

Output: Saved/BlenderExchange/Mannequin/ (git-ignored: it is Epic's template content, regenerated on demand)
  SKM_Manny_Simple.fbx, Anim_<name>.fbx, RefPose_SK_Mannequin.txt

Run:  .\\Scripts\\Build\\Nexus.ps1 py export_mannequin.py editor
(inside the full editor: in a commandlet the skeletal-mesh FBX exporter asserts on a missing MeshObject, UE 5.8)
"""
import os

import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
OUT = os.path.join(PROJECT_DIR, "Saved", "BlenderExchange", "Mannequin")
MESH = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"
ANIMS = "/Game/Characters/Mannequins/Anims/"
# The poses the armour must survive: idle, jog, the 3-hit combo, the charged strike, dash, a heavy hit, a fall
ANIM_LIST = [
    "Unarmed/MM_Idle", "Unarmed/Jog/MF_Unarmed_Jog_Fwd", "Unarmed/Attack/MM_Attack_01", "Unarmed/Attack/MM_Attack_02",
    "Unarmed/Attack/MM_Attack_03", "Unarmed/Attack/MM_ChargedAttack", "Unarmed/Jump/MM_Dash", "Unarmed/Jump/MM_Jump",
    "Rifle/HitReact/MM_HitReact_Front_Hvy_01", "Death/MM_Death_Front_01",
]


def log(msg):
    unreal.log("NEXUS_EXPORT " + msg)


def export(asset, filename, anim=False):
    task = unreal.AssetExportTask()
    task.set_editor_property("object", asset)
    task.set_editor_property("filename", filename)
    task.set_editor_property("automated", True)
    task.set_editor_property("prompt", False)
    task.set_editor_property("replace_identical", True)
    opts = unreal.FbxExportOption()
    opts.set_editor_property("ascii", False)
    opts.set_editor_property("collision", False)
    opts.set_editor_property("level_of_detail", False)
    opts.set_editor_property("vertex_color", True)
    if anim:
        opts.set_editor_property("export_preview_mesh", False)
    task.set_editor_property("options", opts)
    ok = unreal.Exporter.run_asset_export_task(task)
    size = os.path.getsize(filename) if os.path.exists(filename) else 0
    log("{} {} -> {} ({} bytes)".format("ok" if ok and size else "FAILED", asset.get_name(), filename, size))
    return ok and size > 0


def main():
    os.makedirs(OUT, exist_ok=True)
    mesh = unreal.load_asset(MESH)
    ok = export(mesh, os.path.join(OUT, "SKM_Manny_Simple.fbx"))
    for a in ANIM_LIST:
        seq = unreal.load_asset(ANIMS + a)
        if not seq:
            log("FAILED missing " + a)
            ok = False
            continue
        ok = export(seq, os.path.join(OUT, "Anim_" + a.split("/")[-1] + ".fbx"), anim=True) and ok

    # Reference pose in component space (cm), for the Blender round-trip comparison
    skeleton = mesh.get_editor_property("skeleton")
    pose = unreal.AnimPoseExtensions.get_reference_pose(skeleton)
    names = unreal.AnimPoseExtensions.get_bone_names(pose)
    lines = []
    for n in names:
        t = unreal.AnimPoseExtensions.get_bone_pose(pose, n, unreal.AnimPoseSpaces.WORLD)
        q, p = t.rotation, t.translation
        lines.append("{} {:.4f} {:.4f} {:.4f} {:.6f} {:.6f} {:.6f} {:.6f}".format(n, p.x, p.y, p.z, q.x, q.y, q.z, q.w))
    with open(os.path.join(OUT, "RefPose_SK_Mannequin.txt"), "w") as f:
        f.write("\n".join(lines) + "\n")
    log("ref pose: {} bones".format(len(lines)))
    log("DONE" if ok else "DONE WITH FAILURES")


try:
    main()
finally:
    # Run inside the full editor (the skeletal-mesh FBX exporter needs render state): close it when done
    unreal.SystemLibrary.quit_editor()
