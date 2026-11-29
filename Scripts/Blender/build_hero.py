"""NEXUS hero (spec CH-01), Blender build (ADR-028).

  .\\Scripts\\Build\\Nexus.ps1 blender build_hero.py "preview front,threequarter,back,head"   renders only
  .\\Scripts\\Build\\Nexus.ps1 blender build_hero.py "preview poses"                          the game's animations
  .\\Scripts\\Build\\Nexus.ps1 blender build_hero.py "export"                                 + UVs, bakes, FBX

The armour is modelled on the UE5 mannequin (SKM_Manny_Simple, exported by Scripts/Editor/export_mannequin.py) in
its reference pose and skinned to the same skeleton, so every template animation plays on it unchanged. All
coordinates are the mannequin's (cm): +Z up, the character faces -Y, +X is the character's LEFT. Parts are built for
the left side and mirrored.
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
VIEWS = ARGS[1].split(",") if len(ARGS) > 1 else ["front", "threequarter", "back", "head"]
M = nr.material
SILVER, NAVY, TRIM, ENERGY, VISOR, SUIT = "ArmorSilver", "ArmorNavy", "Trim", "Energy", "Visor", "Suit"
deg = hs.deg

# Action poses checked for clipping: (label, exported animation, fraction of its length)
POSES = [("jog", "Anim_MF_Unarmed_Jog_Fwd", 0.3), ("attack1", "Anim_MM_Attack_01", 0.45), ("attack3", "Anim_MM_Attack_03", 0.5),
         ("charged", "Anim_MM_ChargedAttack", 0.62), ("dash", "Anim_MM_Dash", 0.35), ("hit", "Anim_MM_HitReact_Front_Hvy_01", 0.3),
         ("jump", "Anim_MM_Jump", 0.5), ("death", "Anim_MM_Death_Front_01", 0.8)]


def polar(points):
    """(rho, phi deg) -> Cap domain (u, v)."""
    return [(r * math.cos(math.radians(a)), r * math.sin(math.radians(a))) for (r, a) in points]


def sector(r_in, r_out, a0, a1, n=24):
    """Annular sector in a Cap domain: r_in/r_out are functions of phi (deg)."""
    angs = [a0 + (a1 - a0) * i / n for i in range(n + 1)]
    outer = [(r_out(a), a) for a in angs]
    inner = [(r_in(a), a) for a in reversed(angs)]
    return polar(outer + inner)


class Builder:
    def __init__(self):
        nc.reset_scene()
        self.arm, self.body = nc.import_mannequin()
        self.surf = hs.Surface(self.body)
        self.parts = []

    def J(self, n):
        return hs.joint(self.arm, n)

    def add(self, obj, material, **tags):
        hs.assign(obj, M(material))
        hs.tag(obj, **tags)
        self.parts.append(obj)
        return obj

    def pair(self, obj, material, **tags):
        self.add(obj, material, **tags)
        r = hs.mirror_x(obj, obj.name.replace("_L", "_R"))
        if "rigid" in r.keys():
            r["rigid"] = str(r["rigid"]).replace("_l", "_r")
        r.data.materials.clear()
        r.data.materials.append(M(material))
        self.parts.append(r)
        return obj

    def line(self, name, proj, pts, width, base, material, lift=0.03, thick=0.22, closed=False, mirror=True, spacing=0.8, **tags):
        """Low-poly strip on another part's outer surface (energy line, groove, trim)."""
        o = hs.ribbon(name, proj, pts, width, hs.Surface(base, weights=False), lift=lift, thick=thick, spacing=spacing, closed=closed)
        return self.pair(o, material, **tags) if mirror else self.add(o, material, **tags)


def crest_profile(shell, x0, thick_out=1.25):
    """Side profile (y, z) of a swept crest blade riding on the helmet shell at x = x0."""
    c, r, n = shell.c, shell.r, shell.n

    def zb(y):
        k = 1.0 - abs(x0 / r.x) ** n - abs((y - c.y) / r.y) ** n
        return c.z + r.z * max(k, 0.0) ** (1.0 / n) + thick_out
    top = [(-10.5, 0.35), (-6.5, 1.0), (-2.0, 1.8), (3.0, 2.6), (7.0, 3.2), (9.5, 3.5)]
    pts = [(y, zb(y) + h) for y, h in top]
    pts += [(16.5, zb(9.5) + 2.2), (12.0, zb(9.5) - 0.2)]
    pts += [(y, zb(y) - 1.4) for y, _ in reversed(top)]
    return hs.catmull(pts, 3)


def build():
    B = Builder()
    S = B.surf
    torso = hs.TorsoCyl(yc=-1.0, r0=15.0)
    UB = math.pi * 15.0   # torso arc length to the back centre

    # ================================================================ helmet (rigid on the head)
    hc = Vector((0.0, -2.2, 169.4))
    shell = hs.SuperEllipsoid(hc, (11.2, 14.0, 14.6), 2.3)
    face_shell = hs.SuperEllipsoid(Vector((0.0, -3.0, 167.4)), (11.0, 14.6, 15.4), 2.3)
    cap = hs.Cap(hc, pole=(0, 0.15, 1), front=(0, -1, 0))
    dome = hs.catmull(polar([(64, 0), (66, 40), (72, 70), (86, 95), (108, 135), (126, 180), (108, 225), (86, 265), (72, 290), (66, 320)]), 5)
    d = B.add(hs.plate("HelmetDome", cap, dome, shell, gap=0.0, thick=1.1, bulge=0.5, falloff=20.0, step=deg(1.6, 14), smooth=4,
                       clearance=S, max_ratio=10), NAVY, rigid="head")
    brow = [(62.0 * math.cos(math.radians(a)), 62.0 * math.sin(math.radians(a))) for a in range(-66, 67, 6)]
    B.line("Brow", cap, brow, 2.4, d, SILVER, lift=0.02, thick=0.35, mirror=False, spacing=3.0, rigid="head")
    for sgn in (1,):
        x0 = 5.2
        c = hs.prism("Crest_L", crest_profile(shell, x0), "X", x0 - 0.6, x0 + 0.6)
        c.data.transform(Matrix.Translation((x0, 0, 182)) @ Matrix.Rotation(math.radians(-9), 4, "Y") @ Matrix.Translation((-x0, 0, -182)))
        hs.bevel_part(c, 0.25, 2, 30)
        B.pair(c, SILVER, rigid="head")
    sph = hs.Sphere(Vector((0.0, -2.2, 166.0)), front=(0, -1, 0))
    face = hs.catmull([(0, -3), (22, 2), (46, 3), (68, 0), (84, -10), (80, -30), (58, -46), (28, -58), (0, -62),
                       (-28, -58), (-58, -46), (-80, -30), (-84, -10), (-68, 0), (-46, 3), (-22, 2)], 4)
    fp = B.add(hs.plate("Faceplate", sph, face, face_shell, gap=0.15, thick=1.2, bulge=0.5, falloff=10.0, step=deg(1.5, 15), smooth=4,
                        clearance=S, max_ratio=10), SILVER, rigid="head")
    B.line("JawKeel", sph, [(0, -10), (0, -58)], 3.0, fp, TRIM, lift=0.02, thick=0.4, mirror=False, spacing=3.0, rigid="head")
    for k in range(3):
        B.line("Vent{}_L".format(k), sph, [(30 + k * 6, -22 - k * 2), (40 + k * 6, -32 - k * 2)], 1.8, fp, TRIM, lift=0.0,
               thick=0.25, spacing=3.0, rigid="head")
    visor = hs.catmull([(-78, 22), (-42, 38), (0, 44), (42, 38), (78, 22), (80, -1), (46, 2), (0, -5), (-46, 2), (-80, -1)], 4)
    v = B.add(hs.plate("Visor", sph, visor, shell, gap=-0.2, thick=0.8, bulge=0.2, falloff=6.0, step=deg(1.5, 14), smooth=3,
                       clearance=S, max_ratio=10), VISOR, rigid="head")
    B.line("Slit_L", sph, [(4, 1.0), (28, 7.0), (52, 11.5)], 3.0, v, ENERGY, lift=0.02, thick=0.2, spacing=3.0, rigid="head")
    hub = hs.cylinder("EarHub_L", 3.7, 2.4, 24, center=(10.6, -1.6, 168.6), axis=(1, 0, 0))
    hs.bevel_part(hub, 0.35, 2, 30)
    B.pair(hub, TRIM, rigid="head")
    ring = hs.cylinder("EarRing_L", 3.15, 0.5, 32, center=(11.95, -1.6, 168.6), axis=(1, 0, 0))
    ring_in = hs.cylinder("EarRingIn", 2.45, 2.0, 32, center=(11.95, -1.6, 168.6), axis=(1, 0, 0))
    hs.boolean(ring, ring_in, "DIFFERENCE")
    hs.bevel_part(ring, 0.06, 1, 30)
    B.pair(ring, ENERGY, rigid="head")
    neck = hs.LimbCyl(B.J("neck_01"), B.J("head"), ref=(0, -1, 0), toward=(1, 0, 0), r0=5.0)
    ns = hs.rounded([(-15.2, 0.5), (15.2, 0.5), (15.2, 8.5), (-15.2, 8.5)], 0.5)
    B.add(hs.plate("NeckSeal", neck, ns, S, gap=0.55, thick=0.7, bulge=0.2, falloff=1.5, step=1.5, smooth=6), TRIM)

    # ================================================================ torso front
    up_chest = hs.rounded([(1.9, 133.6), (1.9, 146.8), (4.0, 148.6), (12.6, 148.2), (17.8, 145.6), (20.0, 140.6),
                           (19.6, 134.6), (15.0, 132.4), (8.0, 132.8)], 1.3, 3)
    uc = B.pair(hs.plate("ChestUpper_L", torso, up_chest, S, gap=1.25, thick=0.9, bulge=0.9, falloff=4.0, step=1.5, smooth=10), SILVER)
    lo_chest = hs.rounded([(1.9, 122.0), (1.9, 132.0), (8.0, 132.6), (15.0, 132.0), (19.2, 129.6), (18.4, 125.2), (13.6, 122.4), (7.0, 121.2)], 1.1, 3)
    lc = B.pair(hs.plate("ChestLower_L", torso, lo_chest, S, gap=0.75, thick=0.8, bulge=0.6, falloff=3.0, step=1.5, smooth=10), SILVER)
    B.line("ChestLine_L", torso, [(3.2, 134.6), (9.0, 134.0), (15.0, 134.4), (18.6, 136.0)], 0.55, uc, ENERGY, lift=0.02, thick=0.22)
    B.line("ChestGroove_L", torso, [(4.6, 147.0), (11.0, 142.0), (17.5, 141.6)], 0.32, uc, TRIM, lift=0.0, thick=0.1)
    B.line("RibGroove_L", torso, [(9.0, 131.5), (12.5, 126.0), (15.5, 123.2)], 0.32, lc, TRIM, lift=0.0, thick=0.1)
    B.add(hs.ribbon("Keel", torso, [(0.0, 120.8), (0.0, 148.0)], 2.6, S, lift=1.7, thick=1.0, spacing=1.2, bevel=0.2), TRIM)
    ring_o = [(math.cos(a) * 3.8, 139.0 + math.sin(a) * 3.8) for a in [i * math.pi / 16 for i in range(32)]]
    ring_i = [(math.cos(a) * 2.5, 139.0 + math.sin(a) * 2.5) for a in [i * math.pi / 16 for i in range(32)]]
    B.add(hs.plate("CoreRing", torso, ring_o, S, gap=2.7, thick=1.0, bulge=0.2, falloff=1.0, step=0.6, smooth=4, holes=[ring_i]), TRIM)
    B.add(hs.plate("Core", torso, ring_i, S, gap=3.0, thick=0.35, bulge=0.5, falloff=1.6, step=0.6, smooth=4), ENERGY)
    # Abdomen: three chevron rows of navy plates rising toward the flanks
    for i, (z0, z1, s1) in enumerate(((113.2, 119.8, 10.0), (105.9, 112.2, 9.6), (98.9, 104.9, 8.8))):
        row = hs.rounded([(1.7, z0), (s1, z0 + 1.6), (s1 - 0.5, z1 + 1.1), (1.7, z1 - 0.3)], 0.8, 3)
        B.pair(hs.plate("Abs{}_L".format(i), torso, row, S, gap=0.8, thick=0.75, bulge=0.35, falloff=2.5, step=1.0, smooth=8), NAVY)
    for sx in (-0.8, 0.8):
        B.add(hs.ribbon("Seam", torso, [(sx, 99.2), (sx, 120.2)], 0.45, S, lift=0.7, thick=0.35, spacing=1.0, bevel=0.05), ENERGY)
    flank = hs.rounded([(12.0, 107.0), (19.5, 108.6), (22.6, 114.2), (21.6, 121.4), (16.0, 121.0), (12.0, 115.0)], 1.2, 3)
    B.pair(hs.plate("Flank_L", torso, flank, S, gap=0.8, thick=0.75, bulge=0.5, falloff=3.0, step=1.2, smooth=10), SILVER)
    collar_f = hs.rounded([(-8.6, 146.4), (8.6, 146.4), (10.6, 150.4), (6.2, 153.0), (-6.2, 153.0), (-10.6, 150.4)], 1.0, 3)
    B.add(hs.plate("CollarFront", torso, collar_f, S, gap=2.3, thick=0.9, bulge=0.3, falloff=2.0, step=1.2, smooth=8, max_ratio=1.4), NAVY)
    collar_b = hs.rounded([(UB - 11.0, 148.0), (UB + 11.0, 148.0), (UB + 8.0, 154.6), (UB - 8.0, 154.6)], 1.2, 3)
    B.add(hs.plate("CollarBack", torso, collar_b, S, gap=1.9, thick=0.9, bulge=0.3, falloff=2.0, step=1.3, smooth=8, max_ratio=1.4), NAVY)

    # ================================================================ torso back and power pack
    bp = hs.rounded([(UB - 16.0, 128.5), (UB - 15.2, 146.4), (UB - 6.5, 150.6), (UB + 6.5, 150.6), (UB + 15.2, 146.4),
                     (UB + 16.0, 128.5), (UB + 7.0, 124.0), (UB - 7.0, 124.0)], 1.6, 3)
    bk_ = B.add(hs.plate("BackUpper", torso, bp, S, gap=0.9, thick=0.9, bulge=0.8, falloff=5.0, step=1.7, smooth=10), SILVER)
    for sgn in (-1, 1):
        B.line("BackGroove{}".format("L" if sgn > 0 else "R"), torso, [(UB + sgn * 11.5, 146.0), (UB + sgn * 12.5, 136.0), (UB + sgn * 10.5, 127.0)],
               0.32, bk_, TRIM, lift=0.0, thick=0.1, mirror=False)
    for i, (z0, z1, w) in enumerate(((112.5, 122.6, 10.5), (100.5, 111.6, 9.8))):
        for sgn in (-1, 1):
            u0, u1 = (UB + 1.6, UB + w) if sgn > 0 else (UB - w, UB - 1.6)
            row = hs.rounded([(u0, z0), (u1, z0), (u1, z1), (u0, z1)], 1.0, 3)
            B.add(hs.plate("BackRow{}{}".format(i, "L" if sgn > 0 else "R"), torso, row, S, gap=0.8, thick=0.75, bulge=0.35,
                           falloff=2.5, step=1.2, smooth=8), NAVY)
    B.add(hs.ribbon("SpineRidge", torso, [(UB, 99.8), (UB, 151.2)], 2.4, S, lift=1.5, thick=0.8, spacing=1.4, bevel=0.2), TRIM)
    side = hs.rounded([(17.4, 123.5), (21.8, 125.5), (23.2, 131.0), (23.2, 140.0), (21.4, 145.8), (17.4, 147.0)], 1.0, 3)
    front = hs.rounded([(-8.6, 124.5), (8.6, 124.5), (9.6, 131.0), (9.6, 140.0), (7.8, 146.6), (-7.8, 146.6), (-9.6, 140.0), (-9.6, 131.0)], 1.4, 3)
    pack = hs.profile_solid("Pack", side, front)
    hs.bevel_part(pack, 0.45, 2, 30)
    B.add(pack, NAVY, rigid="spine_05:0.7,spine_04:0.3")
    pside = hs.rounded([(22.6, 126.0), (24.4, 127.5), (24.4, 143.0), (22.6, 144.5)], 0.5, 2)
    pfront = hs.rounded([(-6.2, 125.0), (6.2, 125.0), (6.2, 145.5), (-6.2, 145.5)], 1.0, 3)
    frame = hs.profile_solid("PackFrame", pside, pfront)
    hole = hs.profile_solid("PackHole", hs.rounded([(20.0, 129.0), (26.0, 129.0), (26.0, 141.0), (20.0, 141.0)], 0.5, 2),
                            hs.rounded([(-1.3, 129.0), (1.3, 129.0), (1.3, 141.0), (-1.3, 141.0)], 0.6, 2))
    hs.boolean(frame, hole, "DIFFERENCE")
    hs.bevel_part(frame, 0.25, 2, 30)
    B.add(frame, SILVER, rigid="spine_05:0.7,spine_04:0.3")
    slot = hs.profile_solid("PackSlot", hs.rounded([(22.4, 129.3), (24.0, 129.3), (24.0, 140.7), (22.4, 140.7)], 0.3, 2),
                            hs.rounded([(-1.1, 129.3), (1.1, 129.3), (1.1, 140.7), (-1.1, 140.7)], 0.5, 2))
    B.add(slot, ENERGY, rigid="spine_05:0.7,spine_04:0.3")
    # two exhaust vents at the bottom of the pack
    for sx in (-4.6, 4.6):
        vent = hs.cylinder("PackVent", 1.6, 2.2, 16, center=(sx, 21.0, 123.8), axis=(0, 0, 1))
        hs.bevel_part(vent, 0.2, 1, 30)
        B.add(vent, TRIM, rigid="spine_05:0.7,spine_04:0.3")

    # ================================================================ belt, hips
    belt = hs.rounded([(-46.4, 91.0), (46.4, 91.0), (46.4, 97.8), (-46.4, 97.8)], 0.8)
    bl = B.add(hs.plate("Belt", torso, belt, S, gap=0.9, thick=1.0, bulge=0.3, falloff=1.5, step=1.7, smooth=8), NAVY)
    buckle = hs.rounded([(-4.2, 90.0), (4.2, 90.0), (4.8, 98.8), (-4.8, 98.8)], 1.0)
    bk = B.add(hs.plate("Buckle", torso, buckle, S, gap=2.0, thick=0.9, bulge=0.4, falloff=1.5, step=1.0, smooth=6), SILVER)
    B.line("BuckleLine", torso, [(-2.6, 94.4), (2.6, 94.4)], 0.6, bk, ENERGY, lift=0.02, thick=0.2, mirror=False, spacing=0.6)
    # hip pouches: small hard-surface boxes sitting on the belt sides (moving with the hips as one piece)
    belt_s = hs.Surface(bl, weights=False)
    o, dvec = torso.ray(17.0, 94.4)
    hit = belt_s.cast_in(o, dvec)
    if hit[0] is not None:
        n = Vector((hit[1].x, hit[1].y, 0)).normalized()
        if n.dot(dvec) < 0:
            n = -n
        t = Vector((0, 0, 1)).cross(n).normalized()
        R = Matrix((t, n, Vector((0, 0, 1)))).transposed()
        pouch = hs.box("Pouch_L", (6.4, 3.4, 7.6), center=hit[0] + n * 1.6, rot=R)
        hs.bevel_part(pouch, 0.5, 2, 30)
        B.pair(pouch, TRIM, rigid_avg=1)
    cod = hs.catmull([(-5.5, 90.0), (5.5, 90.0), (4.0, 86.0), (0.0, 84.0), (-4.0, 86.0)], 5)
    B.add(hs.plate("Cod", torso, cod, S, gap=1.0, thick=0.8, bulge=0.6, falloff=2.0, step=0.9, smooth=8, outside_in=True), NAVY)

    # ================================================================ shoulders: layered pauldrons on a sphere about the joint
    sh = B.J("upperarm_l")
    out = Vector((0.816, 0.0, 0.576))
    pc = sh + out * 1.6 + Vector((0, 0, 0.6))
    pcap = hs.Cap(pc, pole=out, front=(0, -1, 0))

    def rmax(a):
        return 50 + 5 * math.cos(math.radians(2 * a)) - 12 * max(0.0, -math.sin(math.radians(a))) ** 2
    cap_o = polar([(rmax(a), a) for a in range(0, 360, 8)])
    pa = B.pair(hs.plate("Pauldron_L", pcap, cap_o, hs.SuperEllipsoid(pc, (12.2, 12.2, 12.2), 2.0), gap=0.0, thick=1.3,
                         bulge=0.8, falloff=14.0, step=deg(1.4, 12), smooth=3, clearance=S, max_ratio=10), SILVER,
                rigid="upperarm_l:0.75,clavicle_l:0.25")
    for k, (rad, r0, r1, matl) in enumerate(((11.5, -8, 12, NAVY), (10.8, 6, 26, SILVER))):
        lame = sector(lambda a, r0=r0: rmax(a) + r0, lambda a, r1=r1: rmax(a) + r1, -20, 200, 28)
        B.pair(hs.plate("Lame{}_L".format(k), pcap, lame, hs.SuperEllipsoid(pc, (rad, rad, rad), 2.0), gap=0.0, thick=1.0,
                        bulge=0.3, falloff=4.0, step=deg(1.4, rad), smooth=3, clearance=S, max_ratio=10), matl,
               rigid="upperarm_l:0.85,clavicle_l:0.15")
    edge = [(rmax(a) - 3.0, a) for a in range(20, 165, 5)]
    B.line("PauldronLine_L", pcap, polar(edge), 1.4, pa, ENERGY, lift=0.02, thick=0.22, spacing=3.0, rigid="upperarm_l:0.75,clavicle_l:0.25")
    ridge = [(rmax(a) * 0.55, a) for a in range(-10, 191, 8)]
    B.line("PauldronRidge_L", pcap, polar(ridge), 2.2, pa, SILVER, lift=0.0, thick=0.5, spacing=3.0, rigid="upperarm_l:0.75,clavicle_l:0.25")

    # ================================================================ arms
    el, wr = B.J("lowerarm_l"), B.J("hand_l")
    upper = hs.LimbCyl(sh, el, ref=(0.82, 0.0, 0.58), toward=(0, -1, 0), r0=6.0)
    ua = hs.rounded([(-8.5, 13.0), (8.5, 13.0), (7.6, 23.6), (-7.6, 23.6)], 2.0, 3)
    B.pair(hs.plate("UpperArm_L", upper, ua, S, gap=0.8, thick=0.8, bulge=0.6, falloff=2.5, step=1.3, smooth=8), NAVY)
    a1 = (el - sh).normalized()
    a2 = (wr - el).normalized()
    back = (a1 - a2).normalized()
    ecap = hs.Cap(el, pole=back, front=a2)
    eo = hs.catmull(polar([(48, 0), (42, 60), (40, 120), (46, 180), (40, 240), (42, 300)]), 4)
    B.pair(hs.plate("Elbow_L", ecap, eo, hs.SuperEllipsoid(el + back * 0.5, (6.0, 6.0, 6.0), 2.0), gap=0.0, thick=1.0, bulge=0.5,
                    falloff=10.0, step=deg(0.9, 6), smooth=3, clearance=S, max_ratio=10), SILVER, rigid="lowerarm_l")
    fore = hs.LimbCyl(el, wr, ref=(1.0, 0.0, 0.35), toward=(0, -1, 0), r0=6.0)
    g = hs.rounded([(-10.5, 5.0), (0.0, 4.2), (10.5, 5.0), (12.0, 15.0), (13.6, 24.4), (0.0, 25.6), (-13.6, 24.4), (-12.0, 15.0)], 1.6, 3)
    gt = B.pair(hs.plate("Gauntlet_L", fore, g, S, gap=0.8, thick=0.85, bulge=0.6, falloff=2.5, step=1.35, smooth=8), SILVER)
    top = hs.rounded([(-5.0, 7.5), (5.0, 7.5), (5.6, 21.5), (-5.6, 21.5)], 1.2, 3)
    tp = B.pair(hs.plate("GauntletTop_L", fore, top, hs.Surface(gt, weights=False), gap=0.05, thick=0.7, bulge=0.2, falloff=1.5,
                         step=1.1, smooth=4, outside_in=True, max_ratio=4.0), NAVY)
    B.line("GauntletLine_L", fore, [(0.0, 9.0), (0.0, 20.0)], 0.6, tp, ENERGY, lift=0.02, thick=0.22)
    B.line("CuffGroove_L", fore, [(-12.5, 22.4), (0.0, 23.4), (12.5, 22.4)], 0.32, gt, TRIM, lift=0.0, thick=0.1)
    mid = B.J("middle_01_l")
    k1, k2 = B.J("index_01_l"), B.J("pinky_01_l")
    ha = (mid - wr).normalized()
    hn = ha.cross(k2 - k1).normalized()
    if hn.dot(Vector((1, 0, 0.3))) < 0:
        hn = -hn
    hand = hs.LimbCyl(wr, mid + ha * 1.5, ref=hn, toward=(0, -1, 0), r0=3.0)
    hp = hs.rounded([(-3.6, 0.8), (3.6, 0.8), (4.2, 7.0), (-4.2, 7.0)], 0.9, 3)
    B.pair(hs.plate("HandPlate_L", hand, hp, S, gap=0.45, thick=0.6, bulge=0.3, falloff=1.5, step=0.7, smooth=6, max_ratio=2.0), NAVY, rigid="hand_l")
    kp = hs.rounded([(-4.4, 7.4), (4.4, 7.4), (4.4, 9.6), (-4.4, 9.6)], 0.6, 2)
    B.pair(hs.plate("Knuckles_L", hand, kp, S, gap=0.6, thick=0.7, bulge=0.2, falloff=1.0, step=0.6, smooth=4, max_ratio=2.0), SILVER, rigid="hand_l")

    # ================================================================ legs
    hip, knee, ankle = B.J("thigh_l"), B.J("calf_l"), B.J("foot_l")
    thigh = hs.LimbCyl(hip, knee, ref=(0, -1, 0), toward=(1, 0, 0), r0=8.0)
    tf = hs.rounded([(-7.5, 13.0), (8.0, 12.0), (9.6, 24.0), (7.4, 33.6), (0.0, 38.2), (-6.2, 33.6), (-7.8, 24.0)], 1.6, 3)
    tfo = B.pair(hs.plate("ThighFront_L", thigh, tf, S, gap=0.9, thick=0.9, bulge=0.8, falloff=4.0, step=1.6, smooth=10), SILVER)
    B.line("ThighLine_L", thigh, [(5.6, 16.0), (6.6, 25.0), (5.4, 32.0)], 0.55, tfo, ENERGY, lift=0.02, thick=0.22)
    B.line("ThighGroove_L", thigh, [(-6.8, 18.0), (0.0, 16.4), (7.6, 17.0)], 0.32, tfo, TRIM, lift=0.0, thick=0.1)
    to = hs.rounded([(10.4, 11.0), (18.5, 12.0), (19.5, 24.0), (17.0, 32.0), (10.6, 30.5)], 1.4, 3)
    B.pair(hs.plate("ThighOuter_L", thigh, to, S, gap=0.85, thick=0.8, bulge=0.5, falloff=3.0, step=1.6, smooth=10), NAVY)
    tas = hs.rounded([(5.5, 1.5), (17.5, 1.0), (18.5, 11.2), (6.5, 12.6)], 1.2, 3)
    B.pair(hs.plate("Tasset_L", thigh, tas, S, gap=1.8, thick=0.85, bulge=0.5, falloff=3.0, step=1.2, smooth=8), NAVY)
    kc = knee + Vector((0.0, -1.6, 0.0))
    kcap = hs.Cap(kc, pole=(0, -1, 0), front=(0, 0, 1))
    kshape = hs.catmull([(44, 0), (30, -36), (-18, -40), (-54, 0), (-18, 40), (30, 36)], 4)
    kp_ = B.pair(hs.plate("Knee_L", kcap, kshape, hs.SuperEllipsoid(kc, (6.6, 6.4, 7.2), 2.3), gap=0.0, thick=1.1, bulge=0.6,
                          falloff=12.0, step=deg(0.9, 7), smooth=3, clearance=S, max_ratio=10), SILVER, rigid="calf_l")
    dot = [(math.cos(a) * 7.0, math.sin(a) * 7.0) for a in [i * math.pi / 12 for i in range(24)]]
    B.line("KneeDot_L", kcap, dot, 3.0, kp_, ENERGY, lift=0.02, thick=0.2, closed=True, spacing=3.0, rigid="calf_l")
    shin = hs.LimbCyl(knee, ankle, ref=(0, -1, 0), toward=(1, 0, 0), r0=6.0)
    sp = hs.rounded([(0.0, 5.6), (6.4, 9.0), (7.4, 20.0), (6.4, 33.0), (7.8, 38.4), (-7.8, 38.4), (-6.4, 33.0), (-7.4, 20.0), (-6.4, 9.0)], 1.2, 3)
    sg = B.pair(hs.plate("Shin_L", shin, sp, S, gap=0.9, thick=0.9, bulge=0.8, falloff=3.5, step=1.5, smooth=10), SILVER)
    B.line("ShinRidge_L", shin, [(0.0, 9.0), (0.0, 36.5)], 1.6, sg, TRIM, lift=0.0, thick=0.4)
    B.line("ShinLine_L", shin, [(3.6, 12.0), (3.9, 32.0)], 0.55, sg, ENERGY, lift=0.02, thick=0.22)
    cb = hs.rounded([(12.6, 6.0), (25.2, 6.0), (24.6, 29.0), (13.2, 29.0)], 2.0, 3)
    B.pair(hs.plate("Calf_L", shin, cb, S, gap=1.0, thick=0.8, bulge=0.4, falloff=3.0, step=1.5, smooth=18), NAVY)

    # ================================================================ boots
    heel_c = Vector((14.4, 3.2, 5.0))
    toe_c = Vector((15.8, -17.5, 2.6))
    foot = hs.LimbCyl(heel_c, toe_c, ref=(0, 0, 1), toward=(1, 0, 0), r0=4.0)
    upper_b = hs.rounded([(-7.2, -1.0), (7.2, -1.0), (7.2, 13.0), (-7.2, 13.0)], 1.0, 3)
    B.pair(hs.plate("BootUpper_L", foot, upper_b, S, gap=0.55, thick=0.8, bulge=0.4, falloff=2.0, step=1.2, smooth=8, max_ratio=2.2), NAVY)
    toe = hs.rounded([(-7.0, 13.4), (7.0, 13.4), (6.4, 21.4), (-6.4, 21.4)], 1.6, 3)
    B.pair(hs.plate("ToeCap_L", foot, toe, S, gap=0.65, thick=0.9, bulge=0.4, falloff=2.0, step=1.1, smooth=6, max_ratio=2.2), SILVER, rigid="ball_l")
    pts = [(v.co.x, v.co.y) for v in B.body.data.vertices if v.co.z < 2.0 and v.co.x > 2.0]
    hull = _hull(pts)
    cx = sum(p[0] for p in hull) / len(hull)
    cy = sum(p[1] for p in hull) / len(hull)
    hull = [(cx + (x - cx) * 1.08, cy + (y - cy) * 1.05) for x, y in hull]
    sole = hs.prism("Sole_L", hs.resample(hs.catmull(hull, 3), 1.6), "Z", 0.05, 2.4)
    hs.bevel_part(sole, 0.35, 2, 30)
    B.pair(sole, TRIM)

    # ================================================================ undersuit: the mannequin body, head removed
    _remove_head(B.body)
    hs.assign(B.body, M(SUIT))
    hs.skin_parts(B.parts, S)
    return B


def _hull(pts):
    pts = sorted(set((round(x, 2), round(y, 2)) for x, y in pts))

    def cross(o, a, b):
        return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    lower, upper = [], []
    for p in pts:
        while len(lower) >= 2 and cross(lower[-2], lower[-1], p) <= 0:
            lower.pop()
        lower.append(p)
    for p in reversed(pts):
        while len(upper) >= 2 and cross(upper[-2], upper[-1], p) <= 0:
            upper.pop()
        upper.append(p)
    return lower[:-1] + upper[:-1]


def _remove_head(body):
    """The helmet encloses the head: drop the body faces inside it (all corners above the neck seal)."""
    import bmesh
    bm = bmesh.new()
    bm.from_mesh(body.data)
    kill = [f for f in bm.faces if all(v.co.z > 158.5 for v in f.verts)]
    bmesh.ops.delete(bm, geom=kill, context="FACES")
    bm.to_mesh(body.data)
    bm.free()


def render_poses(B, full, out_dir):
    """Renders the joined character in the game's own animations (clipping check)."""
    nr.setup(res=(700, 900), samples=32)
    for label, anim, frac in POSES:
        nr.apply_action(B.arm, os.path.join(nc.MANNEQUIN_DIR, anim + ".fbx"), frac, nc.import_fbx)
        bpy.context.view_layer.update()
        pelvis = B.arm.matrix_world @ B.arm.pose.bones["pelvis"].head
        for yaw in (30, 150):
            cam = nr.camera((pelvis.x, pelvis.y, max(pelvis.z, 60.0)), yaw, 520, max(pelvis.z, 60.0) + 25)
            nr.render(os.path.join(out_dir, "hero_pose_{}_{}.png".format(label, yaw)))
            bpy.data.objects.remove(cam, do_unlink=True)


def main():
    B = build()
    tris = sum(sum(len(p.vertices) - 2 for p in o.data.polygons) for o in B.parts)
    body_tris = sum(len(p.vertices) - 2 for p in B.body.data.polygons)
    nc.log("parts {} armour triangles {} body triangles {}".format(len(B.parts), tris, body_tris))
    per = sorted(((sum(len(p.vertices) - 2 for p in o.data.polygons), o.name) for o in B.parts), reverse=True)
    nc.log("heaviest: " + ", ".join("{} {}".format(n, t) for t, n in per[:25]))
    out = os.path.join(nc.OUT_DIR, "Renders")
    if MODE.startswith("preview"):
        if "poses" in VIEWS:
            full = hs.join([B.body] + B.parts, "SKM_Nexus_Hero")
            render_poses(B, full, out)
        else:
            nr.setup(res=(900, 1200), samples=48)
            nr.turnaround(out, "hero", VIEWS)
    elif MODE == "export":
        nx.decimate(B.body, 0.5)
        armor = hs.join(B.parts, "HeroArmor")
        nx.uv_unwrap(armor)
        nx.uv_unwrap(B.body)
        full = hs.join([B.body, armor], "SKM_Nexus_Hero")
        tris = sum(len(p.vertices) - 2 for p in full.data.polygons)
        nc.log("export mesh {} triangles, {} vertices, slots {}".format(tris, len(full.data.vertices), [s.material.name for s in full.material_slots]))
        nx.bake_masks(full, {"Suit": [SUIT], "Armor": [SILVER, NAVY, TRIM, ENERGY, VISOR]}, 2048,
                      os.path.join(nc.SOURCE_ART, "Hero"), "Hero")
        nc.export_fbx(os.path.join(nc.OUT_DIR, "SKM_Nexus_Hero.fbx"), [full], B.arm)
    nc.log("DONE")


main()
