"""Builds every project-original NEXUS asset (idempotent; safe to re-run).

  - Materials (master + instances) with procedural HLSL detail, no textures required
  - Static meshes generated with Geometry Script (environment kit, gameplay props, drone, armor)
  - Imported synthesized audio (SourceArt/Audio), attenuation
  - Hero/robot Blueprints (from the template, renamed and re-parented by CoreRedirects)
  - DA_NexusGame data asset wiring everything for C++ (UNexusGameData)

Run headless:
  UnrealEditor-Cmd.exe Nexus.uproject -run=pythonscript -script="<abs>/Scripts/Editor/build_content.py" -unattended -nullrhi
"""
import math
import os

import unreal

ROOT = "/Game/NEXUS"
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
GP = unreal.GeometryScript_Primitives
EDIT = unreal.GeometryScript_MeshEdits
PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())

CENTER = unreal.GeometryScriptPrimitiveOriginMode.CENTER
BASE = unreal.GeometryScriptPrimitiveOriginMode.BASE


def log(msg):
    unreal.log("NEXUS_BUILD " + msg)


def api(cls, name):
    """Resolves a Python-exposed function regardless of snake_case quirks (e.g. 'UVs' -> 'u_vs')."""
    key = name.replace("_", "").lower()
    for attr in dir(cls):
        if attr.replace("_", "").lower() == key:
            return getattr(cls, attr)
    raise AttributeError("{} has no function matching {}".format(cls, name))


# =============================================================== helpers

def V(x=0.0, y=0.0, z=0.0):
    return unreal.Vector(float(x), float(y), float(z))


def R(pitch=0.0, yaw=0.0, roll=0.0):
    return unreal.Rotator(roll=float(roll), pitch=float(pitch), yaw=float(yaw))


def T(loc=(0, 0, 0), rot=(0, 0, 0), scale=(1, 1, 1)):
    """rot = (pitch, yaw, roll)"""
    return unreal.Transform(location=V(*loc), rotation=R(*rot), scale=V(*scale))


def ensure_dir(path):
    if not EAL.does_directory_exist(path):
        EAL.make_directory(path)


def color(r, g, b, a=1.0):
    return unreal.LinearColor(r, g, b, a)


# =============================================================== materials

def new_material(path):
    folder, name = path.rsplit("/", 1)
    ensure_dir(folder)
    if EAL.does_asset_exist(path):
        mat = unreal.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = TOOLS.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    return mat


def expr(mat, cls, x, y, **props):
    e = MEL.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def vparam(mat, name, value, x, y):
    return expr(mat, unreal.MaterialExpressionVectorParameter, x, y, parameter_name=name, default_value=value)


def sparam(mat, name, value, x, y):
    return expr(mat, unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=value)


def custom(mat, code, inputs, out_type, x, y, desc="Custom"):
    c = expr(mat, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property("code", code)
    c.set_editor_property("description", desc)
    c.set_editor_property("output_type", out_type)
    ins = []
    for name in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", name)
        ins.append(ci)
    c.set_editor_property("inputs", ins)
    return c


def link(src, dst, dst_input, src_output=""):
    if not MEL.connect_material_expressions(src, src_output, dst, dst_input):
        unreal.log_warning("NEXUS_BUILD failed to connect -> {}".format(dst_input))


def to_prop(src, prop, src_output=""):
    MEL.connect_material_property(src, src_output, prop)


def finish_material(mat):
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)


F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1

PANEL_COMMON = r"""
float3 p = WP / max(Size, 1.0);
float3 an = abs(N);
float2 uv = (an.z >= an.x && an.z >= an.y) ? p.xy : ((an.x >= an.y) ? p.yz : p.xz);
float2 cell = floor(uv);
float2 f = frac(uv);
float2 d = min(f, 1.0 - f);
float e = min(d.x, d.y);
float lineMask = 1.0 - smoothstep(0.003, 0.010, e);
float h = frac(sin(dot(cell, float2(12.9898, 78.233))) * 43758.5453);
float sub = frac(uv.y * 2.0);
float lineMask2 = (h > 0.6) ? (1.0 - smoothstep(0.003, 0.009, min(sub, 1.0 - sub))) * 0.7 : 0.0;
float m = saturate(lineMask + lineMask2);
"""


def build_surface_material():
    """World-aligned paneled surface for static environment (graphite/steel/concrete/floor)."""
    mat = new_material(ROOT + "/Materials/M_Nexus_Surface")
    wp = expr(mat, unreal.MaterialExpressionWorldPosition, -1400, 0)
    n = expr(mat, unreal.MaterialExpressionVertexNormalWS, -1400, 150)
    base = vparam(mat, "BaseColor", color(0.04, 0.045, 0.055), -1400, 300)
    size = sparam(mat, "PanelSize", 200.0, -1400, 450)
    dark = sparam(mat, "LineDarken", 0.6, -1400, 550)
    var = sparam(mat, "Variation", 0.25, -1400, 650)
    rough = sparam(mat, "Roughness", 0.45, -1400, 750)
    metal = sparam(mat, "Metallic", 0.6, -900, 800)
    emis_c = vparam(mat, "EmissiveColor", color(0, 0, 0), -900, 950)
    emis_s = sparam(mat, "EmissiveStrength", 0.0, -900, 1100)

    col = custom(mat, PANEL_COMMON + "float3 c = Base * (1.0 + (h - 0.5) * Variation);\nreturn c * (1.0 - m * LineDarken);",
                 ["WP", "N", "Base", "Size", "LineDarken", "Variation"], F3, -900, 100, "NexusPanelColor")
    for src, name in ((wp, "WP"), (n, "N"), (base, "Base"), (size, "Size"), (dark, "LineDarken"), (var, "Variation")):
        link(src, col, name)
    rgh = custom(mat, PANEL_COMMON + "return saturate(Rough + (h - 0.5) * 0.18 + m * 0.25);",
                 ["WP", "N", "Rough", "Size"], F1, -900, 500, "NexusPanelRoughness")
    for src, name in ((wp, "WP"), (n, "N"), (rough, "Rough"), (size, "Size")):
        link(src, rgh, name)
    emis = expr(mat, unreal.MaterialExpressionMultiply, -500, 1000)
    link(emis_c, emis, "A")
    link(emis_s, emis, "B")

    to_prop(col, unreal.MaterialProperty.MP_BASE_COLOR)
    to_prop(rgh, unreal.MaterialProperty.MP_ROUGHNESS)
    to_prop(metal, unreal.MaterialProperty.MP_METALLIC)
    to_prop(emis, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish_material(mat)
    return mat


def build_character_material():
    """Lit material for anything that moves (characters, armor, drone, props): no world-aligned detail."""
    mat = new_material(ROOT + "/Materials/M_Nexus_Character")
    mat.set_editor_property("used_with_skeletal_mesh", True)
    base = vparam(mat, "BaseColor", color(0.05, 0.06, 0.08), -900, 0)
    metal = sparam(mat, "Metallic", 0.7, -900, 150)
    rough = sparam(mat, "Roughness", 0.4, -900, 250)
    rim_c = vparam(mat, "RimColor", color(0.1, 0.6, 1.0), -900, 400)
    rim_s = sparam(mat, "RimStrength", 0.25, -900, 550)
    normal = expr(mat, unreal.MaterialExpressionTextureSampleParameter2D, -900, 700,
                  parameter_name="NormalMap", texture=unreal.load_asset("/Engine/EngineMaterials/FlatNormal"),
                  sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    fres = expr(mat, unreal.MaterialExpressionFresnel, -600, 400, exponent=3.5)
    m1 = expr(mat, unreal.MaterialExpressionMultiply, -400, 400)
    m2 = expr(mat, unreal.MaterialExpressionMultiply, -250, 450)
    link(fres, m1, "A")
    link(rim_c, m1, "B")
    link(m1, m2, "A")
    link(rim_s, m2, "B")
    to_prop(base, unreal.MaterialProperty.MP_BASE_COLOR)
    to_prop(metal, unreal.MaterialProperty.MP_METALLIC)
    to_prop(rough, unreal.MaterialProperty.MP_ROUGHNESS)
    to_prop(m2, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    to_prop(normal, unreal.MaterialProperty.MP_NORMAL, "RGB")
    finish_material(mat)
    return mat


def build_energy_material():
    """Unlit glowing energy. Parameters Color + Intensity are driven at runtime by C++ (NexusVisuals::SetEnergy)."""
    mat = new_material(ROOT + "/Materials/M_Nexus_Energy")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("used_with_skeletal_mesh", True)
    c = vparam(mat, "Color", color(0.0, 0.7, 1.0), -900, 0)
    i = sparam(mat, "Intensity", 6.0, -900, 150)
    wp = expr(mat, unreal.MaterialExpressionWorldPosition, -900, 300)
    t = expr(mat, unreal.MaterialExpressionTime, -900, 450)
    out = custom(mat, "return Color * Intensity * (0.85 + 0.15 * sin(T * 2.5 + WP.z * 0.02));",
                 ["Color", "Intensity", "WP", "T"], F3, -500, 150, "EnergyPulse")
    for src, name in ((c, "Color"), (i, "Intensity"), (wp, "WP"), (t, "T")):
        link(src, out, name)
    to_prop(out, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish_material(mat)
    return mat


def build_portal_material():
    mat = new_material(ROOT + "/Materials/M_Nexus_Portal")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("two_sided", True)
    lp = expr(mat, unreal.MaterialExpressionLocalPosition, -900, 0)
    t = expr(mat, unreal.MaterialExpressionTime, -900, 150)
    c = vparam(mat, "Color", color(0.05, 0.55, 1.0), -900, 300)
    i = sparam(mat, "Intensity", 6.0, -900, 450)
    s = sparam(mat, "Speed", 0.5, -900, 550)
    rad = sparam(mat, "Radius", 535.0, -900, 650)
    code = r"""
float2 c = LP.yz / max(Radius, 1.0);
float r = length(c);
float a = atan2(c.y, c.x);
float t = T * Speed;
float s1 = sin(a * 6.0 + r * 14.0 - t * 6.0) * 0.5 + 0.5;
float s2 = sin(a * 3.0 - r * 22.0 + t * 4.3) * 0.5 + 0.5;
float s3 = sin(a * 11.0 + r * 30.0 - t * 9.0) * 0.5 + 0.5;
float core = saturate(1.0 - r);
float rim = smoothstep(0.78, 0.97, r) * (1.0 - smoothstep(0.97, 1.0, r));
float mask = 1.0 - smoothstep(0.96, 1.0, r);
float v = (pow(s1 * s2, 1.5) * 0.7 + s3 * 0.15 + core * core * 1.1 + rim * 1.6) * mask;
return Color * v * Intensity;
"""
    out = custom(mat, code, ["LP", "T", "Color", "Intensity", "Speed", "Radius"], F3, -450, 250, "PortalSwirl")
    for src, name in ((lp, "LP"), (t, "T"), (c, "Color"), (i, "Intensity"), (s, "Speed"), (rad, "Radius")):
        link(src, out, name)
    to_prop(out, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish_material(mat)
    return mat


def build_holo_material():
    """Animated hologram panel: frame, scanlines and shifting glyph blocks (additive, unlit)."""
    mat = new_material(ROOT + "/Materials/M_Nexus_Holo")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("two_sided", True)
    lp = expr(mat, unreal.MaterialExpressionLocalPosition, -900, 0)
    t = expr(mat, unreal.MaterialExpressionTime, -900, 150)
    c = vparam(mat, "Color", color(0.1, 0.6, 1.0), -900, 300)
    i = sparam(mat, "Intensity", 2.0, -900, 450)
    code = r"""
float2 uv = float2(LP.y / 300.0 + 0.5, LP.z / 160.0 + 0.5);
float border = (uv.x < 0.015 || uv.x > 0.985 || uv.y < 0.03 || uv.y > 0.97) ? 1.0 : 0.0;
float scan = 0.65 + 0.35 * sin(uv.y * 160.0 - T * 6.0);
float2 grid = uv * float2(18.0, 9.0);
float2 cell = floor(grid);
float h = frac(sin(dot(cell + floor(T * 0.7), float2(12.9898, 78.233))) * 43758.5453);
float2 f = frac(grid);
float glyph = step(0.55, h) * step(0.12, uv.y) * step(uv.y, 0.72) * step(0.06, uv.x) * step(uv.x, 0.94);
glyph *= step(0.15, f.x) * step(f.x, 0.85) * step(0.3, f.y) * step(f.y, 0.7);
float title = step(0.8, uv.y) * step(uv.y, 0.9) * step(0.06, uv.x) * step(uv.x, 0.55);
float v = border * 1.6 + glyph * 0.7 + title * 1.3 + 0.06;
return Color * v * scan * Intensity;
"""
    out = custom(mat, code, ["LP", "T", "Color", "Intensity"], F3, -450, 150, "Hologram")
    for src, name in ((lp, "LP"), (t, "T"), (c, "Color"), (i, "Intensity")):
        link(src, out, name)
    to_prop(out, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish_material(mat)
    return mat


def build_sky_material():
    mat = new_material(ROOT + "/Materials/M_Nexus_Sky")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    wp = expr(mat, unreal.MaterialExpressionWorldPosition, -900, 0)
    op = expr(mat, unreal.MaterialExpressionObjectPositionWS, -900, 150)
    b = sparam(mat, "Brightness", 1.0, -900, 300)
    code = r"""
float3 d = normalize(WP - OP);
float h = d.z;
float3 horizon = float3(0.09, 0.19, 0.30);
float3 zenith = float3(0.004, 0.010, 0.032);
float3 col = lerp(horizon, zenith, saturate(pow(max(h, 0.0), 0.45)));
col += float3(0.22, 0.32, 0.55) * pow(saturate(1.0 - abs(h)), 10.0) * 0.6;
col = (h < 0.0) ? lerp(horizon * 0.5, float3(0.008, 0.012, 0.02), saturate(-h * 4.0)) : col;
float3 sp = d * 420.0;
float3 cellId = floor(sp);
float n = frac(sin(dot(cellId, float3(12.9898, 78.233, 37.719))) * 43758.5453);
float3 fp = frac(sp) - 0.5;
float star = (n > 0.986) ? smoothstep(0.09, 0.0, length(fp)) * (n - 0.986) * 70.0 : 0.0;
col += star * saturate(h * 3.0) * float3(0.8, 0.9, 1.0) * 3.0;
float neb = sin(d.x * 3.1 + d.y * 2.3 + 0.7) * sin(d.y * 4.7 - d.z * 2.0);
col += float3(0.12, 0.05, 0.22) * saturate(neb) * saturate(h * 2.0) * 0.35;
return col * Brightness;
"""
    out = custom(mat, code, ["WP", "OP", "Brightness"], F3, -450, 100, "NexusSky")
    for src, name in ((wp, "WP"), (op, "OP"), (b, "Brightness")):
        link(src, out, name)
    to_prop(out, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish_material(mat)
    return mat


def build_windows_material():
    """Skyline facades: reflective dark glass with sparse lit windows (the district is mostly without power)."""
    mat = new_material(ROOT + "/Materials/M_Nexus_Windows")
    wp = expr(mat, unreal.MaterialExpressionWorldPosition, -900, 0)
    n = expr(mat, unreal.MaterialExpressionVertexNormalWS, -900, 150)
    dens = sparam(mat, "Density", 0.12, -900, 300)
    inten = sparam(mat, "Intensity", 5.0, -900, 400)
    code = r"""
float3 an = abs(N);
if (an.z > 0.7) return float3(0, 0, 0);
float2 uv = (an.x > an.y) ? float2(WP.y, WP.z) : float2(WP.x, WP.z);
uv /= float2(320.0, 400.0);
float2 cell = floor(uv);
float2 f = frac(uv);
float win = step(0.12, f.x) * step(f.x, 0.88) * step(0.22, f.y) * step(f.y, 0.86);
float h = frac(sin(dot(cell, float2(41.31, 289.17))) * 15731.743);
float lit = step(1.0 - Density, h);
float3 col = lerp(float3(0.25, 0.6, 1.0), float3(1.0, 0.72, 0.45), step(0.6, frac(h * 7.13)));
return win * lit * col * Intensity;
"""
    out = custom(mat, code, ["WP", "N", "Density", "Intensity"], F3, -450, 100, "Windows")
    for src, name in ((wp, "WP"), (n, "N"), (dens, "Density"), (inten, "Intensity")):
        link(src, out, name)
    base = vparam(mat, "BaseColor", color(0.012, 0.016, 0.024), -450, 400)
    metal = expr(mat, unreal.MaterialExpressionConstant, -450, 550, r=0.8)
    rough = expr(mat, unreal.MaterialExpressionConstant, -450, 650, r=0.18)
    to_prop(out, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    to_prop(base, unreal.MaterialProperty.MP_BASE_COLOR)
    to_prop(metal, unreal.MaterialProperty.MP_METALLIC)
    to_prop(rough, unreal.MaterialProperty.MP_ROUGHNESS)
    finish_material(mat)
    return mat


def build_planet_material():
    mat = new_material(ROOT + "/Materials/M_Nexus_Planet")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    lp = expr(mat, unreal.MaterialExpressionLocalPosition, -900, 0)
    b = sparam(mat, "Brightness", 0.6, -900, 150)
    code = r"""
float3 n = normalize(LP);
float bands = sin(n.z * 18.0 + sin(n.x * 5.0 + n.y * 3.0) * 1.6) * 0.5 + 0.5;
float3 base = lerp(float3(0.08, 0.15, 0.32), float3(0.30, 0.45, 0.70), bands);
float3 L = normalize(float3(0.7, -0.3, 0.45));
float lit = saturate(dot(n, L) * 1.3 + 0.05);
float rim = pow(1.0 - saturate(abs(n.x)), 6.0) * 0.0;
return base * lit * Brightness + rim;
"""
    out = custom(mat, code, ["LP", "Brightness"], F3, -450, 50, "Planet")
    link(lp, out, "LP")
    link(b, out, "Brightness")
    to_prop(out, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish_material(mat)
    return mat


def material_instance(path, parent, vectors=None, scalars=None, textures=None):
    folder, name = path.rsplit("/", 1)
    ensure_dir(folder)
    if EAL.does_asset_exist(path):
        mi = unreal.load_asset(path)
    else:
        mi = TOOLS.create_asset(name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, parent)
    for k, v in (vectors or {}).items():
        MEL.set_material_instance_vector_parameter_value(mi, k, v)
    for k, v in (scalars or {}).items():
        MEL.set_material_instance_scalar_parameter_value(mi, k, v)
    for k, v in (textures or {}).items():
        MEL.set_material_instance_texture_parameter_value(mi, k, v)
    MEL.update_material_instance(mi)
    EAL.save_loaded_asset(mi)
    return mi


# =============================================================== geometry

def dm():
    return unreal.DynamicMesh()


def popt(mat_id=0, flip=False):
    o = unreal.GeometryScriptPrimitiveOptions()
    o.material_id = mat_id
    o.flip_orientation = flip
    return o


def bevel(mesh, dist):
    if dist > 0:
        b = unreal.GeometryScriptMeshBevelOptions()
        b.bevel_distance = dist
        unreal.GeometryScript_MeshModeling.apply_mesh_polygroup_bevel(mesh, b)


def part_box(dx, dy, dz, mat=0, bev=0.0):
    p = dm()
    GP.append_box(p, popt(mat), T(), dx, dy, dz, 0, 0, 0, CENTER)
    bevel(p, bev)
    return p


def part_cyl(radius, height, steps=16, mat=0, bev=0.0, origin=CENTER):
    p = dm()
    GP.append_cylinder(p, popt(mat), T(), radius, height, steps, 0, True, origin)
    bevel(p, bev)
    return p


def part_cone(r0, r1, height, steps=16, mat=0):
    p = dm()
    GP.append_cone(p, popt(mat), T(), r0, r1, height, steps, 1, True, BASE)
    return p


def part_torus(major, minor, msteps=32, nsteps=8, mat=0):
    p = dm()
    GP.append_torus(p, popt(mat), T(), unreal.GeometryScriptRevolveOptions(), major, minor, msteps, nsteps, CENTER)
    return p


def part_sphere(radius, phi=12, theta=20, mat=0, flip=False):
    p = dm()
    GP.append_sphere_lat_long(p, popt(mat, flip), T(), radius, phi, theta, CENTER)
    return p


def part_disc(radius, steps=48, mat=0):
    p = dm()
    GP.append_disc(p, popt(mat), T(), radius, steps, 0, 0.0, 360.0, 0.0)
    return p


def part_wedge(length, height, width, mat=0):
    """Triangular fin in XZ, extruded along Y"""
    p = dm()
    poly = [unreal.Vector2D(-length * 0.5, 0.0), unreal.Vector2D(length * 0.5, 0.0), unreal.Vector2D(-length * 0.3, height)]
    GP.append_simple_extrude_polygon(p, popt(mat), T(rot=(0, 0, 90)), poly, width, 0, True, CENTER)
    return p


def add(target, part, loc=(0, 0, 0), rot=(0, 0, 0), scale=(1, 1, 1)):
    EDIT.append_mesh(target, part, T(loc, rot, scale))


def finalize_geometry(mesh, uv_scale=100.0):
    api(unreal.GeometryScript_UVs, "SetMeshUVsFromBoxProjection")(mesh, 0, T(scale=(uv_scale / 100.0,) * 3), unreal.GeometryScriptMeshSelection(), 2)
    split = unreal.GeometryScriptSplitNormalsOptions()
    split.split_by_opening_angle = True
    split.opening_angle_deg = 25.0
    unreal.GeometryScript_Normals.compute_split_normals(mesh, split, unreal.GeometryScriptCalculateNormalsOptions())


def save_mesh(mesh, path, materials, lightmap=64, collision="complex"):
    """collision: 'complex' (complex-as-simple), 'box' (simple box), 'none'"""
    finalize_geometry(mesh)
    folder = path.rsplit("/", 1)[0]
    ensure_dir(folder)
    if EAL.does_asset_exist(path):
        sm = unreal.load_asset(path)
    else:
        opts = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
        opts.enable_collision = collision != "none"
        sm, _ = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(mesh, path, opts)
    copy = unreal.GeometryScriptCopyMeshToAssetOptions()
    copy.replace_materials = True
    copy.new_materials = materials
    copy.enable_recompute_tangents = True
    copy.emit_transaction = False
    # Force lightmap UV generation into UV channel 1 (needed for baked lighting)
    lm_enum = unreal.GeometryScriptGenerateLightmapUVOptions
    gen_value = next(getattr(lm_enum, a) for a in dir(lm_enum) if a.replace("_", "").upper() == "GENERATELIGHTMAPUVS")
    gen_field = next(a for a in dir(copy) if a.replace("_", "").lower() == "generatelightmapuvs")
    setattr(copy, gen_field, gen_value)
    unreal.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(mesh, sm, copy, unreal.GeometryScriptMeshWriteLOD())

    sm.set_editor_property("light_map_resolution", max(16, lightmap))
    sm.set_editor_property("light_map_coordinate_index", 1)

    bs = sm.get_editor_property("body_setup")
    if bs is not None:
        if collision in ("complex", "box"):
            bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        else:
            bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
    EAL.save_loaded_asset(sm)
    return sm


# =============================================================== build steps

def build_materials():
    log("materials")
    m = {}
    m["surface"] = build_surface_material()
    m["character"] = build_character_material()
    m["energy"] = build_energy_material()
    m["portal"] = build_portal_material()
    m["sky"] = build_sky_material()
    m["windows"] = build_windows_material()
    m["planet"] = build_planet_material()

    mi = ROOT + "/Materials/Instances/"
    S = m["surface"]
    m["graphite"] = material_instance(mi + "MI_Env_Graphite", S, {"BaseColor": color(0.032, 0.037, 0.048)}, {"Metallic": 0.7, "Roughness": 0.42, "PanelSize": 200})
    m["steel"] = material_instance(mi + "MI_Env_Steel", S, {"BaseColor": color(0.30, 0.33, 0.38)}, {"Metallic": 0.95, "Roughness": 0.3, "PanelSize": 100, "LineDarken": 0.45})
    m["concrete"] = material_instance(mi + "MI_Env_Concrete", S, {"BaseColor": color(0.10, 0.105, 0.115)}, {"Metallic": 0.0, "Roughness": 0.82, "PanelSize": 400, "LineDarken": 0.35})
    m["floor"] = material_instance(mi + "MI_Env_Floor", S, {"BaseColor": color(0.022, 0.026, 0.034)}, {"Metallic": 0.55, "Roughness": 0.2, "PanelSize": 200, "LineDarken": 0.7, "Variation": 0.1})
    m["warning"] = material_instance(mi + "MI_Env_Warning", S, {"BaseColor": color(0.55, 0.30, 0.02)}, {"Metallic": 0.2, "Roughness": 0.55, "PanelSize": 50, "LineDarken": 0.2})
    C = m["character"]
    m["hero_suit"] = material_instance(mi + "MI_Char_HeroSuit", C, {"BaseColor": color(0.008, 0.012, 0.03), "RimColor": color(0.1, 0.55, 1.0)}, {"Metallic": 0.3, "Roughness": 0.6, "RimStrength": 0.05})
    m["hero_armor"] = material_instance(mi + "MI_Char_HeroArmor", C, {"BaseColor": color(0.50, 0.55, 0.64), "RimColor": color(0.2, 0.7, 1.0)}, {"Metallic": 1.0, "Roughness": 0.26, "RimStrength": 0.04})
    m["hero_armor_dark"] = material_instance(mi + "MI_Char_HeroArmorDark", C, {"BaseColor": color(0.02, 0.04, 0.10)}, {"Metallic": 0.85, "Roughness": 0.32, "RimStrength": 0.05})
    m["robot_shell"] = material_instance(mi + "MI_Char_RobotShell", C, {"BaseColor": color(0.55, 0.56, 0.58), "RimColor": color(1.0, 0.2, 0.1)}, {"Metallic": 0.35, "Roughness": 0.38, "RimStrength": 0.03})
    m["robot_frame"] = material_instance(mi + "MI_Char_RobotFrame", C, {"BaseColor": color(0.03, 0.03, 0.035)}, {"Metallic": 0.8, "Roughness": 0.5, "RimStrength": 0.05})
    m["dark_metal"] = material_instance(mi + "MI_Char_DarkMetal", C, {"BaseColor": color(0.035, 0.04, 0.05)}, {"Metallic": 0.85, "Roughness": 0.36, "RimStrength": 0.1})
    m["char_steel"] = material_instance(mi + "MI_Char_Steel", C, {"BaseColor": color(0.42, 0.45, 0.5)}, {"Metallic": 1.0, "Roughness": 0.28, "RimStrength": 0.05})
    E = m["energy"]
    m["energy_cyan"] = material_instance(mi + "MI_Energy_Cyan", E, {"Color": color(0.0, 0.7, 1.0)}, {"Intensity": 8.0})
    m["energy_red"] = material_instance(mi + "MI_Energy_Red", E, {"Color": color(1.0, 0.05, 0.02)}, {"Intensity": 10.0})
    m["energy_amber"] = material_instance(mi + "MI_Energy_Amber", E, {"Color": color(1.0, 0.45, 0.04)}, {"Intensity": 6.0})
    m["energy_magenta"] = material_instance(mi + "MI_Energy_Magenta", E, {"Color": color(0.9, 0.1, 0.6)}, {"Intensity": 4.0})
    m["holo_src"] = build_holo_material()
    m["holo"] = material_instance(mi + "MI_Holo_Cyan", m["holo_src"], {"Color": color(0.1, 0.6, 1.0)}, {"Intensity": 2.0})
    m["holo_magenta"] = material_instance(mi + "MI_Holo_Magenta", m["holo_src"], {"Color": color(0.9, 0.15, 0.65)}, {"Intensity": 1.6})
    return m


def build_environment_meshes(m):
    log("environment meshes")
    env = ROOT + "/Environment/Modular/"
    mesh = {}

    # Floor tile 400x400, top at z=0
    f = dm()
    add(f, part_box(400, 400, 30, 0, 1.5), (0, 0, -15))
    mesh["floor"] = save_mesh(f, env + "SM_Floor_400", [m["floor"]], 64)

    # Wall 400 wide (Y), 40 thick (X), 500 tall, base at z=0, with ribs, kick plate, cornice and a light strip
    w = dm()
    add(w, part_box(40, 400, 500, 0, 2), (0, 0, 250))
    add(w, part_box(56, 400, 40, 0, 3), (0, 0, 20))
    add(w, part_box(56, 400, 30, 0, 3), (0, 0, 485))
    for y in (-190, 190):
        add(w, part_box(60, 20, 500, 0, 4), (0, y, 250))
    add(w, part_box(6, 360, 6, 1), (23, 0, 300))
    mesh["wall"] = save_mesh(w, env + "SM_Wall_400", [m["graphite"], m["energy_cyan"]], 128)

    # Pillar
    p = dm()
    add(p, part_box(80, 80, 600, 0, 8), (0, 0, 300))
    add(p, part_box(110, 110, 40, 0, 4), (0, 0, 20))
    add(p, part_box(100, 100, 30, 0, 4), (0, 0, 585))
    add(p, part_box(4, 8, 420, 1), (41, 0, 300))
    mesh["pillar"] = save_mesh(p, env + "SM_Pillar_600", [m["steel"], m["energy_cyan"]], 64)

    # Beam 400 along Y
    b = dm()
    add(b, part_box(50, 400, 60, 0, 3))
    mesh["beam"] = save_mesh(b, env + "SM_Beam_400", [m["steel"]], 32)

    # Railing 400 along Y, 110 high
    r = dm()
    for y in (-195, -100, 0, 100, 195):
        add(r, part_box(8, 8, 110, 0, 1), (0, y, 55))
    add(r, part_box(10, 400, 8, 0, 1), (0, 0, 110))
    add(r, part_box(6, 400, 5, 0, 1), (0, 0, 60))
    add(r, part_box(3, 390, 3, 1), (0, 0, 104))
    mesh["railing"] = save_mesh(r, env + "SM_Railing_400", [m["steel"], m["energy_cyan"]], 32)

    # Stairs: 12 steps x 25 cm rise x 40 cm run, 400 wide, ascending toward +X, base at z=0
    s = dm()
    for i in range(12):
        add(s, part_box(40, 400, (i + 1) * 25, 0, 1), (i * 40 + 20, 0, (i + 1) * 25 * 0.5))
    for y in (-196, 196):
        add(s, part_box(560, 4, 4, 1), (240, y, 190), (-32, 0, 0))
    mesh["stairs"] = save_mesh(s, env + "SM_Stairs_300", [m["graphite"], m["energy_cyan"]], 64, "none")

    # Invisible ramp collision for the stairs (smooth 32 deg slope; reliable step-up for characters and NavMesh)
    # A 20 cm slab tilted up 32 deg whose top face runs from (0,0,0) to (480,0,300) (stairs foot to deck edge)
    rp = dm()
    angle = math.degrees(math.atan2(300.0, 480.0))
    slope_len = math.hypot(480.0, 300.0) + 40.0
    nx, nz = -math.sin(math.radians(angle)), math.cos(math.radians(angle))
    add(rp, part_box(slope_len, 400, 20, 0), (240.0 - nx * 10.0, 0.0, 150.0 - nz * 10.0), (angle, 0, 0))
    mesh["stairs_ramp"] = save_mesh(rp, env + "SM_Stairs_300_Ramp", [m["energy_amber"]], 16)

    # Round platform r=1200, top at z=0, with an energy rim
    d = dm()
    add(d, part_cyl(1200, 60, 48, 0, 4), (0, 0, -30))
    add(d, part_torus(1195, 6, 64, 6, 1), (0, 0, 0))
    mesh["platform"] = save_mesh(d, env + "SM_Platform_Round", [m["floor"], m["energy_cyan"]], 256)

    # Crate 120
    c = dm()
    add(c, part_box(120, 120, 120, 0, 6), (0, 0, 60))
    add(c, part_box(124, 90, 6, 1), (0, 0, 92))
    mesh["crate"] = save_mesh(c, env + "SM_Crate_120", [m["dark_metal"], m["energy_cyan"]], 32, "box")

    # Cover barrier 300x80x120 with warning stripe
    bar = dm()
    add(bar, part_box(80, 300, 110, 0, 6), (0, 0, 55))
    add(bar, part_box(84, 300, 14, 1), (0, 0, 95))
    mesh["barrier"] = save_mesh(bar, env + "SM_Barrier_300", [m["graphite"], m["warning"]], 32, "box")

    # Light strip (no collision)
    ls = dm()
    add(ls, part_box(6, 400, 6, 0))
    mesh["strip"] = save_mesh(ls, env + "SM_LightStrip_400", [m["energy_cyan"]], 16, "none")

    # Door frame: opening 600 wide x 500 high
    df = dm()
    for y in (-340, 340):
        add(df, part_box(90, 80, 560, 0, 5), (0, y, 280))
    add(df, part_box(90, 760, 80, 0, 5), (0, 0, 580))
    add(df, part_box(4, 600, 6, 1), (46, 0, 535))
    for y in (-298, 298):
        add(df, part_box(4, 6, 480, 1), (46, y, 260))
    mesh["doorframe"] = save_mesh(df, env + "SM_DoorFrame_600", [m["steel"], m["energy_cyan"]], 64)

    # Lamp post 450 tall with an emissive head
    lp = dm()
    add(lp, part_cyl(10, 450, 12, 0, 0, BASE))
    add(lp, part_box(140, 30, 14, 0, 2), (45, 0, 450))
    add(lp, part_box(110, 20, 3, 1), (55, 0, 442))
    mesh["lamp"] = save_mesh(lp, env + "SM_LampPost", [m["steel"], m["energy_cyan"]], 32, "box")

    # Hub reactor centerpiece (dormant core powered by the network)
    rx = dm()
    add(rx, part_cyl(320, 100, 32, 0, 6), (0, 0, 50))
    add(rx, part_cyl(140, 1000, 32, 1, 0, BASE), (0, 0, 100))
    for z, r in ((300, 240), (600, 220), (900, 200)):
        add(rx, part_torus(r, 18, 48, 8, 0), (0, 0, z))
    add(rx, part_cyl(200, 60, 32, 0, 6), (0, 0, 1120))
    for a in range(0, 360, 60):
        x, y = math.cos(math.radians(a)) * 260, math.sin(math.radians(a)) * 260
        add(rx, part_box(40, 40, 1050, 0, 3), (x, y, 600))
    mesh["reactor"] = save_mesh(rx, env + "SM_Reactor", [m["steel"], m["energy_cyan"]], 128)

    # Holo sign panel
    hs = dm()
    add(hs, part_box(4, 300, 160, 0))
    mesh["holo"] = save_mesh(hs, env + "SM_HoloSign", [m["holo"]], 16, "none")

    # Invisible blocker (hidden in game by the level builder)
    bl = dm()
    add(bl, part_box(100, 100, 100), (0, 0, 50))
    mesh["blocker"] = save_mesh(bl, env + "SM_Blocker_100", [m["energy_amber"]], 16, "box")

    # --- Skyline (no collision, tiny lightmaps)
    sk = ROOT + "/Environment/Skyline/"
    ta = dm()
    add(ta, part_box(1600, 1600, 6000, 0, 20), (0, 0, 3000))
    add(ta, part_box(1200, 1200, 3000, 0, 20), (0, 0, 7500))
    add(ta, part_box(700, 700, 2500, 0, 20), (0, 0, 10250))
    add(ta, part_cone(220, 10, 3500, 12, 1), (0, 0, 11500))
    for z in (6000, 9000, 11500):
        add(ta, part_box(1700 if z == 6000 else (1300 if z == 9000 else 800), 30, 30, 1), (0, 0, z))
    mesh["tower_a"] = save_mesh(ta, sk + "SM_Tower_A", [m["windows"], m["energy_cyan"]], 16, "none")

    tb = dm()
    add(tb, part_cyl(900, 9000, 24, 0, 0, BASE))
    for z in range(1500, 9000, 1500):
        add(tb, part_cyl(1150, 60, 32, 1, 0), (0, 0, z))
    add(tb, part_cone(900, 200, 1600, 24, 0), (0, 0, 9000))
    mesh["tower_b"] = save_mesh(tb, sk + "SM_Tower_B", [m["windows"], m["steel"]], 16, "none")

    tc = dm()  # the Nexus Spire: far landmark behind the gateway
    add(tc, part_cyl(1400, 1500, 32, 0, 0, BASE))
    add(tc, part_cone(900, 40, 26000, 24, 0), (0, 0, 1500))
    for z, r in ((5000, 1600), (9000, 1200), (13000, 900)):
        add(tc, part_torus(r, 60, 64, 8, 1), (0, 0, z))
    add(tc, part_cyl(60, 6000, 12, 1, 0, BASE), (0, 0, 22000))
    mesh["spire"] = save_mesh(tc, sk + "SM_Nexus_Spire", [m["windows"], m["energy_cyan"]], 16, "none")

    td = dm()
    add(td, part_box(3000, 2000, 3500, 0, 20), (0, 0, 1750))
    add(td, part_box(2200, 1400, 1500, 0, 20), (0, 0, 4250))
    add(td, part_box(3100, 2100, 40, 1), (0, 0, 3500))
    mesh["tower_d"] = save_mesh(td, sk + "SM_Tower_D", [m["windows"], m["energy_cyan"]], 16, "none")

    sky = dm()
    GP.append_sphere_lat_long(sky, popt(0, True), T(), 400000.0, 32, 64, CENTER)
    mesh["skydome"] = save_mesh(sky, sk + "SM_SkyDome", [m["sky"]], 16, "none")

    pl = dm()
    add(pl, part_sphere(40000, 48, 64, 0))
    mesh["planet"] = save_mesh(pl, sk + "SM_Planet", [m["planet"]], 16, "none")
    return mesh


def build_gameplay_meshes(m):
    log("gameplay meshes")
    gp = ROOT + "/Interactables/"
    mesh = {}

    # Power node
    nb = dm()
    add(nb, part_cyl(72, 95, 8, 0, 4, BASE))
    add(nb, part_cyl(80, 12, 8, 1, 0, BASE), (0, 0, 0))
    add(nb, part_box(50, 110, 90, 0, 4), (52, 0, 45))
    add(nb, part_box(4, 96, 4, 1), (78, 0, 86))
    for a in range(0, 360, 90):
        x, y = math.cos(math.radians(a + 45)) * 60, math.sin(math.radians(a + 45)) * 60
        add(nb, part_box(14, 14, 230, 0, 2), (x, y, 210))
    add(nb, part_cyl(70, 14, 8, 0, 2), (0, 0, 330))
    mesh["node_base"] = save_mesh(nb, gp + "SM_Node_Base", [m["dark_metal"], m["energy_cyan"]], 0)

    nc = dm()
    add(nc, part_cyl(26, 150, 24, 0, 0, BASE))
    mesh["node_core"] = save_mesh(nc, gp + "SM_Node_Core", [m["energy_cyan"]], 0, "box")

    nr = dm()
    add(nr, part_torus(50, 5, 32, 8, 0))
    for a in range(0, 360, 90):
        add(nr, part_box(12, 12, 12, 0, 1), (math.cos(math.radians(a)) * 50, math.sin(math.radians(a)) * 50, 0))
    mesh["node_ring"] = save_mesh(nr, gp + "SM_Node_Ring", [m["char_steel"]], 0, "none")

    ns = dm()
    add(ns, part_box(3, 56, 38, 0))
    mesh["node_screen"] = save_mesh(ns, gp + "SM_Node_Screen", [m["energy_cyan"]], 0, "none")

    # Terminal
    tb = dm()
    add(tb, part_box(70, 70, 6, 0, 1), (0, 0, 3))
    add(tb, part_box(30, 44, 104, 0, 3), (-6, 0, 58))
    add(tb, part_box(20, 78, 56, 0, 3), (0, 0, 128), (-15, 0, 0))
    mesh["terminal"] = save_mesh(tb, gp + "SM_Terminal_Body", [m["dark_metal"]], 0)

    ts = dm()
    add(ts, part_box(3, 66, 44, 0))
    mesh["terminal_screen"] = save_mesh(ts, gp + "SM_Terminal_Screen", [m["energy_cyan"]], 0, "none")

    lf = dm()
    add(lf, part_box(70, 18, 8, 0, 1))
    mesh["fixture"] = save_mesh(lf, gp + "SM_Light_Fixture", [m["energy_cyan"]], 0, "none")

    # Gateway (ring in the YZ plane, centered at origin; local +X faces the player)
    gw = ROOT + "/Environment/Gateway/"
    gb = dm()
    for i, (r, h) in enumerate(((1150, 25), (1000, 25), (850, 25))):
        add(gb, part_cyl(r, h, 48, 0, 2, BASE), (0, 0, i * 25))
    for y in (-1000, 1000):
        add(gb, part_box(260, 220, 1900, 0, 10), (0, y, 950))
        add(gb, part_box(6, 30, 1600, 1), (131, y, 950))
        add(gb, part_cone(150, 20, 600, 4, 0), (0, y, 1900))
    mesh["gate_base"] = save_mesh(gb, gw + "SM_Gate_Base", [m["dark_metal"], m["energy_cyan"]], 0)

    fr = dm()
    add(fr, part_torus(600, 55, 64, 12, 0), rot=(90, 0, 0))
    add(fr, part_torus(690, 16, 64, 8, 0), rot=(90, 0, 0))
    for i in range(12):
        a = i * 30.0
        y, z = math.cos(math.radians(a)) * 600, math.sin(math.radians(a)) * 600
        add(fr, part_box(150, 190, 110, 0, 6), (0, y, z), (0, 0, a))
        add(fr, part_box(152, 40, 20, 1), (0, y * 1.08, z * 1.08), (0, 0, a))
    mesh["gate_frame"] = save_mesh(fr, gw + "SM_Gate_Frame", [m["char_steel"], m["energy_cyan"]], 0)

    ir = dm()
    add(ir, part_torus(540, 13, 64, 8, 0), rot=(90, 0, 0))
    mesh["gate_inner"] = save_mesh(ir, gw + "SM_Gate_InnerRing", [m["energy_cyan"]], 0, "none")

    pd = dm()
    add(pd, part_disc(535, 64, 0), rot=(90, 0, 0))
    mesh["gate_portal"] = save_mesh(pd, gw + "SM_Gate_Portal", [m["portal"]], 0, "none")

    bc = dm()
    add(bc, part_cyl(30, 9000, 12, 0, 0, BASE))
    mesh["gate_beacon"] = save_mesh(bc, gw + "SM_Gate_Beacon", [m["energy_cyan"]], 0, "none")

    # Drone parts (pivot at body center; +X forward)
    dr = ROOT + "/Characters/Enemies/Drone/"
    body = dm()
    add(body, part_sphere(36, 12, 20, 0), scale=(1.25, 1.0, 0.7))
    add(body, part_box(70, 36, 14, 1, 3), (-6, 0, 22))
    for y in (-46, 46):
        add(body, part_box(16, 46, 8, 1, 2), (0, y, 6))
    add(body, part_wedge(40, 22, 6, 0), (-18, 0, 26))
    add(body, part_cyl(4, 30, 8, 1, 0), (-10, 0, -30))
    add(body, part_box(18, 30, 26, 0, 3), (30, 0, -4))
    mesh["drone_body"] = save_mesh(body, dr + "SM_Drone_Body", [m["dark_metal"], m["char_steel"]], 0, "none")

    eye = dm()
    add(eye, part_sphere(9, 10, 16, 0))
    mesh["drone_eye"] = save_mesh(eye, dr + "SM_Drone_Eye", [m["energy_red"]], 0, "none")

    rot = dm()
    add(rot, part_torus(30, 3.5, 32, 6, 0))
    add(rot, part_cyl(5, 6, 8, 0, 0))
    add(rot, part_box(56, 5, 1.5, 0))
    add(rot, part_box(5, 56, 1.5, 0))
    mesh["drone_rotor"] = save_mesh(rot, dr + "SM_Drone_Rotor", [m["char_steel"]], 0, "none")

    beam = dm()
    add(beam, part_cyl(50, 100, 8, 0, 0, BASE))
    mesh["beam"] = save_mesh(beam, dr + "SM_Laser_Beam", [m["energy_red"]], 0, "none")

    # Armor unit shapes (100 cm unit bounds, centered)
    ar = ROOT + "/Characters/Armor/"
    plate = dm()
    add(plate, part_box(100, 100, 100, 0, 14))
    mesh["armor_plate"] = save_mesh(plate, ar + "SM_Armor_Plate", [m["hero_armor"]], 0, "none")
    shell = dm()
    add(shell, part_sphere(50, 12, 20, 0))
    mesh["armor_shell"] = save_mesh(shell, ar + "SM_Armor_Shell", [m["hero_armor"]], 0, "none")
    tube = dm()
    add(tube, part_cyl(50, 100, 12, 0, 6), rot=(90, 0, 0))
    mesh["armor_tube"] = save_mesh(tube, ar + "SM_Armor_Tube", [m["hero_armor"]], 0, "none")
    fin = dm()
    add(fin, part_wedge(100, 100, 100, 0), (0, 0, -50))
    mesh["armor_fin"] = save_mesh(fin, ar + "SM_Armor_Fin", [m["hero_armor"]], 0, "none")
    return mesh


def build_audio():
    log("audio")
    src = os.path.join(PROJECT_DIR, "SourceArt", "Audio")
    dest = ROOT + "/Audio"
    ensure_dir(dest)
    tasks = []
    for fname in sorted(os.listdir(src)):
        if not fname.lower().endswith(".wav"):
            continue
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", os.path.join(src, fname))
        task.set_editor_property("destination_path", dest)
        task.set_editor_property("destination_name", os.path.splitext(fname)[0])
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", True)
        tasks.append(task)
    TOOLS.import_asset_tasks(tasks)

    sounds = {}
    for fname in sorted(os.listdir(src)):
        name = os.path.splitext(fname)[0]
        sw = unreal.load_asset(dest + "/" + name)
        if sw is None:
            unreal.log_warning("NEXUS_BUILD missing imported sound " + name)
            continue
        sw.set_editor_property("looping", "Loop" in name)
        EAL.save_loaded_asset(sw)
        sounds[name] = sw

    att_path = dest + "/SA_World"
    if EAL.does_asset_exist(att_path):
        att = unreal.load_asset(att_path)
    else:
        att = TOOLS.create_asset("SA_World", dest, unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
    settings = att.get_editor_property("attenuation")
    settings.set_editor_property("attenuation_shape_extents", V(400, 0, 0))
    settings.set_editor_property("falloff_distance", 3200.0)
    att.set_editor_property("attenuation", settings)
    EAL.save_loaded_asset(att)
    log("imported {} sounds".format(len(sounds)))
    return sounds, att


def blueprint_class(path):
    bp = unreal.load_asset(path)
    return bp.generated_class() if bp else None


def move_template_blueprint(old, new):
    if EAL.does_asset_exist(new):
        return unreal.load_asset(new)
    if not EAL.does_asset_exist(old):
        unreal.log_error("NEXUS_BUILD template blueprint missing: " + old)
        return None
    ensure_dir(new.rsplit("/", 1)[0])
    if not EAL.rename_asset(old, new):
        unreal.log_error("NEXUS_BUILD rename failed {} -> {}".format(old, new))
        return None
    return unreal.load_asset(new)


def build_blueprints():
    log("blueprints")
    hero = move_template_blueprint("/Game/Variant_Combat/Blueprints/BP_CombatCharacter", ROOT + "/Characters/Player/BP_NexusHero")
    robot = move_template_blueprint("/Game/Variant_Combat/Blueprints/AI/BP_CombatEnemy", ROOT + "/Characters/Enemies/BP_NexusCombatRobot")

    if hero:
        unreal.BlueprintEditorLibrary.compile_blueprint(hero)
        cdo = unreal.get_default_object(hero.generated_class())
        for k, v in (("max_hp", 10.0), ("default_camera_distance", 380.0), ("death_camera_distance", 520.0), ("respawn_time", 3.0)):
            cdo.set_editor_property(k, v)
        EAL.save_loaded_asset(hero)
    if robot:
        unreal.BlueprintEditorLibrary.compile_blueprint(robot)
        cdo = unreal.get_default_object(robot.generated_class())
        cdo.set_editor_property("ai_controller_class", unreal.NexusSecurityAIController.static_class())
        cdo.set_editor_property("max_hp", 4.0)
        EAL.save_loaded_asset(robot)
    return hero, robot


def piece(mesh, socket, loc, scale, mat, align="", length_scale=0.0, rot=(0, 0, 0)):
    p = unreal.NexusAttachedPiece()
    p.set_editor_property("mesh", mesh)
    p.set_editor_property("socket", socket)
    p.set_editor_property("align_to_bone", align if align else "None")
    p.set_editor_property("length_scale", length_scale)
    p.set_editor_property("offset", T(loc, rot, scale))
    p.set_editor_property("material", mat)
    return p


def hero_armor(mesh, m):
    """Armor layout in skeleton-independent frames (see FNexusAttachedPiece). cm, X fwd / Z up (or X along limb, Z front)."""
    A, D, E = m["hero_armor"], m["hero_armor_dark"], m["energy_cyan"]
    plate, shell, tube, fin = mesh["armor_plate"], mesh["armor_shell"], mesh["armor_tube"], mesh["armor_fin"]
    out = [
        # Helmet, visor and crest
        piece(shell, "head", (2.5, 0, 10), (0.27, 0.235, 0.30), D),
        piece(plate, "head", (13.2, 0, 11), (0.05, 0.19, 0.03), E),
        piece(fin, "head", (-3, 0, 24.5), (0.22, 0.025, 0.08), A),

        # Chest, core and back
        piece(shell, "spine_04", (4, 0, 9), (0.19, 0.36, 0.25), A),
        piece(shell, "spine_04", (12.5, 0, 10), (0.03, 0.07, 0.07), E),
        piece(plate, "spine_04", (-11, 0, 0), (0.07, 0.32, 0.30), D),
        piece(plate, "spine_04", (-16, 0, -3), (0.08, 0.15, 0.20), D),
        piece(plate, "spine_04", (-20.5, 0, -3), (0.01, 0.02, 0.16), E),
        piece(plate, "spine_02", (9, 0, 2), (0.05, 0.20, 0.10), D),
        # Shoulders
        piece(shell, "upperarm_l", (-9, 0, 0), (0.21, 0.18, 0.17), A, "lowerarm_l"),
        piece(shell, "upperarm_r", (-9, 0, 0), (0.21, 0.18, 0.17), A, "lowerarm_r"),
        piece(plate, "upperarm_l", (2, 0, 0), (1.0, 0.085, 0.085), D, "lowerarm_l", 0.5),
        piece(plate, "upperarm_r", (2, 0, 0), (1.0, 0.085, 0.085), D, "lowerarm_r", 0.5),
        # Energy gauntlets
        piece(tube, "lowerarm_l", (2, 0, 0), (1.0, 0.105, 0.105), A, "hand_l", 0.75),
        piece(tube, "lowerarm_r", (2, 0, 0), (1.0, 0.105, 0.105), A, "hand_r", 0.75),
        piece(plate, "lowerarm_l", (2, 0, 5.4), (1.0, 0.012, 0.012), E, "hand_l", 0.6),
        piece(plate, "lowerarm_r", (2, 0, 5.4), (1.0, 0.012, 0.012), E, "hand_r", 0.6),
        # Legs
        piece(plate, "thigh_l", (0, 0, 7.5), (1.0, 0.13, 0.05), D, "calf_l", 0.55),
        piece(plate, "thigh_r", (0, 0, 7.5), (1.0, 0.13, 0.05), D, "calf_r", 0.55),
        piece(plate, "calf_l", (2, 0, 6), (1.0, 0.11, 0.05), A, "foot_l", 0.7),
        piece(plate, "calf_r", (2, 0, 6), (1.0, 0.11, 0.05), A, "foot_r", 0.7),
        piece(shell, "calf_l", (-19, 0, 6.5), (0.10, 0.10, 0.08), A, "foot_l"),
        piece(shell, "calf_r", (-19, 0, 6.5), (0.10, 0.10, 0.08), A, "foot_r"),
        piece(plate, "calf_l", (6, 0, 6.6), (1.0, 0.01, 0.01), E, "foot_l", 0.4),
        piece(plate, "calf_r", (6, 0, 6.6), (1.0, 0.01, 0.01), E, "foot_r", 0.4),
        # Hips
        piece(plate, "pelvis", (0, -17, -6), (0.15, 0.04, 0.15), D),
        piece(plate, "pelvis", (0, 17, -6), (0.15, 0.04, 0.15), D),
    ]
    return out


def robot_armor(mesh, m):
    W, F, R = m["robot_shell"], m["robot_frame"], m["energy_red"]
    plate, shell, tube = mesh["armor_plate"], mesh["armor_shell"], mesh["armor_tube"]
    return [
        piece(plate, "head", (3, 0, 10), (0.24, 0.21, 0.25), W),
        piece(plate, "head", (14.5, 0, 11), (0.03, 0.12, 0.03), R),
        piece(shell, "spine_04", (4, 0, 0), (0.26, 0.44, 0.34), W),
        piece(shell, "spine_04", (14.5, 0, 0), (0.035, 0.09, 0.09), R),
        piece(plate, "spine_04", (-12, 0, 0), (0.10, 0.36, 0.34), F),
        piece(plate, "spine_02", (8, 0, 0), (0.10, 0.28, 0.16), F),
        piece(shell, "upperarm_l", (-8, 0, 0), (0.26, 0.22, 0.22), W, "lowerarm_l"),
        piece(shell, "upperarm_r", (-8, 0, 0), (0.26, 0.22, 0.22), W, "lowerarm_r"),
        piece(tube, "lowerarm_l", (2, 0, 0), (1.0, 0.13, 0.13), W, "hand_l", 0.8),
        piece(tube, "lowerarm_r", (2, 0, 0), (1.0, 0.13, 0.13), W, "hand_r", 0.8),
        piece(plate, "thigh_l", (0, 0, 7), (1.0, 0.15, 0.08), W, "calf_l", 0.6),
        piece(plate, "thigh_r", (0, 0, 7), (1.0, 0.15, 0.08), W, "calf_r", 0.6),
        piece(plate, "calf_l", (2, 0, 6), (1.0, 0.13, 0.07), W, "foot_l", 0.75),
        piece(plate, "calf_r", (2, 0, 6), (1.0, 0.13, 0.07), W, "foot_r", 0.75),
    ]


def build_data_asset(m, env, gp, sounds, att):
    log("data asset")
    path = ROOT + "/Data/DA_NexusGame"
    ensure_dir(ROOT + "/Data")
    if EAL.does_asset_exist(path):
        da = unreal.load_asset(path)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.NexusGameData.static_class())
        da = TOOLS.create_asset("DA_NexusGame", ROOT + "/Data", unreal.NexusGameData, factory)

    manny = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
    anims = "/Game/Characters/Mannequins/Anims/"
    set_ = da.set_editor_property
    set_("energy_material", m["energy"])
    set_("dark_metal_material", m["dark_metal"])
    set_("steel_material", m["char_steel"])
    set_("portal_material", m["portal"])
    set_("hero_mesh", manny)
    set_("dodge_animation", unreal.load_asset(anims + "Unarmed/Jump/MM_Dash"))
    set_("hit_react_animations", [unreal.load_asset(anims + "Rifle/HitReact/" + n) for n in ("MM_HitReact_Front_Lgt_01", "MM_HitReact_Front_Lgt_02", "MM_HitReact_Front_Med_01", "MM_HitReact_Front_Med_02")])
    set_("hero_body_materials", [m["hero_suit"], m["hero_suit"]])
    set_("hero_armor", hero_armor(gp, m))
    set_("robot_mesh", manny)
    set_("robot_body_materials", [m["robot_frame"], m["robot_frame"]])
    set_("robot_armor", robot_armor(gp, m))
    set_("drone_body_mesh", gp["drone_body"])
    set_("drone_rotor_mesh", gp["drone_rotor"])
    set_("drone_eye_mesh", gp["drone_eye"])
    set_("beam_mesh", gp["beam"])
    set_("life_bar_widget_class", blueprint_class("/Game/Variant_Combat/UI/UI_LifeBar"))
    set_("impact_effect", unreal.load_asset("/Game/Variant_Combat/VFX/NS_Damage"))
    set_("node_base_mesh", gp["node_base"])
    set_("node_core_mesh", gp["node_core"])
    set_("node_ring_mesh", gp["node_ring"])
    set_("node_screen_mesh", gp["node_screen"])
    set_("gateway_base_mesh", gp["gate_base"])
    set_("gateway_frame_mesh", gp["gate_frame"])
    set_("gateway_inner_ring_mesh", gp["gate_inner"])
    set_("gateway_portal_mesh", gp["gate_portal"])
    set_("gateway_beacon_mesh", gp["gate_beacon"])
    set_("terminal_mesh", gp["terminal"])
    set_("terminal_screen_mesh", gp["terminal_screen"])
    set_("light_fixture_mesh", gp["fixture"])

    s = lambda n: sounds.get(n)  # noqa: E731
    set_("world_attenuation", att)
    for field, name in (
        ("ambient_loop", "SW_Amb_District_Loop"), ("menu_music", "SW_Music_Menu_Loop"), ("ui_click", "SW_UI_Click"),
        ("ui_hover", "SW_UI_Hover"), ("node_activate", "SW_Node_Activate"), ("node_hum", "SW_Node_Hum_Loop"),
        ("terminal_beep", "SW_Terminal_Beep"), ("checkpoint", "SW_Checkpoint"), ("gateway_unlock", "SW_Gateway_Unlock"),
        ("portal_loop", "SW_Portal_Loop"), ("ending_sting", "SW_Ending_Sting"), ("drone_alert", "SW_Drone_Alert"),
        ("drone_hover", "SW_Drone_Hover_Loop"), ("laser_charge", "SW_Laser_Charge"), ("laser_fire", "SW_Laser_Fire"),
        ("robot_alert", "SW_Robot_Alert"), ("enemy_hit", "SW_Enemy_Hit"), ("enemy_destroyed", "SW_Enemy_Destroyed"),
        ("player_hit", "SW_Player_Hit"), ("dodge", "SW_Dodge"), ("punch_swing", "SW_Punch_Swing"),
    ):
        set_(field, s(name))
    EAL.save_loaded_asset(da)
    return da


def main():
    ensure_dir(ROOT)
    mats = build_materials()
    env = build_environment_meshes(mats)
    gp = build_gameplay_meshes(mats)
    sounds, att = build_audio()
    build_blueprints()
    build_data_asset(mats, env, gp, sounds, att)
    log("DONE")


main()
