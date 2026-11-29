"""NEXUS AEGIS combat robot (spec EN-02), Blender build (ADR-028).

  .\\Scripts\\Build\\Nexus.ps1 blender build_robot.py "preview front,threequarter,back"   renders only
  .\\Scripts\\Build\\Nexus.ps1 blender build_robot.py "preview poses"                     the game's animations
  .\\Scripts\\Build\\Nexus.ps1 blender build_robot.py "export"                            + UVs, bakes, FBX

A machine, so no body under the armour: every part is rigid on one bone of the UE5 mannequin skeleton (white shell
over a graphite frame, metal joint hubs, red energy eye, core and joint lights). Built at mannequin scale; the game
scales the actor by 1.1 (205 cm). Coordinates: +Z up, the robot faces -Y, +X is its LEFT; left parts are mirrored.
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import nexus_common as nc  # noqa: E402
import nexus_export as nx  # noqa: E402
import nexus_hs as hs  # noqa: E402
import nexus_render as nr  # noqa: E402

import bpy  # noqa: E402
from mathutils import Matrix, Vector  # noqa: E402

ARGS = nc.script_args()
MODE = ARGS[0] if ARGS else "preview"
VIEWS = ARGS[1].split(",") if len(ARGS) > 1 else ["front", "threequarter", "back"]
M = nr.material
SHELL, FRAME, JOINT, RED, PAINT = "Shell", "Frame", "Joint", "RedEnergy", "RedPaint"
POSES = [("jog", "Anim_MF_Unarmed_Jog_Fwd", 0.3), ("attack1", "Anim_MM_Attack_01", 0.45), ("attack3", "Anim_MM_Attack_03", 0.5),
         ("charged", "Anim_MM_ChargedAttack", 0.62), ("hit", "Anim_MM_HitReact_Front_Hvy_01", 0.3), ("death", "Anim_MM_Death_Front_01", 0.8)]


def polar(points):
    return [(r * math.cos(math.radians(a)), r * math.sin(math.radians(a))) for (r, a) in points]


def sector(r_in, r_out, a0, a1, n=24):
    angs = [a0 + (a1 - a0) * i / n for i in range(n + 1)]
    return polar([(r_out(a), a) for a in angs] + [(r_in(a), a) for a in reversed(angs)])


class Builder:
    def __init__(self):
        nc.reset_scene()
        self.arm, self.body = nc.import_mannequin()
        self.parts = []

    def J(self, n):
        return hs.joint(self.arm, n)

    def add(self, obj, material, bone):
        hs.assign(obj, M(material))
        obj["rigid"] = bone
        self.parts.append(obj)
        return obj

    def pair(self, obj, material, bone):
        self.add(obj, material, bone)
        r = hs.mirror_x(obj, obj.name.replace("_L", "_R"))
        r["rigid"] = bone.replace("_l", "_r")
        r.data.materials.clear()
        r.data.materials.append(M(material))
        self.parts.append(r)
        return obj

    def frame(self, bone, child, ref=(0, -1, 0)):
        """Local frame of a limb: origin at the joint, +Z toward the child joint, +Y toward `ref` (the front)."""
        a, b = self.J(bone), self.J(child)
        return hs.frame_matrix(a, b - a, ref), (b - a).length


def solid(name, side, front, Mx, bevel=0.35, segs=2, grooves=(), top=None):
    """Hard-surface block from silhouettes in a local frame (side = (y, z), front = (x, z)), optional panel grooves
    (z positions across the part), bevelled, then placed with matrix Mx."""
    o = hs.profile_solid(name, side, front, top=top)
    for gz in grooves:
        g = hs.box(name + "_g", (80, 80, 0.32), center=(0, 0, gz))
        shell_in = hs.profile_solid(name + "_in", [(y * 0.9, z) for y, z in side], [(x * 0.9, z) for x, z in front])
        hs.boolean(g, shell_in, "DIFFERENCE")
        hs.boolean(o, g, "DIFFERENCE")
    hs.bevel_part(o, bevel, segs, 30)
    o.data.transform(Mx)
    return o


def cyl(name, r, h, z0, Mx, segs=20, axis=(0, 0, 1), center_xy=(0, 0), bevel=0.25, r_top=None):
    """Cylinder from z0 to z0 + h along the local axis (bevelled), placed with Mx."""
    ax = Vector(axis).normalized()
    c = Vector((center_xy[0], center_xy[1], 0)) + ax * (z0 + h * 0.5) if tuple(axis) == (0, 0, 1) else Vector(center_xy + (0,)) if False else None
    if tuple(axis) == (0, 0, 1):
        center = (center_xy[0], center_xy[1], z0 + h * 0.5)
    else:
        center = tuple(Vector(center_xy if len(center_xy) == 3 else (center_xy[0], center_xy[1], 0)))
    o = hs.cylinder(name, r, h, segs, center=center, axis=axis, r_top=r_top)
    if bevel:
        hs.bevel_part(o, bevel, 2, 30)
    o.data.transform(Mx)
    return o


def ball(name, r, center, segs=20, rings=12):
    me = bpy.data.meshes.new(name)
    import bmesh
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segs, v_segments=rings, radius=r)
    bm.to_mesh(me)
    bm.free()
    o = hs.link(bpy.data.objects.new(name, me))
    me.transform(Matrix.Translation(Vector(center)))
    hs.shade_smooth(o)
    return o


def build():
    B = Builder()
    I = Matrix.Identity(4)

    # ================================================================ head (rigid)
    hside = hs.catmull([(7.2, 177.8), (-5.6, 179.4), (-10.6, 174.6), (-9.8, 171.6), (-11.2, 167.8), (-12.0, 162.6),
                        (-8.4, 159.4), (1.8, 160.2), (7.8, 165.0)], 3)
    hfront = hs.catmull([(-5.4, 179.2), (5.4, 179.2), (7.2, 174.4), (7.7, 168.0), (5.2, 161.0), (3.4, 159.2), (-3.4, 159.2),
                         (-5.2, 161.0), (-7.7, 168.0), (-7.2, 174.4)], 3)
    head = hs.profile_solid("Head", hside, hfront)
    slot = hs.box("EyeSlot", (12.6, 8.0, 2.2), center=(0, -13.2, 171.0))
    hs.boolean(head, slot, "DIFFERENCE")
    for gz in (165.2,):
        g = hs.box("HeadGroove", (30, 30, 0.3), center=(0, 0, gz))
        core = hs.box("HeadCore", (14.2, 21.0, 30), center=(0, -1.0, 165))
        hs.boolean(g, core, "DIFFERENCE")
        hs.boolean(head, g, "DIFFERENCE")
    hs.bevel_part(head, 0.4, 2, 30)
    B.add(head, SHELL, "head")
    eye = hs.box("Eye", (11.4, 1.6, 1.5), center=(0, -9.9, 171.0))
    hs.bevel_part(eye, 0.2, 1, 30)
    B.add(eye, RED, "head")
    crest = hs.profile_solid("HeadCrest", hs.catmull([(-7.5, 178.8), (4.0, 180.8), (8.0, 179.0), (7.0, 177.0), (-6.0, 177.0)], 2),
                             [(-0.9, 176), (0.9, 176), (0.9, 182), (-0.9, 182)])
    hs.bevel_part(crest, 0.25, 2, 30)
    B.add(crest, FRAME, "head")
    ear = cyl("Ear_L", 2.7, 1.8, 0, I, 20, axis=(1, 0, 0), center_xy=(7.6, -0.6, 168.6), bevel=0.3)
    B.pair(ear, FRAME, "head")
    earl = cyl("EarLight_L", 1.2, 0.5, 0, I, 16, axis=(1, 0, 0), center_xy=(8.55, -0.6, 168.6), bevel=0.0)
    B.pair(earl, RED, "head")
    # neck: two stacked pistons
    n1 = hs.cylinder("Neck1", 3.8, 6.0, 20, center=(0, 1.0, 154.6), axis=(0, 0.15, 1))
    hs.bevel_part(n1, 0.3, 2, 30)
    B.add(n1, JOINT, "neck_01")
    n2 = hs.cylinder("Neck2", 3.2, 5.6, 20, center=(0, 0.2, 159.8), axis=(0, 0.1, 1))
    hs.bevel_part(n2, 0.3, 2, 30)
    B.add(n2, FRAME, "neck_02")
    for sgn in (-1, 1):
        cable = hs.cylinder("NeckCable", 0.8, 9.0, 10, center=(sgn * 3.4, 3.2, 156.8), axis=(0, 0.25, 1))
        B.add(cable, FRAME, "neck_01")

    # ================================================================ chest (two layers, red core) and back
    CH = "spine_05:0.65,spine_04:0.35"
    core_blk = hs.profile_solid("ChestFrame", hs.rounded([(-13.6, 120.0), (11.6, 120.0), (13.4, 132.0), (12.6, 148.6), (4.0, 152.2), (-9.6, 151.0), (-14.6, 140.0)], 1.5, 3),
                                hs.rounded([(-12.2, 120.0), (12.2, 120.0), (19.4, 141.0), (19.8, 148.6), (13.0, 151.6), (-13.0, 151.6), (-19.8, 148.6), (-19.4, 141.0)], 1.5, 3))
    hs.bevel_part(core_blk, 0.4, 2, 30)
    B.add(core_blk, FRAME, CH)
    up = hs.profile_solid("ChestUpper", hs.rounded([(-19.2, 132.0), (-17.2, 146.6), (-11.0, 152.0), (-1.0, 152.0), (-1.0, 131.0)], 1.5, 3),
                          hs.rounded([(-20.8, 140.4), (-21.6, 148.2), (-14.6, 152.6), (14.6, 152.6), (21.6, 148.2), (20.8, 140.4), (13.0, 131.6), (-13.0, 131.6)], 1.8, 3))
    cut = hs.cylinder("CoreCut", 4.8, 30, 32, center=(0, -15, 136.0), axis=(0, 1, 0))
    hs.boolean(up, cut, "DIFFERENCE")
    hs.bevel_part(up, 0.45, 2, 30)
    B.add(up, SHELL, CH)
    lo = hs.profile_solid("ChestLower", hs.rounded([(-17.6, 121.0), (-18.6, 131.0), (-1.0, 130.6), (-1.0, 121.0)], 1.2, 3),
                          hs.rounded([(-12.6, 120.6), (12.6, 120.6), (16.4, 130.8), (-16.4, 130.8)], 1.6, 3))
    hs.bevel_part(lo, 0.4, 2, 30)
    B.add(lo, SHELL, CH)
    ring = hs.cylinder("CoreRing", 4.6, 3.2, 40, center=(0, -18.2, 136.0), axis=(0, 1, 0))
    ring_in = hs.cylinder("CoreRingIn", 3.3, 6, 40, center=(0, -18.2, 136.0), axis=(0, 1, 0))
    hs.boolean(ring, ring_in, "DIFFERENCE")
    hs.bevel_part(ring, 0.25, 2, 30)
    B.add(ring, JOINT, CH)
    core = hs.cylinder("Core", 3.35, 2.0, 40, center=(0, -17.6, 136.0), axis=(0, 1, 0))
    hs.bevel_part(core, 0.3, 2, 30)
    B.add(core, RED, CH)
    # back: plate with four vertical heat-sink fins
    bpl = hs.profile_solid("BackPlate", hs.rounded([(11.0, 122.0), (15.6, 124.0), (16.2, 146.0), (11.0, 150.0)], 1.0, 3),
                           hs.rounded([(-14.0, 123.0), (14.0, 123.0), (17.0, 146.0), (12.0, 150.6), (-12.0, 150.6), (-17.0, 146.0)], 1.5, 3))
    hs.bevel_part(bpl, 0.4, 2, 30)
    B.add(bpl, SHELL, CH)
    for i, x in enumerate((-6.0, -2.0, 2.0, 6.0)):
        fin = hs.box("Fin{}".format(i), (1.2, 4.0, 18.0), center=(x, 17.2, 136.5))
        hs.bevel_part(fin, 0.25, 2, 30)
        B.add(fin, FRAME, CH)

    # ================================================================ abdomen: exposed spine and stacked ribs
    for bone, z0, z1 in (("spine_01", 98.5, 106.2), ("spine_02", 106.2, 113.4), ("spine_03", 113.4, 121.2)):
        col = hs.cylinder("Spine_" + bone, 3.6, z1 - z0 - 0.4, 20, center=(0, 1.0, (z0 + z1) * 0.5), axis=(0, 0, 1))
        hs.bevel_part(col, 0.3, 2, 30)
        B.add(col, JOINT, bone)
    for bone, z, rx in (("spine_01", 102.6, 10.6), ("spine_02", 109.6, 11.4), ("spine_03", 116.8, 12.2)):
        rib = hs.cylinder("Rib_" + bone, 1.0, 3.0, 32, center=(0, -0.5, z), axis=(0, 0, 1))
        rib.data.transform(Matrix.Translation((0, -0.5, z)) @ Matrix.Diagonal((rx, 8.0, 1.0, 1.0)) @ Matrix.Translation((0, 0.5, -z)))
        hs.bevel_part(rib, 0.4, 2, 30)
        B.add(rib, FRAME, bone)
        stripe = hs.box("RibLight_" + bone, (6.0, 0.8, 0.8), center=(0, -8.4, z))
        hs.bevel_part(stripe, 0.2, 1, 30)
        B.add(stripe, RED, bone)

    # ================================================================ pelvis
    pel = hs.profile_solid("Pelvis", hs.rounded([(-9.6, 84.0), (9.4, 86.0), (9.6, 99.6), (-9.0, 99.6)], 1.5, 3),
                           hs.rounded([(-7.0, 83.0), (7.0, 83.0), (13.8, 93.0), (13.6, 100.0), (-13.6, 100.0), (-13.8, 93.0)], 1.5, 3))
    hs.bevel_part(pel, 0.4, 2, 30)
    B.add(pel, FRAME, "pelvis")
    groin = hs.profile_solid("Groin", hs.rounded([(-11.2, 82.6), (-10.0, 97.2), (-7.0, 97.2), (-7.0, 82.6)], 1.0, 3),
                             hs.rounded([(-3.4, 82.2), (3.4, 82.2), (7.0, 92.0), (6.8, 97.6), (-6.8, 97.6), (-7.0, 92.0)], 1.0, 3))
    hs.bevel_part(groin, 0.35, 2, 30)
    B.add(groin, SHELL, "pelvis")
    waist = hs.cylinder("Waist", 9.6, 2.6, 32, center=(0, 0.0, 100.4), axis=(0, 0, 1))
    hs.bevel_part(waist, 0.4, 2, 30)
    B.add(waist, JOINT, "pelvis")
    hip = hs.profile_solid("HipPlate_L", hs.rounded([(-8.0, 84.0), (8.0, 84.0), (8.6, 97.6), (-8.6, 97.6)], 2.0, 3),
                           hs.rounded([(12.6, 85.0), (15.6, 86.0), (16.6, 97.4), (12.6, 98.6)], 1.0, 3))
    hs.bevel_part(hip, 0.4, 2, 30)
    B.pair(hip, SHELL, "pelvis")

    # ================================================================ arms (left, mirrored)
    Mu, Lu = B.frame("upperarm_l", "lowerarm_l")
    B.pair(ball("Shoulder_L", 5.4, B.J("upperarm_l")), JOINT, "upperarm_l")
    B.pair(cyl("UpperFrame_L", 3.6, 20.0, 4.0, Mu, 20), FRAME, "upperarm_l")
    ua = solid("UpperShell_L", hs.rounded([(-4.8, 7.5), (4.6, 7.5), (5.0, 22.0), (-5.2, 22.0)], 1.0, 2),
               hs.rounded([(-3.6, 7.5), (5.8, 7.0), (6.2, 22.6), (-3.8, 22.0)], 1.2, 2), Mu, 0.4, 2, grooves=(15.0,))
    B.pair(ua, SHELL, "upperarm_l")
    # shoulder guard: big layered rounded-square shell on a superellipsoid about the joint
    sh = B.J("upperarm_l")
    out = Vector((0.816, 0.0, 0.576))
    pc = sh + out * 1.2 + Vector((0, 0, 0.4))
    pcap = hs.Cap(pc, pole=out, front=(0, -1, 0))

    def rmax(a):
        return 64 + 12 * math.sin(math.radians(a)) + 5 * math.cos(math.radians(2 * a)) - 18 * max(0.0, -math.sin(math.radians(a))) ** 2
    se = hs.SuperEllipsoid(pc, (11.6, 11.6, 11.6), 2.7, frame=hs.frame_matrix(pc, out))
    gd = B.pair(hs.plate("Guard_L", pcap, polar([(rmax(a), a) for a in range(0, 360, 8)]), se, gap=0.0, thick=1.6, bulge=0.6,
                         falloff=16.0, step=hs.deg(1.4, 11.6), smooth=3, max_ratio=10), SHELL, "upperarm_l")
    under = hs.SuperEllipsoid(pc, (10.8, 10.8, 10.8), 2.7, frame=hs.frame_matrix(pc, out))
    B.pair(hs.plate("GuardUnder_L", pcap, sector(lambda a: rmax(a) - 10, lambda a: rmax(a) + 12, -25, 205, 28), under, gap=0.0,
                    thick=1.2, bulge=0.2, falloff=4.0, step=hs.deg(1.4, 10.8), smooth=3, max_ratio=10), FRAME, "upperarm_l")
    stripe = [(rmax(a) - 7.0, a) for a in range(10, 171, 6)]
    B.pair(hs.ribbon("GuardStripe_L", pcap, polar(stripe), 3.2, hs.Surface(gd, weights=False), lift=0.02, thick=0.18, spacing=3.0), PAINT, "upperarm_l")
    mount = hs.profile_solid("ShoulderMount_L", hs.rounded([(-6.0, 139.0), (6.0, 139.0), (5.4, 149.6), (-5.4, 149.6)], 1.2, 3),
                             hs.rounded([(12.0, 139.0), (18.0, 140.0), (19.0, 148.6), (12.0, 151.0)], 1.0, 3))
    hs.bevel_part(mount, 0.4, 2, 30)
    B.pair(mount, FRAME, "clavicle_l")
    # elbow hub (forearm), forearm armour, wrist
    el, wr = B.J("lowerarm_l"), B.J("hand_l")
    a1 = (el - sh).normalized()
    a2 = (wr - el).normalized()
    hinge = a1.cross(a2).normalized()
    hub = hs.cylinder("Elbow_L", 4.4, 8.6, 24, center=el, axis=hinge)
    hs.bevel_part(hub, 0.4, 2, 30)
    B.pair(hub, JOINT, "lowerarm_l")
    for sgn in (1, -1):
        cap = hs.cylinder("ElbowLight_L", 1.6, 0.5, 16, center=el + hinge * sgn * 4.45, axis=hinge)
        B.pair(cap, RED, "lowerarm_l")
    Mf, Lf = B.frame("lowerarm_l", "hand_l", ref=(0, -1, 0))
    fa = solid("Forearm_L", hs.rounded([(5.0, 3.6), (6.2, 10.0), (5.4, 24.6), (-4.6, 24.6), (-5.6, 12.0), (-4.4, 3.6)], 1.4, 2),
               hs.rounded([(-4.6, 3.6), (5.6, 3.6), (7.0, 10.0), (6.4, 17.0), (5.2, 24.6), (-4.2, 24.6), (-5.4, 12.0)], 1.4, 2), Mf, 0.45, 2,
               grooves=(9.5, 18.5))
    B.pair(fa, SHELL, "lowerarm_l")
    B.pair(cyl("ForeFrame_L", 3.0, 24.0, 2.0, Mf, 18), FRAME, "lowerarm_l")
    B.pair(cyl("Wrist_L", 3.5, 2.4, 24.8, Mf, 20), JOINT, "lowerarm_l")
    wl = hs.box("WristLight_L", (0.6, 3.6, 0.9), center=(6.6, 0.0, 21.6))
    wl.data.transform(Mf)
    B.pair(wl, RED, "lowerarm_l")
    # hand: palm block, back plate and articulated fingers (one rigid segment per finger bone)
    hb = B.J("hand_l")
    mid = B.J("middle_01_l")
    k1, k2 = B.J("index_01_l"), B.J("pinky_01_l")
    za = (mid - hb).normalized()
    xa = (k1 - k2)
    xa = (xa - za * xa.dot(za)).normalized()
    ya = za.cross(xa).normalized()
    Mh = Matrix((xa, ya, za)).transposed().to_4x4()
    Mh.translation = hb
    palm = hs.box("Palm_L", (6.6, 3.0, 8.6), center=(0, 0, 4.6))
    hs.bevel_part(palm, 0.5, 2, 30)
    palm.data.transform(Mh)
    B.pair(palm, FRAME, "hand_l")
    handback = hs.box("HandBack_L", (6.0, 1.0, 6.6), center=(0, -1.9 if ya.dot(Vector((1, 0, 0.3))) < 0 else 1.9, 4.4))
    hs.bevel_part(handback, 0.35, 2, 30)
    handback.data.transform(Mh)
    B.pair(handback, SHELL, "hand_l")
    for f in ("index", "middle", "ring", "pinky", "thumb"):
        chain = [f + "_0{}_l".format(i) for i in (1, 2, 3)]
        pts = [B.J(b) for b in chain]
        pts.append(pts[-1] + (pts[-1] - pts[-2]) * 0.9)
        for i, b in enumerate(chain):
            p0, p1 = pts[i], pts[i + 1]
            L = (p1 - p0).length
            w = 1.7 if f != "thumb" else 2.0
            seg = hs.box("F_{}_L".format(b), (w, w * 0.85, max(L - 0.35, 0.6)), center=(0, 0, L * 0.5))
            hs.bevel_part(seg, 0.3, 1, 30)
            seg.data.transform(hs.frame_matrix(p0, p1 - p0, ya))
            B.pair(seg, JOINT if i % 2 == 0 else FRAME, b)

    # ================================================================ legs (left, mirrored)
    Mt, Lt = B.frame("thigh_l", "calf_l")
    B.pair(ball("Hip_L", 5.6, B.J("thigh_l")), JOINT, "thigh_l")
    B.pair(cyl("ThighFrame_L", 4.6, 38.0, 3.0, Mt, 20), FRAME, "thigh_l")
    th = solid("Thigh_L", hs.rounded([(8.4, 6.0), (8.8, 20.0), (7.0, 36.0), (-2.4, 36.0), (-3.0, 6.0)], 1.6, 2),
               hs.rounded([(-6.4, 6.0), (7.6, 6.0), (8.2, 20.0), (6.4, 36.0), (-5.0, 36.0), (-6.8, 20.0)], 1.6, 2), Mt, 0.5, 2,
               grooves=(21.0,))
    B.pair(th, SHELL, "thigh_l")
    tstripe = hs.box("ThighStripe_L", (0.5, 3.0, 12.0), center=(8.5, 1.8, 13.5))
    hs.bevel_part(tstripe, 0.15, 1, 30)
    tstripe.data.transform(Mt)
    B.pair(tstripe, PAINT, "thigh_l")
    Ms, Ls = B.frame("calf_l", "foot_l")
    knee = B.J("calf_l")
    khub = hs.cylinder("Knee_L", 5.0, 10.6, 24, center=knee, axis=(1, 0, 0))
    hs.bevel_part(khub, 0.4, 2, 30)
    B.pair(khub, JOINT, "calf_l")
    kcap = hs.profile_solid("KneeCap_L", hs.rounded([(-3.0, 45.0), (-9.6, 46.4), (-10.6, 52.0), (-8.6, 56.4), (-3.0, 55.0)], 1.4, 3),
                            hs.rounded([(7.0, 45.0), (17.6, 45.0), (18.0, 55.6), (6.6, 55.6)], 1.6, 3))
    hs.bevel_part(kcap, 0.45, 2, 30)
    B.pair(kcap, SHELL, "calf_l")
    klight = hs.cylinder("KneeLight_L", 1.4, 0.6, 16, center=(12.4, -10.75, 51.6), axis=(0, 1, 0))
    B.pair(klight, RED, "calf_l")
    sn = solid("Shin_L", hs.rounded([(7.4, 5.0), (7.8, 18.0), (6.4, 37.0), (-1.4, 37.0), (-1.8, 5.0)], 1.5, 2),
               hs.rounded([(-5.6, 5.0), (5.6, 5.0), (6.0, 18.0), (4.4, 37.0), (-4.4, 37.0), (-5.8, 18.0)], 1.5, 2), Ms, 0.45, 2,
               grooves=(16.0, 28.0))
    B.pair(sn, SHELL, "calf_l")
    calf = solid("Calf_L", hs.rounded([(-0.5, 6.0), (-6.6, 9.0), (-6.0, 30.0), (-0.5, 33.0)], 1.4, 2),
                 hs.rounded([(-4.4, 6.0), (4.4, 6.0), (4.0, 33.0), (-4.0, 33.0)], 1.4, 2), Ms, 0.4, 2)
    B.pair(calf, FRAME, "calf_l")
    pist = cyl("Piston_L", 1.2, 22.0, 9.0, Ms, 12, center_xy=(0.0, -7.4), bevel=0.15)
    B.pair(pist, JOINT, "calf_l")
    B.pair(cyl("Ankle_L", 4.2, 3.0, 39.2, Ms, 20), JOINT, "calf_l")
    # feet: heavy shell over a sole; toes on the ball bone
    fs = hs.profile_solid("Foot_L", hs.catmull([(8.0, 1.0), (8.6, 8.2), (2.0, 10.6), (-7.0, 7.4), (-13.6, 4.0), (-13.6, 1.0)], 2),
                          hs.rounded([(9.2, 0.8), (21.6, 0.8), (21.0, 8.0), (10.0, 8.0)], 1.6, 3))
    hs.bevel_part(fs, 0.45, 2, 30)
    B.pair(fs, SHELL, "foot_l")
    sole = hs.box("Sole_L", (13.6, 22.4, 1.8), center=(15.4, -2.4, 0.95))
    hs.bevel_part(sole, 0.4, 2, 30)
    B.pair(sole, FRAME, "foot_l")
    toe = hs.profile_solid("Toe_L", hs.catmull([(-13.2, 0.2), (-13.2, 5.4), (-19.4, 4.2), (-22.6, 2.4), (-22.6, 0.2)], 2),
                           hs.rounded([(9.8, 0.2), (21.4, 0.2), (20.8, 6.0), (10.4, 6.0)], 1.4, 3))
    hs.bevel_part(toe, 0.4, 2, 30)
    B.pair(toe, SHELL, "ball_l")
    tsole = hs.box("ToeSole_L", (12.4, 9.6, 1.4), center=(15.6, -18.0, 0.75))
    hs.bevel_part(tsole, 0.3, 2, 30)
    B.pair(tsole, FRAME, "ball_l")
    hs.skin_parts(B.parts, None)
    return B


def render_poses(B, out_dir):
    nr.setup(res=(700, 900), samples=32)
    for label, anim, frac in POSES:
        nr.apply_action(B.arm, os.path.join(nc.MANNEQUIN_DIR, anim + ".fbx"), frac, nc.import_fbx)
        bpy.context.view_layer.update()
        pelvis = B.arm.matrix_world @ B.arm.pose.bones["pelvis"].head
        for yaw in (30, 150):
            cam = nr.camera((pelvis.x, pelvis.y, max(pelvis.z, 60.0)), yaw, 520, max(pelvis.z, 60.0) + 25)
            nr.render(os.path.join(out_dir, "robot_pose_{}_{}.png".format(label, yaw)))
            bpy.data.objects.remove(cam, do_unlink=True)


def main():
    B = build()
    tris = sum(sum(len(p.vertices) - 2 for p in o.data.polygons) for o in B.parts)
    nc.log("robot parts {} triangles {}".format(len(B.parts), tris))
    out = os.path.join(nc.OUT_DIR, "Renders")
    B.body.hide_render = True
    if MODE.startswith("preview"):
        if "poses" in VIEWS:
            mesh = hs.join(B.parts, "SKM_Nexus_Robot")
            mesh.parent = B.arm
            mod = mesh.modifiers.new("Armature", "ARMATURE")
            mod.object = B.arm
            render_poses(B, out)
        else:
            nr.setup(res=(900, 1200), samples=48)
            nr.turnaround(out, "robot", VIEWS)
    elif MODE == "export":
        hs.delete(B.body)
        mesh = hs.join(B.parts, "SKM_Nexus_Robot")
        mesh.parent = B.arm
        mod = mesh.modifiers.new("Armature", "ARMATURE")
        mod.object = B.arm
        nx.uv_unwrap(mesh)
        nc.log("export mesh {} triangles, {} vertices, slots {}".format(sum(len(p.vertices) - 2 for p in mesh.data.polygons),
               len(mesh.data.vertices), [s.material.name for s in mesh.material_slots]))
        nx.bake_masks(mesh, {"Robot": [SHELL, FRAME, JOINT, RED, PAINT]}, 2048, os.path.join(nc.SOURCE_ART, "Robot"), "Robot")
        nc.export_fbx(os.path.join(nc.OUT_DIR, "SKM_Nexus_Robot.fbx"), [mesh], B.arm)
    nc.log("DONE")


main()
