"""Preview rendering for the NEXUS character pipeline (ADR-028): Cycles on the CPU (no GPU context needed in
background mode over RDP), a studio with softbox reflections for the metal, and turnaround / close-up / action
cameras. Materials here only preview the look; the game uses the UE materials assigned by slot name."""
import math
import os

import bpy
from mathutils import Vector

# Preview looks of the material slots (the slot names are what UE sees)
PREVIEW = {
    "Suit": dict(color=(0.030, 0.038, 0.062), metal=0.0, rough=0.62),
    "ArmorSilver": dict(color=(0.60, 0.62, 0.66), metal=1.0, rough=0.27),
    "ArmorNavy": dict(color=(0.030, 0.050, 0.120), metal=0.55, rough=0.32, coat=0.6),
    "Trim": dict(color=(0.10, 0.11, 0.13), metal=1.0, rough=0.34),
    "Energy": dict(color=(0.10, 0.55, 1.0), emit=14.0),
    "Visor": dict(color=(0.006, 0.008, 0.014), metal=0.0, rough=0.06, coat=1.0),
    "Shell": dict(color=(0.74, 0.75, 0.77), metal=0.0, rough=0.33, coat=0.5),
    "Frame": dict(color=(0.045, 0.047, 0.052), metal=0.85, rough=0.42),
    "Joint": dict(color=(0.16, 0.16, 0.17), metal=1.0, rough=0.30),
    "RedEnergy": dict(color=(1.0, 0.06, 0.03), emit=16.0),
    "RedPaint": dict(color=(0.48, 0.035, 0.03), metal=0.0, rough=0.38, coat=0.5),
}


def material(name):
    m = bpy.data.materials.get(name)
    if m:
        return m
    m = bpy.data.materials.new(name)
    spec = PREVIEW.get(name, dict(color=(0.5, 0.5, 0.5)))
    nt = m.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    c = spec["color"]
    bsdf.inputs["Base Color"].default_value = (c[0], c[1], c[2], 1.0)
    bsdf.inputs["Metallic"].default_value = spec.get("metal", 0.0)
    bsdf.inputs["Roughness"].default_value = spec.get("rough", 0.5)
    if "coat" in spec:
        bsdf.inputs["Coat Weight"].default_value = spec["coat"]
        bsdf.inputs["Coat Roughness"].default_value = 0.08
    if "sheen" in spec:
        bsdf.inputs["Sheen Weight"].default_value = spec["sheen"]
    if "emit" in spec:
        bsdf.inputs["Emission Color"].default_value = (c[0], c[1], c[2], 1.0)
        bsdf.inputs["Emission Strength"].default_value = spec["emit"]
        bsdf.inputs["Base Color"].default_value = (0.02, 0.02, 0.02, 1.0)
    m.diffuse_color = (c[0], c[1], c[2], 1.0)
    return m


def setup(res=(900, 1200), samples=64):
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = samples
    sc.cycles.use_denoising = True
    try:
        sc.cycles.denoiser = "OPENIMAGEDENOISE"
    except Exception:  # noqa: BLE001
        pass
    sc.cycles.max_bounces = 6
    sc.render.resolution_x, sc.render.resolution_y = res
    sc.render.resolution_percentage = 100
    sc.render.image_settings.file_format = "PNG"
    sc.view_settings.view_transform = "AgX"
    sc.view_settings.look = "AgX - Medium High Contrast"
    sc.render.film_transparent = False
    _world()
    _lights()
    _floor()


def _world():
    w = bpy.data.worlds.new("Studio")
    bpy.context.scene.world = w
    nt = w.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputWorld")
    tc = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["Generated"], sep.inputs[0])
    # Dark gradient: brighter toward the horizon, near black below
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    nt.links.new(sep.outputs["Z"], ramp.inputs[0])
    ramp.color_ramp.elements[0].position = 0.45
    ramp.color_ramp.elements[0].color = (0.05, 0.055, 0.065, 1)
    ramp.color_ramp.elements[1].position = 0.75
    ramp.color_ramp.elements[1].color = (0.20, 0.23, 0.28, 1)
    acc = ramp.outputs["Color"]
    # Softboxes (bright patches the metal reflects): key upper front-left, strip right, cool rim behind
    for d, col, sharp, gain in (((-0.55, -0.75, 0.45), (1.0, 0.97, 0.92), 0.93, 9.0), ((0.85, -0.25, 0.25), (0.9, 0.95, 1.0), 0.96, 4.0),
                                ((0.2, 0.9, 0.35), (0.35, 0.6, 1.0), 0.94, 6.0)):
        dn = nt.nodes.new("ShaderNodeVectorMath")
        dn.operation = "DOT_PRODUCT"
        dv = Vector(d).normalized()
        dn.inputs[1].default_value = (dv.x, dv.y, dv.z)
        norm = nt.nodes.new("ShaderNodeVectorMath")
        norm.operation = "NORMALIZE"
        sub = nt.nodes.new("ShaderNodeVectorMath")
        sub.operation = "SUBTRACT"
        sub.inputs[1].default_value = (0.5, 0.5, 0.5)
        nt.links.new(tc.outputs["Generated"], sub.inputs[0])
        nt.links.new(sub.outputs[0], norm.inputs[0])
        nt.links.new(norm.outputs[0], dn.inputs[0])
        mr = nt.nodes.new("ShaderNodeMapRange")
        mr.inputs["From Min"].default_value = sharp
        mr.inputs["From Max"].default_value = sharp + 0.02
        mr.inputs["To Min"].default_value = 0.0
        mr.inputs["To Max"].default_value = gain
        nt.links.new(dn.outputs["Value"], mr.inputs["Value"])
        mul = nt.nodes.new("ShaderNodeMix")
        mul.data_type = "RGBA"
        mul.blend_type = "ADD"
        mul.inputs["Factor"].default_value = 1.0
        colnode = nt.nodes.new("ShaderNodeMix")
        colnode.data_type = "RGBA"
        colnode.blend_type = "MULTIPLY"
        colnode.inputs["Factor"].default_value = 1.0
        nt.links.new(mr.outputs["Result"], colnode.inputs["A"])
        colnode.inputs["B"].default_value = (col[0], col[1], col[2], 1)
        nt.links.new(acc, mul.inputs["A"])
        nt.links.new(colnode.outputs["Result"], mul.inputs["B"])
        acc = mul.outputs["Result"]
    bg = nt.nodes.new("ShaderNodeBackground")
    nt.links.new(acc, bg.inputs["Color"])
    bg.inputs["Strength"].default_value = 1.0
    nt.links.new(bg.outputs[0], out.inputs["Surface"])


def _sun(name, rot, strength, color, angle=8.0):
    ld = bpy.data.lights.new(name, "SUN")
    ld.energy = strength
    ld.color = color
    ld.angle = math.radians(angle)
    o = bpy.data.objects.new(name, ld)
    bpy.context.scene.collection.objects.link(o)
    o.rotation_euler = tuple(math.radians(a) for a in rot)
    return o


def _lights():
    _sun("Key", (50, 0, -35), 3.2, (1.0, 0.96, 0.9))
    _sun("Rim", (-60, 0, 160), 4.5, (0.55, 0.75, 1.0), 4.0)
    _sun("Fill", (70, 0, 60), 0.7, (0.8, 0.85, 1.0), 20.0)


def _floor():
    me = bpy.data.meshes.new("Floor")
    s = 600
    me.from_pydata([(-s, -s, 0), (s, -s, 0), (s, s, 0), (-s, s, 0)], [], [(0, 1, 2, 3)])
    o = bpy.data.objects.new("Floor", me)
    bpy.context.scene.collection.objects.link(o)
    m = bpy.data.materials.new("FloorMat")
    b = m.node_tree.nodes.get("Principled BSDF")
    b.inputs["Base Color"].default_value = (0.11, 0.115, 0.125, 1)
    b.inputs["Roughness"].default_value = 0.45
    me.materials.append(m)


def camera(target, yaw_deg, dist, height, lens=85.0, pitch_target=None):
    """Camera orbiting `target` (yaw 0 = in front of the character, +90 = character's left side)."""
    cd = bpy.data.cameras.new("Cam")
    cd.lens = lens
    cd.clip_start = 1.0
    cd.clip_end = 20000.0
    cam = bpy.data.objects.new("Cam", cd)
    bpy.context.scene.collection.objects.link(cam)
    a = math.radians(yaw_deg)
    t = Vector(target)
    pos = Vector((t.x + math.sin(a) * dist, t.y - math.cos(a) * dist, height))
    cam.location = pos
    look = (Vector(pitch_target) if pitch_target else t) - pos
    cam.rotation_euler = look.to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.camera = cam
    return cam


def render(path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    bpy.context.scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    print("NEXUS_BLENDER rendered " + path, flush=True)


VIEWS = {
    "front": dict(yaw=0, dist=620, h=105, target=(0, 0, 95)),
    "threequarter": dict(yaw=35, dist=620, h=115, target=(0, 0, 95)),
    "left": dict(yaw=90, dist=620, h=105, target=(0, 0, 95)),
    "back": dict(yaw=180, dist=620, h=110, target=(0, 0, 95)),
    "backthreequarter": dict(yaw=215, dist=620, h=120, target=(0, 0, 95)),
    "head": dict(yaw=25, dist=150, h=172, target=(0, -2, 167)),
    "upper": dict(yaw=20, dist=290, h=140, target=(0, -2, 128)),
    "knees": dict(yaw=20, dist=200, h=60, target=(0, -4, 50)),
    "legs": dict(yaw=25, dist=330, h=55, target=(0, -2, 48)),
    "arm": dict(yaw=60, dist=230, h=125, target=(32, -4, 118)),
    "backpack": dict(yaw=200, dist=280, h=150, target=(0, 6, 130)),
}


def turnaround(out_dir, prefix, views=("front", "threequarter", "left", "back"), res=(900, 1200), samples=64):
    sc = bpy.context.scene
    sc.render.resolution_x, sc.render.resolution_y = res
    sc.cycles.samples = samples
    paths = []
    for v in views:
        spec = VIEWS[v]
        cam = camera(spec["target"], spec["yaw"], spec["dist"], spec["h"])
        p = os.path.join(out_dir, "{}_{}.png".format(prefix, v))
        render(p)
        paths.append(p)
        bpy.data.objects.remove(cam, do_unlink=True)
    return paths


def apply_action(arm, fbx_path, frame_fraction, import_fn):
    """Poses `arm` with the animation in an exported UE animation FBX at a fraction of its length."""
    keep = arm.matrix_world.copy()
    before = set(bpy.data.actions)
    objs = import_fn(fbx_path, anim=True)
    acts = [a for a in bpy.data.actions if a not in before]
    for o in objs:
        bpy.data.objects.remove(o, do_unlink=True)
    if not acts:
        raise RuntimeError("no action in " + fbx_path)
    act = acts[0]
    ad = arm.animation_data or arm.animation_data_create()
    ad.action = act
    try:
        if act.slots:
            ad.action_slot = act.slots[0]
    except AttributeError:
        pass
    # The FBX root node became the armature object, so the clip also keys the object's own transform (including the
    # importer's 0.01 scale). Keep only the bone channels; the object stays where the build put it.
    try:
        from bpy_extras import anim_utils
        bag = anim_utils.action_get_channelbag_for_slot(act, ad.action_slot)
        curves = bag.fcurves
    except Exception:  # noqa: BLE001
        bag, curves = None, act.fcurves
    for fc in list(curves):
        if not fc.data_path.startswith("pose.bones"):
            curves.remove(fc)
    arm.matrix_world = keep
    f0, f1 = act.frame_range
    f = f0 + (f1 - f0) * frame_fraction
    bpy.context.scene.frame_set(int(round(f)))
    return act
