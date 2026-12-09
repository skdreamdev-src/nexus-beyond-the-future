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
    """MAT-PORTAL v3 (spec FX-01, style guide: azure to hot core). A vortex of logarithmic spiral filaments that wind
    into a deep centre with a small hot core, a soft inner rim, and sparks drifting inward. Opaque unlit: the disc hides
    the scene behind it, and as an opaque surface it also writes depth, so nothing behind it is shaded. Version 2 was
    additive: the city showed through and the disc read as a pale blob (2026-11-27). The disc edge (r 535) sits under
    the inner rim light (r 538, minor 9), so it needs no soft edge.
    Runtime parameters (ANexusGateway): Color and Intensity (amber and dim when locked, azure when open) and Phase,
    which the gateway accumulates from its swirl speed. A phase of Time x Speed jumped while the speed ramped during
    the unlock, by an amount that grew with the time already spent in the level (code review, 2026-11-27)."""
    mat = new_material(ROOT + "/Materials/M_Nexus_Portal")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("two_sided", True)
    lp = expr(mat, unreal.MaterialExpressionLocalPosition, -900, 0)
    c = vparam(mat, "Color", color(0.06, 0.32, 1.0), -900, 300)
    i = sparam(mat, "Intensity", 3.0, -900, 450)
    ph = sparam(mat, "Phase", 0.0, -900, 550)
    rad = sparam(mat, "Radius", 535.0, -900, 650)
    code = r"""
float2 c = LP.yz / max(Radius, 1.0) + float2(1e-5, 0.0);
float r = length(c);
float a = atan2(c.y, c.x);
float t = Phase;
float lr = log(max(r, 0.015));
float edge = 1.0 - smoothstep(0.985, 1.0, r);
float f1 = pow(saturate(0.5 + 0.5 * sin(a * 3.0 + lr * 4.5 - t * 2.4)), 6.0);
float f2 = pow(saturate(0.5 + 0.5 * sin(a * 5.0 + lr * 7.0 - t * 3.7 + 1.7)), 10.0);
float f3 = pow(saturate(0.5 + 0.5 * sin(a * 2.0 - lr * 3.0 + t * 1.1)), 4.0);
float brk = 0.55 + 0.45 * sin(lr * 11.0 + a - t * 5.0) * sin(a * 7.0 + t * 0.7);
float fil = (f1 * 0.9 + f2 * 0.6) * brk + f3 * 0.25;
float depth = smoothstep(0.08, 0.70, r) * (1.0 - 0.35 * smoothstep(0.75, 0.98, r));
float core = 1.0 - smoothstep(0.0, 0.13, r);
float rim = smoothstep(0.88, 0.965, r) * (1.0 - smoothstep(0.965, 1.0, r));
float2 sp = float2(a * 2.8648, lr * 5.0 + t * 1.5);
float sh = frac(sin(dot(floor(sp), float2(12.9898, 78.233))) * 43758.5453);
float spark = step(0.86, sh) * smoothstep(0.22, 0.0, length(frac(sp) - 0.5)) * depth;
float3 hot = lerp(Color, float3(1.0, 1.0, 1.0), 0.35);
float3 col = Color * (0.025 + 0.06 * depth + fil * depth * 1.1 + rim * 0.5 + spark * 1.6);
col += hot * (core * core * 1.4 + saturate(fil * depth - 0.75) * 0.6);
return col * Intensity * edge;
"""
    out = custom(mat, code, ["LP", "Phase", "Color", "Intensity", "Radius"], F3, -450, 250, "PortalVortex")
    for src, name in ((lp, "LP"), (ph, "Phase"), (c, "Color"), (i, "Intensity"), (rad, "Radius")):
        link(src, out, name)
    to_prop(out, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish_material(mat)
    return mat


def build_glass_material():
    """MAT-GLASS shell for the power-station tube: additive fresnel edge glow plus a fixed vertical highlight.
    Color/Intensity are driven at runtime (NexusVisuals::SetEnergy), so the glass follows the station state."""
    mat = new_material(ROOT + "/Materials/M_Nexus_Glass")
    mat.set_editor_property("used_with_static_lighting", True)   # hub reactor glass column is a baked static component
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
    mat.set_editor_property("used_with_static_lighting", True)   # screens on baked street props (kiosk, pillar, board)
    lp = expr(mat, unreal.MaterialExpressionLocalPosition, -900, 0)
    t = expr(mat, unreal.MaterialExpressionTime, -900, 150)
    c = vparam(mat, "Color", color(0.08, 0.38, 1.0), -900, 300)
    i = sparam(mat, "Intensity", 2.0, -900, 450)
    size = vparam(mat, "Size", color(300.0, 160.0, 0.0), -900, 600)
    cells = vparam(mat, "Cells", color(18.0, 9.0, 0.0), -900, 750)
    # Screen centre in mesh-local (Y, Z): lets one mesh carry its screen anywhere (default = mesh origin)
    center = vparam(mat, "Center", color(0.0, 0.0, 0.0), -900, 900)
    code = r"""
float2 uv = float2((LP.y - Center.x) / max(Size.x, 1.0) + 0.5, (LP.z - Center.y) / max(Size.y, 1.0) + 0.5);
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
    out = custom(mat, code, ["LP", "T", "Color", "Intensity", "Size", "Cells", "Center"], F3, -450, 150, "Hologram")
    for src, name in ((lp, "LP"), (t, "T"), (c, "Color"), (i, "Intensity"), (size, "Size"), (cells, "Cells"), (center, "Center")):
        link(src, out, name)
    to_prop(out, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish_material(mat)
    return mat


# Facade v3 (2026-11-27). Version 2 drew one dark square per cell, which read as identical black holes in a flat white
# grid. Each cell (WinSize: one bay wide, one floor high) now has a white spandrel band and a glass ribbon (0.34-0.82
# of the floor) split by mullions at the bay edge and mid-bay. Per building (actor position seed): about 18 % of the
# bay columns are solid piers and 8 % of the floors are plant floors with louvers. The window head sits in the
# spandrel's shadow, lit rooms vary in level, and unlit panes catch a faint sky reflection. Edges are filtered with
# the screen-space footprint (fwidth): a line is drawn at least one footprint wide and dimmed by its true width over
# the drawn width, so its average coverage stays the same at any distance instead of growing (code review,
# 2026-11-27); each axis gets at least half the larger footprint, against moire on faces seen at a grazing angle.
WINDOW_COMMON = r"""
float3 an = abs(N);
float vert = step(an.z, 0.7);
float2 uv = (an.x > an.y) ? float2(WP.y, WP.z) : float2(WP.x, WP.z);
uv /= max(WinSize.xy, float2(1.0, 1.0));
float2 cell = floor(uv);
float2 f = frac(uv);
float2 fw = clamp(fwidth(uv), 0.0005, 0.5);
fw = max(fw, max(fw.x, fw.y) * 0.5);
float seed = frac(sin(dot(floor(OP.xy * 0.001), float2(12.9898, 78.233))) * 43758.5453);
float hCol = frac(sin((cell.x + seed * 97.0) * 91.17) * 47453.21);
float hRow = frac(sin((cell.y + seed * 57.0) * 37.71) * 23421.63);
float pane = step(0.5, f.x);
float h = frac(sin(dot(cell + float2(pane * 0.5, 0.0) + seed * 13.0, float2(41.31, 289.17))) * 15731.743);
float inBand = smoothstep(0.34 - fw.y, 0.34 + fw.y, f.y) * (1.0 - smoothstep(0.82 - fw.y, 0.82 + fw.y, f.y));
float bandT = saturate((f.y - 0.34) / 0.48);
float pier = step(hCol, 0.18);
float plant = step(0.92, hRow);
float dm = min(min(f.x, 1.0 - f.x), abs(f.x - 0.5));
float wm = max(0.018, fw.x);
float mull = (1.0 - smoothstep(wm - fw.x, wm + fw.x, dm)) * (0.018 / wm);
float win = inBand * (1.0 - mull) * (1.0 - pier) * (1.0 - plant) * vert;
float louver = inBand * plant * (1.0 - pier) * vert;
float frameMask = inBand * mull * (1.0 - pier) * (1.0 - plant) * vert;
float wl = max(0.01, fw.y);
float floorLine = (1.0 - smoothstep(wl - fw.y, wl + fw.y, abs(frac(uv.y + 0.49) - 0.5))) * (0.01 / wl) * vert;
float ws = max(0.004, fw.x);
float seam = (1.0 - smoothstep(ws - fw.x, ws + fw.x, min(f.x, 1.0 - f.x))) * (0.004 / ws) * (1.0 - inBand) * vert;
float3 panel = Base * (1.0 + (hRow - 0.5) * 0.06) * (1.0 - floorLine * 0.45) * (1.0 - seam * 0.2);
"""


def build_windows_material():
    """Skyline facades v3 (spec ARC-01): panel-white spandrels and blue glass ribbons with mullions, solid pier
    columns and louvered plant floors per building, a few rooms lit (the district is mostly without power).
    See WINDOW_COMMON. Movable, unshadowed skyline meshes only."""
    mat = new_material(ROOT + "/Materials/M_Nexus_Windows")
    wp = expr(mat, unreal.MaterialExpressionWorldPosition, -1200, 0)
    n = expr(mat, unreal.MaterialExpressionVertexNormalWS, -1200, 150)
    op = expr(mat, unreal.MaterialExpressionObjectPositionWS, -1200, 225)
    size = vparam(mat, "WinSize", color(320.0, 400.0, 0.0), -1200, 300)
    dens = sparam(mat, "Density", 0.10, -1200, 450)
    inten = sparam(mat, "Intensity", 4.0, -1200, 550)
    warm = sparam(mat, "WarmMix", 0.25, -1200, 650)
    base = vparam(mat, "BaseColor", color(0.61, 0.644, 0.738), -1200, 800)
    glass = vparam(mat, "GlassColor", color(0.012, 0.018, 0.03), -1200, 950)
    metal = sparam(mat, "Metallic", 0.15, -1200, 1100)
    rough = sparam(mat, "Roughness", 0.45, -1200, 1200)
    glow = sparam(mat, "FacadeGlow", 0.09, -1200, 1300)
    refl = sparam(mat, "GlassReflect", 1.0, -1200, 1400)
    common = ((wp, "WP"), (n, "N"), (op, "OP"), (size, "WinSize"), (base, "Base"))
    common_in = ["WP", "N", "OP", "WinSize", "Base"]

    col = custom(mat, WINDOW_COMMON + """
float3 glassC = Glass * (1.0 - 0.6 * smoothstep(0.80, 1.0, bandT));
float slat = 0.5 + 0.5 * sin(f.y * 62.831853) * saturate(1.0 - fw.y * 20.0);
float3 c = lerp(panel, Base * 0.82, frameMask);
c = lerp(c, Base * lerp(0.10, 0.28, slat), louver);
return lerp(c, glassC, win);""", common_in + ["Glass"], F3, -700, 0, "FacadeColor")
    for src, nm in common + ((glass, "Glass"),):
        link(src, col, nm)
    # Emissive = lit windows + sky reflection on unlit glass + "FacadeGlow": city uplight on the panels, stronger near
    # the city floor (z -3500) and fading with height. Without it the faces turned away from the moon read as dark
    # navy, not white (2026-11-26).
    emis = custom(mat, WINDOW_COMMON + """
float lit = step(1.0 - Density, h);
float3 c = lerp(float3(0.25, 0.6, 1.0), float3(1.0, 0.72, 0.45), step(1.0 - WarmMix, frac(h * 7.13)));
float level = (0.55 + 0.45 * frac(h * 13.7)) * lerp(0.8, 1.15, bandT);
float3 sky = float3(0.008, 0.020, 0.050) * (0.55 + 0.9 * h) * lerp(0.6, 1.3, bandT) * Reflect;
float uplight = lerp(1.3, 0.6, saturate((WP.z + 3500.0) / 25000.0));
return win * (lit * c * Intensity * level + (1.0 - lit) * sky) + panel * (1.0 - win - louver) * Glow * uplight;""",
                  common_in + ["Density", "Intensity", "WarmMix", "Glow", "Reflect"], F3, -700, 300, "FacadeWindows")
    for src, nm in common + ((dens, "Density"), (inten, "Intensity"), (warm, "WarmMix"), (glow, "Glow"), (refl, "Reflect")):
        link(src, emis, nm)
    mask = custom(mat, WINDOW_COMMON + "return win;", common_in, F1, -700, 600, "WindowMask")
    for src, nm in common:
        link(src, mask, nm)
    m_lerp = expr(mat, unreal.MaterialExpressionLinearInterpolate, -350, 800)
    link(metal, m_lerp, "A")
    link(expr(mat, unreal.MaterialExpressionConstant, -700, 850, r=0.85), m_lerp, "B")
    link(mask, m_lerp, "Alpha")
    r_lerp = expr(mat, unreal.MaterialExpressionLinearInterpolate, -350, 1000)
    link(rough, r_lerp, "A")
    link(expr(mat, unreal.MaterialExpressionConstant, -700, 1050, r=0.12), r_lerp, "B")
    link(mask, r_lerp, "Alpha")
    # SSR cut-off: from SSRFadeStart to SSRFadeStart + SSRFadeLength (view depth) the roughness rises to 0.62, past the
    # screen-space reflection max roughness (0.6), so the SSR ray march exits early on distant facades. Those rays mostly
    # reach the sky, which SSR cannot sample. Perf probe 2026-11-26: SSR was the largest single share of the Phase C cost.
    depth = expr(mat, unreal.MaterialExpressionPixelDepth, -700, 1150)
    fade_start = sparam(mat, "SSRFadeStart", 2500.0, -700, 1250)
    fade_len = sparam(mat, "SSRFadeLength", 2000.0, -700, 1350)
    r_far = custom(mat, "return lerp(R, max(R, 0.62), saturate((D - Start) / max(Len, 1.0)));",
                   ["R", "D", "Start", "Len"], F1, -150, 1100, "SSRCutoff")
    for src, nm in ((r_lerp, "R"), (depth, "D"), (fade_start, "Start"), (fade_len, "Len")):
        link(src, r_far, nm)
    to_prop(col, unreal.MaterialProperty.MP_BASE_COLOR)
    to_prop(emis, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    to_prop(m_lerp, unreal.MaterialProperty.MP_METALLIC)
    to_prop(r_far, unreal.MaterialProperty.MP_ROUGHNESS)
    finish_material(mat)
    return mat


def build_beam_material():
    """Vertical light beam from the NEXUS spire (ARC-02): additive, brightest on the axis, fades out with height."""
    mat = new_material(ROOT + "/Materials/M_Nexus_Beam")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    n = expr(mat, unreal.MaterialExpressionVertexNormalWS, -900, 0)
    v = expr(mat, unreal.MaterialExpressionCameraVectorWS, -900, 150)
    lp = expr(mat, unreal.MaterialExpressionLocalPosition, -900, 300)
    c = vparam(mat, "Color", color(0.05, 0.258, 0.776), -900, 450)
    i = sparam(mat, "Intensity", 3.0, -900, 600)
    hgt = sparam(mat, "Height", 60000.0, -900, 700)
    code = r"""
float ndv = saturate(abs(dot(normalize(N), normalize(V))));
float fade = saturate(1.0 - LP.z / max(Height, 1.0));
return Color * Intensity * pow(ndv, 2.5) * fade * fade;
"""
    out = custom(mat, code, ["N", "V", "LP", "Color", "Intensity", "Height"], F3, -450, 200, "SpireBeam")
    for src, nm in ((n, "N"), (v, "V"), (lp, "LP"), (c, "Color"), (i, "Intensity"), (hgt, "Height")):
        link(src, out, nm)
    to_prop(out, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish_material(mat)
    return mat


# Planet light (world space, pointing from the planet toward its light). The planet hangs in the sky at
# (2600, -900, 1200) m; the moon light shines from behind it as seen from the district, so the version 1 material showed
# only the night side, a flat fog-navy disc (2026-11-27). This direction keeps the light on the moon light's side of the
# frame (upper right from the district) but swings it round toward the viewer, about 85 degrees from the moon light, so
# it is 55 degrees from the direction to the viewer: about 79 % of the visible disc is lit.
PLANET_LIGHT = color(-0.42, 0.89, 0.15)
PLANET_RADIUS, PLANET_ATMO_RADIUS = 40000.0, 42400.0


def import_texture(src_rel, dest, name, srgb=True, compression=None, lod_group=None, never_stream=True, wrap_v=False):
    """Imports SourceArt/<src_rel> as a texture (ADR-025). Generated PNGs are committed, so the content build does not
    need the generator's Python (system Python 3.12 with numpy and Pillow, which UE's embedded Python lacks)."""
    src = os.path.join(PROJECT_DIR, "SourceArt", *src_rel.split("/"))
    if not os.path.isfile(src):
        unreal.log_error("NEXUS_BUILD missing generated texture " + src)
        return None
    ensure_dir(dest)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", src)
    task.set_editor_property("destination_path", dest)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    TOOLS.import_asset_tasks([task])
    tex = unreal.load_asset(dest + "/" + name)
    if tex is None:
        unreal.log_error("NEXUS_BUILD texture import failed: " + src)
        return None
    tex.set_editor_property("srgb", srgb)
    if compression is not None:
        tex.set_editor_property("compression_settings", compression)
    if lod_group is not None:
        tex.set_editor_property("lod_group", lod_group)
    tex.set_editor_property("never_stream", never_stream)
    if not wrap_v:
        tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    EAL.save_loaded_asset(tex)
    log("texture {} imported ({} x {})".format(name, tex.blueprint_get_size_x(), tex.blueprint_get_size_y()))
    return tex


def build_planet_textures():
    """Equirectangular planet and star maps from Scripts/Art/make_planet.py (SourceArt/Planet)"""
    dest = ROOT + "/Textures/Planet"
    TC = unreal.TextureCompressionSettings
    g = unreal.TextureGroup.TEXTUREGROUP_SKYBOX
    return {
        "albedo": import_texture("Planet/T_Planet_Albedo.png", dest, "T_Planet_Albedo", True, TC.TC_BC7, g),
        "normal": import_texture("Planet/T_Planet_Normal.png", dest, "T_Planet_Normal", False, TC.TC_NORMALMAP, g),
        "masks": import_texture("Planet/T_Planet_Masks.png", dest, "T_Planet_Masks", False, TC.TC_MASKS, g),
        "clouds": import_texture("Planet/T_Planet_Clouds.png", dest, "T_Planet_Clouds", False, TC.TC_GRAYSCALE, g),
        "stars": import_texture("Planet/T_Sky_Stars.png", dest, "T_Sky_Stars", False, TC.TC_GRAYSCALE, g),
    }


# Equirect lookup on a unit direction (Z up) with seam-safe derivatives: the longitude wraps at +-pi, where a plain
# Sample would pick the smallest mip for a one-pixel column. Both the wrapped and the shifted coordinate are
# differentiated and the smaller derivative is kept.
EQUIRECT = r"""
float lonA = atan2(n.y, n.x);
float latA = asin(clamp(n.z, -1.0, 1.0));
float2 uv = float2(lonA * 0.15915494 + 0.5, 0.5 - latA * 0.31830989);
float2 uvS = float2(frac(uv.x + 0.5), uv.y);
float2 dX = ddx(uv), dY = ddy(uv);
float2 dXs = ddx(uvS), dYs = ddy(uvS);
dX.x = (abs(dXs.x) < abs(dX.x)) ? dXs.x : dX.x;
dY.x = (abs(dYs.x) < abs(dY.x)) ? dYs.x : dY.x;
"""


def build_planet_material(tex):
    """Planet v3 (ADR-025): a terrestrial world from generated maps. Albedo with relief lighting from a normal map, a
    sharp day/night terminator with twilight reddening, ocean glint, drifting clouds lit past the terminator with their
    shadows on the ground, city lights on the night side and a blue limb haze. Lit in the planet's own frame: LightDir
    (world, set per level by ANexusSkyAnchor) and the view vector are turned into local space first."""
    mat = new_material(ROOT + "/Materials/M_Nexus_Planet")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    lp = expr(mat, unreal.MaterialExpressionLocalPosition, -1300, 0)
    cv = expr(mat, unreal.MaterialExpressionCameraVectorWS, -1300, 120)
    ld = vparam(mat, "LightDir", color(-0.42, 0.89, 0.15), -1300, 240)
    to_local = []
    for i, src in enumerate((ld, cv)):
        t = expr(mat, unreal.MaterialExpressionTransform, -1000, 120 + i * 120,
                 transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
                 transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
        link(src, t, "")
        to_local.append(t)
    tm = expr(mat, unreal.MaterialExpressionTime, -1300, 360)
    objs = {}
    for i, key in enumerate(("albedo", "normal", "masks", "clouds")):
        name = {"albedo": "Albedo", "normal": "NormalMap", "masks": "Masks", "clouds": "Clouds"}[key]
        ST = unreal.MaterialSamplerType
        sampler = {"albedo": ST.SAMPLERTYPE_COLOR, "normal": ST.SAMPLERTYPE_NORMAL, "masks": ST.SAMPLERTYPE_MASKS,
                   "clouds": ST.SAMPLERTYPE_LINEAR_GRAYSCALE}[key]
        objs[name] = expr(mat, unreal.MaterialExpressionTextureObjectParameter, -1300, 480 + i * 140, parameter_name=name,
                          texture=tex[key], sampler_type=sampler)
    b = sparam(mat, "Brightness", 1.0, -1000, 400)
    bump = sparam(mat, "Relief", 1.6, -1000, 500)
    ac = vparam(mat, "AtmoColor", color(0.28, 0.52, 1.0), -1000, 600)
    cc = vparam(mat, "CityColor", color(1.0, 0.62, 0.28), -1000, 740)
    cs = sparam(mat, "CloudSpeed", 0.0015, -1000, 880)
    code = EQUIRECT.replace("float lonA", "float3 n = normalize(LP);\nfloat lonA") + r"""
float3 L = normalize(Ll);
float3 Vv = normalize(Vl);
float3 east = normalize(float3(-n.y, n.x, 0.0) + float3(1e-5, 0.0, 0.0));
float3 north = cross(n, east);
float3 alb = Albedo.SampleGrad(AlbedoSampler, uv, dX, dY).rgb;
float2 nxy = NormalMap.SampleGrad(NormalMapSampler, uv, dX, dY).rg * 2.0 - 1.0;
float3 nb = normalize(east * nxy.x * Relief + north * nxy.y * Relief + n * sqrt(saturate(1.0 - dot(nxy, nxy))));
float4 mk = Masks.SampleGrad(MasksSampler, uv, dX, dY);
float ocean = mk.r;
float city = mk.g;
float2 drift = float2(Time * CloudSpeed, 0.0);
float cloud = Clouds.SampleGrad(CloudsSampler, uv + drift, dX, dY).r;
float cosLat = max(sqrt(saturate(1.0 - n.z * n.z)), 0.15);
float2 shadowShift = float2(dot(L, east) / (6.2831853 * cosLat), -dot(L, north) / 3.14159265) * 0.006;
float cloudShadow = Clouds.SampleGrad(CloudsSampler, uv + drift - shadowShift, dX, dY).r;
float ndlG = dot(n, L);
float ndl = dot(nb, L);
float day = smoothstep(-0.03, 0.10, ndlG);
float3 trans = exp(-float3(0.32, 0.75, 1.75) * 0.22 / (saturate(ndlG) + 0.10));
float3 ground = alb * saturate(ndl) * (1.0 - 0.55 * cloudShadow) * trans;
float3 H = normalize(L + Vv);
float fres = 0.02 + 0.98 * pow(1.0 - saturate(dot(H, Vv)), 5.0);
float glint = pow(saturate(dot(n, H)), 260.0) * 30.0 * fres * ocean * (1.0 - cloud) * day;
float cloudLit = saturate(ndlG + 0.08) * (0.85 + 0.15 * saturate(ndl));
float3 col = lerp(ground, float3(0.92, 0.94, 0.97) * cloudLit * trans, cloud) + glint * trans;
float night = 1.0 - smoothstep(-0.18, 0.04, ndlG);
col += CityColor * city * night * (1.0 - 0.85 * cloud) * 0.55;
float ndv = saturate(dot(n, Vv));
float haze = pow(1.0 - ndv, 2.4);
float hazeLit = smoothstep(-0.25, 0.35, ndlG);
col = col * (1.0 - 0.55 * haze) + AtmoColor * haze * hazeLit * 0.55;
return col * Brightness;
"""
    out = custom(mat, code, ["LP", "Ll", "Vl", "Time", "Albedo", "NormalMap", "Masks", "Clouds", "Brightness", "Relief", "AtmoColor", "CityColor", "CloudSpeed"],
                 F3, -500, 200, "PlanetV3")
    link(lp, out, "LP")
    link(to_local[0], out, "Ll")
    link(to_local[1], out, "Vl")
    link(tm, out, "Time")
    for nm, e in objs.items():
        link(e, out, nm)
    for e, nm in ((b, "Brightness"), (bump, "Relief"), (ac, "AtmoColor"), (cc, "CityColor"), (cs, "CloudSpeed")):
        link(e, out, nm)
    to_prop(out, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish_material(mat)
    return mat


def build_planet_atmo_material():
    """Atmosphere shell v2 (slot 1 of SM_Planet, additive): single scattering along the view ray through an exponential
    shell. Density falls off with height above the planet's limb, the glow is brightest where the ray grazes the sunlit
    limb (Rayleigh phase) with a small forward-scattering lobe near the terminator (Mie), and nothing is drawn over the
    disc itself (the planet material carries its own haze there)."""
    mat = new_material(ROOT + "/Materials/M_Nexus_PlanetAtmo")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    wp = expr(mat, unreal.MaterialExpressionWorldPosition, -900, 0)
    op = expr(mat, unreal.MaterialExpressionObjectPositionWS, -900, 120)
    cp = expr(mat, unreal.MaterialExpressionCameraPositionWS, -900, 240)
    ld = vparam(mat, "LightDir", color(-0.42, 0.89, 0.15), -900, 360)
    ac = vparam(mat, "AtmoColor", color(0.28, 0.52, 1.0), -900, 510)
    i = sparam(mat, "Intensity", 1.1, -900, 660)
    rp = sparam(mat, "PlanetRadius", PLANET_RADIUS, -900, 760)
    hs = sparam(mat, "ScaleHeight", 0.018, -900, 860)
    code = r"""
float3 O = CamPos - OP;
float3 D = normalize(WP - CamPos);
float t = -dot(O, D);
float3 P = O + D * t;
float b = length(P) / PlanetRadius;
if (b < 1.0) return float3(0, 0, 0);
float h = (b - 1.0) / ScaleHeight;
float density = exp(-h);
float depth = density * sqrt(6.2831853 * b / ScaleHeight) * 0.02;
float3 L = normalize(LightDir);
float sunlit = smoothstep(-0.30, 0.25, dot(normalize(P), L));
float mu = dot(D, L);
float rayleigh = 0.75 * (1.0 + mu * mu);
float g = 0.72;
float mie = (1.0 - g * g) / pow(abs(1.0 + g * g - 2.0 * g * mu), 1.5) * 0.08;
float3 tint = AtmoColor + float3(1.0, 0.75, 0.55) * mie;
return tint * (1.0 - exp(-depth)) * sunlit * rayleigh * Intensity;
"""
    out = custom(mat, code, ["WP", "OP", "CamPos", "LightDir", "AtmoColor", "Intensity", "PlanetRadius", "ScaleHeight"], F3, -450, 50, "PlanetAtmosphereV2")
    for src, nm in ((wp, "WP"), (op, "OP"), (cp, "CamPos"), (ld, "LightDir"), (ac, "AtmoColor"), (i, "Intensity"), (rp, "PlanetRadius"), (hs, "ScaleHeight")):
        link(src, out, nm)
    to_prop(out, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish_material(mat)
    return mat


def build_sky_material(tex=None):
    """Night sky v2 (ADR-025): the same horizon-to-zenith gradient, with a generated, pre-filtered star field and
    Milky Way (T_Sky_Stars) instead of hashed cells, which flickered under TAA. The dome follows the camera
    (ANexusSkyAnchor), so the view direction is the direction from the dome's centre."""
    mat = new_material(ROOT + "/Materials/M_Nexus_Sky")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    wp = expr(mat, unreal.MaterialExpressionWorldPosition, -900, 0)
    op = expr(mat, unreal.MaterialExpressionObjectPositionWS, -900, 150)
    b = sparam(mat, "Brightness", 1.0, -900, 300)
    sb = sparam(mat, "StarBrightness", 1.6, -900, 400)
    stars = expr(mat, unreal.MaterialExpressionTextureObjectParameter, -900, 500, parameter_name="Stars", texture=tex["stars"],
                 sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
    code = EQUIRECT.replace("float lonA", "float3 d = normalize(WP - OP);\nfloat3 n = d;\nfloat lonA") + r"""
float h = d.z;
float3 horizon = float3(0.09, 0.19, 0.30);
float3 zenith = float3(0.004, 0.010, 0.032);
float3 col = lerp(horizon, zenith, saturate(pow(max(h, 0.0), 0.45)));
col += float3(0.22, 0.32, 0.55) * pow(saturate(1.0 - abs(h)), 10.0) * 0.6;
col = (h < 0.0) ? lerp(horizon * 0.5, float3(0.008, 0.012, 0.02), saturate(-h * 4.0)) : col;
float s = Stars.SampleGrad(StarsSampler, uv, dX, dY).r;
col += float3(0.82, 0.9, 1.0) * s * s * StarBrightness * saturate(h * 3.0);
return col * Brightness;
"""
    out = custom(mat, code, ["WP", "OP", "Brightness", "StarBrightness", "Stars"], F3, -450, 100, "NexusSkyV2")
    for src, name in ((wp, "WP"), (op, "OP"), (b, "Brightness"), (sb, "StarBrightness"), (stars, "Stars")):
        link(src, out, name)
    to_prop(out, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish_material(mat)
    return mat


def build_detail_textures():
    """Tileable detail maps from Scripts/Art/make_detail_textures.py (SourceArt/Textures), ADR-026"""
    dest = ROOT + "/Textures/Detail"
    TC = unreal.TextureCompressionSettings
    g = unreal.TextureGroup.TEXTUREGROUP_CHARACTER
    w = unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP
    return {
        "panel_n": import_texture("Textures/T_Detail_ArmorPanel_N.png", dest, "T_Detail_ArmorPanel_N", False, TC.TC_NORMALMAP, g, True, True),
        "fabric_n": import_texture("Textures/T_Detail_Fabric_N.png", dest, "T_Detail_Fabric_N", False, TC.TC_NORMALMAP, g, True, True),
        "brushed_n": import_texture("Textures/T_Detail_BrushedMetal_N.png", dest, "T_Detail_BrushedMetal_N", False, TC.TC_NORMALMAP, g, True, True),
        "concrete_n": import_texture("Textures/T_Detail_Concrete_N.png", dest, "T_Detail_Concrete_N", False, TC.TC_NORMALMAP, w, True, True),
        "masks": import_texture("Textures/T_Detail_Masks.png", dest, "T_Detail_Masks", False, TC.TC_MASKS, g, True, True),
    }


def tex_obj(mat, name, texture, sampler, x, y):
    return expr(mat, unreal.MaterialExpressionTextureObjectParameter, x, y, parameter_name=name, texture=texture, sampler_type=sampler)


def build_suit_body_material(dt):
    """Suit body v1 (ADR-026) for the skinned hero and robot bodies (the UE5 mannequin mesh). The body is split into
    suit regions by its rest-pose position (pre-skinned, so the regions ride with the skin): gloves past the wrist,
    cuffs, forearm and upper-arm sleeves, elbow and knee joint pads, thigh and shin panels, boots, a belt and a hood.
    Each region has its own colour, roughness and detail normal (a technical-fabric weave or armour panelling, tiled on
    the mesh UVs), seams are cut where regions meet, and thin emissive piping runs around the cuffs, the boot tops,
    the belt, the collar and down the outer seams of the legs and torso. Mesh space: X is the side, Y forward, Z up;
    heights are the mannequin's (shoulder 144 cm, elbow 121, wrist x 45, knee 50, ankle 8)."""
    mat = new_material(ROOT + "/Materials/M_Nexus_SuitBody")
    mat.set_editor_property("used_with_skeletal_mesh", True)
    ST = unreal.MaterialSamplerType
    # Pre-skinned position and normal exist only in the vertex shader (UE 5.8): pass them through interpolators
    pp_vs = expr(mat, unreal.MaterialExpressionPreSkinnedPosition, -1900, 0)
    pn_vs = expr(mat, unreal.MaterialExpressionPreSkinnedNormal, -1900, 120)
    pp = expr(mat, unreal.MaterialExpressionVertexInterpolator, -1600, 0)
    pn = expr(mat, unreal.MaterialExpressionVertexInterpolator, -1600, 120)
    link(pp_vs, pp, "VS")
    link(pn_vs, pn, "VS")
    uv = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1600, 240)
    fab = tex_obj(mat, "FabricNormal", dt["fabric_n"], ST.SAMPLERTYPE_NORMAL, -1600, 360)
    pan = tex_obj(mat, "PanelNormal", dt["panel_n"], ST.SAMPLERTYPE_NORMAL, -1600, 500)
    msk = tex_obj(mat, "DetailMasks", dt["masks"], ST.SAMPLERTYPE_MASKS, -1600, 640)
    params = [
        ("SuitColor", color(0.008, 0.012, 0.03)), ("PlateColor", color(0.018, 0.024, 0.045)), ("JointColor", color(0.012, 0.013, 0.016)),
        ("GloveColor", color(0.014, 0.016, 0.02)), ("HoodColor", color(0.006, 0.007, 0.009)), ("PipingColor", color(0.05, 0.258, 0.776)),
    ]
    vps = {nm: vparam(mat, nm, v, -1300, 0 + i * 130) for i, (nm, v) in enumerate(params)}
    sps = {nm: sparam(mat, nm, v, -1300, 800 + i * 100) for i, (nm, v) in enumerate((
        ("FabricTiling", 22.0), ("PanelTiling", 6.0), ("PipingIntensity", 2.5), ("HoodGloss", 0.0), ("SuitRoughness", 0.62),
        ("PlateMetallic", 0.55), ("NormalStrength", 1.0)))}
    region = r"""
float3 p = PP;
float ax = abs(p.x);
float arm = step(19.0, ax) * step(98.0, p.z);
float glove = arm * step(44.0, ax);
float forearm = arm * (1.0 - glove) * step(p.z, 124.0);
float elbow = arm * (1.0 - glove) * step(116.0, p.z) * step(p.z, 127.0);
float upper = arm * (1.0 - glove) * (1.0 - forearm);
float leg = (1.0 - arm) * step(p.z, 92.0);
float boot = leg * step(p.z, 15.0);
float knee = leg * (1.0 - boot) * step(43.0, p.z) * step(p.z, 58.0);
float thigh = leg * step(58.0, p.z);
float shin = leg * (1.0 - boot) * (1.0 - knee) * (1.0 - thigh);
float head = (1.0 - arm) * step(153.0, p.z);
float belt = (1.0 - arm) * (1.0 - leg) * step(p.z, 101.0);
float torso = (1.0 - arm) * (1.0 - leg) * (1.0 - head) * (1.0 - belt);
float plate = saturate(forearm * (1.0 - elbow) + shin + thigh * step(0.0, p.y) + torso * step(0.25, PN.y) + boot);
float joint = saturate(elbow + knee + belt);
float seamZ = min(min(min(abs(p.z - 15.0), abs(p.z - 43.0)), min(abs(p.z - 58.0), abs(p.z - 92.0))), min(abs(p.z - 101.0), abs(p.z - 153.0)));
float seamA = arm * min(min(abs(ax - 44.0), abs(p.z - 124.0)), min(abs(p.z - 116.0), abs(p.z - 127.0)));
float seam = 1.0 - smoothstep(0.25, 0.7, (1.0 - arm) * seamZ + arm * seamA);
float side = (1.0 - smoothstep(0.06, 0.13, abs(PN.y))) * step(0.4, PN.x * sign(p.x)) * (leg * (1.0 - boot) + torso);
float pipe = saturate(arm * (1.0 - smoothstep(0.25, 0.55, abs(ax - 42.2)))
          + leg * (1.0 - smoothstep(0.2, 0.45, abs(p.z - 16.2)))
          + (1.0 - arm) * (1.0 - smoothstep(0.2, 0.45, abs(p.z - 97.5))) * step(0.0, p.y)
          + (1.0 - arm) * (1.0 - smoothstep(0.2, 0.4, abs(p.z - 151.0)))
          + side);
"""
    color_code = region + r"""
float3 c = lerp(SuitColor, PlateColor, plate);
c = lerp(c, JointColor, joint);
c = lerp(c, GloveColor, glove);
c = lerp(c, HoodColor, head);
float4 mk = DetailMasks.Sample(DetailMasksSampler, UV * PanelTiling * 0.5);
c *= lerp(1.0, 0.82 + 0.36 * mk.r, 0.6) * (1.0 - 0.35 * mk.b);
c = lerp(c, c * 0.25, seam * (1.0 - pipe));
return c;
"""
    rough_code = region + r"""
float4 mk = DetailMasks.Sample(DetailMasksSampler, UV * PanelTiling * 0.5);
float r = lerp(SuitRoughness, 0.5, plate);
r = lerp(r, 0.7, joint);
r = lerp(r, 0.55, glove);
r = lerp(r, lerp(0.8, 0.12, HoodGloss), head);
r = saturate(r + (mk.r - 0.5) * 0.22 + mk.g * 0.15 * plate);
return r;
"""
    metal_code = region + "return saturate(plate * PlateMetallic + head * HoodGloss * 0.85);"
    emis_code = region + "return PipingColor * pipe * PipingIntensity;"
    normal_code = region + r"""
float2 fz = FabricNormal.Sample(FabricNormalSampler, UV * FabricTiling).rg * 2.0 - 1.0;
float2 pz = PanelNormal.Sample(PanelNormalSampler, UV * PanelTiling).rg * 2.0 - 1.0;
float hard = saturate(plate + glove * 0.6 + joint * 0.5);
float2 xy = lerp(fz * 0.8, pz, hard) * NormalStrength * (1.0 - head * 0.7);
return normalize(float3(xy, sqrt(saturate(1.0 - dot(xy, xy))) + 0.001));
"""
    inputs_common = ["PP", "PN", "UV"]
    def wire(node, extra):
        link(pp, node, "PP")
        link(pn, node, "PN")
        link(uv, node, "UV")
        for nm in extra:
            src = vps.get(nm) or sps.get(nm) or {"FabricNormal": fab, "PanelNormal": pan, "DetailMasks": msk}[nm]
            link(src, node, nm)
    col_in = ["SuitColor", "PlateColor", "JointColor", "GloveColor", "HoodColor", "PanelTiling", "DetailMasks"]
    c_node = custom(mat, color_code, inputs_common + col_in, F3, -700, 0, "SuitColor")
    wire(c_node, col_in)
    r_in = ["SuitRoughness", "HoodGloss", "PanelTiling", "DetailMasks"]
    r_node = custom(mat, rough_code, inputs_common + r_in, F1, -700, 300, "SuitRoughness")
    wire(r_node, r_in)
    m_in = ["PlateMetallic", "HoodGloss"]
    m_node = custom(mat, metal_code, inputs_common + m_in, F1, -700, 500, "SuitMetallic")
    wire(m_node, m_in)
    e_in = ["PipingColor", "PipingIntensity"]
    e_node = custom(mat, emis_code, inputs_common + e_in, F3, -700, 650, "SuitPiping")
    wire(e_node, e_in)
    n_in = ["FabricNormal", "PanelNormal", "FabricTiling", "PanelTiling", "NormalStrength"]
    n_node = custom(mat, normal_code, inputs_common + n_in, F3, -700, 850, "SuitNormal")
    wire(n_node, n_in)
    to_prop(c_node, unreal.MaterialProperty.MP_BASE_COLOR)
    to_prop(r_node, unreal.MaterialProperty.MP_ROUGHNESS)
    to_prop(m_node, unreal.MaterialProperty.MP_METALLIC)
    to_prop(e_node, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    to_prop(n_node, unreal.MaterialProperty.MP_NORMAL)
    finish_material(mat)
    return mat


def build_armor_material(dt):
    """Armour and prop surfaces v2 (ADR-026): the character master's parameters (BaseColor, Metallic, Roughness, Rim),
    plus generated detail applied triplanar in the piece's own frame at its real size: armour panelling with bolts
    and vents, brushed-metal streaks, grunge in the roughness, scratches that show brighter bare metal, and dirt in the
    recesses. The armour pieces are unit meshes stretched per piece, so their UVs cannot carry a texture; object
    position times object scale gives centimetres on every piece. The normal is computed in object space (UDN blend)
    and output in world space."""
    mat = new_material(ROOT + "/Materials/M_Nexus_ArmorPBR")
    mat.set_editor_property("used_with_static_lighting", True)
    mat.set_editor_property("tangent_space_normal", False)
    ST = unreal.MaterialSamplerType
    lp = expr(mat, unreal.MaterialExpressionLocalPosition, -1700, 0)
    nws = expr(mat, unreal.MaterialExpressionVertexNormalWS, -1700, 120)
    n_local = expr(mat, unreal.MaterialExpressionTransform, -1450, 120,
                   transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
                   transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
    link(nws, n_local, "")
    axes = []
    for i, v in enumerate(((1, 0, 0), (0, 1, 0), (0, 0, 1))):
        c3 = expr(mat, unreal.MaterialExpressionConstant3Vector, -1700, 260 + i * 110, constant=color(*v))
        t = expr(mat, unreal.MaterialExpressionTransform, -1450, 260 + i * 110,
                 transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
                 transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        link(c3, t, "")
        axes.append(t)
    pan = tex_obj(mat, "PanelNormal", dt["panel_n"], ST.SAMPLERTYPE_NORMAL, -1700, 600)
    brs = tex_obj(mat, "BrushedNormal", dt["brushed_n"], ST.SAMPLERTYPE_NORMAL, -1700, 740)
    msk = tex_obj(mat, "DetailMasks", dt["masks"], ST.SAMPLERTYPE_MASKS, -1700, 880)
    base = vparam(mat, "BaseColor", color(0.05, 0.06, 0.08), -1200, 0)
    metal = sparam(mat, "Metallic", 0.7, -1200, 150)
    rough = sparam(mat, "Roughness", 0.4, -1200, 250)
    rim_c = vparam(mat, "RimColor", color(0.06, 0.32, 1.0), -1200, 350)
    rim_s = sparam(mat, "RimStrength", 0.25, -1200, 500)
    psize = sparam(mat, "PanelSize", 60.0, -1200, 600)
    bmix = sparam(mat, "Brushed", 0.35, -1200, 700)
    wear = sparam(mat, "Wear", 0.5, -1200, 800)
    nstr = sparam(mat, "DetailStrength", 1.0, -1200, 900)
    tri = r"""
float3 sc = float3(length(AX), length(AY), length(AZ));
float3 p = LP * sc / max(PanelSize, 1.0);
float3 nl = normalize(NL * sc);
float3 w = pow(abs(nl), 4.0);
w /= max(w.x + w.y + w.z, 1e-4);
"""
    # The triplanar mask lookup runs once (ArmorMasks) and feeds colour, roughness and metallic; three separate
    # lookups cost 9 texture samples per pixel (performance follow-up, 2026-11-29)
    mask_code = tri + r"""
return DetailMasks.Sample(DetailMasksSampler, p.zy) * w.x + DetailMasks.Sample(DetailMasksSampler, p.xz) * w.y + DetailMasks.Sample(DetailMasksSampler, p.xy) * w.z;
"""
    color_code = r"""
float4 mk = MK;
float3 c = Base * (0.86 + 0.28 * mk.r) * (1.0 - 0.45 * mk.b);
float bare = saturate(mk.g * 1.6 * Wear);
float3 metalBare = float3(0.55, 0.57, 0.6);
return lerp(c, metalBare, bare);
"""
    rough_code = r"""
float4 mk = MK;
return saturate(Rough + (mk.r - 0.5) * 0.25 + mk.b * 0.2 - mk.g * Wear * 0.15);
"""
    metal_code = r"""
float4 mk = MK;
return saturate(Metal + mk.g * Wear * 0.8);
"""
    normal_code = tri + r"""
float2 tx = lerp(PanelNormal.Sample(PanelNormalSampler, p.zy).rg, BrushedNormal.Sample(BrushedNormalSampler, p.zy * 2.0).rg, Brushed) * 2.0 - 1.0;
float2 ty = lerp(PanelNormal.Sample(PanelNormalSampler, p.xz).rg, BrushedNormal.Sample(BrushedNormalSampler, p.xz * 2.0).rg, Brushed) * 2.0 - 1.0;
float2 tz = lerp(PanelNormal.Sample(PanelNormalSampler, p.xy).rg, BrushedNormal.Sample(BrushedNormalSampler, p.xy * 2.0).rg, Brushed) * 2.0 - 1.0;
tx *= Strength; ty *= Strength; tz *= Strength;
float3 nx = float3(nl.x, tx.y + nl.y, tx.x + nl.z);
float3 ny = float3(ty.x + nl.x, nl.y, ty.y + nl.z);
float3 nz = float3(tz.x + nl.x, tz.y + nl.y, nl.z);
float3 n = normalize(nx * w.x + ny * w.y + nz * w.z);
float3 world = n.x * AX / max(sc.x, 1e-4) + n.y * AY / max(sc.y, 1e-4) + n.z * AZ / max(sc.z, 1e-4);
return normalize(world);
"""
    rim_code = r"""
return RimColor * pow(1.0 - saturate(dot(normalize(NW), normalize(V))), 3.5) * RimStrength;
"""
    cv = expr(mat, unreal.MaterialExpressionCameraVectorWS, -1200, 1000)
    common = ["LP", "NL", "AX", "AY", "AZ", "PanelSize"]
    def wire(node, extra):
        link(lp, node, "LP")
        link(n_local, node, "NL")
        for t, nm in zip(axes, ("AX", "AY", "AZ")):
            link(t, node, nm)
        link(psize, node, "PanelSize")
        for nm, src in extra:
            link(src, node, nm)
    mk_node = custom(mat, mask_code, common + ["DetailMasks"], unreal.CustomMaterialOutputType.CMOT_FLOAT4, -900, 0, "ArmorMasks")
    wire(mk_node, (("DetailMasks", msk),))
    c_node = custom(mat, color_code, ["MK", "Base", "Wear"], F3, -600, 0, "ArmorColor")
    for nm, src in (("MK", mk_node), ("Base", base), ("Wear", wear)):
        link(src, c_node, nm)
    r_node = custom(mat, rough_code, ["MK", "Rough", "Wear"], F1, -600, 250, "ArmorRoughness")
    for nm, src in (("MK", mk_node), ("Rough", rough), ("Wear", wear)):
        link(src, r_node, nm)
    m_node = custom(mat, metal_code, ["MK", "Metal", "Wear"], F1, -600, 450, "ArmorMetallic")
    for nm, src in (("MK", mk_node), ("Metal", metal), ("Wear", wear)):
        link(src, m_node, nm)
    n_node = custom(mat, normal_code, common + ["PanelNormal", "BrushedNormal", "Brushed", "Strength"], F3, -600, 650, "ArmorNormal")
    wire(n_node, (("PanelNormal", pan), ("BrushedNormal", brs), ("Brushed", bmix), ("Strength", nstr)))
    e_node = custom(mat, rim_code, ["NW", "V", "RimColor", "RimStrength"], F3, -600, 900, "ArmorRim")
    link(nws, e_node, "NW")
    link(cv, e_node, "V")
    link(rim_c, e_node, "RimColor")
    link(rim_s, e_node, "RimStrength")
    to_prop(c_node, unreal.MaterialProperty.MP_BASE_COLOR)
    to_prop(r_node, unreal.MaterialProperty.MP_ROUGHNESS)
    to_prop(m_node, unreal.MaterialProperty.MP_METALLIC)
    to_prop(n_node, unreal.MaterialProperty.MP_NORMAL)
    to_prop(e_node, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish_material(mat)
    return mat


def build_char_baked_material(dt, masks):
    """Character master for the Blender-built skinned meshes (ADR-028). UV0 carries an atlas with baked masks
    (R ambient occlusion, G bevelled-edge mask, B cavity), so the detail sticks to the skinned surface: painted
    and bare metal at the edges (Wear), occlusion between plates and suit, a tiling detail normal (brushed metal or
    fabric) and the rim of the other character materials."""
    mat = new_material(ROOT + "/Materials/M_Nexus_CharBaked")
    mat.set_editor_property("used_with_skeletal_mesh", True)
    ST = unreal.MaterialSamplerType
    uv = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1500, 0)
    mk_t = tex_obj(mat, "Masks", masks, ST.SAMPLERTYPE_MASKS, -1500, 150)
    dn_t = tex_obj(mat, "DetailNormal", dt["brushed_n"], ST.SAMPLERTYPE_NORMAL, -1500, 300)
    gr_t = tex_obj(mat, "DetailMasks", dt["masks"], ST.SAMPLERTYPE_MASKS, -1500, 450)
    base = vparam(mat, "BaseColor", color(0.5, 0.5, 0.5), -1200, 0)
    edge_c = vparam(mat, "EdgeColor", color(0.62, 0.64, 0.68), -1200, 150)
    metal = sparam(mat, "Metallic", 0.8, -1200, 300)
    rough = sparam(mat, "Roughness", 0.35, -1200, 400)
    wear = sparam(mat, "Wear", 0.3, -1200, 500)
    aos = sparam(mat, "AOStrength", 1.0, -1200, 600)
    cvs = sparam(mat, "CavityStrength", 0.7, -1200, 700)
    dts = sparam(mat, "DetailStrength", 0.5, -1200, 800)
    dtt = sparam(mat, "DetailTiling", 14.0, -1200, 900)
    grt = sparam(mat, "GrungeTiling", 3.0, -1200, 1000)
    rim_c = vparam(mat, "RimColor", color(0.06, 0.32, 1.0), -1200, 1100)
    rim_s = sparam(mat, "RimStrength", 0.03, -1200, 1250)
    mask_code = """
float3 m = Masks.Sample(MasksSampler, UV).rgb;
float g = DetailMasks.Sample(DetailMasksSampler, UV * GrungeTiling).r;
return float4(m, g);
"""
    color_code = """
float4 mk = MK;
float ao = lerp(1.0, mk.r, AOStrength);
float cav = lerp(1.0, mk.b, CavityStrength);
float3 c = Base * ao * cav * (0.88 + 0.24 * mk.a);
float bare = saturate(mk.g * Wear * 1.4);
return lerp(c, EdgeColor * ao, bare);
"""
    rough_code = """
float4 mk = MK;
return saturate(Rough + (mk.a - 0.5) * 0.18 + (1.0 - mk.b) * 0.25 - mk.g * Wear * 0.12);
"""
    metal_code = "return saturate(Metal + MK.g * Wear * 0.7);"
    ao_code = """
float4 mk = MK;
return lerp(1.0, mk.r, AOStrength) * lerp(1.0, mk.b, CavityStrength);
"""
    normal_code = """
float2 t = (DetailNormal.Sample(DetailNormalSampler, UV * DetailTiling).rg * 2.0 - 1.0) * Strength;
return normalize(float3(t, 1.0));
"""
    rim_code = """
return RimColor * pow(1.0 - saturate(dot(normalize(NW), normalize(V))), 3.5) * RimStrength;
"""
    mk_node = custom(mat, mask_code, ["UV", "Masks", "DetailMasks", "GrungeTiling"], unreal.CustomMaterialOutputType.CMOT_FLOAT4, -900, 0, "CharMasks")
    for src, nm in ((uv, "UV"), (mk_t, "Masks"), (gr_t, "DetailMasks"), (grt, "GrungeTiling")):
        link(src, mk_node, nm)
    c_node = custom(mat, color_code, ["MK", "Base", "EdgeColor", "Wear", "AOStrength", "CavityStrength"], F3, -600, 0, "CharColor")
    for src, nm in ((mk_node, "MK"), (base, "Base"), (edge_c, "EdgeColor"), (wear, "Wear"), (aos, "AOStrength"), (cvs, "CavityStrength")):
        link(src, c_node, nm)
    r_node = custom(mat, rough_code, ["MK", "Rough", "Wear"], F1, -600, 250, "CharRoughness")
    for src, nm in ((mk_node, "MK"), (rough, "Rough"), (wear, "Wear")):
        link(src, r_node, nm)
    m_node = custom(mat, metal_code, ["MK", "Metal", "Wear"], F1, -600, 400, "CharMetallic")
    for src, nm in ((mk_node, "MK"), (metal, "Metal"), (wear, "Wear")):
        link(src, m_node, nm)
    a_node = custom(mat, ao_code, ["MK", "AOStrength", "CavityStrength"], F1, -600, 550, "CharAO")
    for src, nm in ((mk_node, "MK"), (aos, "AOStrength"), (cvs, "CavityStrength")):
        link(src, a_node, nm)
    n_node = custom(mat, normal_code, ["UV", "DetailNormal", "DetailTiling", "Strength"], F3, -600, 700, "CharNormal")
    for src, nm in ((uv, "UV"), (dn_t, "DetailNormal"), (dtt, "DetailTiling"), (dts, "Strength")):
        link(src, n_node, nm)
    nws = expr(mat, unreal.MaterialExpressionVertexNormalWS, -900, 900)
    cv = expr(mat, unreal.MaterialExpressionCameraVectorWS, -900, 1000)
    e_node = custom(mat, rim_code, ["NW", "V", "RimColor", "RimStrength"], F3, -600, 900, "CharRim")
    for src, nm in ((nws, "NW"), (cv, "V"), (rim_c, "RimColor"), (rim_s, "RimStrength")):
        link(src, e_node, nm)
    to_prop(c_node, unreal.MaterialProperty.MP_BASE_COLOR)
    to_prop(r_node, unreal.MaterialProperty.MP_ROUGHNESS)
    to_prop(m_node, unreal.MaterialProperty.MP_METALLIC)
    to_prop(a_node, unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    to_prop(n_node, unreal.MaterialProperty.MP_NORMAL)
    to_prop(e_node, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish_material(mat)
    return mat


BLENDER_HERO = ROOT + "/Characters/Player/SKM_Nexus_Hero"
BLENDER_ROBOT = ROOT + "/Characters/Enemies/SKM_Nexus_Robot"


def build_blender_characters(m, dt):
    """Materials for the Blender-built hero and robot (ADR-028), assigned to their skeletal meshes by slot name.
    The meshes come from Scripts/Editor/import_characters.py; without them nothing changes (the data asset keeps the
    mannequin with the Geometry Script armour)."""
    if not (EAL.does_asset_exist(BLENDER_HERO) and EAL.does_asset_exist(BLENDER_ROBOT)):
        log("Blender characters not imported; skipped")
        return False
    TC = unreal.TextureCompressionSettings
    g = unreal.TextureGroup.TEXTUREGROUP_CHARACTER
    dest = ROOT + "/Characters/Textures"
    t_suit = import_texture("Characters/Hero/T_Hero_Suit_M.png", dest, "T_Hero_Suit_M", False, TC.TC_MASKS, g, False)
    t_armor = import_texture("Characters/Hero/T_Hero_Armor_M.png", dest, "T_Hero_Armor_M", False, TC.TC_MASKS, g, False)
    t_robot = import_texture("Characters/Robot/T_Robot_M.png", dest, "T_Robot_M", False, TC.TC_MASKS, g, False)
    CB = build_char_baked_material(dt, t_armor)
    mi = ROOT + "/Materials/Instances/"
    AZ = color(0.06, 0.32, 1.0)
    hero = {
        "Suit": material_instance(mi + "MI_HeroB_Suit", CB, {"BaseColor": color(0.007, 0.010, 0.022), "EdgeColor": color(0.03, 0.05, 0.11), "RimColor": AZ},
                                  {"Metallic": 0.0, "Roughness": 0.7, "Wear": 0.0, "AOStrength": 1.0, "CavityStrength": 0.6, "DetailStrength": 0.9,
                                   "DetailTiling": 22.0, "RimStrength": 0.012}, {"Masks": t_suit, "DetailNormal": dt["fabric_n"]}),
        "ArmorSilver": material_instance(mi + "MI_HeroB_Silver", CB, {"BaseColor": color(0.55, 0.59, 0.67), "EdgeColor": color(0.82, 0.84, 0.88), "RimColor": AZ},
                                         {"Metallic": 0.9, "Roughness": 0.32, "Wear": 0.25, "DetailStrength": 0.45, "DetailTiling": 16.0, "RimStrength": 0.03},
                                         {"Masks": t_armor, "DetailNormal": dt["brushed_n"]}),
        "ArmorNavy": material_instance(mi + "MI_HeroB_Navy", CB, {"BaseColor": color(0.018, 0.036, 0.095), "EdgeColor": color(0.5, 0.53, 0.58), "RimColor": AZ},
                                       {"Metallic": 0.55, "Roughness": 0.36, "Wear": 0.45, "DetailStrength": 0.3, "DetailTiling": 16.0, "RimStrength": 0.04},
                                       {"Masks": t_armor, "DetailNormal": dt["brushed_n"]}),
        "Trim": material_instance(mi + "MI_HeroB_Trim", CB, {"BaseColor": color(0.07, 0.075, 0.09), "EdgeColor": color(0.6, 0.62, 0.66), "RimColor": AZ},
                                  {"Metallic": 1.0, "Roughness": 0.3, "Wear": 0.3, "DetailStrength": 0.4, "DetailTiling": 18.0, "RimStrength": 0.02},
                                  {"Masks": t_armor, "DetailNormal": dt["brushed_n"]}),
        "Visor": material_instance(mi + "MI_HeroB_Visor", CB, {"BaseColor": color(0.004, 0.006, 0.01), "EdgeColor": color(0.02, 0.03, 0.05), "RimColor": AZ},
                                   {"Metallic": 0.0, "Roughness": 0.05, "Wear": 0.0, "DetailStrength": 0.0, "CavityStrength": 0.3, "RimStrength": 0.35},
                                   {"Masks": t_armor}),
        "Energy": m["energy_azure"],
    }
    RED = color(1.0, 0.2, 0.1)
    robot = {
        "Shell": material_instance(mi + "MI_RobotB_Shell", CB, {"BaseColor": color(0.64, 0.65, 0.68), "EdgeColor": color(0.42, 0.44, 0.47), "RimColor": RED},
                                   {"Metallic": 0.1, "Roughness": 0.34, "Wear": 0.45, "DetailStrength": 0.2, "DetailTiling": 12.0, "RimStrength": 0.02},
                                   {"Masks": t_robot, "DetailNormal": dt["panel_n"]}),
        "Frame": material_instance(mi + "MI_RobotB_Frame", CB, {"BaseColor": color(0.032, 0.033, 0.037), "EdgeColor": color(0.35, 0.36, 0.38), "RimColor": RED},
                                   {"Metallic": 0.8, "Roughness": 0.45, "Wear": 0.3, "DetailStrength": 0.4, "DetailTiling": 12.0, "RimStrength": 0.03},
                                   {"Masks": t_robot, "DetailNormal": dt["brushed_n"]}),
        "Joint": material_instance(mi + "MI_RobotB_Joint", CB, {"BaseColor": color(0.2, 0.2, 0.21), "EdgeColor": color(0.7, 0.71, 0.73), "RimColor": RED},
                                   {"Metallic": 1.0, "Roughness": 0.28, "Wear": 0.25, "DetailStrength": 0.5, "DetailTiling": 14.0, "RimStrength": 0.02},
                                   {"Masks": t_robot, "DetailNormal": dt["brushed_n"]}),
        "RedPaint": material_instance(mi + "MI_RobotB_RedPaint", CB, {"BaseColor": color(0.44, 0.034, 0.03), "EdgeColor": color(0.5, 0.5, 0.52), "RimColor": RED},
                                      {"Metallic": 0.1, "Roughness": 0.4, "Wear": 0.5, "DetailStrength": 0.1, "RimStrength": 0.0},
                                      {"Masks": t_robot, "DetailNormal": dt["panel_n"]}),
        "RedEnergy": m["energy_red"],
    }
    for path, slots in ((BLENDER_HERO, hero), (BLENDER_ROBOT, robot)):
        mesh = unreal.load_asset(path)
        # Editing the structs returned by get_editor_property changes copies: build a new slot list instead
        new = []
        for sm in mesh.get_editor_property("materials"):
            name = str(sm.get_editor_property("material_slot_name"))
            if name not in slots:
                unreal.log_error("NEXUS_BUILD {}: no material for slot {}".format(path, name))
            try:
                ns = unreal.SkeletalMaterial(material_interface=slots.get(name), material_slot_name=name,
                                             imported_material_slot_name=name)
            except Exception:  # noqa: BLE001  (the imported name is read-only in some versions)
                ns = unreal.SkeletalMaterial()
                ns.set_editor_property("material_interface", slots.get(name))
                ns.set_editor_property("material_slot_name", name)
            new.append(ns)
        mesh.modify()
        mesh.set_editor_property("materials", new)
        EAL.save_loaded_asset(mesh)
        got = [m.get_editor_property("material_interface").get_name() if m.get_editor_property("material_interface") else None
               for m in unreal.load_asset(path).get_editor_property("materials")]
        log("{}: slots now {}".format(path.rsplit("/", 1)[1], got))
    return True


def build_campaign_props(m):
    """Props for the campaign sectors (ADR-024): a corrugated cargo container, an industrial tank, a pipe rack and a
    cryo pod. All from Geometry Script primitives like the rest of the kit; materials from the style guide palette
    (graphite, steel, panel white, limited amber, azure energy). Container paint varies per placement through slot 0."""
    ind = ROOT + "/Environment/Industrial/"
    mi = ROOT + "/Materials/Instances/"
    A = m.get("armor_pbr") or m["character"]
    m["container_navy"] = material_instance(mi + "MI_Prop_ContainerNavy", A, {"BaseColor": color(0.03, 0.05, 0.1)},
                                            {"Metallic": 0.55, "Roughness": 0.5, "PanelSize": 90.0, "Brushed": 0.0, "Wear": 0.45, "RimStrength": 0.02})
    m["container_amber"] = material_instance(mi + "MI_Prop_ContainerAmber", A, {"BaseColor": color(0.42, 0.2, 0.04)},
                                             {"Metallic": 0.45, "Roughness": 0.55, "PanelSize": 90.0, "Brushed": 0.0, "Wear": 0.5, "RimStrength": 0.0})
    m["container_white"] = material_instance(mi + "MI_Prop_ContainerWhite", A, {"BaseColor": color(0.45, 0.47, 0.52)},
                                             {"Metallic": 0.35, "Roughness": 0.5, "PanelSize": 90.0, "Brushed": 0.0, "Wear": 0.4, "RimStrength": 0.0})
    m["container_graphite"] = material_instance(mi + "MI_Prop_ContainerGraphite", A, {"BaseColor": color(0.035, 0.038, 0.045)},
                                                {"Metallic": 0.6, "Roughness": 0.45, "PanelSize": 90.0, "Brushed": 0.1, "Wear": 0.4, "RimStrength": 0.0})
    steel = m["char_steel"]
    out = {}

    # Cargo container 244 (X) x 600 (Y) x 259 (Z): corrugated long walls (ribs every 30 cm), corner posts, top and
    # bottom rails, cross members on the roof, double doors with four locking bars at the +Y end.
    # Slots: 0 paint, 1 steel, 2 warning
    c = dm()
    add(c, part_box(236, 592, 251, 0, 1.5), (0, 0, 129.5))
    for sx in (-1, 1):
        for i in range(19):
            y = -270 + i * 30
            add(c, part_box(4, 14, 225, 0, 1.0), (sx * 119, y, 129.5))
    for i in range(10):
        add(c, part_box(220, 8, 4, 0, 1.0), (0, -270 + i * 60, 258))
    for sx in (-1, 1):
        for sy in (-1, 1):
            add(c, part_box(16, 16, 259, 1, 2.0), (sx * 114, sy * 292, 129.5))
        add(c, part_box(10, 600, 14, 1, 1.5), (sx * 117, 0, 7))
        add(c, part_box(10, 600, 12, 1, 1.5), (sx * 117, 0, 253))
    for sy in (-1, 1):
        add(c, part_box(244, 10, 14, 1, 1.5), (0, sy * 297, 7))
        add(c, part_box(244, 10, 12, 1, 1.5), (0, sy * 297, 253))
    add(c, part_box(3, 1, 236, 1), (0, 300.5, 129.5))
    for x in (-80, -30, 30, 80):
        add(c, part_cyl(2.5, 236, 8, 1), (x, 302, 129.5))
        add(c, part_box(10, 4, 8, 1, 0.5), (x, 302, 60))
        add(c, part_box(10, 4, 8, 1, 0.5), (x, 302, 200))
    add(c, part_box(200, 2, 8, 2), (0, -300.5, 220))
    out["container"] = save_mesh(c, ind + "SM_Container_600", [m["container_navy"], steel, m["warning"]], 64, "box")

    # Industrial tank: r 150, 600 high, three hoop bands, domed top with a hatch, a skirt, a ladder and an azure level
    # gauge strip. Slots: 0 panel white, 1 steel, 2 energy, 3 graphite
    t = dm()
    add(t, part_cyl(150, 520, 32, 0, 0, BASE), (0, 0, 40))
    add(t, part_cyl(156, 40, 32, 3, 0, BASE), (0, 0, 0))
    dome = part_sphere(150, 10, 32, 0)
    add(t, dome, (0, 0, 560), (0, 0, 0), (1, 1, 0.35))
    for z in (140, 300, 460):
        add(t, part_cyl(153, 10, 32, 1, 0, CENTER), (0, 0, z))
    add(t, part_cyl(30, 16, 16, 1, 0, BASE), (0, 0, 606))
    for sy in (-1, 1):
        add(t, part_box(4, 4, 560, 1), (156, sy * 22, 300))
    for z in range(60, 580, 35):
        add(t, part_box(4, 44, 3, 1), (156, 0, z))
    add(t, part_box(3, 6, 380, 2), (-151.5, 0, 260))
    out["tank"] = save_mesh(t, ind + "SM_Tank", [m["char_panel"], steel, m["energy_cyan"], m["char_frame"]], 128)

    # Pipe rack 800 long (Y): three pipes (r 22, 16, 12) on two portal frames 320 high, flanges every 200.
    # Slots: 0 steel, 1 graphite, 2 warning
    pr = dm()
    for y in (-320, 320):
        for sx in (-1, 1):
            add(pr, part_box(20, 20, 320, 1, 1.5), (sx * 90, y, 160))
        add(pr, part_box(200, 20, 16, 1, 1.5), (0, y, 312))
        add(pr, part_box(200, 6, 8, 2), (0, y + 13, 312))
    for x, r in ((-50, 22), (0, 16), (45, 12)):
        add(pr, part_cyl(r, 800, 16, 0), (x, 0, 320 + r + 4), (0, 0, 90))
        for y in range(-400, 401, 200):
            add(pr, part_cyl(r + 4, 6, 16, 0), (x, y, 320 + r + 4), (0, 0, 90))
    out["pipe_rack"] = save_mesh(pr, ind + "SM_PipeRack_800", [steel, m["char_frame"], m["warning"]], 64)

    # Cryo pod: a 240 high capsule on a base: graphite plinth, steel collar rings, a frosted glass cylinder with a dark
    # occupant silhouette inside, a cap with an azure status ring and a control strip. Slots: 0 graphite, 1 glass, 2 energy,
    # 3 steel, 4 panel white
    cp = dm()
    add(cp, part_cyl(72, 30, 24, 0, 2.0, BASE), (0, 0, 0))
    add(cp, part_cyl(64, 12, 24, 3, 0, BASE), (0, 0, 30))
    add(cp, part_cyl(52, 170, 24, 1, 0, BASE), (0, 0, 42))
    add(cp, part_cyl(20, 150, 12, 0, 0, BASE), (0, 0, 50))
    add(cp, part_sphere(16, 8, 12, 0), (0, 0, 205))
    add(cp, part_cyl(64, 14, 24, 3, 0, BASE), (0, 0, 212))
    add(cp, part_cyl(56, 18, 24, 4, 1.0, BASE), (0, 0, 226))
    add(cp, part_torus(57, 2.0, 32, 6, 2), (0, 0, 236))
    add(cp, part_box(6, 30, 90, 4, 0.5), (0, 66, 80))
    add(cp, part_box(1.5, 20, 60, 2), (0, 69.5, 85))
    out["cryo_pod"] = save_mesh(cp, ind + "SM_CryoPod", [m["char_frame"], m["glass"], m["energy_cyan"], steel, m["char_panel"]], 64, "box")

    log("campaign props: {}".format(", ".join(sorted(out))))
    return out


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


def bevel(mesh, dist, mat=0):
    if dist > 0:
        b = unreal.GeometryScriptMeshBevelOptions()
        b.bevel_distance = dist
        unreal.GeometryScript_MeshModeling.apply_mesh_polygroup_bevel(mesh, b)
        if mat:
            # The bevel gives its new chamfer faces material ID 0 (the original faces keep theirs), so until
            # 2026-11-27 chamfers rendered in the mesh's first material, e.g. navy edges on the steel crate corners
            api(MATS, "RemapMaterialIDs")(mesh, 0, mat)


def part_box(dx, dy, dz, mat=0, bev=0.0):
    p = dm()
    GP.append_box(p, popt(mat), T(), dx, dy, dz, 0, 0, 0, CENTER)
    bevel(p, bev, mat)
    return checked(p, mat, "box {}x{}x{} bevel {}".format(dx, dy, dz, bev))


def part_cyl(radius, height, steps=16, mat=0, bev=0.0, origin=CENTER):
    p = dm()
    GP.append_cylinder(p, popt(mat), T(), radius, height, steps, 0, True, origin)
    bevel(p, bev, mat)
    return checked(p, mat, "cylinder r{} h{} bevel {}".format(radius, height, bev))


def part_cone(r0, r1, height, steps=16, mat=0):
    p = dm()
    GP.append_cone(p, popt(mat), T(), r0, r1, height, steps, 1, True, BASE)
    return checked(p, mat, "cone")


MATS = getattr(unreal, "GeometryScript_MeshMaterialFunctions", None) or unreal.GeometryScript_Materials
# The list-utility library's Python name differs between engine versions: find it by the function it provides
LIST_TO_ARRAY = next(api(getattr(unreal, n), "ConvertIndexListToArray") for n in dir(unreal)
                     if n.startswith("GeometryScript") and "List" in n and
                     any(a.replace("_", "").lower() == "convertindexlisttoarray" for a in dir(getattr(unreal, n))))


def triangle_material_ids(mesh):
    result = api(MATS, "GetAllTriangleMaterialIDs")(mesh)
    ids = next(r for r in (result if isinstance(result, tuple) else (result,)) if isinstance(r, unreal.GeometryScriptIndexList))
    return LIST_TO_ARRAY(ids)


def checked(p, mat, kind):
    """Every primitive must carry the material ID it was built with. AppendTorus ignores it in UE 5.8 (see part_torus),
    which no capture review caught in three art phases (A to C)."""
    ids = sorted(set(triangle_material_ids(p)))
    if ids != [mat]:
        unreal.log_warning("NEXUS_BUILD {} part has material IDs {} instead of only {}".format(kind, ids, mat))
    return p


def part_torus(major, minor, msteps=32, nsteps=8, mat=0):
    p = dm()
    GP.append_torus(p, popt(mat), T(), unreal.GeometryScriptRevolveOptions(), major, minor, msteps, nsteps, CENTER)
    if mat:
        # AppendTorus ignores PrimitiveOptions.MaterialID in UE 5.8: until 2026-11-27 every torus came out in slot 0,
        # so the azure rings (reactor lips, halo edge, tower rings) rendered in the mesh's first material.
        api(MATS, "RemapMaterialIDs")(p, 0, mat)
    return checked(p, mat, "torus")


def part_sphere(radius, phi=12, theta=20, mat=0, flip=False):
    p = dm()
    GP.append_sphere_lat_long(p, popt(mat, flip), T(), radius, phi, theta, CENTER)
    return checked(p, mat, "sphere")


def part_disc(radius, steps=48, mat=0):
    p = dm()
    GP.append_disc(p, popt(mat), T(), radius, steps, 0, 0.0, 360.0, 0.0)
    return checked(p, mat, "disc")


def part_wedge(length, height, width, mat=0):
    """Triangular fin in XZ, extruded along Y"""
    p = dm()
    poly = [unreal.Vector2D(-length * 0.5, 0.0), unreal.Vector2D(length * 0.5, 0.0), unreal.Vector2D(-length * 0.3, height)]
    GP.append_simple_extrude_polygon(p, popt(mat), T(rot=(0, 0, 90)), poly, width, 0, True, CENTER)
    return checked(p, mat, "wedge")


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


def check_material_slots(mesh, path, materials):
    """Warns when triangles use a material ID beyond the mesh's declared slot list (they would render with the
    engine's default material). Unused slots are fine: skyline pieces share one 4-slot palette."""
    extra = sorted(set(i for i in triangle_material_ids(mesh) if i >= len(materials)))
    if extra:
        unreal.log_warning("NEXUS_BUILD {}: triangles use undeclared material IDs {}".format(path.rsplit("/", 1)[-1], extra))


def save_mesh(mesh, path, materials, lightmap=64, collision="complex"):
    """collision: 'complex' (complex-as-simple), 'box' (simple box), 'none'"""
    check_material_slots(mesh, path, materials)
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
    tex = build_planet_textures()
    m["sky"] = build_sky_material(tex)
    m["windows"] = build_windows_material()
    m["planet"] = build_planet_material(tex)
    m["planet_atmo"] = build_planet_atmo_material()
    dt = build_detail_textures()
    m["armor_pbr"] = build_armor_material(dt)
    m["suit_body"] = build_suit_body_material(dt)

    mi = ROOT + "/Materials/Instances/"
    S = m["surface"]
    # Style guide (docs/art/STYLE_GUIDE.md): white panels in graphite frames, azure energy, yellow warnings
    m["graphite"] = material_instance(mi + "MI_Env_Graphite", S, {"BaseColor": color(0.016, 0.020, 0.033)}, {"Metallic": 0.75, "Roughness": 0.4, "PanelSize": 200})
    m["panel"] = material_instance(mi + "MI_Env_Panel", S, {"BaseColor": color(0.61, 0.644, 0.738)}, {"Metallic": 0.1, "Roughness": 0.45, "PanelSize": 200, "LineDarken": 0.25, "Variation": 0.1})
    # Panel white with the skyline's faint city uplight (like FacadeGlow), for skyline parts seen from below: the spire
    # halo's unlit underside read as navy, and glossy surfaces nearby reflected it as dark blotches (review, 2026-11-27)
    m["panel_glow"] = material_instance(mi + "MI_Env_PanelGlow", S, {"BaseColor": color(0.61, 0.644, 0.738), "EmissiveColor": color(0.61, 0.644, 0.738)},
                                        {"Metallic": 0.1, "Roughness": 0.45, "PanelSize": 200, "LineDarken": 0.25, "Variation": 0.1, "EmissiveStrength": 0.09})
    m["steel"] = material_instance(mi + "MI_Env_Steel", S, {"BaseColor": color(0.319, 0.314, 0.402)}, {"Metallic": 0.95, "Roughness": 0.3, "PanelSize": 100, "LineDarken": 0.45})
    m["stone"] = material_instance(mi + "MI_Env_Stone", S, {"BaseColor": color(0.07, 0.075, 0.105)}, {"Metallic": 0.4, "Roughness": 0.55, "PanelSize": 60, "LineDarken": 0.55, "Variation": 0.45})
    m["glass_env"] = material_instance(mi + "MI_Env_Glass", S, {"BaseColor": color(0.022, 0.032, 0.063), "EmissiveColor": color(0.03, 0.12, 0.4)},
                                       {"Metallic": 0.9, "Roughness": 0.08, "PanelSize": 1000, "LineDarken": 0.0, "Variation": 0.0, "EmissiveStrength": 0.12})
    m["concrete"] = material_instance(mi + "MI_Env_Concrete", S, {"BaseColor": color(0.10, 0.105, 0.115)}, {"Metallic": 0.0, "Roughness": 0.82, "PanelSize": 400, "LineDarken": 0.35})
    m["floor"] = material_instance(mi + "MI_Env_Floor", S, {"BaseColor": color(0.022, 0.026, 0.034)}, {"Metallic": 0.55, "Roughness": 0.2, "PanelSize": 200, "LineDarken": 0.7, "Variation": 0.1})
    # Campaign sector floors (ADR-024): the district's glossy floor gives each 2 m panel a random roughness offset of
    # +-0.09 around 0.2, so on the sectors' wide open decks every other panel mirrors the bright sky (a checkerboard).
    # Satin keeps the panels and dark tone with a much smaller gloss spread.
    m["floor_satin"] = material_instance(mi + "MI_Env_FloorSatin", S, {"BaseColor": color(0.024, 0.028, 0.036)}, {"Metallic": 0.45, "Roughness": 0.42, "PanelSize": 200, "LineDarken": 0.65, "Variation": 0.06})
    m["warning"] = material_instance(mi + "MI_Env_Warning", S, {"BaseColor": color(0.651, 0.451, 0.087)}, {"Metallic": 0.1, "Roughness": 0.5, "PanelSize": 1000, "LineDarken": 0.0, "Variation": 0.05})
    C = m["character"]
    m["hero_suit"] = material_instance(mi + "MI_Char_HeroSuit", C, {"BaseColor": color(0.008, 0.012, 0.03), "RimColor": color(0.06, 0.32, 1.0)}, {"Metallic": 0.3, "Roughness": 0.6, "RimStrength": 0.05})
    m["hero_armor"] = material_instance(mi + "MI_Char_HeroArmor", m["armor_pbr"], {"BaseColor": color(0.50, 0.55, 0.64), "RimColor": color(0.12, 0.40, 1.0)}, {"Metallic": 0.85, "Roughness": 0.44, "RimStrength": 0.03, "PanelSize": 40.0, "Brushed": 0.6, "Wear": 0.35, "DetailStrength": 1.0})
    m["hero_armor_dark"] = material_instance(mi + "MI_Char_HeroArmorDark", m["armor_pbr"], {"BaseColor": color(0.02, 0.04, 0.10)}, {"Metallic": 0.7, "Roughness": 0.42, "RimStrength": 0.04, "PanelSize": 50.0, "Brushed": 0.2, "Wear": 0.5, "DetailStrength": 1.0})
    m["robot_shell"] = material_instance(mi + "MI_Char_RobotShell", m["armor_pbr"], {"BaseColor": color(0.60, 0.61, 0.64), "RimColor": color(1.0, 0.2, 0.1)}, {"Metallic": 0.35, "Roughness": 0.38, "RimStrength": 0.03, "PanelSize": 45.0, "Brushed": 0.1, "Wear": 0.7, "DetailStrength": 1.0})
    m["robot_frame"] = material_instance(mi + "MI_Char_RobotFrame", m["armor_pbr"], {"BaseColor": color(0.03, 0.03, 0.035)}, {"Metallic": 0.8, "Roughness": 0.5, "RimStrength": 0.05, "PanelSize": 30.0, "Brushed": 0.4, "Wear": 0.6, "DetailStrength": 1.1})
    m["dark_metal"] = material_instance(mi + "MI_Char_DarkMetal", m["armor_pbr"], {"BaseColor": color(0.035, 0.04, 0.05)}, {"Metallic": 0.85, "Roughness": 0.36, "RimStrength": 0.1, "PanelSize": 50.0, "Brushed": 0.5, "Wear": 0.4, "DetailStrength": 0.9})
    m["char_steel"] = material_instance(mi + "MI_Char_Steel", m["armor_pbr"], {"BaseColor": color(0.42, 0.45, 0.5)}, {"Metallic": 1.0, "Roughness": 0.28, "RimStrength": 0.05, "PanelSize": 60.0, "Brushed": 0.9, "Wear": 0.2, "DetailStrength": 0.7})
    # Prop versions of the panel/frame palette (no world-aligned panel lines on small movable props)
    m["char_panel"] = material_instance(mi + "MI_Char_Panel", C, {"BaseColor": color(0.61, 0.644, 0.738)}, {"Metallic": 0.1, "Roughness": 0.42, "RimStrength": 0.03})
    m["char_frame"] = material_instance(mi + "MI_Char_Frame", C, {"BaseColor": color(0.016, 0.020, 0.033)}, {"Metallic": 0.75, "Roughness": 0.4, "RimStrength": 0.04})
    m["red_paint"] = material_instance(mi + "MI_Char_RedPaint", C, {"BaseColor": color(0.44, 0.034, 0.033)}, {"Metallic": 0.2, "Roughness": 0.45, "RimStrength": 0.0})
    # Suit bodies (ADR-026): hero navy with azure piping and a matte hood; robot graphite with red piping and a gloss
    # black faceplate where the mannequin's face would show under the head block
    B = m["suit_body"]
    m["hero_body"] = material_instance(mi + "MI_Char_HeroBody", B, {"SuitColor": color(0.008, 0.012, 0.03), "PlateColor": color(0.016, 0.024, 0.05),
                                                                  "JointColor": color(0.012, 0.013, 0.016), "PipingColor": color(0.05, 0.258, 0.776)},
                                       {"PipingIntensity": 2.2, "HoodGloss": 0.0, "PlateMetallic": 0.15, "SuitRoughness": 0.7})
    m["robot_body"] = material_instance(mi + "MI_Char_RobotBody", B, {"SuitColor": color(0.025, 0.026, 0.03), "PlateColor": color(0.045, 0.046, 0.05),
                                                                    "JointColor": color(0.01, 0.01, 0.012), "GloveColor": color(0.03, 0.03, 0.034),
                                                                    "HoodColor": color(0.004, 0.004, 0.005), "PipingColor": color(1.0, 0.05, 0.02)},
                                        {"PipingIntensity": 1.2, "HoodGloss": 1.0, "PlateMetallic": 0.8, "SuitRoughness": 0.5, "FabricTiling": 14.0,
                                         "PanelTiling": 9.0})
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

    # Phase C (specs ARC-01..05, ST-01..06)
    W = m["windows"]
    m["facade"] = material_instance(mi + "MI_Sky_Facade", W, {"BaseColor": color(0.61, 0.644, 0.738)}, {"Density": 0.10, "WarmMix": 0.2})
    m["facade_grey"] = material_instance(mi + "MI_Sky_FacadeGrey", W, {"BaseColor": color(0.30, 0.32, 0.38), "WinSize": color(260.0, 380.0, 0.0)},
                                         {"Density": 0.14, "WarmMix": 0.35, "Metallic": 0.35, "Roughness": 0.4})
    m["energy_soft"] = material_instance(mi + "MI_Energy_AzureSoft", E, {"Color": AZURE}, {"Intensity": 3.0})   # large emissive areas in the skyline
    # Tier 1 and a deeper blue, for large light surfaces seen at a distance (spire halo). The first version (intensity
    # 1.6, a 4.6 m wide band) read as one flat pale neon hoop from the plaza and left grainy reflections on the wet
    # floor (visual review, 2026-11-27).
    m["energy_deep"] = material_instance(mi + "MI_Energy_AzureDeep", E, {"Color": color(0.02, 0.10, 1.0)}, {"Intensity": 1.0})
    m["beam_src"] = build_beam_material()
    m["beam"] = material_instance(mi + "MI_Beam_Azure", m["beam_src"], {"Color": color(0.06, 0.32, 1.0)}, {"Intensity": 2.5, "Height": 60000.0})
    m["wood"] = material_instance(mi + "MI_Char_Wood", C, {"BaseColor": color(0.30, 0.13, 0.05)}, {"Metallic": 0.0, "Roughness": 0.55, "RimStrength": 0.0})
    m["bark"] = material_instance(mi + "MI_Char_Bark", C, {"BaseColor": color(0.045, 0.03, 0.022)}, {"Metallic": 0.0, "Roughness": 0.85, "RimStrength": 0.0})
    m["soil"] = material_instance(mi + "MI_Char_Soil", C, {"BaseColor": color(0.02, 0.018, 0.016)}, {"Metallic": 0.0, "Roughness": 0.95, "RimStrength": 0.0})
    m["leaf_green"] = material_instance(mi + "MI_Char_FoliageGreen", C, {"BaseColor": color(0.05, 0.16, 0.035), "RimColor": color(0.2, 0.5, 0.15)},
                                        {"Metallic": 0.0, "Roughness": 0.75, "RimStrength": 0.06})
    m["leaf_pink"] = material_instance(mi + "MI_Char_FoliagePink", C, {"BaseColor": color(0.55, 0.06, 0.30), "RimColor": color(1.0, 0.3, 0.7)},
                                       {"Metallic": 0.0, "Roughness": 0.7, "RimStrength": 0.08})
    m["leaf_green_dark"] = material_instance(mi + "MI_Char_FoliageGreenDark", C, {"BaseColor": color(0.022, 0.07, 0.016), "RimColor": color(0.2, 0.5, 0.15)},
                                             {"Metallic": 0.0, "Roughness": 0.8, "RimStrength": 0.04})
    m["leaf_pink_dark"] = material_instance(mi + "MI_Char_FoliagePinkDark", C, {"BaseColor": color(0.28, 0.025, 0.14), "RimColor": color(1.0, 0.3, 0.7)},
                                            {"Metallic": 0.0, "Roughness": 0.75, "RimStrength": 0.05})
    H = m["holo_src"]
    # Screens carried inside prop meshes: Size/Center in mesh-local (Y, Z) cm
    m["holo_kiosk"] = material_instance(mi + "MI_Holo_Kiosk", H, {"Color": color(0.06, 0.30, 0.95), "Size": color(62.0, 52.0, 0.0),
                                                                   "Cells": color(6.0, 5.0, 0.0), "Center": color(0.0, 148.0, 0.0)}, {"Intensity": 2.2})
    m["holo_pillar"] = material_instance(mi + "MI_Holo_Pillar", H, {"Color": color(0.06, 0.30, 0.95), "Size": color(34.0, 150.0, 0.0),
                                                                     "Cells": color(4.0, 14.0, 0.0), "Center": color(0.0, 150.0, 0.0)}, {"Intensity": 2.2})
    m["holo_board"] = material_instance(mi + "MI_Holo_Portrait", H, {"Color": color(0.08, 0.38, 1.0), "Size": color(160.0, 300.0, 0.0),
                                                                      "Cells": color(7.0, 15.0, 0.0), "Center": color(0.0, 290.0, 0.0)}, {"Intensity": 1.8})
    m["holo_board_magenta"] = material_instance(mi + "MI_Holo_PortraitMagenta", H, {"Color": color(0.9, 0.15, 0.65), "Size": color(160.0, 300.0, 0.0),
                                                                                    "Cells": color(7.0, 15.0, 0.0), "Center": color(0.0, 290.0, 0.0)}, {"Intensity": 1.5})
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
    # Rim at the soft tier: since the torus fix it is lit, and at tier 2 its reflection glittered on the glossy floor
    mesh["platform"] = save_mesh(d, env + "SM_Platform_Round", [m["floor"], m["energy_soft"]], 256)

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

    # Lamp post v2 (spec ST-01): slim steel pole, curved neck, elongated head with an azure underside light.
    # The head reaches +X; level lights sit 60 cm out at z 430-440, under the head. Slots: 0 steel, 1 energy, 2 graphite, 3 white
    lp = dm()
    add(lp, part_box(44, 44, 6, 2, 1.5), (0, 0, 3))                             # base plate
    add(lp, part_cyl(12, 34, 16, 2, 1, BASE), (0, 0, 6))                         # base collar
    add(lp, part_cyl(7, 362, 12, 0, 0, BASE), (0, 0, 40))                        # pole
    add(lp, part_box(2, 2.5, 220, 1), (7.2, 0, 220))                             # azure strip up the pole (faces +X)
    arc = [(60.0 + 60.0 * math.cos(math.radians(a)), 400.0 + 60.0 * math.sin(math.radians(a))) for a in (180, 157.5, 135, 112.5, 90)]
    for (x0, z0), (x1, z1) in zip(arc, arc[1:]):
        seg = math.hypot(x1 - x0, z1 - z0)
        add(lp, part_cyl(6, seg + 3, 10, 0), ((x0 + x1) * 0.5, 0, (z0 + z1) * 0.5), (pitch_to(z1 - z0, -(x1 - x0)), 0, 0))
    add(lp, part_box(110, 24, 12, 2, 4), (78, 0, 458))                           # head (graphite)
    add(lp, part_box(96, 20, 3, 3, 1), (80, 0, 465))                             # white top cap
    add(lp, part_box(86, 14, 1.5, 1), (80, 0, 451.5))                            # azure underside light
    mesh["lamp"] = save_mesh(lp, env + "SM_LampPost", [m["steel"], m["energy_cyan"], m["char_frame"], m["char_panel"]], 32, "box")

    # Hub reactor v2 (spec ENV-06), used by ANexusHubReactor: PR-01 at monumental scale.
    # Base: 3-tier dais (r 460/380/300) with azure lips, column collar, 6 ribs (r 215) from 180 to 1050, crown.
    # Slots: 0 graphite, 1 white panel, 2 energy (runtime-driven), 3 steel. Radius stays under 520 so the hub
    # robot's patrol chords (r 650 hexagon, capsule 44) keep clear.
    rx = dm()
    for r, z in ((460, 0), (380, 40), (300, 80)):
        add(rx, part_cyl(r, 40, 48, 0, 2, BASE), (0, 0, z))
        add(rx, part_cyl(r + 1.5, 6, 48, 1, 0, BASE), (0, 0, z + 30))            # white edge band
        add(rx, part_torus(r - 6, 2.2, 64, 6, 2), (0, 0, z + 40.5))               # azure lip light
    for a in range(0, 360, 45):                                                   # access steps into the dais
        ca, sa = math.cos(math.radians(a + 22.5)), math.sin(math.radians(a + 22.5))
        add(rx, part_box(30, 90, 8, 3, 1), (ca * 470, sa * 470, 4), (0, a + 22.5, 0))
    add(rx, part_cyl(200, 60, 48, 3, 2, BASE), (0, 0, 120))                       # column collar
    # Light ring just below the collar top. It sits outside the 48-sided collar (r 200): at r 196 it hid inside the
    # flat facets and showed only as dashes once tori rendered in their own slot (2026-11-27)
    add(rx, part_torus(203, 4, 64, 6, 2), (0, 0, 176))
    for a in range(0, 360, 60):
        ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a))
        add(rx, part_box(44, 36, 870, 0, 3), (ca * 215, sa * 215, 615), (0, a, 0))    # rib
        add(rx, part_box(6, 8, 700, 2), (ca * 238, sa * 238, 615), (0, a, 0))         # rib light
        add(rx, part_box(60, 50, 70, 1, 4), (ca * 220, sa * 220, 220), (0, a, 0))     # white rib foot
    add(rx, part_cyl(250, 70, 48, 0, 3, BASE), (0, 0, 1050))                      # crown
    add(rx, part_cyl(252, 10, 48, 1, 0, BASE), (0, 0, 1080))
    add(rx, part_cone(240, 120, 90, 48, 0), (0, 0, 1120))
    add(rx, part_torus(105, 6, 48, 6, 2), (0, 0, 1212))                          # crown light on the cone top
    add(rx, part_cyl(70, 50, 24, 3, 2, BASE), (0, 0, 1210))
    mesh["reactor"] = save_mesh(rx, env + "SM_Reactor", [m["char_frame"], m["char_panel"], m["energy_cyan"], m["char_steel"]], 256)

    rg = dm()   # glass column r 165, 870 tall (component at z 180); collision fills the gaps between the ribs
    add(rg, part_cyl(165, 870, 48, 0, 0, BASE))
    mesh["reactor_glass"] = save_mesh(rg, env + "SM_Reactor_Glass", [m["glass"]], 64, "complex")

    rc = dm()   # energy core: column r 60 plus 4 filaments (component at z 180)
    add(rc, part_cyl(60, 870, 24, 0, 0, BASE))
    for a in range(0, 360, 90):
        add(rc, part_cyl(5, 870, 8, 0, 0, BASE), (math.cos(math.radians(a + 45)) * 105, math.sin(math.radians(a + 45)) * 105, 0))
    for z in (120, 435, 750):
        add(rc, part_torus(105, 4, 32, 6, 0), (0, 0, z))
    mesh["reactor_core"] = save_mesh(rc, env + "SM_Reactor_Core", [m["energy_cyan"]], 32, "none")

    rr = dm()   # halo ring r 430 (white band, graphite rim, azure inner edge, 4 pods). Slots: 0 white, 1 graphite, 2 energy
    add(rr, part_torus(430, 24, 96, 10, 0), scale=(1, 1, 0.45))
    add(rr, part_torus(455, 6, 96, 6, 1))
    add(rr, part_torus(404, 3.5, 96, 6, 2))
    for a in range(0, 360, 90):
        add(rr, part_box(50, 34, 26, 1, 3), (math.cos(math.radians(a)) * 432, math.sin(math.radians(a)) * 432, 0), (0, a, 0))
    mesh["reactor_ring"] = save_mesh(rr, env + "SM_Reactor_Ring", [m["char_panel"], m["char_frame"], m["energy_cyan"]], 32, "none")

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

    # --- Street props (specs ST-02..ST-05). Pivot at the floor centre, front = +X.
    st = ROOT + "/Environment/Street/"

    # Bench (ST-02): 180 long (Y), seat 50 deep at 45 cm, graphite frames, warm wood slats (the only warm material),
    # backrest leaning back 12 deg. Slots: 0 graphite, 1 wood, 2 steel
    bn = dm()
    lean = pitch_to(math.cos(math.radians(12)), math.sin(math.radians(12)))      # Z-up parts lean their top toward -X
    back = lambda h: (-22.0 - h * math.tan(math.radians(12)), 50.0 + h)           # noqa: E731 - point on the backrest line
    for sy in (-1, 1):
        add(bn, part_box(52, 8, 6, 2, 1), (0, sy * 80, 3))                        # steel foot
        add(bn, part_box(8, 8, 36, 0, 1), (4, sy * 80, 24))                       # upright
        add(bn, part_box(54, 8, 6, 0, 1), (0, sy * 80, 41))                       # seat rail
        add(bn, part_box(44, 8, 5, 0, 1), (4, sy * 86, 64))                       # armrest
        add(bn, part_box(6, 8, 22, 0, 1), (20, sy * 86, 52))                      # armrest post
        bx, bz = back(26.0)
        add(bn, part_box(5, 8, 56, 0, 1), (bx, sy * 80, bz), (lean, 0, 0))       # backrest post
    for x in (-18, -6, 6, 18):
        add(bn, part_box(10, 176, 4, 1, 1), (x, 0, 46))                           # seat slats
    for h in (16, 30, 44):
        bx, bz = back(h)
        add(bn, part_box(3, 176, 11, 1, 1), (bx + 2.5, 0, bz), (lean, 0, 0))     # back slats
    mesh["bench"] = save_mesh(bn, st + "SM_Bench", [m["char_frame"], m["wood"], m["char_steel"]], 64)

    # Planter with stylized tree (ST-03): octagonal graphite planter Ø160 x 56 with a white rim and azure base strip,
    # tapered trunk with 3 branches, canopy of 11 smooth spheres in two foliage tones. Level adds a hidden blocker;
    # no own collision. Slots: 0 graphite, 1 bark, 2 energy, 3 white, 4 soil, 5 foliage, 6 foliage (dark tone)
    def planter_tree():
        t = dm()
        add(t, part_cyl(80, 56, 8, 0, 2, BASE))
        add(t, part_cyl(83, 6, 8, 3, 1, BASE), (0, 0, 54))
        add(t, part_cyl(81.5, 3, 8, 2, 0, BASE), (0, 0, 9))
        add(t, part_cyl(75, 2, 8, 4, 0, BASE), (0, 0, 59.5))                 # soil sits on the rim disc, leaving a 8 cm white edge
        add(t, part_cone(11, 6, 215, 8, 1), (0, 0, 56))
        for yaw, tilt, length in ((20, 42, 80), (150, 38, 75), (265, 46, 70)):
            dx, dz = math.sin(math.radians(tilt)), math.cos(math.radians(tilt))
            cx, cz = dx * length * 0.5, 200 + dz * length * 0.5
            add(t, part_cyl(3.5, length, 6, 1), (cx * math.cos(math.radians(yaw)), cx * math.sin(math.radians(yaw)), cz),
                (pitch_to(dz, -dx), yaw, 0))
        blobs = ((0, 0, 315, 80), (55, 20, 268, 58), (-50, 35, 276, 56), (15, -55, 268, 60), (-25, -35, 300, 55),
                 (40, -28, 345, 52), (-38, -20, 352, 50), (-10, 30, 370, 50), (5, 5, 398, 44), (62, -10, 310, 46), (-60, -5, 318, 44))
        for k, (x, y, z, r) in enumerate(blobs):
            add(t, part_sphere(r, 10, 14, 5 if k % 2 == 0 else 6), (x, y, z))
        return t
    tree_mats = [m["char_frame"], m["bark"], m["energy_cyan"], m["char_panel"], m["soil"]]
    mesh["tree_green"] = save_mesh(planter_tree(), st + "SM_Planter_Tree_Green", tree_mats + [m["leaf_green"], m["leaf_green_dark"]], 64, "none")
    mesh["tree_pink"] = save_mesh(planter_tree(), st + "SM_Planter_Tree_Pink", tree_mats + [m["leaf_pink"], m["leaf_pink_dark"]], 64, "none")

    # Vending kiosk (ST-04a): 120 W (Y) x 70 D x 200 H. Upper holo screen (MI_Holo_Kiosk: centre z 148, 62 x 52),
    # dark product window, slot and keypad, azure edge strips. Slots: 0 graphite, 1 white, 2 energy, 3 holo, 4 dark glass, 5 steel
    kv = dm()
    add(kv, part_box(70, 120, 200, 0, 3), (0, 0, 100))
    for sy in (-1, 1):
        add(kv, part_box(60, 2, 180, 1, 0.5), (0, sy * 60.5, 100))
        add(kv, part_box(2, 2.5, 170, 2), (35.5, sy * 57, 100))
    add(kv, part_box(74, 126, 14, 1, 2), (0, 0, 207))
    add(kv, part_box(2, 110, 3, 2), (37.5, 0, 197))
    add(kv, part_box(3, 74, 64, 0, 1), (35.5, 0, 148))
    add(kv, part_box(1, 62, 52, 3), (37.5, 0, 148))
    add(kv, part_box(2, 70, 54, 4), (35.5, -14, 78))
    add(kv, part_box(3, 30, 12, 5, 1), (36, 34, 58))
    add(kv, part_box(2, 16, 24, 1, 0.5), (36, 34, 92))
    mesh["kiosk"] = save_mesh(kv, st + "SM_Kiosk_Vending", [m["char_frame"], m["char_panel"], m["energy_cyan"], m["holo_kiosk"], m["glass_env"], m["char_steel"]], 64)

    # Info pillar (ST-04b): 50 x 50 x 260 white pillar, vertical holo screen on the front (MI_Holo_Pillar: centre z 150,
    # 34 x 150), azure edge strips. Slots: 0 graphite, 1 white, 2 energy, 3 holo
    ip = dm()
    add(ip, part_box(62, 62, 10, 0, 2), (0, 0, 5))
    add(ip, part_box(46, 46, 240, 1, 3), (0, 0, 130))
    add(ip, part_box(54, 54, 14, 0, 2), (0, 0, 255))
    add(ip, part_box(2, 40, 160, 0, 0.5), (23.5, 0, 150))
    add(ip, part_box(1, 34, 150, 3), (24.8, 0, 150))
    for sy in (-1, 1):
        add(ip, part_box(2, 2, 200, 2), (23.5, sy * 22, 140))
    mesh["info_pillar"] = save_mesh(ip, st + "SM_InfoPillar", [m["char_frame"], m["char_panel"], m["energy_cyan"], m["holo_pillar"]], 32)

    # Portrait holo board (ST-05): 160 x 300 panel (bottom at 140) in a graphite frame on a slim steel post.
    # Slot 0 is the panel so the level can swap in the rare magenta variant. Slots: 0 holo, 1 graphite, 2 energy, 3 steel
    hb = dm()
    add(hb, part_box(2, 160, 300, 0), (0, 0, 290))
    add(hb, part_box(8, 176, 8, 1, 1), (0, 0, 444))
    add(hb, part_box(8, 176, 8, 1, 1), (0, 0, 136))
    for sy in (-1, 1):
        add(hb, part_box(8, 8, 316, 1, 1), (0, sy * 84, 290))
    add(hb, part_box(2, 150, 2, 2), (4.5, 0, 136))
    add(hb, part_cyl(7, 134, 12, 3, 0, BASE), (0, 0, 6))
    add(hb, part_box(50, 50, 6, 1, 1.5), (0, 0, 3))
    mesh["holo_board"] = save_mesh(hb, st + "SM_HoloBoard", [m["holo_board"], m["char_frame"], m["energy_cyan"], m["char_steel"]], 32)

    # Invisible blocker (hidden in game by the level builder)
    bl = dm()
    add(bl, part_box(100, 100, 100), (0, 0, 50))
    mesh["blocker"] = save_mesh(bl, env + "SM_Blocker_100", [m["energy_amber"]], 16, "box")

    # --- Skyline v2 (specs ARC-01..05): movable, no collision, no shadows, tiny lightmaps. Facades use the
    # world-aligned M_Nexus_Windows instances, so any level scale keeps 3-4 m floors.
    # Slots for every skyline piece: 0 facade, 1 graphite, 2 energy azure, 3 soft energy (large glowing areas)
    sk = ROOT + "/Environment/Skyline/"
    sky_mats = lambda facade: [facade, m["graphite"], m["energy_cyan"], m["energy_soft"]]   # noqa: E731

    def frame_box(t, w, d, z0, z1, ox=0.0, oy=0.0, fin=140, strips="faces"):
        """Facade block with graphite corner fins, a graphite band on top and azure strips"""
        h = z1 - z0
        zc = (z0 + z1) * 0.5
        add(t, part_box(w, d, h, 0), (ox, oy, zc))
        for sx in (-1, 1):
            for sy in (-1, 1):
                add(t, part_box(fin, fin, h, 1), (ox + sx * w * 0.5, oy + sy * d * 0.5, zc))
        add(t, part_box(w + 100, d + 100, 90, 1), (ox, oy, z1))
        if strips == "faces":         # full-height vertical strips at the face centres
            for sx in (-1, 1):
                add(t, part_box(36, 36, h - 200, 2), (ox + sx * (w * 0.5 + 6), oy, zc))
            for sy in (-1, 1):
                add(t, part_box(36, 36, h - 200, 2), (ox, oy + sy * (d * 0.5 + 6), zc))
        elif strips == "band":        # horizontal strip ring under the top band
            for sy in (-1, 1):
                add(t, part_box(w, 30, 30, 2), (ox, oy + sy * (d * 0.5 + 18), z1 - 90))
            for sx in (-1, 1):
                add(t, part_box(30, d, 30, 2), (ox + sx * (w * 0.5 + 18), oy, z1 - 90))

    # ARC-01 Tower A: square setback tower, corner fins, full-height strips, satellite shafts, needle tops
    ta = dm()
    add(ta, part_box(2300, 2300, 800, 1), (0, 0, 400))
    for w, z0, z1 in ((1400, 800, 7000), (1000, 7000, 10500), (620, 10500, 13000)):
        frame_box(ta, w, w, z0, z1)
    add(ta, part_cone(260, 15, 4000, 12, 1), (0, 0, 13000))
    for sx in (-1, 1):
        frame_box(ta, 520, 520, 800, 9000, ox=sx * 950, fin=90, strips="none")
        add(ta, part_box(30, 30, 7800, 2), (sx * 1216, 0, 4900))
        add(ta, part_cone(170, 10, 2200, 10, 1), (sx * 950, 0, 9045))
    mesh["tower_a"] = save_mesh(ta, sk + "SM_Tower_A", sky_mats(m["facade"]), 16, "none")

    # ARC-01 Tower B: round shaft with 8 graphite fins, azure strips between them, saucer deck, crown and needle
    tb = dm()
    add(tb, part_cyl(1100, 700, 24, 1, 0, BASE))
    add(tb, part_cyl(800, 8300, 24, 0, 0, BASE), (0, 0, 700))
    for k in range(8):
        a, a2 = k * 45.0, k * 45.0 + 22.5
        add(tb, part_box(260, 150, 8300, 1), (math.cos(math.radians(a)) * 820, math.sin(math.radians(a)) * 820, 4850), (0, a, 0))
        add(tb, part_box(30, 30, 7600, 2), (math.cos(math.radians(a2)) * 803, math.sin(math.radians(a2)) * 803, 4700), (0, a2, 0))
    add(tb, part_cyl(1650, 120, 48, 0, 0), (0, 0, 6800))                          # saucer deck
    add(tb, part_torus(1650, 60, 64, 6, 1), (0, 0, 6800))
    add(tb, part_torus(1450, 22, 64, 6, 2), (0, 0, 6735))                        # azure underside ring
    add(tb, part_cyl(830, 120, 24, 1, 0, BASE), (0, 0, 9000))
    add(tb, part_cone(800, 300, 1400, 24, 0), (0, 0, 9120))
    add(tb, part_torus(320, 26, 32, 6, 2), (0, 0, 10500))
    add(tb, part_cyl(60, 2600, 8, 1, 0, BASE), (0, 0, 10520))
    add(tb, part_cone(60, 5, 600, 8, 1), (0, 0, 13120))
    mesh["tower_b"] = save_mesh(tb, sk + "SM_Tower_B", sky_mats(m["facade"]), 16, "none")

    # ARC-05 Tower D: wide mid-rise, two framed blocks with azure band strips, roof plant and masts (grey variant)
    td = dm()
    frame_box(td, 3000, 2000, 0, 3500, fin=160, strips="band")
    frame_box(td, 2200, 1400, 3500, 5300, ox=-200, fin=160, strips="band")
    add(td, part_box(600, 600, 400, 1), (350, 300, 5500))
    for x, y in ((-900, 400), (-700, -450)):
        add(td, part_cyl(30, 1800, 8, 1, 0, BASE), (x, y, 5300))
        add(td, part_sphere(45, 6, 8, 2), (x, y, 7100))
    mesh["tower_d"] = save_mesh(td, sk + "SM_Tower_D", sky_mats(m["facade_grey"]), 16, "none")

    # ARC-01 Tower E: glowing azure core between 4 diagonal white wings that step back, needle top
    te = dm()
    add(te, part_box(1800, 1800, 600, 1), (0, 0, 300))
    add(te, part_box(600, 600, 10400, 3), (0, 0, 5800))
    for k in range(4):
        a = 45.0 + k * 90.0
        ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a))
        for z0, z1, r1 in ((600, 6500, 1000), (6500, 9500, 760), (9500, 11000, 520)):
            rm, depth = (300 + r1) * 0.5, r1 - 300
            add(te, part_box(depth, 200, z1 - z0, 0), (ca * rm, sa * rm, (z0 + z1) * 0.5), (0, a, 0))
            add(te, part_box(60, 230, z1 - z0, 1), (ca * (r1 + 25), sa * (r1 + 25), (z0 + z1) * 0.5), (0, a, 0))
    add(te, part_box(700, 700, 160, 1), (0, 0, 11000))
    add(te, part_cone(330, 10, 4500, 12, 1), (0, 0, 11080))
    mesh["tower_e"] = save_mesh(te, sk + "SM_Tower_E", sky_mats(m["facade"]), 16, "none")

    # ARC-02 NEXUS spire: the landmark behind the gateway. 280 m tapered white shaft in 3 sections with leaning
    # graphite buttress fins (azure edge strips), a 120 m halo ring on 6 struts at 120 m, crown ring and needle.
    sp = dm()
    add(sp, part_cyl(2400, 600, 32, 1, 0, BASE))
    add(sp, part_cyl(1900, 900, 32, 0, 0, BASE), (0, 0, 600))
    add(sp, part_torus(1912, 40, 64, 6, 2), (0, 0, 1440))
    for r0, r1, z0, z1 in ((1500, 1100, 1500, 9000), (1100, 700, 9000, 16000), (700, 300, 16000, 23000)):
        add(sp, part_cone(r0, r1, z1 - z0, 32, 0), (0, 0, z0))
        add(sp, part_cyl(r1 + 90, 200, 32, 1, 0), (0, 0, z1))
        lean_deg = math.degrees(math.atan2(r0 - r1, z1 - z0))
        length = (z1 - z0) / math.cos(math.radians(lean_deg))
        fin_pitch = pitch_to(math.cos(math.radians(lean_deg)), math.sin(math.radians(lean_deg)))   # top leans inward (-X)
        for k in range(6):
            a = k * 60.0
            ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a))
            rm = (r0 + r1) * 0.5 + 150
            add(sp, part_box(450, 180, length, 1), (ca * rm, sa * rm, (z0 + z1) * 0.5), (fin_pitch, a, 0))
            add(sp, part_box(30, 40, length - 300, 2), (ca * (rm + 240), sa * (rm + 240), (z0 + z1) * 0.5), (fin_pitch, a, 0))
    # Halo v2 (2026-11-27). In version 1 every torus was built in slot 0 (see part_torus), so the "azure" inner edge
    # and the rim rendered in the white facade material and the halo read as a plain white ring. Now: white panel
    # body (slot 4, no window grid), a deep-azure band on the underside and the inner edge (slot 5), 72 light modules
    # around the outer face (slot 2) and azure strips under the struts. Seen from below, as from the plaza.
    add(sp, part_torus(6000, 320, 96, 8, 4), (0, 0, 12000), scale=(1, 1, 0.28))
    add(sp, part_torus(6000, 110, 96, 6, 5), (0, 0, 12000 - 84), scale=(1, 1, 0.12))   # underside light band, 2.2 m of the 6.4 m body
    add(sp, part_torus(6320, 50, 96, 6, 1), (0, 0, 12000))
    add(sp, part_torus(5620, 70, 96, 6, 5), (0, 0, 12000))                        # azure inner edge
    for k in range(72):
        a = k * 5.0 + 2.5
        add(sp, part_box(60, 260, 50, 2), (math.cos(math.radians(a)) * 6385, math.sin(math.radians(a)) * 6385, 12000), (0, a, 0))
    for k in range(6):
        a = k * 60.0 + 30.0
        ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a))
        add(sp, part_box(4900, 150, 200, 1), (ca * 3300, sa * 3300, 12000), (0, a, 0))
        add(sp, part_box(4600, 40, 30, 5), (ca * 3300, sa * 3300, 12000 - 112), (0, a, 0))
    add(sp, part_torus(820, 60, 48, 6, 3), (0, 0, 19500))
    add(sp, part_cone(300, 20, 5000, 16, 1), (0, 0, 23100))
    add(sp, part_sphere(90, 8, 10, 2), (0, 0, 28100))      # needle tip (the beam starts here)
    mesh["spire"] = save_mesh(sp, sk + "SM_Nexus_Spire", sky_mats(m["facade"]) + [m["panel_glow"], m["energy_deep"]], 16, "none")

    bm = dm()   # spire light beam (placed on the needle tip), fades out over 600 m
    add(bm, part_cyl(260, 60000, 16, 0, 0, BASE))
    mesh["spire_beam"] = save_mesh(bm, sk + "SM_Nexus_Beam", [m["beam"]], 16, "none")

    # ARC-03 Research facility backdrop: plinth, main drum with 3 wraparound balcony decks, upper drum, crown and
    # mast, framed side tower and side block. 68 m tall (placed on the city floor 35 m below the district).
    fa = dm()
    frame_box(fa, 3400, 2600, 0, 1400, fin=160, strips="band")
    add(fa, part_cyl(1150, 3000, 32, 0, 0, BASE), (0, 0, 1400))
    for z, r in ((2400, 1450), (3400, 1450), (4400, 1450), (5700, 1050)):
        add(fa, part_cyl(r, 70, 48, 1, 0), (0, 0, z))
        add(fa, part_torus(r, 18, 64, 6, 2), (0, 0, z - 20))
    add(fa, part_cyl(800, 1300, 32, 0, 0, BASE), (0, 0, 4400))
    add(fa, part_cone(800, 200, 500, 32, 1), (0, 0, 5735))
    add(fa, part_cyl(40, 1500, 8, 1, 0, BASE), (0, 0, 6235))
    add(fa, part_sphere(60, 6, 8, 2), (0, 0, 7735))
    for k in range(8):
        a = math.radians(k * 45 + 22.5)
        add(fa, part_box(30, 30, 2700, 2), (math.cos(a) * 1153, math.sin(a) * 1153, 2850), (0, k * 45 + 22.5, 0))
    frame_box(fa, 1000, 1000, 0, 5200, ox=1500, oy=-900, fin=100, strips="faces")
    frame_box(fa, 1200, 1000, 0, 3200, ox=-1600, oy=700, fin=100, strips="band")
    mesh["facility"] = save_mesh(fa, sk + "SM_Facility", sky_mats(m["facade"]), 16, "none")

    # ARC-05 modular blocks for the district edges (about 60 m from the city floor, 20-25 m above the district)
    ba = dm()
    frame_box(ba, 2600, 2000, 0, 2600, strips="band")
    frame_box(ba, 2200, 1700, 2600, 4600, ox=-150, strips="band")
    frame_box(ba, 1500, 1200, 4600, 6000, ox=200, strips="faces")
    add(ba, part_box(600, 500, 300, 1), (0, 300, 6150))
    add(ba, part_cyl(25, 1200, 8, 1, 0, BASE), (-400, -300, 6045))
    add(ba, part_sphere(40, 6, 8, 2), (-400, -300, 7250))
    mesh["block_a"] = save_mesh(ba, sk + "SM_Block_A", sky_mats(m["facade"]), 16, "none")

    bb = dm()   # L-shaped grey block with vertical azure strips on the tall wing
    frame_box(bb, 3200, 1300, 0, 4200, strips="band")
    frame_box(bb, 1300, 2600, 0, 5600, ox=950, oy=650, strips="none")
    for y in (250, 1050):
        add(bb, part_box(30, 30, 5000, 2), (950 + 656, y, 2900))
    add(bb, part_box(500, 500, 280, 1), (950, 650, 5785))
    mesh["block_b"] = save_mesh(bb, sk + "SM_Block_B", sky_mats(m["facade_grey"]), 16, "none")

    sky = dm()
    GP.append_sphere_lat_long(sky, popt(0, True), T(), 400000.0, 32, 64, CENTER)
    mesh["skydome"] = save_mesh(sky, sk + "SM_SkyDome", [m["sky"]], 16, "none")

    pl = dm()   # slot 0 planet surface, slot 1 additive atmosphere shell (6 % larger)
    add(pl, part_sphere(PLANET_RADIUS, 48, 64, 0))
    add(pl, part_sphere(PLANET_ATMO_RADIUS, 48, 64, 1))
    mesh["planet"] = save_mesh(pl, sk + "SM_Planet", [m["planet"], m["planet_atmo"]], 16, "none")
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

    scorch = dm()   # small dark scorch disc for missed laser shots (25 cm radius, decal-free mesh)
    add(scorch, part_disc(25, 32, 0))
    mesh["scorch"] = save_mesh(scorch, dr + "SM_Scorch_Mark", [m["graphite"]], 0, "none")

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
    mesh["hero_helmet"] = build_hero_helmet(m)
    mesh.update(build_armor_parts(m))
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


def build_ui_textures():
    """Menu warm-up backdrop (ADR-022): a real in-engine capture of the main menu view without UI, made with
    `Nexus.ps1 showcase L_MainMenu "NexusShowcaseHighRes=1920x1080"` and copied to SourceArt/Captures/MenuBackdrop.png.
    Optional: without the file the menu waits on black during the warm-up, as before."""
    src = os.path.join(PROJECT_DIR, "SourceArt", "Captures", "MenuBackdrop.png")
    if not os.path.isfile(src):
        unreal.log_warning("NEXUS_BUILD no menu backdrop capture at " + src + " (the menu warm-up stays black)")
        return None
    dest = ROOT + "/UI"
    ensure_dir(dest)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", src)
    task.set_editor_property("destination_path", dest)
    task.set_editor_property("destination_name", "T_MenuBackdrop")
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    TOOLS.import_asset_tasks([task])
    tex = unreal.load_asset(dest + "/T_MenuBackdrop")
    if tex is None:
        unreal.log_warning("NEXUS_BUILD menu backdrop import failed")
        return None
    # Full-screen UI image: no mips, never streamed, BC7 (smooth night-sky gradients band in BC1)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
    tex.set_editor_property("never_stream", True)
    tex.set_editor_property("srgb", True)
    EAL.save_loaded_asset(tex)
    log("menu backdrop imported ({} x {})".format(tex.blueprint_get_size_x(), tex.blueprint_get_size_y()))
    return tex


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



def revolve_band(profile, degrees, center_deg, mat, loc=(0, 0, 0), scale=(1, 1, 1), steps=40):
    """A band revolved about local Z: profile = [(radius, z), ...] counter-clockwise, swept over `degrees` centred on
    the direction `center_deg` (0 = +X)"""
    p = dm()
    ro = unreal.GeometryScriptRevolveOptions()
    ro.revolve_degrees = degrees
    ro.degree_offset = center_deg - degrees * 0.5
    ro.fill_partial_revolve_endcaps = True
    GP.append_revolve_polygon(p, popt(mat), T(loc, (0, 0, 0), scale), [unreal.Vector2D(r, z) for r, z in profile], ro, 0.0, steps)
    if mat:
        api(MATS, "RemapMaterialIDs")(p, 0, mat)   # like AppendTorus, AppendRevolvePolygon ignores MaterialID in UE 5.8
    return checked(p, mat, "revolve band")


def build_hero_helmet(m):
    """Hero helmet v3 (ADR-026, spec CH-01): one real-size mesh on the head bone instead of two intersecting spheres.
    Head-bone frame: X forward, Z up, cm. An ellipsoid shell (13.6 x 11.9 x 14.6 cm radii, centred 2.5 cm forward and
    10.5 cm up), a wrap-around dark visor band with a thin azure slit at eye level, a silver chin guard below it, a
    flared rear neck guard, a segmented silver crest from the brow over to the back, and ear modules with azure rings.
    Slots: 0 navy armour, 1 silver armour, 2 visor, 3 energy."""
    c = (2.5, 0.0, 10.5)
    rx, ry, rz = 13.6, 11.9, 14.6
    ys = ry / rx
    h = dm()
    add(h, part_sphere(10.0, 24, 40, 0), c, (0, 0, 0), (rx / 10.0, ry / 10.0, rz / 10.0))
    # Visor band (eye level z 7..15) and the azure slit across it
    add(h, revolve_band([(12.4, 7.0), (14.0, 7.0), (13.75, 15.2), (12.2, 15.2)], 150, 0, 2, (c[0], 0, 0), (1, ys, 1)))
    add(h, revolve_band([(13.6, 10.7), (14.1, 10.7), (14.05, 11.2), (13.55, 11.2)], 112, 0, 3, (c[0], 0, 0), (1, ys, 1)))
    # Chin guard (silver) from the visor's lower edge down to the jaw line
    add(h, revolve_band([(10.0, 0.0), (11.6, 0.0), (14.1, 7.1), (12.8, 7.1)], 128, 0, 1, (c[0], 0, 0), (1, ys, 1)))
    # Rear neck guard (navy), flared
    add(h, revolve_band([(7.2, -3.5), (9.2, -4.2), (12.9, 4.2), (11.4, 4.2)], 210, 180, 0, (c[0], 0, 0), (1, ys, 1)))
    # Crest: 15 short bevelled segments following the shell's mid-line from the brow over to the nape
    n = 15
    for i in range(n):
        t0 = math.radians(25 + (175 - 25) * i / n)
        t1 = math.radians(25 + (175 - 25) * (i + 1) / n)
        x0, z0 = c[0] + (rx + 0.5) * math.cos(t0), c[2] + (rz + 0.5) * math.sin(t0)
        x1, z1 = c[0] + (rx + 0.5) * math.cos(t1), c[2] + (rz + 0.5) * math.sin(t1)
        seg = math.hypot(x1 - x0, z1 - z0) + 0.4
        add(h, part_box(seg, 3.0, 1.6, 1, 0.3), ((x0 + x1) * 0.5, 0, (z0 + z1) * 0.5), (pitch_to(x1 - x0, z1 - z0), 0, 0))
    # Ear modules
    for sy in (-1, 1):
        add(h, part_cyl(4.4, 2.6, 24, 1, 0.4), (c[0] - 1.0, sy * (ry + 0.6), c[2] - 1.5), (0, 0, 90))
        add(h, part_torus(3.0, 0.35, 24, 6, 3), (c[0] - 1.0, sy * (ry + 1.95), c[2] - 1.5), (0, 0, 90))
    mi = ROOT + "/Materials/Instances/"
    visor = material_instance(mi + "MI_Char_HeroVisor", m["armor_pbr"], {"BaseColor": color(0.004, 0.006, 0.012), "RimColor": color(0.06, 0.32, 1.0)},
                              {"Metallic": 0.9, "Roughness": 0.07, "RimStrength": 0.35, "Wear": 0.0, "DetailStrength": 0.0})
    return save_mesh(h, ROOT + "/Characters/Armor/SM_Hero_Helmet", [m["hero_armor_dark"], m["hero_armor"], visor, m["energy_cyan"]], 0, "none")


def build_armor_parts(m):
    """Character pass 2 (ADR-026): real-size shoulder pads and breastplates instead of stretched unit ellipsoids.

    Pauldron, in the limb frame of FNexusAttachedPiece (origin at the upper-arm midpoint, X along the arm toward the
    elbow, Z toward the actor's front, +Y outward on the right arm; the left arm mirrors it with Y scale -1): a domed
    cap over the shoulder and three overlapping lames down the upper arm, revolved about the arm's own axis over the
    outer side, with a trim strip on the lowest lame. Slots: 0 main plate, 1 second-tone lame, 2 trim.

    Breastplate, in the spine_05 bone frame (X forward, Z up): a plate revolved about the spine over the front, with a
    sculpted side profile (rising from the waist, fullest at the chest, rolling back under the collar). Slot 0 only.
    Each part is saved twice, once per character palette, because a piece's material override would paint every slot."""
    out = {}
    arm_rot = (pitch_to(0.0, -1.0), 0, 0)       # turns the revolve axis (local Z) onto the limb axis (X)
    pa = dm()
    # Revolve angle 0 lies along local X, which arm_rot turns toward the actor's back; 90 = outward (+Y)
    add(pa, revolve_band([(0.3, -20.6), (5.8, -19.7), (9.4, -17.0), (11.2, -12.5), (10.2, -12.5), (8.5, -16.3),
                          (5.3, -18.8), (0.3, -19.6)], 200, 90, 0), rot=arm_rot)
    add(pa, revolve_band([(10.3, -12.8), (11.3, -12.8), (11.6, -6.5), (10.5, -6.5)], 190, 90, 0), rot=arm_rot)
    add(pa, revolve_band([(10.6, -7.2), (11.8, -7.2), (12.0, -1.5), (10.9, -1.5)], 184, 90, 1), rot=arm_rot)
    add(pa, revolve_band([(10.8, -2.2), (12.0, -2.2), (12.2, 3.0), (11.0, 3.0)], 178, 90, 0), rot=arm_rot)
    add(pa, revolve_band([(12.05, 1.6), (12.45, 1.6), (12.45, 2.5), (12.05, 2.5)], 150, 90, 2), rot=arm_rot)
    ar = ROOT + "/Characters/Armor/"
    out["pauldron_hero"] = save_mesh(pa, ar + "SM_Pauldron_Hero", [m["hero_armor"], m["hero_armor_dark"], m["energy_cyan"]], 0, "none")
    out["pauldron_robot"] = save_mesh(pa, ar + "SM_Pauldron_Robot", [m["robot_shell"], m["robot_frame"], m["red_paint"]], 0, "none")

    bp = dm()
    add(bp, revolve_band([(12.0, -11.0), (13.0, -11.5), (15.4, -8.0), (16.2, -3.0), (15.6, 2.0), (13.6, 5.5),
                          (12.6, 5.0), (14.4, 2.0), (15.0, -3.0), (14.3, -8.0)], 140, 0, 0, steps=48))
    # A raised keel down the centre and two pectoral ridges, so the plate catches light like formed metal
    add(bp, part_box(2.2, 2.4, 13.0, 0, 0.6), (16.4, 0, -2.5))
    for sy in (-1, 1):
        add(bp, part_box(1.6, 9.0, 1.4, 0, 0.4), (14.7, sy * 6.2, 1.6), (0, sy * 23, 0))
    out["breastplate_hero"] = save_mesh(bp, ar + "SM_Breastplate_Hero", [m["hero_armor"]], 0, "none")
    out["breastplate_robot"] = save_mesh(bp, ar + "SM_Breastplate_Robot", [m["robot_shell"]], 0, "none")
    return out


def hero_armor(mesh, m):
    """Hero armor v2 (spec CH-01). Frames (see FNexusAttachedPiece / NexusVisuals::AttachPieces):
    - no align bone: origin at the bone, X = actor forward, Z = up
    - align bone: origin at the limb midpoint, X along the limb, Z toward the actor's front
    Mannequin reference (mesh space): spine_04 z 122 (upper abdomen), spine_05 z 141 (chest), head z 163."""
    A, D, E = m["hero_armor"], m["hero_armor_dark"], m["energy_cyan"]
    plate, shell, tube, fin = mesh["armor_plate"], mesh["armor_shell"], mesh["armor_tube"], mesh["armor_fin"]
    shell_hi = mesh["armor_shell_hi"]
    out = [
        # Helmet v3 (ADR-026): one real-size mesh with its own slots (shell, visor band and slit, chin and neck guards,
        # crest, ear modules); no material override
        piece(mesh["hero_helmet"], "head", (0, 0, 0), (1, 1, 1), None),
        # Collar ring
        piece(tube, "neck_01", (1.5, 0, 0), (0.07, 0.18, 0.17), D, rot=(90, 0, 0)),

        # Segmented chest (upper on spine_05, lower on spine_04), sternum core and two seams to the abdomen
        piece(mesh["breastplate_hero"], "spine_05", (0, 0, 0), (1, 1, 1), None),
        piece(shell, "spine_05", (17.6, 0, -6), (0.02, 0.07, 0.07), E),
        piece(shell, "spine_04", (13, 0, 7), (0.06, 0.27, 0.085), A),
        piece(plate, "spine_04", (16.2, -4.5, 4), (0.008, 0.006, 0.12), E),
        piece(plate, "spine_04", (16.2, 4.5, 4), (0.008, 0.006, 0.12), E),
        # Abdomen: three segmented plates and two flank plates, so the mannequin's torso anatomy no longer shows
        # through the suit (ADR-026)
        piece(plate, "spine_03", (10.5, 0, 1), (0.05, 0.25, 0.075), D),
        piece(plate, "spine_02", (10.0, 0, 1.5), (0.05, 0.24, 0.07), D),
        piece(plate, "spine_02", (9.4, 0, -5.5), (0.05, 0.22, 0.065), D),
        piece(plate, "spine_02", (4, -12.5, 0), (0.12, 0.04, 0.13), D),
        piece(plate, "spine_02", (4, 12.5, 0), (0.12, 0.04, 0.13), D),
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
            # Pauldron v3 (ADR-026): domed cap and three lames (silver, silver, navy) with an azure trim; mirrored left
            piece(mesh["pauldron_hero"], "upperarm_" + s, (0, 0, 0), (1, o, 1), None, "lowerarm_" + s),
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
        piece(mesh["breastplate_robot"], "spine_05", (0, 0, -1), (1.05, 1.25, 1.2), None),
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
            # Pauldron v3 (ADR-026) in the robot palette (white plates, graphite lame, red paint trim), enlarged
            piece(mesh["pauldron_robot"], "upperarm_" + s, (0, 0, 0), (1.15, 1.25 * o, 1.25), None, "lowerarm_" + s),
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


def build_data_asset(m, env, gp, sounds, att, backdrop=None):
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
    set_("menu_backdrop", backdrop)
    hero_b = unreal.load_asset(BLENDER_HERO) if EAL.does_asset_exist(BLENDER_HERO) else None
    robot_b = unreal.load_asset(BLENDER_ROBOT) if EAL.does_asset_exist(BLENDER_ROBOT) else None
    # Blender characters (ADR-028) carry their armour and materials in the mesh; the mannequin + Geometry Script
    # armour stays as the fallback when they are not imported
    set_("hero_mesh", hero_b or manny)
    set_("dodge_animation", unreal.load_asset(anims + "Unarmed/Jump/MM_Dash"))
    set_("hit_react_animations", [unreal.load_asset(anims + "Rifle/HitReact/" + n) for n in ("MM_HitReact_Front_Lgt_01", "MM_HitReact_Front_Lgt_02", "MM_HitReact_Front_Med_01", "MM_HitReact_Front_Med_02")])
    set_("hero_body_materials", [] if hero_b else [m["hero_body"], m["hero_body"]])
    set_("hero_armor", [] if hero_b else hero_armor(gp, m))
    set_("robot_mesh", robot_b or manny)
    set_("robot_body_materials", [] if robot_b else [m["robot_body"], m["robot_body"]])
    set_("robot_armor", [] if robot_b else robot_armor(gp, m))
    set_("drone_body_mesh", gp["drone_body"])
    set_("drone_rotor_mesh", gp["drone_rotor"])
    set_("drone_eye_mesh", gp["drone_eye"])
    set_("beam_mesh", gp["beam"])
    set_("scorch_mesh", gp["scorch"])
    set_("life_bar_widget_class", blueprint_class("/Game/Variant_Combat/UI/UI_LifeBar"))
    set_("impact_effect", unreal.load_asset("/Game/Variant_Combat/VFX/NS_Damage"))
    set_("node_base_mesh", gp["node_base"])
    set_("node_core_mesh", gp["node_core"])
    set_("node_ring_mesh", gp["node_ring"])
    set_("node_screen_mesh", gp["node_screen"])
    set_("node_console_mesh", gp["node_console"])
    set_("node_glass_mesh", gp["node_glass"])
    set_("gateway_stairs_mesh", gp["gate_stairs"])
    set_("reactor_base_mesh", env["reactor"])
    set_("reactor_glass_mesh", env["reactor_glass"])
    set_("reactor_core_mesh", env["reactor_core"])
    set_("reactor_ring_mesh", env["reactor_ring"])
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
    build_campaign_props(mats)
    sounds, att = build_audio()
    backdrop = build_ui_textures()
    build_blueprints()
    build_blender_characters(mats, build_detail_textures())
    build_data_asset(mats, env, gp, sounds, att, backdrop)
    log("DONE")


# build_characters.py imports this file as a library (NEXUS_CONTENT_LIB=1) to rebuild only the characters
if os.environ.get("NEXUS_CONTENT_LIB") != "1":
    main()
