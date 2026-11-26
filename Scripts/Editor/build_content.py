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
    # Static (baked) meshes use it: without the saved usage flag the game falls back to the default material
    mat.set_editor_property("used_with_static_lighting", True)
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
    mat.set_editor_property("used_with_static_lighting", True)   # also on baked props (crates, supply boxes)
    base = vparam(mat, "BaseColor", color(0.05, 0.06, 0.08), -900, 0)
    metal = sparam(mat, "Metallic", 0.7, -900, 150)
    rough = sparam(mat, "Roughness", 0.4, -900, 250)
    rim_c = vparam(mat, "RimColor", color(0.06, 0.32, 1.0), -900, 400)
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
    mat.set_editor_property("used_with_static_lighting", True)   # light strips on baked kit meshes
    c = vparam(mat, "Color", color(0.05, 0.258, 0.776), -900, 0)   # canonical energy azure #3F8BE4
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
    c = vparam(mat, "Color", color(0.06, 0.32, 1.0), -900, 300)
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


def build_glass_material():
    """MAT-GLASS shell for the power-station tube: additive fresnel edge glow plus a fixed vertical highlight.
    Color/Intensity are driven at runtime (NexusVisuals::SetEnergy), so the glass follows the station state."""
    mat = new_material(ROOT + "/Materials/M_Nexus_Glass")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    c = vparam(mat, "Color", color(0.05, 0.258, 0.776), -900, 0)
    i = sparam(mat, "Intensity", 0.6, -900, 150)
    n = expr(mat, unreal.MaterialExpressionVertexNormalWS, -900, 300)
    v = expr(mat, unreal.MaterialExpressionCameraVectorWS, -900, 450)
    lp = expr(mat, unreal.MaterialExpressionLocalPosition, -900, 600)
    code = r"""
float ndv = saturate(abs(dot(normalize(N), normalize(V))));
float fres = pow(1.0 - ndv, 3.0);
float a = atan2(LP.y, LP.x);
float streak = pow(saturate(cos(a - 0.6)), 60.0);
float bands = 0.75 + 0.25 * sin(LP.z * 0.2);
return Color * Intensity * (0.05 + fres * 1.2 + streak * 0.5 * bands) + float3(0.55, 0.75, 1.0) * streak * 0.06;
"""
    out = custom(mat, code, ["N", "V", "LP", "Color", "Intensity"], F3, -450, 200, "GlassShell")
    for src, name in ((n, "N"), (v, "V"), (lp, "LP"), (c, "Color"), (i, "Intensity")):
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
    c = vparam(mat, "Color", color(0.08, 0.38, 1.0), -900, 300)
    i = sparam(mat, "Intensity", 2.0, -900, 450)
    size = vparam(mat, "Size", color(300.0, 160.0, 0.0), -900, 600)
    cells = vparam(mat, "Cells", color(18.0, 9.0, 0.0), -900, 750)
    code = r"""
float2 uv = float2(LP.y / max(Size.x, 1.0) + 0.5, LP.z / max(Size.y, 1.0) + 0.5);
float border = (uv.x < 0.015 || uv.x > 0.985 || uv.y < 0.03 || uv.y > 0.97) ? 1.0 : 0.0;
float scan = 0.65 + 0.35 * sin(uv.y * 160.0 - T * 6.0);
float2 grid = uv * Cells.xy;
float2 cell = floor(grid);
float h = frac(sin(dot(cell + floor(T * 0.7), float2(12.9898, 78.233))) * 43758.5453);
float2 f = frac(grid);
float glyph = step(0.55, h) * step(0.12, uv.y) * step(uv.y, 0.72) * step(0.06, uv.x) * step(uv.x, 0.94);
glyph *= step(0.15, f.x) * step(f.x, 0.85) * step(0.3, f.y) * step(f.y, 0.7);
float title = step(0.8, uv.y) * step(uv.y, 0.9) * step(0.06, uv.x) * step(uv.x, 0.55);
float v = border * 1.6 + glyph * 0.7 + title * 1.3 + 0.06;
return Color * v * scan * Intensity;
"""
    out = custom(mat, code, ["LP", "T", "Color", "Intensity", "Size", "Cells"], F3, -450, 150, "Hologram")
    for src, name in ((lp, "LP"), (t, "T"), (c, "Color"), (i, "Intensity"), (size, "Size"), (cells, "Cells")):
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


def _axis_signs():
    f = unreal.MathLibrary.get_forward_vector(R(30, 0, 0))   # where local +X goes after a positive pitch
    r = unreal.MathLibrary.get_right_vector(R(0, 0, 30))     # where local +Y goes after a positive roll
    return (1.0 if f.z > 0 else -1.0), (1.0 if r.z > 0 else -1.0)


PITCH_SIGN, ROLL_SIGN = _axis_signs()


def pitch_to(dx, dz):
    """Pitch (deg) that turns a part's local +X axis toward direction (dx, dz) in the XZ plane"""
    return PITCH_SIGN * math.degrees(math.atan2(dz, dx))


def roll_to(dy, dz):
    """Roll (deg) that turns a part's local +Y axis toward direction (dy, dz) in the YZ plane"""
    return ROLL_SIGN * math.degrees(math.atan2(dz, dy))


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
    log("materials (pitch sign {:+.0f}, roll sign {:+.0f})".format(PITCH_SIGN, ROLL_SIGN))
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
    # Style guide (docs/art/STYLE_GUIDE.md): white panels in graphite frames, azure energy, yellow warnings
    m["graphite"] = material_instance(mi + "MI_Env_Graphite", S, {"BaseColor": color(0.016, 0.020, 0.033)}, {"Metallic": 0.75, "Roughness": 0.4, "PanelSize": 200})
    m["panel"] = material_instance(mi + "MI_Env_Panel", S, {"BaseColor": color(0.61, 0.644, 0.738)}, {"Metallic": 0.1, "Roughness": 0.45, "PanelSize": 200, "LineDarken": 0.25, "Variation": 0.1})
    m["steel"] = material_instance(mi + "MI_Env_Steel", S, {"BaseColor": color(0.319, 0.314, 0.402)}, {"Metallic": 0.95, "Roughness": 0.3, "PanelSize": 100, "LineDarken": 0.45})
    m["stone"] = material_instance(mi + "MI_Env_Stone", S, {"BaseColor": color(0.07, 0.075, 0.105)}, {"Metallic": 0.4, "Roughness": 0.55, "PanelSize": 60, "LineDarken": 0.55, "Variation": 0.45})
    m["glass_env"] = material_instance(mi + "MI_Env_Glass", S, {"BaseColor": color(0.022, 0.032, 0.063), "EmissiveColor": color(0.03, 0.12, 0.4)},
                                       {"Metallic": 0.9, "Roughness": 0.08, "PanelSize": 1000, "LineDarken": 0.0, "Variation": 0.0, "EmissiveStrength": 0.12})
    m["concrete"] = material_instance(mi + "MI_Env_Concrete", S, {"BaseColor": color(0.10, 0.105, 0.115)}, {"Metallic": 0.0, "Roughness": 0.82, "PanelSize": 400, "LineDarken": 0.35})
    m["floor"] = material_instance(mi + "MI_Env_Floor", S, {"BaseColor": color(0.022, 0.026, 0.034)}, {"Metallic": 0.55, "Roughness": 0.2, "PanelSize": 200, "LineDarken": 0.7, "Variation": 0.1})
    m["warning"] = material_instance(mi + "MI_Env_Warning", S, {"BaseColor": color(0.651, 0.451, 0.087)}, {"Metallic": 0.1, "Roughness": 0.5, "PanelSize": 1000, "LineDarken": 0.0, "Variation": 0.05})
    C = m["character"]
    m["hero_suit"] = material_instance(mi + "MI_Char_HeroSuit", C, {"BaseColor": color(0.008, 0.012, 0.03), "RimColor": color(0.06, 0.32, 1.0)}, {"Metallic": 0.3, "Roughness": 0.6, "RimStrength": 0.05})
    m["hero_armor"] = material_instance(mi + "MI_Char_HeroArmor", C, {"BaseColor": color(0.50, 0.55, 0.64), "RimColor": color(0.12, 0.40, 1.0)}, {"Metallic": 1.0, "Roughness": 0.34, "RimStrength": 0.04})
    m["hero_armor_dark"] = material_instance(mi + "MI_Char_HeroArmorDark", C, {"BaseColor": color(0.02, 0.04, 0.10)}, {"Metallic": 0.85, "Roughness": 0.32, "RimStrength": 0.05})
    m["robot_shell"] = material_instance(mi + "MI_Char_RobotShell", C, {"BaseColor": color(0.651, 0.604, 0.730), "RimColor": color(1.0, 0.2, 0.1)}, {"Metallic": 0.35, "Roughness": 0.38, "RimStrength": 0.03})
    m["robot_frame"] = material_instance(mi + "MI_Char_RobotFrame", C, {"BaseColor": color(0.03, 0.03, 0.035)}, {"Metallic": 0.8, "Roughness": 0.5, "RimStrength": 0.05})
    m["dark_metal"] = material_instance(mi + "MI_Char_DarkMetal", C, {"BaseColor": color(0.035, 0.04, 0.05)}, {"Metallic": 0.85, "Roughness": 0.36, "RimStrength": 0.1})
    m["char_steel"] = material_instance(mi + "MI_Char_Steel", C, {"BaseColor": color(0.42, 0.45, 0.5)}, {"Metallic": 1.0, "Roughness": 0.28, "RimStrength": 0.05})
    # Prop versions of the panel/frame palette (no world-aligned panel lines on small movable props)
    m["char_panel"] = material_instance(mi + "MI_Char_Panel", C, {"BaseColor": color(0.61, 0.644, 0.738)}, {"Metallic": 0.1, "Roughness": 0.42, "RimStrength": 0.03})
    m["char_frame"] = material_instance(mi + "MI_Char_Frame", C, {"BaseColor": color(0.016, 0.020, 0.033)}, {"Metallic": 0.75, "Roughness": 0.4, "RimStrength": 0.04})
    m["red_paint"] = material_instance(mi + "MI_Char_RedPaint", C, {"BaseColor": color(0.44, 0.034, 0.033)}, {"Metallic": 0.2, "Roughness": 0.45, "RimStrength": 0.0})
    E = m["energy"]
    AZURE = color(0.05, 0.258, 0.776)
    m["energy_azure"] = material_instance(mi + "MI_Energy_Azure", E, {"Color": AZURE}, {"Intensity": 8.0})
    material_instance(mi + "MI_Energy_Cyan", E, {"Color": AZURE}, {"Intensity": 8.0})   # legacy asset kept in sync
    m["energy_cyan"] = m["energy_azure"]   # legacy key: every energy slot uses the canonical azure
    m["energy_white"] = material_instance(mi + "MI_Energy_White", E, {"Color": color(0.565, 0.768, 0.855)}, {"Intensity": 3.0})
    m["glass"] = build_glass_material()
    m["energy_red"] = material_instance(mi + "MI_Energy_Red", E, {"Color": color(1.0, 0.05, 0.02)}, {"Intensity": 10.0})
    m["energy_amber"] = material_instance(mi + "MI_Energy_Amber", E, {"Color": color(1.0, 0.45, 0.04)}, {"Intensity": 6.0})
    m["energy_magenta"] = material_instance(mi + "MI_Energy_Magenta", E, {"Color": color(0.9, 0.1, 0.6)}, {"Intensity": 4.0})
    m["holo_src"] = build_holo_material()
    m["holo"] = material_instance(mi + "MI_Holo_Cyan", m["holo_src"], {"Color": color(0.08, 0.38, 1.0)}, {"Intensity": 2.0})
    m["holo_terminal"] = material_instance(mi + "MI_Holo_Terminal", m["holo_src"], {"Color": color(0.06, 0.30, 0.95), "Size": color(52.0, 88.0, 0.0), "Cells": color(9.0, 16.0, 0.0)}, {"Intensity": 2.5})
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

    # Wall module v2 (spec ENV-01a): 400 W (Y) x 40 D (X) x 500 H, base at z=0, identical on both faces.
    # White inset panels (MAT-ENV-PANEL) inside a graphite frame (MAT-ENV-FRAME), azure strip in the mid rail.
    # Slots: 0 graphite frame, 1 energy, 2 white panel (3 dark glass in the window variant)
    def wall_frame(w):
        add(w, part_box(30, 400, 500, 0, 1), (0, 0, 250))                     # core
        for y in (-185, 185):
            add(w, part_box(40, 30, 500, 0, 2), (0, y, 250))                  # stiles (adjacent modules form a 60 cm frame)
        for z in (15, 300, 485):
            add(w, part_box(40, 400, 30, 0, 2), (0, 0, z))                    # kick rail, mid rail, top rail
        for sx in (-1, 1):
            add(w, part_box(4, 332, 254, 2, 2), (sx * 16, 0, 157.5))          # lower white panel (recessed 2 cm)
            add(w, part_box(2, 340, 4, 1), (sx * 20.5, 0, 300))               # azure strip on the mid rail

    w = dm()
    wall_frame(w)
    for sx in (-1, 1):
        add(w, part_box(4, 332, 154, 2, 2), (sx * 16, 0, 392.5))              # upper white panel
    mesh["wall"] = save_mesh(w, env + "SM_Wall_400", [m["graphite"], m["energy_cyan"], m["panel"]], 128)

    # Window variant (spec ENV-01b): the upper panel becomes a 300 x 130 dark glass window with an azure sill light
    ww = dm()
    wall_frame(ww)
    for sx in (-1, 1):
        add(ww, part_box(4, 332, 12, 2, 1), (sx * 16, 0, 464))                # panel strips around the window
        add(ww, part_box(4, 332, 12, 2, 1), (sx * 16, 0, 322))
        for sy in (-1, 1):
            add(ww, part_box(4, 16, 130, 2, 1), (sx * 16, sy * 158, 393))
        add(ww, part_box(3, 300, 130, 3), (sx * 14.5, 0, 393))                # recessed glass
        add(ww, part_box(1.5, 296, 2, 1), (sx * 16.5, 0, 329.5))              # sill light
    mesh["wall_window"] = save_mesh(ww, env + "SM_Wall_Window_400", [m["graphite"], m["energy_cyan"], m["panel"], m["glass_env"]], 128)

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

    # Railing v2 (spec ENV-04): 400 along Y, 110 high. Posts every 100, rounded top rail, dark glass mid panel,
    # azure strip under the rail. Slots: 0 steel, 1 energy, 2 dark glass
    r = dm()
    for y in (-195, -100, 0, 100, 195):
        add(r, part_box(6, 6, 104, 0, 1), (0, y, 52))
    add(r, part_cyl(4.5, 400, 12, 0, 0), (0, 0, 108), (0, 0, 90))
    add(r, part_box(6, 400, 5, 0, 1), (0, 0, 22))
    add(r, part_box(2, 388, 66, 2), (0, 0, 60))
    add(r, part_box(3, 390, 2, 1), (0, 0, 101))
    mesh["railing"] = save_mesh(r, env + "SM_Railing_400", [m["steel"], m["energy_cyan"], m["glass_env"]], 32)

    # Stairs v2 (spec ENV-04): 12 steps x 25 rise x 40 run, 400 wide, ascending toward +X, base at z=0.
    # Graphite risers, white treads with azure nosing strips, steel stringers and handrails. Visual only:
    # collision comes from SM_Stairs_300_Ramp (project rule: all stairs use ramp collision).
    # Slots: 0 graphite, 1 energy, 2 white panel, 3 steel
    s = dm()
    for i in range(12):
        top = (i + 1) * 25.0
        add(s, part_box(40, 400, top, 0, 1), (i * 40 + 20, 0, top * 0.5))
        add(s, part_box(37, 384, 1.0, 2), (i * 40 + 21.5, 0, top + 0.5))      # white tread inlay
        add(s, part_box(1.2, 384, 2.5, 1), (i * 40 + 0.6, 0, top - 2.0))      # azure nosing on the riser lip
    slope = pitch_to(480.0, 300.0)
    for sy in (-1, 1):
        add(s, part_box(566, 8, 34, 3, 1), (240, sy * 204, 128), (slope, 0, 0))          # stringers
        for x, top in ((20, 25), (260, 175), (460, 300)):
            add(s, part_box(5, 5, 95, 3, 1), (x, sy * 192, top + 47.5))                 # handrail posts
        add(s, part_box(520, 5, 5, 3, 1.5), (240, sy * 192, 257.5), (pitch_to(440.0, 275.0), 0, 0))   # handrail
    mesh["stairs"] = save_mesh(s, env + "SM_Stairs_300", [m["graphite"], m["energy_cyan"], m["panel"], m["steel"]], 64, "none")

    # Invisible ramp collision for the stairs (smooth 32 deg slope; reliable step-up for characters and NavMesh)
    # A 20 cm slab tilted up 32 deg whose top face runs from (0,0,0) to (480,0,300) (stairs foot to deck edge)
    rp = dm()
    angle = math.degrees(math.atan2(300.0, 480.0))
    slope_len = math.hypot(480.0, 300.0) + 40.0
    nx, nz = -math.sin(math.radians(angle)), math.cos(math.radians(angle))
    add(rp, part_box(slope_len, 400, 20, 0), (240.0 - nx * 10.0, 0.0, 150.0 - nz * 10.0), (pitch_to(480.0, 300.0), 0, 0))
    mesh["stairs_ramp"] = save_mesh(rp, env + "SM_Stairs_300_Ramp", [m["energy_amber"]], 16)

    # Round platform r=1200, top at z=0, with an energy rim
    d = dm()
    add(d, part_cyl(1200, 60, 48, 0, 4), (0, 0, -30))
    add(d, part_torus(1195, 6, 64, 6, 1), (0, 0, 0))
    mesh["platform"] = save_mesh(d, env + "SM_Platform_Round", [m["floor"], m["energy_cyan"]], 256)

    # Supply crates (spec PR-03): navy body, 8 chamfered steel corner caps, raised lid rim, azure band.
    # Slots: 0 navy, 1 steel, 2 energy
    def crate(dx, dy, dz):
        c = dm()
        add(c, part_box(dx, dy, dz, 0, 3), (0, 0, dz * 0.5))
        for sx in (-1, 1):
            for sy in (-1, 1):
                for z in (11, dz - 11):
                    add(c, part_box(22, 22, 22, 1, 3), (sx * (dx * 0.5 - 10), sy * (dy * 0.5 - 10), z))
        for sx in (-1, 1):                                                       # lid rim
            add(c, part_box(4, dy - 44, 3, 1, 0.5), (sx * (dx * 0.5 - 4), 0, dz + 1))
        for sy in (-1, 1):
            add(c, part_box(dx - 44, 4, 3, 1, 0.5), (0, sy * (dy * 0.5 - 4), dz + 1))
        for sx in (-1, 1):                                                       # azure band, front and back
            add(c, part_box(2, dy - 50, 5, 2), (sx * (dx * 0.5 + 0.5), 0, dz * 0.62))
        return c

    mesh["crate"] = save_mesh(crate(120, 120, 120), env + "SM_Crate_120", [m["hero_armor_dark"], m["char_steel"], m["energy_cyan"]], 32, "box")
    mesh["crate_long"] = save_mesh(crate(80, 120, 70), env + "SM_Crate_Long", [m["hero_armor_dark"], m["char_steel"], m["energy_cyan"]], 32, "box")

    # Supply box (spec PR-04): 90 W x 60 D x 55 H gunmetal case, end handles, raised yellow chevron on the front.
    # Slots: 0 graphite, 1 steel, 2 warning yellow
    sb = dm()
    add(sb, part_box(60, 90, 50, 0, 4), (0, 0, 25))
    add(sb, part_box(62, 92, 5, 1, 1), (0, 0, 41))                              # lid band
    for sy in (-1, 1):
        add(sb, part_box(26, 5, 5, 1, 1.5), (0, sy * 48, 36))                   # end handles
        for sx in (-1, 1):
            add(sb, part_box(4, 4, 8, 1), (sx * 11, sy * 46.5, 32))
    for sy, d in ((-1, 1), (1, -1)):                                            # "^" chevron, both long faces
        for sx in (-1, 1):
            add(sb, part_box(1.5, 24, 6, 2), (sx * 30.6, sy * 8.5, 24), (0, 0, roll_to(1.0, d * 0.75)))
    for sx in (-1, 1):
        add(sb, part_box(1.5, 40, 3, 2), (sx * 30.6, 0, 12))
    mesh["supply_box"] = save_mesh(sb, env + "SM_SupplyBox", [m["graphite"], m["char_steel"], m["warning"]], 32, "box")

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

    # Corridor rib frame (spec ENV-02, reduced: ribs over the v2 panel walls instead of full arch modules so the
    # station alcove opening stays clear). Spans y +/-400, 30 thick along the corridor, top beam under the ceiling.
    # Slots: 0 graphite, 1 energy
    cr = dm()
    for sy in (-1, 1):
        add(cr, part_box(30, 30, 440, 0, 2), (0, sy * 385, 220))                                   # leg
        add(cr, part_box(30, 113, 30, 0, 2), (0, sy * 345, 480), (0, 0, roll_to(-sy * 80.0, 80.0)))  # chamfer
        add(cr, part_box(4, 3, 380, 1), (0, sy * 368.5, 230))                                      # leg inner strip
        add(cr, part_box(4, 100, 3, 1), (0, sy * 333.3, 468.3), (0, 0, roll_to(-sy * 80.0, 80.0)))  # chamfer strip
    add(cr, part_box(30, 610, 30, 0, 2), (0, 0, 515))
    add(cr, part_box(4, 560, 3, 1), (0, 0, 498.5))
    mesh["corridor_rib"] = save_mesh(cr, env + "SM_Corridor_Rib", [m["graphite"], m["energy_cyan"]], 64)

    # Floor edge trim (spec ENV-05): 400 along Y, 30 wide, 2 high; yellow diagonal warning stripes. No collision.
    fe = dm()
    add(fe, part_box(30, 400, 1.5, 0), (0, 0, 0.75))
    for k in range(8):
        add(fe, part_box(18, 22, 0.8, 1), (0, -175 + k * 50, 1.8), (0, 45, 0))
    mesh["floor_edge"] = save_mesh(fe, env + "SM_Floor_Edge_400", [m["graphite"], m["warning"]], 32, "none")

    # Chevron barrier (spec ENV-05): 200 W x 40 D x 90 H, yellow chevrons as geometry on both faces
    cb = dm()
    add(cb, part_box(40, 200, 86, 0, 3), (0, 0, 47))
    add(cb, part_box(46, 206, 8, 0, 1), (0, 0, 4))
    for sx in (-1, 1):
        for y0 in (-85, -40, 5, 50):
            add(cb, part_box(1.5, 42, 12, 1), (sx * 20.6, y0 + 15, 60), (0, 0, roll_to(30.0, -30.0)))
            add(cb, part_box(1.5, 42, 12, 1), (sx * 20.6, y0 + 15, 30), (0, 0, roll_to(30.0, 30.0)))
    mesh["chevron_barrier"] = save_mesh(cb, env + "SM_Chevron_Barrier", [m["graphite"], m["warning"]], 32, "box")

    # Control panel (spec PR-10): 110 W x 60 D x 150 H desk console, sloped deck, two upright screens. +X = front.
    # Slots: 0 graphite, 1 white panel, 2 energy
    cp = dm()
    add(cp, part_box(50, 110, 80, 0, 2), (-5, 0, 40))
    for sy in (-1, 1):
        add(cp, part_box(46, 2, 66, 1, 0.5), (-5, sy * 56, 40))                   # white side trims
    deck = pitch_to(1.0, -0.36)
    add(cp, part_box(42, 106, 6, 1, 1), (12, 0, 86), (deck, 0, 0))                # sloped white deck
    add(cp, part_box(30, 84, 1.0, 0), (13, 0, 89.4), (deck, 0, 0))                # dark keyboard field
    tilt = pitch_to(math.cos(math.radians(8)), math.sin(math.radians(8)))
    for sy in (-1, 1):
        add(cp, part_box(6, 50, 36, 0, 1.5), (-22, sy * 27, 122), (tilt, 0, 0))   # screen housings
        add(cp, part_box(1.5, 44, 30, 2), (-18.6, sy * 27, 122.5), (tilt, 0, 0))  # screens
        add(cp, part_box(8, 8, 26, 0, 1), (-24, sy * 27, 92))                     # screen stands
    mesh["control_panel"] = save_mesh(cp, env + "SM_ControlPanel", [m["graphite"], m["panel"], m["energy_cyan"]], 32)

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

    # Power station v2 (spec PR-01). Pivot at the base center, +X faces the console.
    # Base: stepped tiers, steel edge bands, 4 tube ribs, collars, tapered cap. Slots: 0 frame, 1 steel, 2 cap light
    nb = dm()
    for r, z in ((75, 0), (65, 12), (55, 24)):
        add(nb, part_cyl(r, 12, 40, 0, 1.0, BASE), (0, 0, z))
        add(nb, part_cyl(r + 0.6, 1.6, 40, 1, 0, BASE), (0, 0, z + 9.5))
    for a in (45, 135, 225, 315):
        add(nb, part_box(6, 6, 190, 1, 1), (math.cos(math.radians(a)) * 36, math.sin(math.radians(a)) * 36, 131))
    add(nb, part_cyl(40, 10, 40, 1, 1, BASE), (0, 0, 36))
    add(nb, part_cyl(40, 10, 40, 1, 1, BASE), (0, 0, 216))
    add(nb, part_cone(45, 35, 34, 40, 0), (0, 0, 226))
    add(nb, part_torus(44.5, 2.5, 40, 6, 2), (0, 0, 238))
    add(nb, part_cyl(28, 2, 32, 2, 0, BASE), (0, 0, 259.5))
    mesh["node_base"] = save_mesh(nb, gp + "SM_Node_Base", [m["char_frame"], m["char_steel"], m["energy_cyan"]], 0)

    nc = dm()   # energy column (runtime-driven), r 17, 180 tall
    add(nc, part_cyl(17, 180, 24, 0, 0, BASE))
    mesh["node_core"] = save_mesh(nc, gp + "SM_Node_Core", [m["energy_cyan"]], 0, "box")

    ng = dm()   # glass tube shell, r 35, 190 tall (MAT-GLASS, runtime-driven)
    add(ng, part_cyl(35, 190, 40, 0, 0, BASE))
    mesh["node_glass"] = save_mesh(ng, gp + "SM_Node_Glass", [m["glass"]], 0, "none")

    nr = dm()   # ring band, Ø86, counter-rotates when powered
    add(nr, part_torus(43, 3, 40, 6, 0))
    for a in range(0, 360, 90):
        add(nr, part_box(8, 8, 9, 0, 1), (math.cos(math.radians(a)) * 43, math.sin(math.radians(a)) * 43, 0))
    mesh["node_ring"] = save_mesh(nr, gp + "SM_Node_Ring", [m["char_steel"]], 0, "none")

    # Console (component at +X 110): pedestal, sloped deck at 35 deg facing +X, white bezel for the round screen.
    # The screen component sits at console-local (13, 0, 101); the deck top face is 1 cm under it. Slots: 0 frame, 1 white
    co = dm()
    add(co, part_box(40, 60, 85, 0, 2), (0, 0, 42.5))
    add(co, part_box(48, 66, 6, 0, 1), (0, 0, 3))
    for sy in (-1, 1):
        add(co, part_box(30, 1.5, 60, 1, 0.5), (0, sy * 30.5, 45))
    deck = pitch_to(math.cos(math.radians(35)), -math.sin(math.radians(35)))
    nx, nz = math.sin(math.radians(35)), math.cos(math.radians(35))
    sx_, sz_ = 13.0, 101.0
    add(co, part_box(50, 70, 8, 0, 1.5), (sx_ - nx * 5.0, 0, sz_ - nz * 5.0), (deck, 0, 0))
    add(co, part_box(14, 60, 19, 0, 1), (-13, 0, 94.5))
    add(co, part_torus(19.5, 2.0, 40, 6, 1), (sx_ - nx * 0.5, 0, sz_ - nz * 0.5), (deck, 0, 0))
    mesh["node_console"] = save_mesh(co, gp + "SM_Node_Console", [m["char_frame"], m["char_panel"]], 0)

    ns = dm()   # round screen Ø36, lies flat (normal +Z); the C++ component pitches it onto the deck
    add(ns, part_cyl(18, 1.5, 40, 0, 0))
    mesh["node_screen"] = save_mesh(ns, gp + "SM_Node_Screen", [m["energy_cyan"]], 0, "none")

    # Info terminal v2 (spec PR-02): tall kiosk, head tilted back 8 deg; the portrait screen component sits at
    # (19, 0, 135). Slots: 0 frame, 1 white trims, 2 azure status light, 3 amber status light
    tb = dm()
    add(tb, part_box(50, 70, 6, 0, 1.5), (0, 0, 3))
    add(tb, part_box(26, 44, 74, 0, 2), (-2, 0, 43))
    add(tb, part_box(30, 52, 8, 0, 1.5), (-1, 0, 80))
    head = pitch_to(math.cos(math.radians(8)), math.sin(math.radians(8)))
    add(tb, part_box(32, 60, 115, 0, 2.5), (2.5, 0, 135), (head, 0, 0))
    for sy in (-1, 1):
        add(tb, part_box(24, 1.5, 100, 1, 0.5), (0.5, sy * 30.6, 135), (head, 0, 0))
    add(tb, part_box(4, 30, 20, 1, 1), (11.5, 0, 56), (pitch_to(math.cos(math.radians(20)), math.sin(math.radians(20))), 0, 0))
    add(tb, part_box(1.5, 4, 2.5, 2), (11.5, -8, 72))
    add(tb, part_box(1.5, 4, 2.5, 3), (11.5, 8, 72))
    mesh["terminal"] = save_mesh(tb, gp + "SM_Terminal_Body", [m["char_frame"], m["char_panel"], m["energy_cyan"], m["energy_amber"]], 0)

    ts = dm()   # portrait screen 52 x 88
    add(ts, part_box(3, 52, 88, 0))
    mesh["terminal_screen"] = save_mesh(ts, gp + "SM_Terminal_Screen", [m["holo_terminal"]], 0, "none")

    lf = dm()
    add(lf, part_box(70, 18, 8, 0, 1))
    mesh["fixture"] = save_mesh(lf, gp + "SM_Light_Fixture", [m["energy_cyan"]], 0, "none")

    # Gateway v2 (spec FX-01). Local +X faces the player; the ring stands in the YZ plane centered at the actor's
    # RingCenterHeight (720). Threshold platform top at z 150 (ANexusGateway::ThresholdHeight).
    gw = ROOT + "/Environment/Gateway/"
    TH = 150.0
    gb = dm()   # platform x -350..410, y +/-700, plus the two flanking pylons. Slots: 0 graphite, 1 energy, 2 white, 3 stone
    add(gb, part_box(760, 1400, TH, 0, 3), (30, 0, TH * 0.5))
    add(gb, part_box(720, 1360, 1.0, 2), (30, 0, TH + 0.5))
    add(gb, part_box(4, 1000, 3, 1), (412, 0, TH - 4))
    for sy in (-1, 1):
        add(gb, part_box(4, 180, 3, 1), (412, sy * 600, TH - 30))
        add(gb, part_box(260, 220, 1900, 3, 10), (0, sy * 1000, 950))
        add(gb, part_box(6, 30, 1600, 1), (131, sy * 1000, 950))
        add(gb, part_cone(150, 20, 600, 4, 3), (0, sy * 1000, 1900))
    mesh["gate_base"] = save_mesh(gb, gw + "SM_Gate_Base", [m["graphite"], m["energy_cyan"], m["panel"], m["stone"]], 0)

    st = dm()   # front stairs (visual; the actor's hidden ramp box carries the player): 5 steps x 60 run, 1020 wide
    for i in range(5):
        top = (i + 1) * 25.0
        x0, x1 = 710.0 - 60.0 * (i + 1), 710.0 - 60.0 * i
        add(st, part_box(x1 - x0, 1020, top, 0, 1), ((x0 + x1) * 0.5, 0, top * 0.5))
        add(st, part_box(56, 980, 1.0, 2), ((x0 + x1) * 0.5 - 1.0, 0, top + 0.5))
        add(st, part_box(1.2, 980, 2.5, 1), (x1 + 0.6, 0, top - 2.0))
    mesh["gate_stairs"] = save_mesh(st, gw + "SM_Gate_Stairs", [m["graphite"], m["energy_cyan"], m["panel"]], 0, "none")

    # Block ring: 20 irregular stone blocks (varied size, +/-8 deg jitter) with recessed azure gap lights.
    # Inner faces stay >= 545 so the separate inner rim light (r 538) reads in front of them. Slots: 0 stone, 1 energy
    import random
    rng = random.Random(1138)
    fr = dm()
    add(fr, part_torus(612, 60, 64, 10, 0), rot=(90, 0, 0))
    count = 20
    angles = [(i + rng.uniform(-0.15, 0.15)) * 360.0 / count for i in range(count)]
    for a in angles:
        ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a))
        radial, tang, depth = rng.uniform(140, 168), rng.uniform(125, 178), rng.uniform(200, 240)
        rc = 547.0 + radial * 0.5 + rng.uniform(0, 6)
        rot = (rng.uniform(-3, 3), rng.uniform(-3, 3), roll_to(ca, sa) + rng.uniform(-8, 8))
        add(fr, part_box(depth, radial, tang, 0, 6), (rng.uniform(-8, 8), ca * rc, sa * rc), rot)
    for k in range(count):
        a0, a1 = angles[k], angles[(k + 1) % count] + (360.0 if k == count - 1 else 0.0)
        am = math.radians((a0 + a1) * 0.5)
        add(fr, part_box(160, 110, 12, 1), (0, math.cos(am) * 615, math.sin(am) * 615), (0, 0, roll_to(math.cos(am), math.sin(am))))
    mesh["gate_frame"] = save_mesh(fr, gw + "SM_Gate_Frame", [m["stone"], m["energy_cyan"]], 0)

    ir = dm()   # inner rim light (rotates; small blocks make the motion readable)
    add(ir, part_torus(538, 9, 96, 8, 0), rot=(90, 0, 0))
    for k in range(12):
        a = math.radians(k * 30.0)
        add(ir, part_box(16, 14, 30, 0), (0, math.cos(a) * 538, math.sin(a) * 538), (0, 0, roll_to(math.cos(a), math.sin(a))))
    mesh["gate_inner"] = save_mesh(ir, gw + "SM_Gate_InnerRing", [m["energy_cyan"]], 0, "none")

    pd = dm()
    add(pd, part_disc(535, 64, 0), rot=(90, 0, 0))
    mesh["gate_portal"] = save_mesh(pd, gw + "SM_Gate_Portal", [m["portal"]], 0, "none")

    bc = dm()
    add(bc, part_cyl(30, 9000, 12, 0, 0, BASE))
    mesh["gate_beacon"] = save_mesh(bc, gw + "SM_Gate_Beacon", [m["energy_cyan"]], 0, "none")

    # Health pack (spec PR-05): white hard case 50 W x 25 D x 40 H, raised red crosses, red side grips, steel handle.
    # Pivot at the base center. Slots: 0 white, 1 red paint, 2 steel
    hp = dm()
    add(hp, part_box(25, 50, 34, 0, 4), (0, 0, 17))
    add(hp, part_box(25.6, 50.6, 2, 2, 0.5), (0, 0, 25))
    add(hp, part_box(6, 22, 4, 2, 1.5), (0, 0, 39))
    for sy in (-1, 1):
        add(hp, part_box(5, 4, 6, 2), (0, sy * 10, 36))
        add(hp, part_box(16, 3, 20, 1, 1), (0, sy * 25.5, 15))
    for sx in (-1, 1):
        add(hp, part_box(1.5, 16, 5, 1), (sx * 12.9, 0, 14))
        add(hp, part_box(1.5, 5, 16, 1), (sx * 12.9, 0, 14))
    mesh["health_pack"] = save_mesh(hp, gp + "SM_HealthPack", [m["char_panel"], m["red_paint"], m["char_steel"]], 0, "none")

    pr = dm()   # glow ring under pickups (lies flat)
    add(pr, part_torus(38, 2.0, 40, 6, 0))
    add(pr, part_torus(26, 1.2, 32, 6, 0))
    mesh["pickup_ring"] = save_mesh(pr, gp + "SM_Pickup_Ring", [m["energy_white"]], 0, "none")

    # Security drone v2 (spec EN-01). Pivot at the body center, +X forward. Rotor rings are separate components
    # at y +/-110 (span 220). Body slots: 0 graphite frame, 1 white shell, 2 red emissive, 3 steel
    dr = ROOT + "/Characters/Enemies/Drone/"
    body = dm()
    add(body, part_sphere(30, 14, 24, 0), scale=(0.92, 1.0, 0.75))                 # core ellipsoid 55 L x 60 W x 45 H
    add(body, part_torus(30.3, 1.2, 40, 6, 3), scale=(0.92, 1.0, 1.0))              # equator seam
    add(body, part_sphere(28, 12, 24, 1), (0, 0, 9), scale=(0.92, 1.0, 0.55))      # white top shell (upper third)
    for sy in (-1, 1):
        add(body, part_box(16, 72, 10, 0, 2), (0, sy * 66, 4))                       # arms to the rotor rings
        add(body, part_box(20, 18, 12, 1, 2.5), (0, sy * 34, 6))                     # white arm-root caps
        add(body, part_cyl(7, 12, 16, 0, 1), (0, sy * 102, 4))                       # rotor hub socket
        add(body, part_cyl(4.5, 10, 12, 0, 0), (-27, sy * 12, 0), (90, 0, 0))        # rear vents
    add(body, part_cyl(11, 8, 28, 0, 1), (29, 0, -2), (90, 0, 0))                    # sensor housing (axis X)
    add(body, part_torus(9.5, 1.4, 28, 6, 3), (33, 0, -2), (90, 0, 0))               # housing lip
    add(body, part_box(14, 10, 8, 0, 1.5), (22, 0, -18))                             # emitter pod (laser origin)
    add(body, part_sphere(2.5, 8, 10, 2), (29.5, 0, -18))                            # emitter tip
    add(body, part_cyl(1.0, 16, 8, 3, 0, BASE), (-10, 0, 20))                        # antenna
    mesh["drone_body"] = save_mesh(body, dr + "SM_Drone_Body", [m["robot_frame"], m["robot_shell"], m["energy_red"], m["char_steel"]], 0, "none")

    eye = dm()   # red lens Ø14 (runtime-driven); sits in the housing, front cap visible
    add(eye, part_sphere(7, 12, 18, 0))
    mesh["drone_eye"] = save_mesh(eye, dr + "SM_Drone_Eye", [m["energy_red"]], 0, "none")

    rot = dm()   # ring rotor Ø80: white outer ring, graphite inner ring, 3 spokes, hub, 2 red running lights
    add(rot, part_torus(40, 4, 48, 8, 0))
    add(rot, part_torus(35, 1.8, 48, 6, 1))
    add(rot, part_cyl(6, 8, 16, 1, 1))
    for k in range(3):
        a = k * 120.0
        add(rot, part_box(34, 3.5, 1.5, 1), (math.cos(math.radians(a)) * 19, math.sin(math.radians(a)) * 19, 0), (0, a, 0))
    for a in (90.0, 270.0):
        add(rot, part_box(5, 3, 3, 2), (math.cos(math.radians(a)) * 40, math.sin(math.radians(a)) * 40, 4.5), (0, a, 0))
    mesh["drone_rotor"] = save_mesh(rot, dr + "SM_Drone_Rotor", [m["robot_shell"], m["robot_frame"], m["energy_red"]], 0, "none")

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
    shell_hi = dm()   # smoother sphere for large, close-up pieces (helmet dome and faceplate: clean seam)
    add(shell_hi, part_sphere(50, 20, 32, 0))
    mesh["armor_shell_hi"] = save_mesh(shell_hi, ar + "SM_Armor_ShellHi", [m["hero_armor"]], 0, "none")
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
    """Hero armor v2 (spec CH-01). Frames (see FNexusAttachedPiece / NexusVisuals::AttachPieces):
    - no align bone: origin at the bone, X = actor forward, Z = up
    - align bone: origin at the limb midpoint, X along the limb, Z toward the actor's front
    Mannequin reference (mesh space): spine_04 z 122 (upper abdomen), spine_05 z 141 (chest), head z 163."""
    A, D, E = m["hero_armor"], m["hero_armor_dark"], m["energy_cyan"]
    plate, shell, tube, fin = mesh["armor_plate"], mesh["armor_shell"], mesh["armor_tube"], mesh["armor_fin"]
    shell_hi = mesh["armor_shell_hi"]
    out = [
        # Helmet: navy dome, silver jaw and cheek guards, azure V visor (two slits meeting at the nose bridge)
        piece(shell_hi, "head", (2.5, 0, 10.5), (0.27, 0.235, 0.29), D),
        # Jaw/cheek guard: a silver shell set lower and slightly forward inside the dome; only its lower front and
        # sides emerge, giving one continuous cheek-to-cheek guard with a clean seam against the navy dome
        piece(shell_hi, "head", (4, 0, 6), (0.27, 0.245, 0.22), A),
        piece(plate, "head", (15.0, -4.3, 12.3), (0.03, 0.085, 0.017), E, rot=(0, 0, roll_to(1.0, -0.28))),
        piece(plate, "head", (15.0, 4.3, 12.3), (0.03, 0.085, 0.017), E, rot=(0, 0, roll_to(1.0, 0.28))),
        # Swept dual crest: two low blades from the temples, splayed outward toward the back
        piece(fin, "head", (-1, -6.5, 24), (0.20, 0.02, 0.09), A, rot=(0, 10, 0)),
        piece(fin, "head", (-1, 6.5, 24), (0.20, 0.02, 0.09), A, rot=(0, -10, 0)),
        # Collar ring
        piece(tube, "neck_01", (1.5, 0, 0), (0.07, 0.18, 0.17), D, rot=(90, 0, 0)),

        # Segmented chest (upper on spine_05, lower on spine_04), sternum core and two seams to the abdomen
        piece(shell, "spine_05", (13.5, 0, -3), (0.055, 0.34, 0.17), A),
        piece(plate, "spine_05", (15.8, 0, -4), (0.035, 0.045, 0.16), A),
        piece(shell, "spine_05", (17.6, 0, -6), (0.02, 0.07, 0.07), E),
        piece(shell, "spine_04", (13, 0, 7), (0.06, 0.27, 0.085), A),
        piece(plate, "spine_04", (16.2, -4.5, 4), (0.008, 0.006, 0.12), E),
        piece(plate, "spine_04", (16.2, 4.5, 4), (0.008, 0.006, 0.12), E),
        # Abdomen plates
        piece(plate, "spine_02", (9.5, 0, 2), (0.04, 0.16, 0.06), D),
        piece(plate, "spine_02", (9, 0, -5.5), (0.04, 0.14, 0.05), D),
        # Back: spine plate, power pack and vertical azure slot
        piece(plate, "spine_04", (-11, 0, 0), (0.07, 0.32, 0.30), D),
        piece(plate, "spine_04", (-16, 0, -3), (0.08, 0.15, 0.20), D),
        piece(plate, "spine_04", (-20.5, 0, -3), (0.01, 0.02, 0.16), E),
        # Hips / tassets
        piece(plate, "pelvis", (0, -17, -6), (0.15, 0.04, 0.15), D),
        piece(plate, "pelvis", (0, 17, -6), (0.15, 0.04, 0.15), D),
    ]
    for s in ("l", "r"):
        o = -1.0 if s == "l" else 1.0   # outward side in the limb frame (Y = Z x X): -Y on the left arm, +Y on the right
        out += [
            # Three stacked pauldron plates (silver, silver, navy) on the outer shoulder; the top one rises above it
            piece(shell, "upperarm_" + s, (-15.5, o * 6.5, 0), (0.16, 0.05, 0.22), A, "lowerarm_" + s),
            piece(shell, "upperarm_" + s, (-8, o * 7.0, 0), (0.13, 0.045, 0.19), A, "lowerarm_" + s),
            piece(shell, "upperarm_" + s, (-3, o * 7.0, 0), (0.11, 0.04, 0.16), D, "lowerarm_" + s),
            piece(plate, "upperarm_" + s, (4, 0, 0), (1.0, 0.085, 0.085), D, "lowerarm_" + s, 0.4),
            # Gauntlet: silver sleeve, azure top strip, elbow cap, navy hand plate
            piece(tube, "lowerarm_" + s, (2, 0, 0), (1.0, 0.11, 0.11), A, "hand_" + s, 0.85),
            piece(plate, "lowerarm_" + s, (2, 0, 5.7), (1.0, 0.012, 0.012), E, "hand_" + s, 0.65),
            piece(shell, "lowerarm_" + s, (-13, 0, 0), (0.08, 0.10, 0.10), A, "hand_" + s),
            piece(plate, "hand_" + s, (0, 0, 0), (0.10, 0.045, 0.085), D, "middle_01_" + s),
            # Legs: silver thigh plate, knee cap, shin guard with azure strip, navy boot with silver toe cap
            piece(plate, "thigh_" + s, (0, 0, 7.5), (1.0, 0.13, 0.05), A, "calf_" + s, 0.55),
            piece(shell, "calf_" + s, (-19, 0, 6.5), (0.10, 0.11, 0.09), A, "foot_" + s),
            piece(plate, "calf_" + s, (2, 0, 6), (1.0, 0.11, 0.05), A, "foot_" + s, 0.7),
            piece(plate, "calf_" + s, (6, 0, 8.7), (1.0, 0.01, 0.01), E, "foot_" + s, 0.4),
            piece(plate, "foot_" + s, (5.5, 0, -3.5), (0.25, 0.11, 0.09), D),
            piece(plate, "foot_" + s, (16, 0, -5), (0.06, 0.10, 0.05), A),
        ]
    return out


def robot_armor(mesh, m):
    """Combat robot v2 (spec EN-02), same frames as the hero. The actor scales the mesh by 1.1.
    Energy pieces (eye slit, chest core) get runtime instances that follow the AI state."""
    W, F, R, P = m["robot_shell"], m["robot_frame"], m["energy_red"], m["red_paint"]
    plate, shell, tube = mesh["armor_plate"], mesh["armor_shell"], mesh["armor_tube"]
    out = [
        # Angular head: main block, brow, forward chin, ear discs, horizontal red eye slit
        # (sized for the 1.1-scaled head: the mannequin face must stay inside the block)
        piece(plate, "head", (4, 0, 11.5), (0.27, 0.245, 0.26), W),
        piece(plate, "head", (16, 0, 16.5), (0.06, 0.25, 0.05), W),
        piece(plate, "head", (12, 0, 2), (0.10, 0.16, 0.07), W),
        piece(shell, "head", (2.5, -12.7, 10.5), (0.08, 0.05, 0.09), F),
        piece(shell, "head", (2.5, 12.7, 10.5), (0.08, 0.05, 0.09), F),
        piece(plate, "head", (17.8, 0, 12), (0.02, 0.17, 0.016), R),
        # Two-layer chest with a ringed red core; back plate
        piece(shell, "spine_05", (11, 0, -5), (0.16, 0.44, 0.24), W),
        piece(plate, "spine_05", (16, 0, 3), (0.08, 0.38, 0.10), W),
        piece(shell, "spine_05", (18.5, 0, -6), (0.03, 0.14, 0.14), F),
        piece(shell, "spine_05", (19.6, 0, -6), (0.035, 0.10, 0.10), R),
        piece(plate, "spine_04", (-12, 0, 6), (0.10, 0.36, 0.34), F),
        # Exposed abdomen ribs
        piece(plate, "spine_02", (9, 0, -5), (0.08, 0.24, 0.035), F),
        piece(plate, "spine_02", (10, 0, 0), (0.08, 0.26, 0.035), F),
        piece(plate, "spine_04", (10, 0, -6), (0.08, 0.28, 0.035), F),
    ]
    for s in ("l", "r"):
        o = -1.0 if s == "l" else 1.0   # outward side in the limb frame
        out += [
            # Massive layered shoulder guards: graphite base, two white outer plates, red paint stripe on top
            piece(shell, "upperarm_" + s, (-9, o * 4, 0), (0.20, 0.12, 0.25), F, "lowerarm_" + s),
            piece(shell, "upperarm_" + s, (-14.5, o * 8.5, 0), (0.18, 0.07, 0.27), W, "lowerarm_" + s),
            piece(shell, "upperarm_" + s, (-6, o * 9.5, 0), (0.15, 0.06, 0.24), W, "lowerarm_" + s),
            piece(plate, "upperarm_" + s, (-17.5, o * 11.8, 0), (0.025, 0.012, 0.20), P, "lowerarm_" + s),
            piece(tube, "upperarm_" + s, (3, 0, 0), (1.0, 0.09, 0.09), F, "lowerarm_" + s, 0.5),
            # Forearm armor, elbow joint
            piece(plate, "lowerarm_" + s, (2, 0, 0), (1.0, 0.12, 0.13), W, "hand_" + s, 0.8),
            piece(shell, "lowerarm_" + s, (-13, 0, 0), (0.09, 0.10, 0.10), F, "hand_" + s),
            # Thigh plate, knee joint, shin armor, heavy foot shell
            piece(plate, "thigh_" + s, (0, 0, 7), (1.0, 0.15, 0.08), W, "calf_" + s, 0.6),
            piece(shell, "calf_" + s, (-19, 0, 5), (0.11, 0.11, 0.10), F, "foot_" + s),
            piece(plate, "calf_" + s, (2, 0, 6), (1.0, 0.13, 0.07), W, "foot_" + s, 0.75),
            piece(plate, "foot_" + s, (6, 0, -3.5), (0.27, 0.13, 0.09), W),
        ]
    return out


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
    set_("node_console_mesh", gp["node_console"])
    set_("node_glass_mesh", gp["node_glass"])
    set_("gateway_stairs_mesh", gp["gate_stairs"])
    set_("health_pack_mesh", gp["health_pack"])
    set_("pickup_ring_mesh", gp["pickup_ring"])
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
        ("pickup_sound", "SW_Pickup_Health"),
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
