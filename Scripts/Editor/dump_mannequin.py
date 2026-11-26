"""Prints UE5 mannequin reference-pose bone positions and physics-body sizes (for placing armor pieces).

Run headless:
  UnrealEditor-Cmd.exe Nexus.uproject -run=pythonscript -script="<abs>/Scripts/Editor/dump_mannequin.py" -unattended -nullrhi
Output lines are prefixed with NEXUS_MANNY. Mesh space: the mannequin faces +Y, so X is its side and Z is up.
"""
import unreal

BONES = ["pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01", "neck_02", "head",
         "clavicle_l", "upperarm_l", "lowerarm_l", "hand_l", "thigh_l", "calf_l", "foot_l", "ball_l"]


def log(msg):
    unreal.log("NEXUS_MANNY " + msg)


mesh = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
skeleton = mesh.get_editor_property("skeleton")
try:
    pose = unreal.AnimPoseExtensions.get_reference_pose(skeleton)
    for b in BONES:
        t = unreal.AnimPoseExtensions.get_bone_pose(pose, b, unreal.AnimPoseSpaces.WORLD)
        loc = t.translation
        log("bone {:12s} x {:7.1f} y {:7.1f} z {:7.1f}".format(b, loc.x, loc.y, loc.z))
except Exception as exc:  # noqa: BLE001
    log("bone dump failed: {}".format(exc))

phys = mesh.get_editor_property("physics_asset")
log("physics asset: {}".format(phys.get_name() if phys else None))
if phys:
    try:
        for setup in phys.get_editor_property("skeletal_body_setups"):
            name = setup.get_editor_property("bone_name")
            geom = setup.get_editor_property("agg_geom")
            for s in geom.get_editor_property("sphyl_elems"):
                c = s.get_editor_property("center")
                log("capsule {:12s} r {:5.1f} len {:5.1f} center ({:6.1f},{:6.1f},{:6.1f})".format(
                    str(name), s.get_editor_property("radius"), s.get_editor_property("length"), c.x, c.y, c.z))
            for s in geom.get_editor_property("box_elems"):
                c = s.get_editor_property("center")
                log("box     {:12s} {:5.1f} x {:5.1f} x {:5.1f} center ({:6.1f},{:6.1f},{:6.1f})".format(
                    str(name), s.get_editor_property("x"), s.get_editor_property("y"), s.get_editor_property("z"), c.x, c.y, c.z))
            for s in geom.get_editor_property("sphere_elems"):
                c = s.get_editor_property("center")
                log("sphere  {:12s} r {:5.1f} center ({:6.1f},{:6.1f},{:6.1f})".format(str(name), s.get_editor_property("radius"), c.x, c.y, c.z))
    except Exception as exc:  # noqa: BLE001
        log("physics dump failed: {}".format(exc))
