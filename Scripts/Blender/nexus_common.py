"""Shared helpers for the NEXUS Blender character pipeline (ADR-028).

Every script runs in background mode through `Scripts/Build/Nexus.ps1 blender <script>`:
  blender -b --factory-startup --python-exit-code 1 -P Scripts/Blender/<script> [-- args]

Units and axes. The UE mannequin FBX imports as an armature object scaled 0.01 (UE centimetres in a metre scene)
with its rest pose untouched. Everything modelled here is built in the mannequin's own object space, so one
Blender unit inside the armature equals one UE centimetre, and the round trip back to UE keeps bone frames
exactly (checked by roundtrip_test.py against UE's own reference pose).
"""
import math
import os
import sys

import bpy
from mathutils import Matrix

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.abspath(os.path.join(HERE, "..", ".."))
EXCHANGE = os.path.join(PROJECT, "Saved", "BlenderExchange")
MANNEQUIN_DIR = os.path.join(EXCHANGE, "Mannequin")
MANNEQUIN_FBX = os.path.join(MANNEQUIN_DIR, "SKM_Manny_Simple.fbx")
OUT_DIR = os.path.join(EXCHANGE, "Characters")
SOURCE_ART = os.path.join(PROJECT, "SourceArt", "Characters")


def log(msg):
    print("NEXUS_BLENDER " + str(msg), flush=True)


def script_args():
    argv = sys.argv
    return argv[argv.index("--") + 1:] if "--" in argv else []


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


# FBX settings shared by import and export. Bone axes are left as stored (primary Y, secondary X, no automatic
# orientation) so a bone's local frame in the FBX is the same on the way in and the way out.
IMPORT_ARGS = dict(use_custom_normals=True, ignore_leaf_bones=False, automatic_bone_orientation=False,
                   primary_bone_axis="Y", secondary_bone_axis="X", global_scale=1.0, use_anim=False)


def import_fbx(path, anim=False):
    before = set(bpy.data.objects)
    args = dict(IMPORT_ARGS)
    args["use_anim"] = anim
    bpy.ops.import_scene.fbx(filepath=path, **args)
    return [o for o in bpy.data.objects if o not in before]


def import_mannequin():
    """Returns (armature object, body mesh object) of SKM_Manny_Simple."""
    objs = import_fbx(MANNEQUIN_FBX)
    arm = next(o for o in objs if o.type == "ARMATURE")
    meshes = [o for o in objs if o.type == "MESH"]
    body = max(meshes, key=lambda o: len(o.data.vertices))
    # The importer leaves the armature at a 0.01 world scale (centimetres in a metre scene). Work at identity, so
    # world space = armature space = UE centimetres, and put the imported transform back just before export.
    bpy.context.view_layer.update()
    arm["nexus_import_matrix"] = [v for row in arm.matrix_world for v in row]
    arm.matrix_world = Matrix.Identity(4)
    bpy.context.view_layer.update()
    return arm, body


def export_fbx(path, objects, armature):
    """Skeletal-mesh FBX for UE. Blender's importer turns the mannequin's weightless 'root' bone into the armature
    object itself, so the object keeps the name 'root': UE reads that node back as the root bone, and pelvis and the
    IK bones hang under it again exactly as in SK_Mannequin (a different name adds a bone, 'Armature' drops it)."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    armature.name = "root"
    if "nexus_import_matrix" in armature.keys():
        f = list(armature["nexus_import_matrix"])
        armature.matrix_world = Matrix([f[0:4], f[4:8], f[8:12], f[12:16]])
        bpy.context.view_layer.update()
    bpy.ops.object.select_all(action="DESELECT")
    for o in objects + [armature]:
        o.select_set(True)
    bpy.context.view_layer.objects.active = armature
    bpy.ops.export_scene.fbx(
        filepath=path, use_selection=True, object_types={"ARMATURE", "MESH"},
        apply_unit_scale=True, global_scale=1.0, apply_scale_options="FBX_SCALE_NONE",
        axis_forward="-Z", axis_up="Y", use_space_transform=True, bake_space_transform=False,
        mesh_smooth_type="FACE", use_mesh_modifiers=True, use_tspace=False, use_triangles=False,
        add_leaf_bones=False, primary_bone_axis="Y", secondary_bone_axis="X", armature_nodetype="NULL",
        use_armature_deform_only=False, bake_anim=False, embed_textures=False, path_mode="AUTO")
    log("exported {} ({} bytes)".format(path, os.path.getsize(path)))


def deg(v):
    return math.radians(v)
