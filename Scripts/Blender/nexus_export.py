"""Game export for the NEXUS characters (ADR-028): UVs, baked masks, FBX.

Texture sets: each material slot belongs to one set (the hero has 'Suit' for the undersuit and 'Armor' for every hard
part; the robot has one set). A set gets one UV atlas (smart projection, packed into 0..1) and one mask texture:
  R = ambient occlusion (Cycles AO bake in the reference pose: plates shadow the suit and each other)
  G = edge mask (Cycles Bevel normal vs. true normal: bright on the bevelled rims, for edge wear in UE)
  B = cavity (inverse of a wider-radius bevel term, dark in creases)
"""
import math
import os

import bpy
import numpy as np

import nexus_common as nc
import nexus_hs as hs


def uv_unwrap(obj, margin=0.004, angle=60.0):
    """Fresh 'UVMap' (replacing imported layers), smart-projected and packed into 0..1."""
    me = obj.data
    for uv in list(me.uv_layers):
        me.uv_layers.remove(uv)
    me.uv_layers.new(name="UVMap")
    hs.set_active(obj)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(angle), island_margin=margin, area_weight=0.0, correct_aspect=True,
                             scale_to_bounds=False)
    bpy.ops.uv.pack_islands(rotate=True, margin=margin)
    bpy.ops.object.mode_set(mode="OBJECT")
    nc.log("uv {}: {} faces unwrapped".format(obj.name, len(me.polygons)))


def decimate(obj, ratio):
    """Collapse decimation that keeps the left/right symmetry and the skin weights."""
    before = len(obj.data.polygons)
    m = obj.modifiers.new("dec", "DECIMATE")
    m.decimate_type = "COLLAPSE"
    m.ratio = ratio
    m.use_symmetry = True
    m.symmetry_axis = "X"
    m.use_collapse_triangulate = True
    hs.apply_modifiers_keep(obj, keep_types=("ARMATURE",))
    hs.shade_smooth(obj)
    nc.log("decimated {}: {} -> {} faces".format(obj.name, before, len(obj.data.polygons)))


def _image(name, size):
    img = bpy.data.images.get(name)
    if img:
        bpy.data.images.remove(img)
    img = bpy.data.images.new(name, size, size, alpha=False, float_buffer=False)
    img.colorspace_settings.name = "Non-Color"
    return img


def _bake_material(src, img, edge_radius=None):
    """A temporary bake material: an image node (the bake target) plus, for the edge pass, an emission shader."""
    m = bpy.data.materials.new(src.name + "_bake")
    nt = m.node_tree
    for n in list(nt.nodes):
        nt.nodes.remove(n)
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    if edge_radius is None:
        bsdf = nt.nodes.new("ShaderNodeBsdfDiffuse")
        nt.links.new(bsdf.outputs[0], out.inputs["Surface"])
    else:
        bev = nt.nodes.new("ShaderNodeBevel")
        bev.samples = 16
        bev.inputs["Radius"].default_value = edge_radius
        geo = nt.nodes.new("ShaderNodeNewGeometry")
        dot = nt.nodes.new("ShaderNodeVectorMath")
        dot.operation = "DOT_PRODUCT"
        nt.links.new(bev.outputs[0], dot.inputs[0])
        nt.links.new(geo.outputs["Normal"], dot.inputs[1])
        inv = nt.nodes.new("ShaderNodeMath")
        inv.operation = "SUBTRACT"
        inv.inputs[0].default_value = 1.0
        nt.links.new(dot.outputs["Value"], inv.inputs[1])
        gain = nt.nodes.new("ShaderNodeMath")
        gain.operation = "MULTIPLY"
        gain.inputs[1].default_value = 6.0
        gain.use_clamp = True
        nt.links.new(inv.outputs[0], gain.inputs[0])
        em = nt.nodes.new("ShaderNodeEmission")
        nt.links.new(gain.outputs[0], em.inputs["Color"])
        nt.links.new(em.outputs[0], out.inputs["Surface"])
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = img
    nt.nodes.active = tex
    return m


def bake_masks(obj, sets, size, out_dir, prefix, samples=48):
    """Bakes AO, edge and cavity for every texture set of `obj` and writes <prefix>_<set>_M.png (RGB masks).
    sets: {set name: [material names]}."""
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = samples
    sc.render.bake.margin = 8
    sc.render.bake.use_clear = True
    if sc.world is None:
        sc.world = bpy.data.worlds.new("BakeWorld")
    sc.world.light_settings.distance = 8.0
    originals = [s.material for s in obj.material_slots]
    set_of = {}
    for sname, mats in sets.items():
        for m in mats:
            set_of[m] = sname
    results = {}
    passes = (("ao", None, "AO"), ("edge", 0.35, "EMIT"), ("cavity", 1.4, "EMIT"))
    for label, radius, btype in passes:
        imgs = {s: _image("{}_{}_{}".format(prefix, s, label), size) for s in sets}
        temps = []
        for slot, src in zip(obj.material_slots, originals):
            sname = set_of.get(src.name)
            if sname is None:
                raise RuntimeError("material {} is in no texture set".format(src.name))
            t = _bake_material(src, imgs[sname], radius)
            slot.material = t
            temps.append(t)
        hs.set_active(obj)
        bpy.ops.object.bake(type=btype, margin=8, use_clear=True)
        for s, img in imgs.items():
            a = np.array(img.pixels[:], dtype=np.float32).reshape(size, size, 4)
            results.setdefault(s, {})[label] = a[:, :, 0].copy()
        for slot, src in zip(obj.material_slots, originals):
            slot.material = src
        for t in temps:
            bpy.data.materials.remove(t)
        nc.log("baked {} for {}".format(label, ", ".join(sets)))
    os.makedirs(out_dir, exist_ok=True)
    paths = {}
    for s, r in results.items():
        ao = np.clip(r["ao"], 0, 1)
        edge = np.clip(r["edge"], 0, 1)
        cav = 1.0 - np.clip(r["cavity"] * 0.6, 0, 1)
        rgba = np.stack([ao, edge, cav, np.ones_like(ao)], axis=-1)
        img = _image("{}_{}_M".format(prefix, s), size)
        img.pixels[:] = rgba.ravel()
        p = os.path.join(out_dir, "T_{}_M.png".format(prefix) if s == prefix else "T_{}_{}_M.png".format(prefix, s))
        img.filepath_raw = p
        img.file_format = "PNG"
        img.save()
        paths[s] = p
        nc.log("mask {} ao mean {:.3f} edge mean {:.3f} -> {}".format(s, float(ao.mean()), float(edge.mean()), p))
    return paths
