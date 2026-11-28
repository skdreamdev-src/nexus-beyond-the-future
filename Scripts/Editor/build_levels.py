"""Builds the NEXUS maps from code (idempotent; regenerates the maps each run).

  L_ResearchDistrict  - the playable vertical slice (5 zones, see docs/LEVEL_DESIGN.md)
  L_MainMenu          - title screen backdrop
  L_Showcase          - turnaround/inspection stage for hero, enemies and props

Lighting, reflection captures and navigation are baked afterwards by
Scripts/Build/BuildLighting.ps1 (ResavePackages -BuildLighting -BuildNavigationData).
"""
import math

import unreal

ROOT = "/Game/NEXUS"
MAPS = ROOT + "/Maps"
EAL = unreal.EditorAssetLibrary
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

STATIC = unreal.ComponentMobility.STATIC
STATIONARY = unreal.ComponentMobility.STATIONARY
MOVABLE = unreal.ComponentMobility.MOVABLE


def log(msg):
    unreal.log("NEXUS_LEVEL " + msg)


def V(x=0.0, y=0.0, z=0.0):
    return unreal.Vector(float(x), float(y), float(z))


def R(pitch=0.0, yaw=0.0, roll=0.0):
    return unreal.Rotator(roll=float(roll), pitch=float(pitch), yaw=float(yaw))


def color(r, g, b, a=1.0):
    return unreal.LinearColor(r, g, b, a)


def mesh(name):
    for folder in ("/Environment/Modular/", "/Environment/Street/", "/Environment/Skyline/", "/Environment/Gateway/", "/Interactables/", "/Environment/Industrial/"):
        path = ROOT + folder + name
        if EAL.does_asset_exist(path):
            return unreal.load_asset(path)
    raise RuntimeError("mesh not found: " + name)


class Level:
    """Small helper around the editor actor subsystem"""

    def __init__(self, folder_root):
        self.folder_root = folder_root
        self.count = 0

    def _finish(self, actor, folder, label):
        if folder:
            actor.set_folder_path(self.folder_root + "/" + folder)
        if label:
            actor.set_actor_label(label)
        self.count += 1
        return actor

    def mesh(self, m, loc, rot=(0, 0, 0), scale=(1, 1, 1), folder="", label="", mobility=STATIC,
             collide=True, hidden=False, shadow=True, lightmap=0, material=None):
        a = ACTORS.spawn_actor_from_class(unreal.StaticMeshActor, V(*loc), R(*rot))
        c = a.static_mesh_component
        c.set_mobility(mobility)
        c.set_static_mesh(mesh(m) if isinstance(m, str) else m)
        if material is not None:
            c.set_material(0, material)
        a.set_actor_scale3d(V(*scale))
        if not collide:
            c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        if hidden:
            a.set_actor_hidden_in_game(True)
            c.set_editor_property("cast_shadow", False)
        if not shadow:
            c.set_editor_property("cast_shadow", False)
        if lightmap > 0:
            c.set_editor_property("override_light_map_res", True)
            c.set_editor_property("overridden_light_map_res", lightmap)
        return self._finish(a, folder, label)

    def actor(self, cls, loc, rot=(0, 0, 0), folder="", label="", **props):
        a = ACTORS.spawn_actor_from_class(cls, V(*loc), R(*rot))
        for k, v in props.items():
            a.set_editor_property(k, v)
        return self._finish(a, folder, label)

    def point_light(self, loc, rgb, intensity, radius, mobility=STATIC, folder="Lighting", shadows=False, label=""):
        a = ACTORS.spawn_actor_from_class(unreal.PointLight, V(*loc), R())
        c = a.get_component_by_class(unreal.PointLightComponent)
        c.set_mobility(mobility)
        c.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
        c.set_intensity(intensity)
        c.set_light_color(color(*rgb))
        c.set_attenuation_radius(radius)
        c.set_cast_shadows(shadows)
        return self._finish(a, folder, label)

    def camera(self, loc, rot, tags, fov=70.0, folder="Cameras", label=""):
        a = ACTORS.spawn_actor_from_class(unreal.CameraActor, V(*loc), R(*rot))
        a.set_editor_property("tags", tags)
        cam = a.get_component_by_class(unreal.CameraComponent)
        cam.set_editor_property("field_of_view", fov)
        cam.set_editor_property("constrain_aspect_ratio", False)
        return self._finish(a, folder, label)

    def volume(self, cls, center, extent, folder="Volumes", label=""):
        """Script-spawned volumes have no brush; NexusEditorScriptLibrary gives them a real box brush."""
        a = ACTORS.spawn_actor_from_class(cls, V(*center), R())
        if not unreal.NexusEditorScriptLibrary.make_box_volume(a, V(*extent)):
            unreal.log_error("NEXUS_LEVEL could not create brush for " + str(cls))
        origin, ext = a.get_actor_bounds(False)
        log("volume {} extent {:.0f} x {:.0f} x {:.0f}".format(label, ext.x, ext.y, ext.z))
        return self._finish(a, folder, label)


def look_at(src, dst):
    dx, dy, dz = dst[0] - src[0], dst[1] - src[1], dst[2] - src[2]
    yaw = math.degrees(math.atan2(dy, dx))
    pitch = math.degrees(math.atan2(dz, math.hypot(dx, dy)))
    return (pitch, yaw, 0)


def text(s):
    return unreal.Text(s)


def new_map(path):
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    # The map is regenerated from code, so its baked lighting no longer matches any component; a stale
    # _BuiltData package also blocks the next bake from saving ("only partially loaded").
    if EAL.does_asset_exist(path + "_BuiltData"):
        removed = EAL.delete_asset(path + "_BuiltData")
        log("stale {}_BuiltData removed: {} (Nexus.ps1 bake also clears it)".format(path, removed))
    world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    return world


def save_map(world, path):
    ok = unreal.EditorLoadingAndSavingUtils.save_map(world, path)
    log("saved {} -> {}".format(path, ok))


# =================================================================== shared environment

def atmosphere(L, night_intensity=1.0, fog_density=0.025, lights_mobility=STATIONARY, sky_center=(7000, 0, 0), planet=True,
               moon_rot=(-34, 205, 0), moon_rgb=(0.55, 0.70, 1.0), fog_rgb=((0.035, 0.07, 0.13), (0.12, 0.18, 0.3)),
               planet_offset=(253000, -90000, 120000), planet_rot=(10, 30, 0), sun_dir=(-0.42, 0.89, 0.15)):
    """Sky, moon, sky light, height fog and post-process. Campaign sectors (ADR-024) pass their own moon and fog.
    The dome and the planet follow the camera at a fixed offset (ANexusSkyAnchor, ADR-025): planet_offset is the
    planet's place relative to the sky centre, i.e. its direction and distance as seen from anywhere in the level."""
    # Sky dome, planet and distant city lights are movable so Lightmass ignores them
    dome = L.mesh("SM_SkyDome", sky_center, folder="Sky", label="SkyDome", mobility=MOVABLE, collide=False, shadow=False)
    followers = [dome]
    planet_actor = None
    if planet:
        ploc = (sky_center[0] + planet_offset[0], sky_center[1] + planet_offset[1], sky_center[2] + planet_offset[2])
        planet_actor = L.mesh("SM_Planet", ploc, rot=planet_rot, folder="Sky", label="Planet", mobility=MOVABLE, collide=False, shadow=False)
        # The anchor moves the planet every frame: large bounds keep it from being culled at the dome's edge
        planet_actor.static_mesh_component.set_editor_property("bounds_scale", 4.0)
        followers.append(planet_actor)
    L.actor(unreal.NexusSkyAnchor, sky_center, folder="Sky", label="SkyAnchor", followers=followers, planet=planet_actor,
            sun_direction=V(*sun_dir))

    moon = L.actor(unreal.DirectionalLight, (sky_center[0], sky_center[1], 2000), moon_rot, folder="Lighting", label="MoonLight")
    mc = moon.get_component_by_class(unreal.DirectionalLightComponent)
    mc.set_mobility(lights_mobility)
    mc.set_intensity(2.2 * night_intensity)
    mc.set_light_color(color(*moon_rgb))
    mc.set_editor_property("dynamic_shadow_distance_stationary_light", 4500.0)
    mc.set_editor_property("dynamic_shadow_distance_movable_light", 6000.0)

    sky = L.actor(unreal.SkyLight, (0, 0, 1500), folder="Lighting", label="SkyLight")
    sc = sky.get_component_by_class(unreal.SkyLightComponent)
    sc.set_mobility(lights_mobility)
    sc.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
    sc.set_editor_property("cubemap", unreal.load_asset("/Engine/MapTemplates/Sky/DaylightAmbientCubemap"))
    sc.set_intensity(0.35 * night_intensity)
    sc.set_light_color(color(0.35, 0.5, 0.85))
    sc.set_editor_property("lower_hemisphere_is_black", False)

    fog = L.actor(unreal.ExponentialHeightFog, (0, 0, -600), folder="Lighting", label="HeightFog")
    fc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
    fc.set_editor_property("fog_density", fog_density)
    fc.set_editor_property("fog_height_falloff", 0.08)
    fc.set_editor_property("fog_inscattering_luminance", color(*fog_rgb[0]))
    fc.set_editor_property("directional_inscattering_luminance", color(*fog_rgb[1]))
    fc.set_editor_property("directional_inscattering_exponent", 6.0)
    fc.set_editor_property("start_distance", 400.0)

    ppv = L.actor(unreal.PostProcessVolume, (0, 0, 0), folder="Lighting", label="PostProcess")
    ppv.set_editor_property("unbound", True)
    s = ppv.get_editor_property("settings")
    for k, v in (
        ("override_auto_exposure_method", True), ("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL),
        ("override_auto_exposure_apply_physical_camera_exposure", True), ("auto_exposure_apply_physical_camera_exposure", False),
        ("override_auto_exposure_bias", True), ("auto_exposure_bias", 1.2),
        ("override_bloom_intensity", True), ("bloom_intensity", 0.9),
        ("override_bloom_threshold", True), ("bloom_threshold", 1.0),
        ("override_vignette_intensity", True), ("vignette_intensity", 0.45),
        ("override_ambient_occlusion_intensity", True), ("ambient_occlusion_intensity", 0.7),
        ("override_screen_space_reflection_intensity", True), ("screen_space_reflection_intensity", 100.0),
        ("override_screen_space_reflection_quality", True), ("screen_space_reflection_quality", 60.0),
        ("override_color_saturation", True), ("color_saturation", unreal.Vector4(1.05, 1.05, 1.1, 1.0)),
        ("override_color_gain_shadows", True), ("color_gain_shadows", unreal.Vector4(0.92, 1.0, 1.12, 1.0)),
        ("override_film_grain_intensity", True), ("film_grain_intensity", 0.08),
    ):
        try:
            s.set_editor_property(k, v)
        except Exception as exc:  # noqa: BLE001 - property names vary slightly between versions
            unreal.log_warning("NEXUS_LEVEL post-process property {} skipped: {}".format(k, exc))
    ppv.set_editor_property("settings", s)


SPIRE = (40000.0, 0.0)

# ARC-03/05 backdrop on the city floor around the district edges: (mesh, (x, y), yaw, scale, label, clear radius).
# Kept out of the gateway sightline (y within +/-1500 beyond the plaza) and at least 7 m from any walkable area.
BACKDROP = [
    ("SM_Facility", (5600, 4600), 15, 1.0, "Backdrop_Facility", 2600),        # north of the corridor and hub
    ("SM_Block_A", (2400, -3300), 90, 1.0, "Backdrop_BlockSW", 1700),         # south of the corridor, seen from the lane
    ("SM_Block_B", (11000, -4700), 180, 1.0, "Backdrop_BlockSE", 2200),       # east of the lane, south of the plaza
    ("SM_Block_A", (12200, 4300), -90, 0.9, "Backdrop_BlockNE", 1600),        # north of the plaza
    ("SM_Block_B", (-2600, 4200), 30, 0.9, "Backdrop_BlockNW", 2000),         # behind the arrival platform
    ("SM_Facility", (19500, 6200), 200, 0.85, "Backdrop_FacilityFar", 2300),  # beyond the plaza, off the gateway axis
]


def skyline(L, rng_seed=7, keep_clear=()):
    """Three rings of towers around the district plus the NEXUS spire. Towers whose footprint would reach the
    spire halo, the plaza-to-spire sightline or a keep_clear circle (x, y, r) are skipped; every random draw still
    happens, so the rest of the layout does not shift."""
    import random
    rng = random.Random(rng_seed)
    meshes = ["SM_Tower_A", "SM_Tower_B", "SM_Tower_D", "SM_Tower_E", "SM_Tower_A", "SM_Tower_B", "SM_Tower_E"]
    clear = [(SPIRE[0], SPIRE[1], 7000.0)] + list(keep_clear)
    # Void city floor far below the elevated district
    # The city floor keeps the glossy floor material: its screen-space reflections of the towers are part of the vista.
    # A matte version showed no measurable saving in the perf probe and flattened the view (2026-11-26).
    L.mesh("SM_Floor_400", (7000, 0, -3500), scale=(400, 300, 1), folder="Skyline", label="CityFloor", mobility=MOVABLE, collide=False, shadow=False)
    placed = skipped = 0
    for ring, (rmin, rmax, count) in enumerate(((9000, 15000, 14), (16000, 26000, 18), (28000, 45000, 16))):
        for i in range(count):
            a = (i / count) * 2 * math.pi + rng.uniform(-0.15, 0.15)
            r = rng.uniform(rmin, rmax)
            x, y = 7000 + math.cos(a) * r * 1.2, math.sin(a) * r
            s = rng.uniform(0.6, 1.3) * (1.0 + ring * 0.35)
            name, yaw, sz = rng.choice(meshes), rng.uniform(0, 360), rng.uniform(0.8, 1.4)
            in_sightline = 15000.0 < x < SPIRE[0] and abs(y) < 6500.0 + 1700.0 * s   # plaza -> spire view stays open
            if in_sightline or any(math.hypot(x - cx, y - cy) < cr + 1700.0 * s for cx, cy, cr in clear):
                skipped += 1
                continue
            L.mesh(name, (x, y, -3500), rot=(0, yaw, 0), scale=(s, s, s * sz), folder="Skyline", mobility=MOVABLE, collide=False, shadow=False)
            placed += 1
    # ARC-02: the NEXUS spire stands behind the gateway; its halo frames the ring from the plaza. Beam from the needle tip.
    L.mesh("SM_Nexus_Spire", (SPIRE[0], SPIRE[1], -3500), folder="Skyline", label="NexusSpire", mobility=MOVABLE, collide=False, shadow=False)
    L.mesh("SM_Nexus_Beam", (SPIRE[0], SPIRE[1], -3500 + 28100), folder="Skyline", label="NexusSpire_Beam", mobility=MOVABLE, collide=False, shadow=False)
    log("skyline: {} towers placed, {} skipped to keep the spire/backdrop clear".format(placed, skipped))


def backdrop(L):
    """ARC-03/05 pieces from BACKDROP: movable, no collision, no shadows"""
    for name, (x, y), yaw, s, label, _r in BACKDROP:
        L.mesh(name, (x, y, -3500), rot=(0, yaw, 0), scale=(s, s, s), folder="Skyline/Backdrop", label=label,
               mobility=MOVABLE, collide=False, shadow=False)


# =================================================================== district building blocks

def floor_rect(L, x0, x1, y0, y1, z=0.0, folder="", tile=1200.0, lightmap=256):
    """Covers [x0,x1]x[y0,y1] with floor tiles (scaled 400 tiles; world-aligned materials keep panels crisp)"""
    nx = max(1, int(round((x1 - x0) / tile)))
    ny = max(1, int(round((y1 - y0) / tile)))
    sx, sy = (x1 - x0) / nx, (y1 - y0) / ny
    for i in range(nx):
        for j in range(ny):
            cx, cy = x0 + sx * (i + 0.5), y0 + sy * (j + 0.5)
            L.mesh("SM_Floor_400", (cx, cy, z), scale=(sx / 400.0, sy / 400.0, 1), folder=folder, lightmap=lightmap)


def rail_line(L, x0, y0, x1, y1, z=0.0, folder="", gaps=()):
    """Railing + invisible 3 m blocker between two points (segments of 400)"""
    length = math.hypot(x1 - x0, y1 - y0)
    n = max(1, int(round(length / 400.0)))
    yaw = math.degrees(math.atan2(y1 - y0, x1 - x0)) + 90.0
    for i in range(n):
        t = (i + 0.5) / n
        x, y = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
        if any(abs(x - gx) < 220 and abs(y - gy) < 220 for gx, gy in gaps):
            continue
        sy = (length / n) / 400.0
        L.mesh("SM_Railing_400", (x, y, z), rot=(0, yaw, 0), scale=(1, sy, 1), folder=folder)
        L.mesh("SM_Blocker_100", (x, y, z), rot=(0, yaw, 0), scale=(0.1, 4.0 * sy, 3.2), folder=folder + "/Blockers", hidden=True)


def wall_line(L, x0, y0, x1, y1, z=0.0, folder="", height_scale=1.0, skip=(), window_every=0):
    """Wall segments (400) along a line; walls face +X local, rotated so they run along the line.
    window_every=N swaps every Nth module for the window variant (decorative, still solid)."""
    length = math.hypot(x1 - x0, y1 - y0)
    n = max(1, int(round(length / 400.0)))
    yaw = math.degrees(math.atan2(y1 - y0, x1 - x0)) + 90.0
    for i in range(n):
        if i in skip:
            continue
        t = (i + 0.5) / n
        module = "SM_Wall_Window_400" if window_every and i % window_every == window_every // 2 else "SM_Wall_400"
        L.mesh(module, (x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, z), rot=(0, yaw, 0),
               scale=(1, (length / n) / 400.0, height_scale), folder=folder, lightmap=128)


def terminal(L, loc, yaw, title, body, briefing=False, log_=True, folder="Gameplay/Terminals", label=""):
    return L.actor(unreal.NexusInfoTerminal, loc, (0, yaw, 0), folder=folder, label=label,
                   title=text(title), body=text(body), is_briefing=briefing, is_data_log=log_)


def powered_light(L, loc, required, emergency=False, rgb=(0.35, 0.8, 1.0), intensity=40.0, radius=900.0, fixture=True, folder="Lighting/Powered", rot=(0, 0, 0)):
    return L.actor(unreal.NexusPoweredLight, loc, rot, folder=folder, required_active_nodes=required, emergency_while_unpowered=emergency,
                   powered_color=color(*rgb), powered_intensity=intensity, radius=radius, show_fixture=fixture)


def health_pack(L, loc, label):
    return L.actor(unreal.NexusHealthPickup, loc, folder="Gameplay/Pickups", label=label)


def street_tree(L, loc, pink, folder, label=""):
    """ST-03 planter with tree; the mesh has no collision, a hidden 170 x 170 x 420 blocker covers it"""
    L.mesh("SM_Planter_Tree_Pink" if pink else "SM_Planter_Tree_Green", (loc[0], loc[1], 0), rot=(0, (loc[0] * 7 + loc[1] * 3) % 360, 0),
           folder=folder, label=label, collide=False, lightmap=64)
    L.mesh("SM_Blocker_100", (loc[0], loc[1], 0), scale=(1.7, 1.7, 4.2), folder=folder + "/Blockers", hidden=True)


def street_prop(L, name, loc, yaw, folder, label="", material=None, lightmap=64):
    """ST-02/04/05 props: static, baked, solid"""
    return L.mesh(name, (loc[0], loc[1], 0), rot=(0, yaw, 0), folder=folder, label=label, lightmap=lightmap, material=material)


def floor_edges(L, x0, y0, x1, y1, folder):
    """Yellow warning edge trims (400 modules) along a line on the floor"""
    length = math.hypot(x1 - x0, y1 - y0)
    n = max(1, int(round(length / 400.0)))
    yaw = math.degrees(math.atan2(y1 - y0, x1 - x0)) + 90.0
    for i in range(n):
        t = (i + 0.5) / n
        L.mesh("SM_Floor_Edge_400", (x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, 0), rot=(0, yaw, 0),
               scale=(1, (length / n) / 400.0, 1), folder=folder, collide=False, lightmap=32)


def checkpoint(L, loc, yaw, label):
    return L.actor(unreal.NexusCheckpointVolume, loc, (0, yaw, 0), folder="Gameplay/Checkpoints", label=label)


def patrol(L, loc, points, label, wait=1.5):
    return L.actor(unreal.NexusPatrolRoute, loc, folder="Gameplay/AI", label=label,
                   waypoints=[V(*p) for p in points], wait_time=wait)


# =================================================================== the district

BRIEFING = ("DISTRICT CONTROL // STATUS",
            "Main grid OFFLINE. The AEGIS security intelligence shut down the three substation power stations "
            "(ALPHA, BETA, GAMMA) after the containment alert.\n\n"
            "AEGIS still patrols the district and treats every visitor as an intruder. Its drones and combat units "
            "telegraph their attacks: watch for the amber flare, then dodge or break line of sight.\n\n"
            "Restart all three stations by hand to bring the NEXUS gateway back online.")
LOG_1 = ("Research log 114 // Dr. I. Kade",
         "Resonance in the gateway held for nine full seconds tonight. Nine! The district lit up like a second sky.\n\n"
         "AEGIS logged it as a containment breach and pulled the grid. If anyone reads this: the stations can be restarted "
         "manually from their consoles. Station ALPHA is in this wing.")
LOG_2 = ("Maintenance bulletin 7",
         "Reminder to all field crews: security drones must charge their sensor before firing. When the eye flares and the "
         "aim line turns solid, MOVE. Combat units hit hard but slowly. Never engage two at once.\n\n"
         "Station BETA is on the reactor mezzanine. Station GAMMA is at the end of the security lane, south of the hub.")
LOG_3 = ("AEGIS // Directive 0",
         "GATEWAY ACCESS RESTRICTED.\nNO TRAFFIC PERMITTED BEYOND THE THRESHOLD.\n\n"
         "[fragment recovered from a corrupted sector]\n...whatever waits beyond the future must not be allowed to see us first...")


def build_district():
    path = MAPS + "/L_ResearchDistrict"
    world = new_map(path)
    L = Level("District")
    ws = world.get_world_settings()
    ws.set_editor_property("kill_z", -1500.0)
    ws.set_editor_property("default_game_mode", unreal.NexusGameMode.static_class())

    atmosphere(L)
    skyline(L, keep_clear=[(x, y, r) for _n, (x, y), _yaw, _s, _l, r in BACKDROP])
    backdrop(L)

    # ---------------- Zone A: arrival platform (center 0,0) ----------------
    A = "A_Arrival"
    L.mesh("SM_Platform_Round", (0, 0, 0), folder=A, label="ArrivalPlatform", lightmap=512)
    for i in range(24):
        a0, a1 = math.radians(i * 15), math.radians((i + 1) * 15)
        mid = math.degrees((a0 + a1) / 2)
        if -20 < (mid if mid <= 180 else mid - 360) < 20:
            continue  # exit toward the bridge (+X)
        rail_line(L, math.cos(a0) * 1170, math.sin(a0) * 1170, math.cos(a1) * 1170, math.sin(a1) * 1170, 0, A)
    L.actor(unreal.PlayerStart, (-650, 0, 100), (0, 0, 0), folder=A, label="PlayerStart")
    for p in ((-300, 700), (-300, -700), (500, 800), (500, -800)):
        L.mesh("SM_LampPost", (p[0], p[1], 0), rot=(0, 180 if p[1] > 0 else 0, 0), folder=A)
        L.point_light((p[0], p[1], 420), (0.35, 0.75, 1.0), 18, 900, folder=A + "/Lights")
    L.mesh("SM_HoloSign", (-900, 0, 420), rot=(0, 0, 0), scale=(1, 1.4, 1.2), folder=A, label="HoloSign_Welcome", collide=False, mobility=MOVABLE, shadow=False)
    L.mesh("SM_Crate_120", (-600, 650, 0), rot=(0, 20, 0), folder=A)
    L.mesh("SM_Crate_120", (-470, 760, 0), rot=(0, 5, 0), folder=A)
    L.mesh("SM_SupplyBox", (-720, 500, 0), rot=(0, 15, 0), folder=A)
    L.mesh("SM_Barrier_300", (-200, -800, 0), rot=(0, 30, 0), folder=A)
    # Street props (ST-02..05): trees frame the exit to the bridge; benches face the centre; kiosk and info pillar
    # stand behind the player start. The walkway |y| < 400 toward the bridge stays clear.
    AS = A + "/Street"
    street_tree(L, (750, 650), True, AS, "Tree_ArrivalPink")
    street_tree(L, (750, -650), False, AS, "Tree_ArrivalGreen")
    street_prop(L, "SM_Bench", (150, 980), -90, AS, "Bench_ArrivalN")
    street_prop(L, "SM_Bench", (150, -980), 90, AS, "Bench_ArrivalS")
    street_prop(L, "SM_Kiosk_Vending", (-950, -350), 0, AS, "Kiosk_Arrival")
    street_prop(L, "SM_InfoPillar", (-980, 250), 0, AS, "InfoPillar_Arrival", lightmap=32)
    checkpoint(L, (-600, 0, 200), 0, "CP_Arrival")

    # Bridge A -> B (x 1150..2000, 800 wide)
    B0 = "A_Bridge"
    floor_rect(L, 1150, 2000, -400, 400, 0, B0, tile=850)
    rail_line(L, 1150, -400, 2000, -400, 0, B0)
    rail_line(L, 1150, 400, 2000, 400, 0, B0)
    L.mesh("SM_LightStrip_400", (1575, -395, 5), rot=(0, 90, 0), scale=(1, 2.1, 1), folder=B0, collide=False)
    L.mesh("SM_LightStrip_400", (1575, 395, 5), rot=(0, 90, 0), scale=(1, 2.1, 1), folder=B0, collide=False)

    # ---------------- Zone B: research corridor (x 2000..5600, y -400..400) ----------------
    B = "B_Corridor"
    floor_rect(L, 2000, 5600, -400, 400, 0, B, tile=900)
    floor_rect(L, 2000, 5600, -440, 440, 560, B + "/Ceiling", tile=900)
    wall_line(L, 2000, -420, 5600, -420, 0, B, window_every=2)
    wall_line(L, 2000, 420, 3600, 420, 0, B)
    wall_line(L, 4400, 420, 5600, 420, 0, B)
    L.mesh("SM_DoorFrame_600", (2000, 0, 0), rot=(0, 0, 0), folder=B, label="Door_CorridorIn")
    L.mesh("SM_DoorFrame_600", (5600, 0, 0), rot=(0, 0, 0), folder=B, label="Door_CorridorOut")
    for x in range(2400, 5600, 800):
        if 3600 < x < 4400:
            L.mesh("SM_Beam_400", (x, 0, 545), rot=(0, 0, 0), scale=(1, 2.1, 1), folder=B)   # alcove opening stays clear
        else:
            L.mesh("SM_Corridor_Rib", (x, 0, 0), rot=(0, 0, 0), folder=B, lightmap=64)
        L.mesh("SM_LightStrip_400", (x, -395, 30), rot=(0, 90, 0), scale=(1, 0.9, 1), folder=B, collide=False)
        powered_light(L, (x, 0, 500), 1, emergency=True, intensity=26, radius=950, rot=(0, 90, 0))
        L.point_light((x, 300, 120), (1.0, 0.4, 0.08), 2.5, 500, folder=B + "/Lights")
        # Baked cool fill: keeps the white panels readable while the grid is down (free at runtime)
        L.point_light((x, 0, 470), (0.72, 0.84, 1.0), 22, 1000, folder=B + "/Lights", shadows=True, label="Fill_Corridor")
    L.mesh("SM_HoloSign", (3200, 395, 300), rot=(0, 90, 0), scale=(1, 0.8, 0.8), folder=B, collide=False, mobility=MOVABLE, shadow=False)
    L.mesh("SM_Crate_120", (5200, -300, 0), rot=(0, 12, 0), folder=B)
    L.mesh("SM_Crate_120", (5250, -300, 120), rot=(0, -8, 0), scale=(0.8, 0.8, 0.8), folder=B)
    L.mesh("SM_SupplyBox", (5030, -335, 0), rot=(0, 90, 0), folder=B)
    terminal(L, (2450, -365, 0), 90, *BRIEFING, briefing=True, label="Terminal_Briefing")
    checkpoint(L, (2300, 0, 200), 0, "CP_Corridor")

    # Station ALPHA alcove (x 3600..4400, y 400..1300)
    floor_rect(L, 3600, 4400, 400, 1300, 0, B + "/Alcove", tile=900)
    floor_rect(L, 3600, 4400, 400, 1340, 560, B + "/Alcove", tile=940)
    wall_line(L, 3580, 400, 3580, 1300, 0, B + "/Alcove")
    wall_line(L, 4420, 400, 4420, 1300, 0, B + "/Alcove")
    wall_line(L, 3600, 1320, 4400, 1320, 0, B + "/Alcove")
    L.actor(unreal.NexusPowerNode, (4000, 1000, 0), (0, -90, 0), folder="Gameplay/PowerNodes", label="PowerNode_Alpha", node_name=text("Power Station ALPHA"))
    terminal(L, (3720, 1200, 0), -45, *LOG_1, label="Terminal_Log1")
    L.point_light((4000, 700, 450), (0.3, 0.7, 1.0), 10, 800, folder=B + "/Lights")
    L.point_light((4000, 950, 480), (0.72, 0.84, 1.0), 20, 900, folder=B + "/Lights", shadows=True, label="Fill_Alcove")
    L.mesh("SM_ControlPanel", (4250, 1265, 0), rot=(0, -90, 0), folder=B + "/Alcove", label="ControlPanel_Alpha")

    # ---------------- Zone C: power chamber hub (center 7400,0; r 1680) ----------------
    C = "C_Hub"
    HX = 7400
    L.mesh("SM_Platform_Round", (HX, 0, 0), scale=(1.4, 1.4, 1), folder=C, label="HubPlatform", lightmap=512)
    floor_rect(L, 5600, 5800, -400, 400, 0, C, tile=400)
    # ENV-06 reactor v2: dim until the stations come back, full brightness at 3/3 (ANexusHubReactor)
    L.actor(unreal.NexusHubReactor, (HX, 0, 0), folder=C, label="HubReactor")
    for i in range(12):
        a = math.radians(i * 30 + 15)
        x, y = HX + math.cos(a) * 1560, math.sin(a) * 1560
        L.mesh("SM_Pillar_600", (x, y, 0), rot=(0, math.degrees(a) + 180, 0), scale=(1, 1, 1.6), folder=C)
    for i in range(24):
        a0, a1 = math.radians(i * 15), math.radians((i + 1) * 15)
        mid = (i * 15 + 7.5) % 360
        if mid > 345 or mid < 15 or 165 < mid < 195 or 255 < mid < 285:
            continue  # exits: east (plaza), west (corridor), south (lane)
        rail_line(L, HX + math.cos(a0) * 1650, math.sin(a0) * 1650, HX + math.cos(a1) * 1650, math.sin(a1) * 1650, 0, C)
    # Mezzanine with Station BETA (x 6800..8000, y 1100..1500, deck at z=300).
    # Stairs stay fully inside the hub ring: they climb +Y from y=620 to the deck edge at y=1100 (x 6800..7200).
    L.mesh("SM_Stairs_300", (7000, 620, 0), rot=(0, 90, 0), folder=C + "/Mezzanine", label="Stairs_Mezzanine", collide=False)
    L.mesh("SM_Stairs_300_Ramp", (7000, 620, 0), rot=(0, 90, 0), folder=C + "/Mezzanine", label="Stairs_Mezzanine_RampCollision", hidden=True)
    floor_rect(L, 6800, 8000, 1100, 1500, 300, C + "/Mezzanine", tile=400, lightmap=128)
    for x in (6900, 7300, 7700):
        L.mesh("SM_Pillar_600", (x, 1300, -300), scale=(0.8, 0.8, 1.0), folder=C + "/Mezzanine")
    rail_line(L, 6800, 1500, 8000, 1500, 300, C + "/Mezzanine")
    rail_line(L, 6800, 1100, 8000, 1100, 300, C + "/Mezzanine", gaps=((7000, 1100),))
    rail_line(L, 8000, 1100, 8000, 1500, 300, C + "/Mezzanine")
    rail_line(L, 6800, 1100, 6800, 1500, 300, C + "/Mezzanine")
    L.actor(unreal.NexusPowerNode, (7800, 1300, 300), (0, 180, 0), folder="Gameplay/PowerNodes", label="PowerNode_Beta", node_name=text("Power Station BETA"))
    terminal(L, (7350, 1430, 300), -90, *LOG_2, label="Terminal_Log2")
    L.mesh("SM_ControlPanel", (7600, 1455, 300), rot=(0, -90, 0), folder=C + "/Mezzanine", label="ControlPanel_Beta")
    for i in range(6):
        a = math.radians(i * 60)
        powered_light(L, (HX + math.cos(a) * 1250, math.sin(a) * 1250, 650), 2, intensity=45, radius=1400, fixture=False)
    for i in range(4):
        a = math.radians(i * 90 + 45)
        L.point_light((HX + math.cos(a) * 700, math.sin(a) * 700, 300), (0.2, 0.75, 1.0), 14, 1300, folder=C + "/Lights")
    # Outer ring dressing at r 1350, between the exits (west 180, south 270, east 0) and clear of the stairs (north)
    CS = C + "/Street"
    for ang, kind in ((135, "bench"), (45, "bench"), (225, "tree_pink"), (315, "tree_green")):
        x, y = HX + math.cos(math.radians(ang)) * 1350, math.sin(math.radians(ang)) * 1350
        if kind == "bench":
            street_prop(L, "SM_Bench", (x, y), ang + 180, CS, "Bench_Hub{}".format(ang))
        else:
            street_tree(L, (x, y), kind == "tree_pink", CS, "Tree_Hub{}".format(ang))
    checkpoint(L, (6000, 0, 200), 0, "CP_Hub")
    health_pack(L, (6150, -650, 0), "HealthPack_Hub")
    robot_class = EAL.load_blueprint_class(ROOT + "/Characters/Enemies/BP_NexusCombatRobot")
    hub_route = patrol(L, (HX, 0, 0), [(650, 0, 0), (325, 560, 0), (-325, 560, 0), (-650, 0, 0), (-325, -560, 0), (325, -560, 0)], "Route_HubRobot", 1.0)
    r1 = L.actor(robot_class, (HX + 650, 0, 100), (0, 90, 0), folder="Gameplay/AI", label="Robot_Hub")
    r1.set_editor_property("patrol_route", hub_route)

    # ---------------- Zone D: security lane (x 6800..8000, y -1700..-7200) + Station GAMMA bay ----------------
    D = "D_Lane"
    floor_rect(L, 6800, 8000, -7200, -1600, 0, D, tile=1200)
    rail_line(L, 6800, -1650, 6800, -7200, 0, D)
    rail_line(L, 8000, -1650, 8000, -7200, 0, D)
    for y in range(-2400, -7000, -1100):
        for x in (6900, 7900):
            L.mesh("SM_LampPost", (x, y, 0), rot=(0, 0 if x < 7400 else 180, 0), folder=D)
            powered_light(L, (x + (60 if x < 7400 else -60), y, 430), 2, emergency=True, intensity=22, radius=900, fixture=False)
    cover = [((7100, -2900), 15), ((7700, -3500), -20), ((7250, -4300), 90), ((7650, -5100), 10), ((7150, -5900), -30), ((7700, -6500), 80)]
    for (x, y), yaw in cover:
        L.mesh("SM_Barrier_300", (x, y, 0), rot=(0, yaw, 0), folder=D + "/Cover")
    for (x, y) in ((6950, -3300), (7880, -4700), (6950, -6200), (7020, -6300)):
        L.mesh("SM_Crate_120", (x, y, 0), rot=(0, x % 37, 0), folder=D + "/Cover")
    # Lateral offsets keep the 220 cm rotor span clear of the lamp posts at x 6900 / 7900. Waypoint 1 sits 3.5 m north of
    # the cover barrier at (7700, -3500): at (7680, -3600) it lay inside the barrier's NavMesh hole, so the drone found no
    # path and skipped it on every loop (found by the live patrol check, ADR-023)
    drone_route = patrol(L, (7400, -4400, 0), [(0, 2300, 0), (250, 1250, 0), (0, -2400, 0), (-280, -800, 0)], "Route_LaneDrone", 2.0)
    d1 = L.actor(unreal.NexusSecurityDrone, (7400, -2300, 120), (0, -90, 0), folder="Gameplay/AI", label="Drone_Lane")
    d1.set_editor_property("patrol_route", drone_route)
    checkpoint(L, (7400, -2000, 200), -90, "CP_Lane")
    health_pack(L, (7450, -3950, 0), "HealthPack_Lane")
    L.mesh("SM_Crate_Long", (7880, -4560, 0), rot=(0, 0, 0), folder=D + "/Cover")

    # Bay
    floor_rect(L, 6400, 8400, -8600, -7200, 0, D + "/Bay", tile=1000)
    wall_line(L, 6400, -8620, 8400, -8620, 0, D + "/Bay", window_every=3)
    wall_line(L, 6380, -8600, 6380, -7200, 0, D + "/Bay")
    wall_line(L, 8420, -8600, 8420, -7200, 0, D + "/Bay")
    rail_line(L, 6400, -7200, 6800, -7200, 0, D + "/Bay")
    rail_line(L, 8000, -7200, 8400, -7200, 0, D + "/Bay")
    L.actor(unreal.NexusPowerNode, (7400, -8250, 0), (0, 90, 0), folder="Gameplay/PowerNodes", label="PowerNode_Gamma", node_name=text("Power Station GAMMA"))
    terminal(L, (6560, -8450, 0), 45, *LOG_3, label="Terminal_Log3")
    for x in (6950, 7850):
        L.mesh("SM_ControlPanel", (x, -8545, 0), rot=(0, 90, 0), folder=D + "/Bay", label="ControlPanel_Gamma")
    r2 = L.actor(robot_class, (7900, -7750, 100), (0, 150, 0), folder="Gameplay/AI", label="Robot_BayGuard")
    L.point_light((7400, -7900, 450), (1.0, 0.35, 0.08), 8, 1100, folder=D + "/Lights")
    for x in (6900, 7900):
        L.point_light((x, -8150, 460), (0.72, 0.84, 1.0), 20, 1000, folder=D + "/Lights", shadows=True, label="Fill_Bay")
    L.mesh("SM_LightStrip_400", (7400, -8590, 300), rot=(0, 0, 0), scale=(1, 4.5, 1), folder=D + "/Bay", collide=False)
    checkpoint(L, (7400, -7000, 200), -90, "CP_Bay")
    health_pack(L, (6750, -7450, 0), "HealthPack_Bay")

    # ---------------- Zone E: gateway plaza (x 9000..15600, y -2400..2400) ----------------
    E = "E_Plaza"
    floor_rect(L, 9050, 10000, -400, 400, 0, E + "/Bridge", tile=950)
    rail_line(L, 9050, -400, 10000, -400, 0, E + "/Bridge")
    rail_line(L, 9050, 400, 10000, 400, 0, E + "/Bridge")
    floor_rect(L, 10000, 15600, -2400, 2400, 0, E, tile=1200, lightmap=256)
    rail_line(L, 10000, -2400, 10000, -400, 0, E)
    rail_line(L, 10000, 400, 10000, 2400, 0, E)
    rail_line(L, 10000, -2400, 15600, -2400, 0, E)
    rail_line(L, 10000, 2400, 15600, 2400, 0, E)
    rail_line(L, 15600, -2400, 15600, 2400, 0, E)
    gate = L.actor(unreal.NexusGateway, (14400, 0, 0), (0, 180, 0), folder="Gameplay", label="NexusGateway", ring_center_height=720.0)
    for x in range(10600, 13800, 800):
        for y in (-1100, 1100):
            L.mesh("SM_LampPost", (x, y, 0), rot=(0, 90 if y < 0 else -90, 0), folder=E)
            powered_light(L, (x, y + (60 if y < 0 else -60), 440), 3, intensity=30, radius=1000, fixture=False)
            L.point_light((x, y, 120), (0.15, 0.45, 0.9), 3, 500, folder=E + "/Lights")
    for (x, y), yaw in (((11200, -1900), 0), ((11200, 1900), 0), ((12800, -1900), 90), ((12800, 1900), 90)):
        L.mesh("SM_Barrier_300", (x, y, 0), rot=(0, yaw, 0), folder=E)
    for (x, y) in ((10900, 2050), (13300, -2050)):
        L.mesh("SM_HoloSign", (x, y, 350), rot=(0, -90 if y > 0 else 90, 0), folder=E, collide=False, mobility=MOVABLE, shadow=False, material=unreal.load_asset(ROOT + "/Materials/Instances/MI_Holo_Magenta"))
    plaza_route = patrol(L, (12300, 0, 0), [(-1700, -1500, 0), (1300, -1500, 0), (1300, 1500, 0), (-1700, 1500, 0)], "Route_PlazaDrone", 1.5)
    d2 = L.actor(unreal.NexusSecurityDrone, (10600, -1500, 120), (0, 0, 0), folder="Gameplay/AI", label="Drone_Plaza")
    d2.set_editor_property("patrol_route", plaza_route)
    checkpoint(L, (10300, 0, 200), 0, "CP_Plaza")
    health_pack(L, (10450, 950, 0), "HealthPack_Plaza")
    for sy in (-1, 1):
        # The gateway faces -X from x=14400: its stairs span x 13690..13990, |y| <= 510; barriers guard the drop beside them
        L.mesh("SM_Chevron_Barrier", (13900, sy * 610, 0), rot=(0, 0, 0), folder=E, label="ChevronBarrier")
        floor_edges(L, 10000, sy * 2370, 15600, sy * 2370, E + "/Edges")
    L.mesh("SM_Crate_Long", (11500, -2200, 0), rot=(0, 90, 0), folder=E)
    L.mesh("SM_SupplyBox", (11650, -2250, 0), rot=(0, 10, 0), folder=E)
    L.point_light((13200, 0, 600), (0.2, 0.6, 1.0), 30, 2500, folder=E + "/Lights")
    ES = E + "/Street"
    street_tree(L, (10500, 1900), True, ES, "Tree_PlazaPink")
    street_tree(L, (14900, -1900), False, ES, "Tree_PlazaGreen")
    street_prop(L, "SM_Bench", (11800, 2150), -90, ES, "Bench_PlazaN")
    street_prop(L, "SM_Bench", (12200, -2150), 90, ES, "Bench_PlazaS")
    street_prop(L, "SM_Kiosk_Vending", (10350, -1950), 90, ES, "Kiosk_Plaza")
    street_prop(L, "SM_InfoPillar", (10300, 700), 180, ES, "InfoPillar_Plaza", lightmap=32)
    street_prop(L, "SM_HoloBoard", (12000, -2200), 90, ES, "HoloBoard_PlazaS", lightmap=32)
    street_prop(L, "SM_HoloBoard", (14300, 2150), -90, ES, "HoloBoard_PlazaN", lightmap=32)

    # ---------------- Volumes, reflection captures, showcase cameras ----------------
    L.volume(unreal.LightmassImportanceVolume, (7000, -2800, 600), (9200, 6200, 1800), label="LightmassImportance")
    L.volume(unreal.NavMeshBoundsVolume, (7000, -2800, 400), (9200, 6400, 1000), label="NavBounds")
    for loc in ((0, 0, 300), (3800, 0, 300), (4000, 900, 300), (7400, 0, 500), (7400, -4500, 400), (7400, -7900, 300), (12500, 0, 500)):
        L.actor(unreal.SphereReflectionCapture, loc, folder="Lighting/Reflection")

    shots = [
        ("Shot_01_Arrival", (-1050, 350, 320), (900, -150, 250)),
        ("Shot_02_Corridor", (2150, 250, 220), (5000, -100, 180)),
        ("Shot_03_StationAlpha", (3800, 520, 260), (4000, 1050, 150)),
        ("Shot_04_Hub", (5900, -900, 600), (7400, 300, 400)),
        ("Shot_05_Mezzanine", (6950, 1350, 520), (7850, 1300, 400)),
        ("Shot_06_Lane", (7400, -1900, 450), (7400, -5500, 150)),
        ("Shot_07_Bay", (7400, -7350, 300), (7400, -8300, 180)),
        ("Shot_08_Plaza", (10300, -1300, 450), (14400, 0, 650)),
        ("Shot_09_Gateway", (12600, 900, 250), (14400, 0, 800)),
        ("Shot_10_Vista", (-1100, -900, 900), (14400, 0, 600)),
        ("Shot_11_GatewayStairs", (13050, 750, 230), (14150, 0, 520)),
        ("Shot_12_CorridorRibs", (2150, -250, 260), (4800, 150, 300)),
        ("Shot_13_HubReactor", (6150, -800, 330), (7400, 0, 620)),
        ("Shot_14_ArrivalStreet", (-950, -80, 230), (800, 300, 200)),
        ("Shot_15_PlazaStreet", (10250, -1250, 280), (12600, 1900, 250)),
        ("Shot_16_BackdropNorth", (6600, -1300, 650), (5600, 4600, 900)),
        ("Shot_17_SpireHalo", (11200, -300, 220), (40000, 0, 9000)),
    ]
    for tag, src, dst in shots:
        L.camera(src, look_at(src, dst), ["ShowcaseCam", tag], 75.0, folder="Cameras/Showcase", label=tag)
    L.actor(unreal.NexusShowcaseDirector, (0, 0, 500), folder="Dev", label="ShowcaseDirector")

    built = unreal.NexusEditorScriptLibrary.build_navigation_now(world)
    log("navigation data built: {}".format(built))
    save_map(world, path)
    log("district actors: {}".format(L.count))


# =================================================================== main menu

def build_menu():
    path = MAPS + "/L_MainMenu"
    world = new_map(path)
    L = Level("Menu")
    world.get_world_settings().set_editor_property("default_game_mode", unreal.NexusMenuGameMode.static_class())
    # No planet: from the menu camera only a sliver of its lit limb would enter the top-left corner, coming and going
    # with the camera drift (visual review, 2026-11-27)
    atmosphere(L, night_intensity=1.1, fog_density=0.03, lights_mobility=MOVABLE, planet=False)
    skyline(L, rng_seed=11)

    L.mesh("SM_Platform_Round", (0, 0, 0), mobility=MOVABLE, folder="Menu")
    for i in range(24):
        a0, a1 = math.radians(i * 15), math.radians((i + 1) * 15)
        L.mesh("SM_Railing_400", (math.cos((a0 + a1) / 2) * 1170, math.sin((a0 + a1) / 2) * 1170, 0),
               rot=(0, math.degrees((a0 + a1) / 2), 0), scale=(1, 0.77, 1), mobility=MOVABLE, folder="Menu")
    hero_class = EAL.load_blueprint_class(ROOT + "/Characters/Player/BP_NexusHero")
    hero = L.actor(hero_class, (350, 160, 95), (0, 8, 0), folder="Menu", label="Hero_Display")
    hero.set_editor_property("auto_possess_player", unreal.AutoReceiveInput.DISABLED)
    L.actor(unreal.NexusGateway, (5200, 900, -400), (0, 190, 0), folder="Menu", label="Gateway_Backdrop",
            ring_center_height=720.0, decorative_open=True)
    L.point_light((300, -200, 300), (0.3, 0.7, 1.0), 25, 900, mobility=MOVABLE, folder="Menu")
    L.point_light((700, 400, 150), (1.0, 0.45, 0.1), 6, 700, mobility=MOVABLE, folder="Menu")
    cam_src = (-330, -60, 175)
    L.camera(cam_src, look_at(cam_src, (1600, 520, 230)), ["MenuCamera"], 62.0, folder="Menu", label="MenuCamera")
    L.camera(cam_src, look_at(cam_src, (1600, 520, 230)), ["ShowcaseCam", "Shot_00_MainMenu"], 62.0, folder="Menu", label="Shot_00_MainMenu")
    L.actor(unreal.NexusShowcaseDirector, (0, 0, 300), folder="Dev", label="ShowcaseDirector", capture_ui=True, settle_time=3.0)
    L.actor(unreal.PlayerStart, (-330, -60, 120), folder="Menu")
    save_map(world, path)
    log("menu actors: {}".format(L.count))


# =================================================================== showcase / turnaround stage

def stage_lighting(L, fill_points):
    """Neutral movable studio lighting shared by the showcase and pose stages."""
    sun = L.actor(unreal.DirectionalLight, (0, 0, 800), (-45, 35, 0), folder="Stage")
    sc = sun.get_component_by_class(unreal.DirectionalLightComponent)
    sc.set_mobility(MOVABLE)
    sc.set_intensity(4.0)
    sky = L.actor(unreal.SkyLight, (0, 0, 600), folder="Stage")
    sk = sky.get_component_by_class(unreal.SkyLightComponent)
    sk.set_mobility(MOVABLE)
    sk.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
    sk.set_editor_property("cubemap", unreal.load_asset("/Engine/MapTemplates/Sky/DaylightAmbientCubemap"))
    sk.set_intensity(1.0)
    ppv = L.actor(unreal.PostProcessVolume, (0, 0, 0), folder="Stage")
    ppv.set_editor_property("unbound", True)
    s = ppv.get_editor_property("settings")
    s.set_editor_property("override_auto_exposure_method", True)
    s.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
    s.set_editor_property("override_auto_exposure_apply_physical_camera_exposure", True)
    s.set_editor_property("auto_exposure_apply_physical_camera_exposure", False)
    s.set_editor_property("override_auto_exposure_bias", True)
    s.set_editor_property("auto_exposure_bias", 0.8)
    ppv.set_editor_property("settings", s)
    for p in fill_points:
        L.point_light(p, (0.6, 0.8, 1.0), 40, 1500, mobility=MOVABLE, folder="Stage")


def build_showcase():
    path = MAPS + "/L_Showcase"
    world = new_map(path)
    L = Level("Showcase")
    world.get_world_settings().set_editor_property("default_game_mode", unreal.NexusShowcaseGameMode.static_class())
    L.mesh("SM_Floor_400", (0, 0, 0), scale=(12, 11, 1), mobility=MOVABLE, folder="Stage")
    L.mesh("SM_Wall_400", (-1100, 0, 0), scale=(1, 6, 2), mobility=MOVABLE, folder="Stage")
    stage_lighting(L, ((300, -400, 300), (300, 400, 300), (-300, 0, 400)))

    hero_class = EAL.load_blueprint_class(ROOT + "/Characters/Player/BP_NexusHero")
    robot_class = EAL.load_blueprint_class(ROOT + "/Characters/Enemies/BP_NexusCombatRobot")
    hero = L.actor(hero_class, (0, -250, 95), (0, 0, 0), folder="Subjects", label="Hero")
    hero.set_editor_property("auto_possess_player", unreal.AutoReceiveInput.DISABLED)
    # Subjects are spaced so each side camera (520 cm) stays clear of the neighbouring subject
    robot = L.actor(robot_class, (0, 450, 100), (0, 0, 0), folder="Subjects", label="Robot")
    robot.set_editor_property("auto_possess_ai", unreal.AutoPossessAI.DISABLED)
    drone = L.actor(unreal.NexusSecurityDrone, (0, 1250, 95), (0, 0, 0), folder="Subjects", label="Drone")
    drone.set_editor_property("auto_possess_ai", unreal.AutoPossessAI.DISABLED)
    L.actor(unreal.NexusPowerNode, (0, -900, 0), (0, 0, 0), folder="Subjects", label="Node", node_name=text("Power Station"))
    L.actor(unreal.NexusInfoTerminal, (0, -1400, 0), (0, 0, 0), folder="Subjects", label="Terminal")

    # Kit row (y 1900): v2 wall modules facing -Y, corridor rib, railing, floor edge, stairs
    KIT = "Subjects/Kit"
    L.mesh("SM_Wall_400", (-800, 1900, 0), rot=(0, 90, 0), mobility=MOVABLE, folder=KIT)
    L.mesh("SM_Wall_Window_400", (-400, 1900, 0), rot=(0, 90, 0), mobility=MOVABLE, folder=KIT)
    L.mesh("SM_Railing_400", (-600, 1500, 0), rot=(0, 90, 0), mobility=MOVABLE, folder=KIT)
    L.mesh("SM_Floor_Edge_400", (-600, 1380, 0), rot=(0, 90, 0), mobility=MOVABLE, folder=KIT, collide=False)
    L.mesh("SM_Corridor_Rib", (500, 1900, 0), rot=(0, 90, 0), mobility=MOVABLE, folder=KIT)
    L.mesh("SM_Stairs_300", (1300, 1650, 0), rot=(0, 90, 0), mobility=MOVABLE, folder=KIT, collide=False)

    # Props row (x 1300): each prop faces +X
    PROPS = "Subjects/Props"
    L.mesh("SM_ControlPanel", (1300, -1000, 0), mobility=MOVABLE, folder=PROPS)
    L.mesh("SM_SupplyBox", (1300, -550, 0), mobility=MOVABLE, folder=PROPS)
    L.mesh("SM_Crate_Long", (1300, -200, 0), mobility=MOVABLE, folder=PROPS)
    L.mesh("SM_Crate_120", (1300, 200, 0), mobility=MOVABLE, folder=PROPS)
    L.actor(unreal.NexusHealthPickup, (1300, 600, 0), folder=PROPS, label="HealthPack")
    L.mesh("SM_Chevron_Barrier", (1300, 950, 0), mobility=MOVABLE, folder=PROPS)

    # Street row (y -2000, Phase C): each prop faces -Y, toward the cameras
    STREET = "Subjects/Street"
    for name, x in (("SM_Bench", -800), ("SM_Planter_Tree_Green", -330), ("SM_Planter_Tree_Pink", 120), ("SM_Kiosk_Vending", 560),
                    ("SM_InfoPillar", 900), ("SM_HoloBoard", 1230), ("SM_LampPost", 1600)):
        L.mesh(name, (x, -2000, 0), rot=(0, -90, 0), mobility=MOVABLE, folder=STREET, label="Street_" + name[3:])

    # Hub reactor v2 at full power (display override; the district one follows the power network). It stands 60 m
    # behind the stage wall on its own floor, so the wall hides it from the hero, robot and drone turnaround cameras.
    L.mesh("SM_Floor_400", (-6000, 0, 0), scale=(6, 6, 1), mobility=MOVABLE, folder="Stage")
    L.actor(unreal.NexusHubReactor, (-6000, 0, 0), folder="Subjects", label="Reactor", display_level_override=1.0)

    def orbit(tag, target, dist, height, yaw):
        src = (target[0] + math.cos(math.radians(yaw)) * dist, target[1] + math.sin(math.radians(yaw)) * dist, height)
        L.camera(src, look_at(src, target), ["ShowcaseCam", tag], 40.0, folder="Cameras")

    for name, yaw in (("Front", 0), ("Left", 90), ("Back", 180), ("Right", -90), ("ThreeQuarter", 35)):
        orbit("Hero_" + name, (0, -250, 100), 520, 140, yaw)
    orbit("Hero_Head", (0, -250, 165), 170, 175, 20)
    orbit("Hero_Upper", (0, -250, 135), 260, 150, 25)
    for name, yaw in (("Front", 0), ("Side", 90), ("ThreeQuarter", 35)):
        orbit("Robot_" + name, (0, 450, 105), 540, 145, yaw)
        orbit("Drone_" + name, (0, 1250, 170), 520, 210, yaw)
    orbit("Node_ThreeQuarter", (0, -900, 130), 780, 230, 30)
    orbit("Terminal_ThreeQuarter", (0, -1400, 110), 300, 170, 30)
    orbit("Terminal_Front", (0, -1400, 125), 330, 150, 0)
    orbit("Node_Front", (0, -900, 135), 820, 175, 0)
    orbit("Node_Console", (115, -900, 100), 230, 165, 25)
    orbit("Kit_Walls", (-600, 1900, 250), 1550, 300, -100)
    orbit("Kit_RibStairs", (900, 1850, 220), 1750, 360, -62)
    orbit("Props_Row", (1300, -25, 70), 2700, 520, 8)
    orbit("Props_PanelCrates", (1300, -550, 70), 820, 260, 30)
    orbit("Props_HealthBarrier", (1300, 780, 60), 560, 180, 25)
    orbit("Street_Row", (400, -2000, 170), 4100, 520, -90)
    orbit("Street_BenchTrees", (-350, -2000, 210), 1450, 260, -65)
    orbit("Street_KioskPillar", (730, -2000, 140), 720, 170, -60)
    orbit("Street_BoardLamp", (1420, -2000, 250), 1500, 260, -70)
    orbit("Reactor_ThreeQuarter", (-6000, 0, 620), 3600, 650, 215)
    orbit("Reactor_Base", (-6000, 0, 250), 1100, 230, 240)
    L.actor(unreal.NexusShowcaseDirector, (0, 0, 300), folder="Dev", label="ShowcaseDirector", settle_time=1.5)
    L.actor(unreal.PlayerStart, (2100, 0, 120), folder="Stage")
    save_map(world, path)
    log("showcase actors: {}".format(L.count))


# =================================================================== combat pose stage (visual QA)

POSES = [
    # (name, montage, DoAttackTrace notify index, seconds from that strike)
    ("Combo1", "AM_ComboAttack", 0, 0.0),
    ("Combo2", "AM_ComboAttack", 1, 0.0),
    ("Combo3", "AM_ComboAttack", 2, 0.0),
    ("ChargedWindup", "AM_ChargedAttack", 0, -0.35),
    ("ChargedStrike", "AM_ChargedAttack", 0, 0.0),
]


def build_pose_stage():
    """Hero and combat robot frozen at the strike frames of their attack montages, for armour clipping checks.
    One subject every 9 m along Y, so each 40-degree camera sees only its own subject."""
    path = MAPS + "/L_PoseStage"
    world = new_map(path)
    L = Level("PoseStage")
    world.get_world_settings().set_editor_property("default_game_mode", unreal.NexusShowcaseGameMode.static_class())
    L.mesh("SM_Floor_400", (0, 0, 0), scale=(6, 25, 1), mobility=MOVABLE, folder="Stage")
    stage_lighting(L, [(300, y, 320) for y in range(-4500, 4501, 1800)])

    hero_class = EAL.load_blueprint_class(ROOT + "/Characters/Player/BP_NexusHero")
    robot_class = EAL.load_blueprint_class(ROOT + "/Characters/Enemies/BP_NexusCombatRobot")
    montages = {n: unreal.load_asset("/Game/Variant_Combat/Anims/" + n) for n in ("AM_ComboAttack", "AM_ChargedAttack")}

    def orbit(tag, target, dist, height, yaw):
        src = (target[0] + math.cos(math.radians(yaw)) * dist, target[1] + math.sin(math.radians(yaw)) * dist, height)
        L.camera(src, look_at(src, target), ["ShowcaseCam", tag], 40.0, folder="Cameras")

    y = -4050.0
    for who, cls in (("Robot", robot_class), ("Hero", hero_class)):
        for name, montage, strike, offset in POSES:
            label = "{}_{}".format(who, name)
            subject = L.actor(cls, (0, y, 100), (0, 0, 0), folder="Subjects", label=label)
            if who == "Hero":
                subject.set_editor_property("auto_possess_player", unreal.AutoReceiveInput.DISABLED)
            else:
                subject.set_editor_property("auto_possess_ai", unreal.AutoPossessAI.DISABLED)
            L.actor(unreal.NexusPoseDriver, (0, y, 0), folder="Subjects/Drivers", label="Pose_" + label, subject=subject,
                    montage=montages[montage], strike_index=strike, time_offset=offset, pose_label=label)
            orbit("Pose_{}_Front".format(label), (0, y, 110), 560, 150, 35)
            orbit("Pose_{}_Back".format(label), (0, y, 130), 360, 175, 215)
            y += 900.0
    L.actor(unreal.NexusShowcaseDirector, (0, 0, 300), folder="Dev", label="ShowcaseDirector", settle_time=1.5)
    L.actor(unreal.PlayerStart, (2000, 0, 120), folder="Stage")
    save_map(world, path)
    log("pose stage actors: {}".format(L.count))


def main():
    """NEXUS_LEVELS (environment) picks the maps: "all" (default), or a comma list of map names such as
    "L_FoundryYards,L_NexusCore". Each rebuilt map loses its bake, so building only what changed saves re-bakes."""
    import os
    import sys
    import types
    if not EAL.does_directory_exist(MAPS):
        EAL.make_directory(MAPS)
    wanted = [w.strip() for w in os.environ.get("NEXUS_LEVELS", "all").split(",") if w.strip()]
    every = "all" in wanted
    for name, fn in (("L_Showcase", build_showcase), ("L_PoseStage", build_pose_stage), ("L_MainMenu", build_menu),
                     ("L_ResearchDistrict", build_district)):
        if every or name in wanted:
            fn()
    here = os.path.dirname(os.path.abspath(__file__)) if "__file__" in globals() else os.path.join(unreal.Paths.project_dir(), "Scripts", "Editor")
    if here not in sys.path:
        sys.path.insert(0, here)
    import campaign_levels
    sectors = list(campaign_levels.SECTORS) if every else [w for w in wanted if w in campaign_levels.SECTORS]
    campaign_levels.build(types.SimpleNamespace(**globals()), sectors)
    log("DONE")


main()
