"""Imports the Blender-built character meshes (ADR-028) onto the UE5 mannequin skeleton and checks them.

  NEXUS_IMPORT=roundtrip   the unchanged mannequin after a trip through Blender: its reference pose must match
                           SKM_Manny_Simple bone for bone (proves the pipeline keeps bone frames and scale)
  NEXUS_IMPORT=hero,robot  (default) SKM_Nexus_Hero / SKM_Nexus_Robot from Saved/BlenderExchange/Characters

Run:  NEXUS_IMPORT=roundtrip  .\\Scripts\\Build\\Nexus.ps1 py import_characters.py
Each mesh is imported with Interchange, skeleton SK_Mannequin, physics asset PA_Mannequin, no materials (the
build script assigns the project's materials by slot name), and compared with the mannequin's reference pose.
"""
import math
import os

import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
EXCHANGE = os.path.join(PROJECT_DIR, "Saved", "BlenderExchange")
SKELETON = "/Game/Characters/Mannequins/Meshes/SK_Mannequin"
PHYSICS = "/Game/Characters/Mannequins/Rigs/PA_Mannequin"
MANNY = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"
JOBS = {
    "roundtrip": (os.path.join(EXCHANGE, "Roundtrip", "SKM_Manny_Roundtrip.fbx"), "/Game/NEXUS/Characters/_Roundtrip", "SKM_Manny_Roundtrip"),
    "hero": (os.path.join(EXCHANGE, "Characters", "SKM_Nexus_Hero.fbx"), "/Game/NEXUS/Characters/Player", "SKM_Nexus_Hero"),
    "robot": (os.path.join(EXCHANGE, "Characters", "SKM_Nexus_Robot.fbx"), "/Game/NEXUS/Characters/Enemies", "SKM_Nexus_Robot"),
}
EAL = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("NEXUS_IMPORT " + msg)


def setp(obj, name, value):
    try:
        obj.set_editor_property(name, value)
        return True
    except Exception as exc:  # noqa: BLE001
        log("note: cannot set {}.{}: {}".format(obj.get_class().get_name(), name, exc))
        return False


def make_pipeline(skeleton, physics):
    p = unreal.InterchangeGenericAssetsPipeline()
    setp(p, "use_source_name_for_asset", False)
    setp(p, "asset_type_sub_folders", False)
    cm = p.get_editor_property("common_meshes_properties")
    setp(cm, "force_all_mesh_as_type", unreal.InterchangeForceMeshType.IFMT_SKELETAL_MESH)
    setp(cm, "import_lods", False)
    setp(cm, "recompute_normals", False)
    setp(cm, "recompute_tangents", True)
    setp(cm, "use_mikk_t_space", True)
    setp(cm, "import_sockets", False)
    sk = p.get_editor_property("common_skeletal_meshes_and_animations_properties")
    setp(sk, "skeleton", skeleton)
    setp(sk, "import_only_animations", False)
    setp(sk, "use_t0_as_ref_pose", False)
    mp = p.get_editor_property("mesh_pipeline")
    setp(mp, "import_static_meshes", False)
    setp(mp, "import_skeletal_meshes", True)
    setp(mp, "import_morph_targets", False)
    setp(mp, "update_skeleton_reference_pose", False)
    setp(mp, "create_physics_asset", False)
    setp(mp, "physics_asset", physics)
    ap = p.get_editor_property("animation_pipeline")
    setp(ap, "import_animations", False)
    mat = p.get_editor_property("material_pipeline")
    # No materials or textures from the FBX: the build script assigns the project's own by slot name
    members = [m for m in dir(unreal.InterchangeMaterialImportOption) if m.isupper()]
    off = next((m for m in members if "NOT" in m or "NONE" in m), None)
    log("material import options {} -> {}".format(members, off))
    if off:
        setp(mat, "material_import", getattr(unreal.InterchangeMaterialImportOption, off))
    setp(mat, "import_materials", False)
    try:
        tp = mat.get_editor_property("texture_pipeline")
        setp(tp, "import_textures", False)
    except Exception as exc:  # noqa: BLE001
        log("note: texture pipeline: {}".format(exc))
    return p


def import_skeletal(fbx, folder, name):
    if not os.path.exists(fbx):
        log("FAILED missing " + fbx)
        return None
    skeleton = unreal.load_asset(SKELETON)
    physics = unreal.load_asset(PHYSICS)
    pipe = make_pipeline(skeleton, physics)
    params = unreal.ImportAssetParameters()
    params.set_editor_property("is_automated", True)
    params.set_editor_property("replace_existing", True)
    params.set_editor_property("destination_name", name)
    params.get_editor_property("override_pipelines").append(unreal.SoftObjectPath(pipe.get_path_name()))
    mgr = unreal.InterchangeManager.get_interchange_manager_scripted()
    src = unreal.InterchangeManager.create_source_data(fbx)
    ok = mgr.import_asset(folder, src, params)
    path = folder + "/" + name
    mesh = None
    # The second import in one session can return before its task is queued: wait until the asset exists
    for _ in range(600):
        mgr.wait_until_all_tasks_done(True)
        if EAL.does_asset_exist(path):
            mesh = unreal.load_asset(path)
            if isinstance(mesh, unreal.SkeletalMesh):
                break
        unreal.SystemLibrary.delay  # noqa: B018 (keeps the loop explicit; the wait above pumps the import tasks)
    mesh = unreal.load_asset(path)
    if not isinstance(mesh, unreal.SkeletalMesh):
        log("FAILED import {} (manager returned {}); assets in {}: {}".format(fbx, ok, folder, EAL.list_assets(folder, False, False)))
        return None
    skel = mesh.get_editor_property("skeleton")
    log("imported {} skeleton {} physics {}".format(path, skel.get_path_name() if skel else None,
        mesh.get_editor_property("physics_asset").get_name() if mesh.get_editor_property("physics_asset") else None))
    if not skel or skel.get_path_name().split(".")[0] != SKELETON:
        log("FAILED {} is not on SK_Mannequin".format(path))
    EAL.save_asset(path, only_if_is_dirty=False)
    return mesh


def component_pose(mesh):
    comp = unreal.new_object(unreal.SkeletalMeshComponent)
    comp.set_skeletal_mesh_asset(mesh)
    n = comp.get_num_bones()
    names = [comp.get_bone_name(i) for i in range(n)]
    local = [comp.get_ref_pose_transform(i) for i in range(n)]
    world = {}
    for i, b in enumerate(names):
        parent = comp.get_parent_bone(b)
        if parent and str(parent) != "None" and str(parent) in world:
            world[str(b)] = unreal.MathLibrary.compose_transforms(local[i], world[str(parent)])
        else:
            world[str(b)] = local[i]
    return world


def compare(mesh, reference):
    a, b = component_pose(mesh), component_pose(reference)
    common = [k for k in b if k in a]
    missing = [k for k in b if k not in a]
    extra = [k for k in a if k not in b]
    worst_pos, worst_rot, worst_pos_bone, worst_rot_bone = 0.0, 0.0, "", ""
    for k in common:
        ta, tb = a[k], b[k]
        d = (ta.translation - tb.translation).length()
        qa, qb = ta.rotation, tb.rotation
        dot = abs(qa.x * qb.x + qa.y * qb.y + qa.z * qb.z + qa.w * qb.w)
        ang = math.degrees(2.0 * math.acos(min(1.0, dot)))
        if d > worst_pos:
            worst_pos, worst_pos_bone = d, k
        if ang > worst_rot:
            worst_rot, worst_rot_bone = ang, k
    log("ref pose vs {}: {} common bones, missing {}, extra {}; worst position {:.4f} cm ({}), worst rotation {:.4f} deg ({})".format(
        reference.get_name(), len(common), missing[:8], extra[:8], worst_pos, worst_pos_bone, worst_rot, worst_rot_bone))
    verdict = not missing and worst_pos < 0.05 and worst_rot < 0.05
    log("ref pose check {}".format("PASS" if verdict else "FAIL"))
    return verdict


def main():
    jobs = [j.strip() for j in os.environ.get("NEXUS_IMPORT", "hero,robot").split(",") if j.strip()]
    manny = unreal.load_asset(MANNY)
    ok = True
    for j in jobs:
        fbx, folder, name = JOBS[j]
        mesh = import_skeletal(fbx, folder, name)
        if not mesh:
            ok = False
            continue
        ok = compare(mesh, manny) and ok
        log("{}: {} vertices (LOD0), {} materials: {}".format(name, mesh.get_num_vertices(0) if hasattr(mesh, "get_num_vertices") else "?",
            len(mesh.get_editor_property("materials")), [str(m.get_editor_property("material_slot_name")) for m in mesh.get_editor_property("materials")]))
    log("DONE" if ok else "DONE WITH FAILURES")


main()
