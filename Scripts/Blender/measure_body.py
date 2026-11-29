"""Prints the mannequin's bone frames and body cross-sections (Blender object space, cm) for armour design."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import nexus_common as nc  # noqa: E402

import bpy  # noqa: E402
from mathutils import Vector  # noqa: E402

nc.reset_scene()
arm, body = nc.import_mannequin()
nc.log("bones: " + " ".join(b.name for b in arm.data.bones))
for b in arm.data.bones:
    if b.name.endswith("_r") or "ik_" in b.name:
        continue
    h, t = b.head_local, b.tail_local
    m = b.matrix_local.to_3x3()
    nc.log("B {:22s} head ({:7.2f} {:7.2f} {:7.2f}) tail ({:7.2f} {:7.2f} {:7.2f}) X({:5.2f} {:5.2f} {:5.2f}) Y({:5.2f} {:5.2f} {:5.2f}) parent {}".format(
        b.name, h.x, h.y, h.z, t.x, t.y, t.z, m.col[0].x, m.col[0].y, m.col[0].z, m.col[1].x, m.col[1].y, m.col[1].z,
        b.parent.name if b.parent else "-"))
nc.log("vertex groups: " + " ".join(g.name for g in body.vertex_groups))

verts = [v.co.copy() for v in body.data.vertices]
# Torso slices: width (x) and depth (y) of the body near the centre line (|x| < 25 excludes the arms)
for z in range(80, 182, 4):
    pts = [v for v in verts if abs(v.z - z) < 1.0 and abs(v.x) < 24]
    if pts:
        xs = [p.x for p in pts]
        ys = [p.y for p in pts]
        nc.log("Z {:3d}: x {:6.1f}..{:6.1f}  y {:6.1f}..{:6.1f}".format(z, min(xs), max(xs), min(ys), max(ys)))
# Limb radii along each left bone: distance of nearby vertices to the bone axis
for bn, child in (("upperarm_l", "lowerarm_l"), ("lowerarm_l", "hand_l"), ("thigh_l", "calf_l"), ("calf_l", "foot_l"), ("neck_01", "head")):
    b = arm.data.bones[bn]
    a, c = b.head_local, arm.data.bones[child].head_local
    axis = (c - a)
    L = axis.length
    axis.normalize()
    out = []
    for f in (0.0, 0.2, 0.4, 0.6, 0.8, 1.0):
        p = a + axis * (L * f)
        rs = []
        for v in verts:
            d = v - p
            along = d.dot(axis)
            if abs(along) < 1.0:
                r = (d - axis * along).length
                if r < 16:
                    rs.append(r)
        out.append("{:.0f}%:{:.1f}/{:.1f}".format(f * 100, min(rs) if rs else 0, max(rs) if rs else 0))
    nc.log("R {:12s} len {:5.1f}  {}".format(bn, L, "  ".join(out)))
# Head box
hb = arm.data.bones["head"].head_local
hv = [v for v in verts if v.z > hb.z - 6]
nc.log("head verts x {:.1f}..{:.1f} y {:.1f}..{:.1f} z {:.1f}..{:.1f}".format(min(v.x for v in hv), max(v.x for v in hv),
       min(v.y for v in hv), max(v.y for v in hv), min(v.z for v in hv), max(v.z for v in hv)))
# Foot box
fv = [v for v in verts if v.z < 14 and v.x > 0]
nc.log("left foot x {:.1f}..{:.1f} y {:.1f}..{:.1f} z {:.1f}..{:.1f}".format(min(v.x for v in fv), max(v.x for v in fv),
       min(v.y for v in fv), max(v.y for v in fv), min(v.z for v in fv), max(v.z for v in fv)))
# Hand box
hl = arm.data.bones["hand_l"].head_local
hv = [v for v in verts if (v - hl).length < 22 and v.x > hl.x - 2]
nc.log("left hand x {:.1f}..{:.1f} y {:.1f}..{:.1f} z {:.1f}..{:.1f}".format(min(v.x for v in hv), max(v.x for v in hv),
       min(v.y for v in hv), max(v.y for v in hv), min(v.z for v in hv), max(v.z for v in hv)))
mats = {}
for p in body.data.polygons:
    mats[p.material_index] = mats.get(p.material_index, 0) + 1
nc.log("faces per material {}".format(mats))
