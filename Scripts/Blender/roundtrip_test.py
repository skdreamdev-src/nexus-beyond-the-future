"""Round-trip check for the Blender pipeline (ADR-028): imports the UE mannequin FBX, prints what Blender sees,
and exports it back unchanged as Saved/BlenderExchange/Roundtrip/SKM_Manny_Roundtrip.fbx. UE then imports that
file on SK_Mannequin (import_characters.py roundtrip) and compares every bone of its reference pose with the
original, so any axis, scale or bone-frame change in the pipeline shows up as a number."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import nexus_common as nc  # noqa: E402

import bpy  # noqa: E402

nc.reset_scene()
arm, body = nc.import_mannequin()
nc.log("armature {} scale {} bones {}".format(arm.name, tuple(round(s, 4) for s in arm.scale), len(arm.data.bones)))
nc.log("body {} verts {} faces {} materials {} groups {}".format(body.name, len(body.data.vertices), len(body.data.polygons),
       [m.name for m in body.data.materials], len(body.vertex_groups)))
nc.log("body parent {} scale {}".format(body.parent.name if body.parent else None, tuple(round(s, 4) for s in body.scale)))
for n in ("root", "pelvis", "spine_05", "head", "hand_r", "foot_l"):
    b = arm.data.bones.get(n)
    if b:
        h = b.head_local
        nc.log("bone {:9s} head_local ({:8.3f} {:8.3f} {:8.3f}) parent {}".format(n, h.x, h.y, h.z, b.parent.name if b.parent else None))
uvs = [uv.name for uv in body.data.uv_layers]
nc.log("uv layers {}".format(uvs))
# Height of the body in armature space (cm)
zs = [v.co.z for v in body.data.vertices]
nc.log("body z range {:.2f} .. {:.2f}".format(min(zs), max(zs)))
nc.export_fbx(os.path.join(nc.EXCHANGE, "Roundtrip", "SKM_Manny_Roundtrip.fbx"), [body], arm)
nc.log("DONE")
