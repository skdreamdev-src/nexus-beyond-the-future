# Architecture Decisions

Short records of the decisions that shape NEXUS, with the reason for each. Newest at the bottom.

## ADR-001 — Engine: Unreal Engine 5.8.3 (launcher build)
Only UE5 version installed (`C:\Program Files\Epic Games\UE_5.8`). A UE 5.8 C++ project has already compiled on this PC with VS Build Tools 2022 / MSVC 14.44.35229 (allowed by UE 5.8's `Windows_SDK.json`). No engine upgrade or source build.

## ADR-002 — Start from the UE 5.8 Third Person C++ template
The C++ template includes the Combat variant: melee combo, charged attack, hit reactions, deaths, damage interfaces and anim notifies, plus the full UE5 mannequin animation set. Reusing this working, Epic-licensed foundation is faster and safer than rebuilding it.
- The project was created by `Scripts/Setup/CreateProjectFromTemplate.ps1`, which reproduces the Project Browser's steps from `TemplateDefs.ini`.
- Platforming, SideScrolling and base ThirdPerson content were removed as unused.
- Template assets reference `/Script/TP_ThirdPerson`; `ActiveGameNameRedirects` in `DefaultEngine.ini` maps them to `/Script/Nexus`.

## ADR-003 — Rendering path for an SM5 integrated GPU
The dev PC's only GPU is an Intel UHD 630: SM5, 128 MB dedicated VRAM, no 64-bit atomics. On this hardware Nanite and Virtual Shadow Maps are unavailable and Lumen is too slow.

| Setting | Value | Why |
|---|---|---|
| Global illumination | Baked (CPU Lightmass), `r.AllowStaticLighting=True`, `r.DynamicGlobalIlluminationMethod=0` | Highest quality per GPU cost |
| Reflections | Screen-space + reflection captures (`r.ReflectionMethod=2`) | Lumen reflections unavailable |
| Shadows | Shadow maps (`r.Shadow.Virtual.Enable=0`) | VSM needs Nanite-class hardware |
| Nanite | Off (`r.Nanite.ProjectEnabled=False`) | Not supported; meshes use LODs |
| Mesh distance fields | Off | Only needed for Lumen / DF effects |
| Anti-aliasing | TAA (`r.AntiAliasingMethod=2`) | Cheaper than TSR |
| Shader formats | PCD3D_SM5 only (DX12 and DX11) | Runs everywhere; halves shader compile/cook time |
| Custom depth | Enabled with stencil | Interactable highlight |

Revisit if the project moves to a discrete GPU.

## ADR-004 — Logic in C++, Blueprints are data-only
Development is done by an agent that can't operate the editor GUI. Content is authored by C++ (UBT), editor Python scripts (`Scripts/Editor/`, run headless) and config. So:
- All gameplay logic lives in C++.
- Blueprint subclasses only hold asset references and tuning values, which can be tweaked in the editor.
- No logic is duplicated between C++ and Blueprint.
- Template Blueprints that already contain cosmetic graph logic (hit effects, camera shake) are kept.

## ADR-005 — Evolve template combat code rather than rewrite
`CombatCharacter`, `CombatPlayerController`, `CombatGameMode` and `CombatEnemy` are renamed into NEXUS classes via CoreRedirects and extended. The `Combat*` interfaces and anim notifies keep their template names, because Epic's montages reference them. Their files keep Epic's copyright header for attribution.

## ADR-006 — One AI framework: C++ state machine + AI Perception
Both the security drone and the combat robot use `ANexusSecurityAIController`, which runs these states:
1. Patrol
2. Alert (telegraph)
3. Pursue
4. Attack
5. Search
6. Return

It adds failsafes for path failure, being stuck and leash distance. The template's StateTree arena AI doesn't patrol or search, and StateTree assets can't be reliably authored from code, so it is replaced rather than run alongside.

## ADR-007 — The drone navigates on the ground NavMesh and hovers visually
The drone's collision capsule walks the NavMesh while its body floats above with a bob. This gives reliable pathfinding and recovery without 3D flight navigation.

## ADR-008 — Objective state has one owner
`UNexusObjectiveSubsystem` (a world subsystem) is the single source of truth for power-node progress.
- Nodes report activation, and a set of activated nodes makes reporting idempotent.
- The HUD and gateway subscribe to delegates; nothing polls.
- A restart reloads the map, which recreates the subsystem.

## ADR-009 — UI widgets are built in C++
HUD, menus, pause, settings and end screen are UMG `UUserWidget` subclasses that construct their widget tree in code, styled from one `UNexusUIStyle` data asset. This keeps the UI fully reproducible without manual editor work. Trade-off: layout isn't edited visually.

## ADR-010 — One compact, non-World-Partition level
Static lighting is not supported with World Partition, and a compact district doesn't need streaming. `L_ResearchDistrict` is a classic level, and `L_MainMenu` is separate.

## ADR-011 — Decisions delegated by the user (2026-11-25)
The user asked for autonomous, end-to-end execution with recommended defaults:
- **Scope:** security drone + one combat robot in core; heavy mech, Q/R abilities, cloth cape and minimap are stretch.
- **Combat style:** energy-gauntlet melee, matching the existing unarmed attack animations. No sword: no sword animations are available.
- **Drone design:** ring-rotor hover drone with a red central sensor (reference board 02).
- **Plugins:** Python Editor Script Plugin, Editor Scripting Utilities and Geometry Script (editor-only, bundled with UE).
- **Source control:** local Git + LFS; private GitHub repository on the user's `sudedreamdev-source` account once that account is authorised on this PC.
- **Hero art:** armor built procedurally (Geometry Script) as rigid plates on the UE5 mannequin skeleton, with NEXUS materials on the body. No Blender install unless a later need justifies it.

## ADR-012 — Audio is synthesized, not downloaded
Sound effects are generated by project scripts (`Scripts/Audio/`), so they are original and owned by the project. No third-party audio is used.

## ADR-013: The design image library drives art; assets are built from per-asset specs
- **Reference:** the NEXUS Ultimate Design Image Library is the primary visual reference. It contains concept images, not 3D models.
- **Process:** every model is built from an individual spec in `docs/art/specs/`, using the measured palette in `docs/art/STYLE_GUIDE.md`.
- **Default route:** R1, procedural Geometry Script in `build_content.py`. It is reproducible and needs no approvals.
- **Approval-gated routes:** Blender (R2) and licensed assets (R3) need the user's approval.
- **Roadmap and gates:** see `docs/art/ASSET_PRODUCTION_ROADMAP.md`.

## ADR-014: Stairs are visual; collision is a hidden ramp
- **Why:** headless and rendered autopilot runs showed the character capsule stalling on stepped collision.
- **Rule:** every stairs mesh has no collision. A hidden slope carries the player and the NavMesh:
  - `SM_Stairs_300_Ramp` for the kit stairs
  - the `StairsRamp` box component in `ANexusGateway`, computed from the stairs foot and lip
- **Verified:** the autopilot reaches the mezzanine (station BETA) and the gateway threshold.

## ADR-015: The content build owns material usage flags; the bake owns `_BuiltData`
- **Usage flag:** masters used on baked static meshes set `used_with_static_lighting` in `build_content.py`. These are surface, character and energy, plus hologram (street-prop screens, Phase C) and glass (hub reactor column, Phase C).
  - **Check:** after every bake, search the rendered run's log for `missing usage flag`. Phase C caught the glass material this way: the reactor column rendered dark.
  - **Why:** otherwise the editor bake sets the flag only in memory, and the game renders those meshes with the default material. This was observed on 2026-11-26: walls rendered grey and light strips were missing.
- **`_BuiltData`:** `Nexus.ps1 bake` deletes the generated `L_ResearchDistrict_BuiltData` before baking. `build_levels.py` also removes it when it regenerates the map.
  - **Why:** a stale package from a replaced map cannot be re-saved by the commandlet ("only partially loaded").

## ADR-016: The hub reactor is an event-driven actor with a static/movable split
- **What:** `ANexusHubReactor` replaces the static v1 `SM_Reactor` mesh in the hub (spec ENV-06).
- **Power hook:** it binds to `UNexusObjectiveSubsystem::OnNodeProgress`, like `ANexusPoweredLight`. It never polls the subsystem.
  - `LevelForProgress` maps stations to a level: dormant 0.1, then 0.3 at 1/3, 0.5 at 2/3, and 1.0 only at 3/3. The spec asks for "dim until 2/3, bright at 3/3".
  - The tick only ramps toward the target level and turns the halo rings.
- **Mobility:** the dais, glass column and core are **Static** components, so they take baked lighting and contact shadows. Only the two halo rings and the core light are **Movable**.
  - A reactor spawned during play (tests, scripted spawns) switches those parts to Movable in `OnConstruction`. Static components cannot take a mesh at runtime, and a runtime spawn has no baked lighting anyway.
- **Collision:** the glass column mesh blocks, so the player cannot slip between the ribs.
- **Display override:** `DisplayLevelOverride` holds a fixed level for showcase stages. It is unused in the district.
- **Test:** `Nexus.World.HubReactorFollowsPower`.

## ADR-017: Skyline layout keeps landmarks clear; backdrop pieces are separate
- **Problem:** the random tower rings could place towers inside the 120 m spire halo or the new backdrop buildings.
- **Rule:** `skyline()` skips any tower whose footprint reaches a keep-clear circle or the plaza-to-spire sightline (x 150–400 m, |y| < 65 m). The circles are the spire (70 m) and each `BACKDROP` entry. From the plaza, the spire halo then frames the gateway against open sky.
  - Every random draw still happens, so the rest of the layout does not shift.
  - The district skips 9 of 48 towers and the menu skips 6.
- **Backdrop:** research facility and modular blocks stand on the city floor (35 m below the district). They are movable, have no collision and cast no shadows. They stay at least 7 m from walkable areas and off the gateway sightline.

## ADR-018: GPU budget decisions come from the perf probe
- **Problem:** Phase C dropped the rendered run from 19.53 to 18.01 FPS. The dev PC (UHD 630) is 96 % GPU-bound, so the GPU frame time is what counts.
- **Tool:** `Nexus.ps1 perfprobe [cams] [switches]` runs `ANexusShowcaseDirector` in perf-probe mode on fixed district cameras at 1280×720.
  - For each camera it averages the GPU frame time (`RHIGetGPUFrameCycles`) for 4 s with everything visible, then with one asset group hidden at a time, then with all Phase C groups hidden, then everything visible again. The two all-visible runs differed by at most 0.8 ms.
  - `NexusPerfCVars=r.Foo=0+r.Bar=2` measures console-variable changes the same way.
  - The first camera also logs two `ProfileGPU` pass breakdowns.
- **Findings** (Phase C state, 7 views, average GPU 43.4 ms):
  - Hiding all Phase C content saved 5.1 ms. The cost was per pixel, not per triangle: the white towers fill much of the screen.
  - SSR (quality 3, 4 rays per pixel) was the largest pass at 7.8 ms on the arrival view. It traced every facade pixel (roughness 0.45; window glass 0.12), although rays from distant towers mostly reach the sky, which SSR cannot sample.
  - The translucency lighting volume cost about 5.8 ms per frame in every view. Every translucent material in the project is unlit (holo, glass, portal, beam, energy, and Niagara's default sprite), so nothing samples it.
  - The reactor core light (movable, radius 2000) covered most of the screen on the hub and lane views: up to 1.5 ms.
- **Decisions:**
  - `r.TranslucencyLightingVolume=0` in `[SystemSettings]` (DefaultEngine.ini): measured 5.75 ms on average over 3 views, with no visible change. Any future *lit* translucent material needs this switched back on, or a forward-shaded lighting mode.
  - `M_Nexus_Windows` raises roughness to 0.62 between 25 and 45 m of view depth (`SSRFadeStart`, `SSRFadeLength`). That is past the SSR max roughness (0.6), so the SSR shader exits early on distant facades. SSR on the arrival view went from 7.8 to 6.1 ms. Close-up facades keep the authored values.
  - Hub reactor core light: radius 850 (the dais), switched off while the reactor is dormant, and excluded from translucency lighting.
- **Rejected:**
  - A matte city floor (no SSR on it) showed no measurable saving over 7 views (36.29 vs 36.14 ms, within noise) and removed the tower reflections that make the vista read as a glossy plaza.
  - `r.SSR.Quality=2` saved 5.4 ms but drops glossy reflections. It stays an option for a lower quality preset.
- **Result:** rendered autopilot 21.31 FPS (GPU 42.5 ms), up from 18.01 after Phase C and above Phase B's 19.53. The 7-view probe average went from 43.4 to 36.14 ms. All Phase C content together still costs 3.90 ms on those views (mostly towers and backdrop by screen area).

## ADR-019: Combat pose QA freezes real strike frames and measures armour overlap
- **Problem:** armour is rigid pieces attached per bone to the mannequin. Turnarounds use the idle pose, so they cannot show whether plates collide during attacks (roadmap gate G4).
- **Tool:** `L_PoseStage` (built by `build_levels.py`) with one `ANexusPoseDriver` per subject.
  - The driver plays the attack montage the game uses and freezes it at the trigger time of the Nth `DoAttackTrace` notify, plus an offset for wind-ups. Frames come from the animation data, not from guessed times.
  - It measures every armour-piece pair as oriented bounding boxes in the idle pose and in the frozen pose, and logs pairs that gain more than 1.5 cm of overlap (`NEXUS_POSE_CLIP`).
- **Why boxes:** the pieces are boxes, ellipsoids and cylinders, so oriented boxes are a cheap, conservative stand-in. A reported pair is a candidate to inspect in the captures, not a verdict.
- **Showcase stage:** the full-power reactor moved 60 m behind the stage wall (on its own floor), so the wall hides it from the character turnaround cameras.
- **Result (2026-11-26):** robot 0 flagged pairs in 5 poses. Hero 0 in 4 poses; the charged strike flags 6 joint-area pairs that read as normal layering on screen. Details: [captures/2026-11-26_poses](art/captures/2026-11-26_poses/README.md).

## ADR-020: Packaged builds wait for pipelines; Shipping is tested through the menu
- **Problem 1, empty world after load:** in packaged UE 5.8 builds, a primitive's render proxy is created only once its precached pipeline states (PSOs) are compiled. The engine default is `r.PSOPrecache.ProxyCreationWhenPSOReady=1`, although its help text says 0.
  - On the UHD 630 with its 2020 driver this takes 8–10 s after every map load (about 3,000 requests).
  - Measured with the showcase director's draw counter in the Development package: menu 0 of 128 visible objects drawn at 4 s; district 0 of 582 at 6 s and 178 at 12.5 s.
  - The player saw fog colour, or a half-built district. The editor hides this because its pipelines are already cached.
- **Decision 1:** `UNexusWarmupComponent` on both player controllers.
  - It holds a black camera fade until `PipelineStateCache::NumActivePrecacheRequests()` has been 0 for 0.5 s (30 s cap), then fades in.
  - The gameplay controller pauses the game meanwhile, the intro title waits for the fade-in, and the pause key is ignored.
  - The menu UI stays usable during the wait.
  - In the editor the gate opens in 0.5–1 s.
- **Rejected:**
  - `ProxyCreationDelayStrategy=1` would draw every object with the default grey material until it is ready.
  - Forcing proxy creation would draw the world with hitches.
  - A bundled pipeline cache (recorded `.stable.upipelinecache`) is the production-grade addition. It needs a recording pass and does not remove the first compile on this driver. Noted as a later option.
- **Problem 2, Shipping ignores a map on the command line:** `UGameInstance::StartGameInstance` clears it unless the target defines `UE_ALLOW_MAP_OVERRIDE_IN_SHIPPING`. That define needs a unique build environment, which the installed engine cannot build.
- **Decision 2:** with `-NexusAutopilot`, the main menu presses Start Mission through `UNexusMainMenuWidget::PressStart()` (the button's own handler) once its warm-up gate is open. The packaged test then covers boot, menu, mission and end screen, the same path a player takes.
- **Evidence without logs:** Shipping writes no log. With `-NexusAutopilot` or `-NexusTrace`, the game writes `Saved/Autopilot/BootTrace.txt` (map loads, travel failures, warm-up gates, verdict) and `AutopilotResult.txt` (timings, frames, average FPS). These files located both problems above.
- **Result:** Shipping end to end PASS twice (113 s and 125 s runs, 22.5–22.8 FPS). Details: [captures/2026-11-26_shipping](art/captures/2026-11-26_shipping/README.md).
