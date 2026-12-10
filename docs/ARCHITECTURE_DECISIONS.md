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
- **Source control:** local Git + LFS; GitHub repository on the user's `sudedreamdev-source` account, since renamed `skdreamdev-src`: public code repository, Claude sessions in a separate private one (ADR-029).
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

## ADR-021: Menu and flow QA presses the real buttons; UI fixes it found
- **Problem:** the end-to-end tests only pressed Start Mission, through its handler. Settings, Controls, Quit, the pause menu, Restart, Main Menu and the end-screen buttons were untested (T02, T15, T16, T17). "Needs a human pass" was the open item.
- **Decision:** `UNexusUIFlowSubsystem`, a game-instance subsystem active only with `-NexusUIFlow=menus|replay`, so one run can cross map loads.
  - **Mouse clicks:** a move, a button-down and a button-up at the button's centre, sent through `FSlateApplication::OnMouseDown/OnMouseUp`. Those are the entry points the Windows message handler calls. The OS cursor is not moved.
  - **Hit test first:** before each click, `LocateWindowUnderMouse` must return a path that contains the button. A covered button fails the step and names the widget on top.
  - **Keys and gamepad buttons:** sent through `OnKeyDown`/`OnControllerButtonPressed`, so they take the normal route: focused widget, then game viewport, then Enhanced Input.
  - **Checks:** each press is checked against game state: map loads, pause state, focus, cursor, settings values and the save slot, quality groups, the live window mode and size. "Fresh run" covers stations, nodes, gateway, objective stage, game-mode stats, hero position, the HUD and input focus.
  - **Layout audit:** on every screen, it fails on text outside the viewport, text clipped by its box, overlapping texts, or side-by-side texts closer than 0.6 em (about two word spaces). It reports texts under 12 px.
  - **Verdict:** the last step clicks a Quit button. A pass needs exit code 0, `result=PASS` in `Saved/Autopilot/UIFlowResult.txt` and the game's clean-shutdown line.
  - **Settings:** the player's settings are snapshotted and restored, also when a run fails.
  - **Diagnostics:** an input preprocessor records real key presses and clicks from the desktop during a run, and a failed step reports how many frames it lasted. A stalled session (minimised RDP, GPU hang) can then be told apart from a game bug.
- **Rejected:**
  - Calling the button handlers directly: it skips hit testing, focus and input routing, which is where bugs 4 and 5 below were.
  - The AutomationDriver plugin: adding a plugin needs approval.
  - Moving the real OS cursor: it would take over the user's mouse on the shared desktop.
- **Lesson from building the driver:** the first version used paint-space geometry for click positions. In UE5 that is relative to the window, while mouse events and hit tests use desktop coordinates. Every click therefore landed beside its button by the window's offset, and the report blamed a background image. The diagnosis was corrected and the speculative fix reverted; clicks now use tick-space geometry.
- **Game fixes found by it:**
  1. **Quality label:** the Graphics quality label showed LOW at Epic. `GetOverallScalabilityLevel` returns −1 when `sg.ResolutionQuality` is 0, which a fresh settings file stores. `GetGraphicsQuality` now reads the live groups (`GetMinQualityLevel`).
  2. **Quality changed the window:** `SetGraphicsQuality` called `ApplySettings`, which also re-applies the saved window mode. A windowed game (from `-windowed` or Alt+Enter) jumped to fullscreen. It now uses `ApplyNonResolutionSettings`.
  3. **Display mode:** `IsFullscreen` reads the live window, not the saved mode. Switching to fullscreen stores the current window size, so switching back restores it.
  4. **Menu focus:** `SetInputMode` applies its focus after the current input event. Pausing therefore left focus on the menu, not RESUME, and a gamepad player could not resume with A. `UNexusMenuWidgetBase::EnterMenuInput` names the primary button in the input mode; it is used by the main menu, pause menu and end screen.
  5. **Visible focus:** the menu base ticks and gives the focused control the hover look; sliders and the checkbox brighten. Slate drew no visible focus for these styles.
  6. **Minimum text size:** `NexusUI::MinFontSize = 14` pt: 12.4 px at 720p, 18.7 px at 1080p. 7 texts had measured 10.7–11.5 px at 720p.
  7. **Controls columns:** the keyboard column is 220 wide (was 190); "KEYBOARD / MOUSE" ran into "GAMEPAD".
  8. **Text wrapping:** the terminal and objective texts use explicit wrap widths instead of auto-wrap. Auto-wrap measures with the previous frame's width, so the terminal opened too short and its text spilled out.
  9. **Menu shade:** the main menu's shade is a real gradient (`UNexusGradient`, Slate `MakeGradient`), not a flat band with a hard edge.
- **Not changed (needs the user):** the game is not DPI-aware (engine default `bAllowHighDPIInGameMode=false`). On this 125 % display, fullscreen therefore renders at 1536×864 and Windows scales it up. Enabling it would sharpen the picture but render 1.6× the pixels on the UHD 630.
- **Result:** `menus` 62/62 and `replay` 18/18 pass in the editor and in Win64 Shipping, also in fullscreen at 1536×864. Details: [captures/2026-11-26_uiflow](art/captures/2026-11-26_uiflow/README.md).

## ADR-022: Visual polish pass; geometry material-ID fixes; app icon; warm-up backdrop
- **Problem:** the weakest parts of the captures were code-side, not missing art:
  - the planet showed only its night side, a flat fog-navy disc;
  - the skyline facades were flat white grids of identical black squares;
  - the portal was additive, so the city showed through it and it read as a pale blob;
  - the spire's halo read as a plain pale ring;
  - the packaged game showed Unreal's default icon;
  - the menu sat on black for about 8.5 s at every packaged launch while pipelines compiled.
- **Decisions:**
  - **Planet:** the light is a world-space material parameter (`LightDir`). It stays on the moon light's side of the frame but is turned toward the viewer until it is 55° off the line of sight (about 85° from the moon light's direction), so about 79 % of the visible disc is lit.
    - Surface: bands, pale streaks and two storm ovals on the visible face, in the style guide's sky colours.
    - Shading: a soft terminator, limb darkening, and a day-side rim built from the camera vector.
    - A 6 % larger additive shell (slot 1 of `SM_Planet`, `M_Nexus_PlanetAtmo`) carries the atmosphere glow past the limb.
    - The menu map has no planet: from the menu camera only a sliver of its limb entered the corner.
  - **Facades (`M_Nexus_Windows` v3):**
    - Per bay, a white spandrel and a blue glass ribbon split by mullions.
    - Per building (seeded by actor position): about 18 % solid pier columns and 8 % louvered plant floors.
    - Recess shading at the window head, varied room light, and a faint sky reflection on unlit glass.
    - Thin lines are filtered by their screen footprint and keep their average coverage at any distance. Each axis gets at least half the larger footprint, against moiré at grazing angles.
  - **Portal (`M_Nexus_Portal` v3):** opaque unlit, so the disc hides the scene behind it and, by writing depth, saves shading it.
    - Look: logarithmic spiral filaments around a deep centre, a small hot core tinted by the state colour, a soft inner rim, and sparks drifting inward.
    - `ANexusGateway` still drives Color and Intensity (amber and dim when locked, azure when open). It now also drives `Phase`, which it integrates from the swirl speed every tick.
  - **Halo v2:** white panel body (no window grid), a 2.2 m deep-azure band under it and an azure inner edge (`MI_Energy_AzureDeep`, tier 1), 72 light modules on the outer face, and azure strips under the struts. The body uses `MI_Env_PanelGlow`, the skyline's faint city uplight on a white panel, so its unlit underside reads light slate grey from the plaza instead of navy.
  - **App icon:** `Scripts/Art/make_icon.py` draws `Build/Windows/Application.ico` from the gateway's own seeded block layout: the same random sequence and block tilt as `SM_Gate_Frame`.
    - It writes BMP frames at 16–256 px; 16–32 px use a simplified drawing.
    - UnrealBuildTool embeds the icon when the game is packaged.
  - **Warm-up backdrop:** while the warm-up gate holds the live scene back, the main menu shows `T_MenuBackdrop`. It is a real 1920×1080 capture of the same view without UI (`showcase L_MainMenu "NexusShowcaseHighRes=1920x1080"`).
    - When the gate opens, the menu drops the warm-up's black camera fade at once and fades the still out over 1.2 s.
    - The menu camera holds its start pose until then, so the two line up.
    - The still is fitted to the screen height, because the engine keeps the vertical field of view.
    - Pressing Start during the warm-up darkens the still like the camera fade it covers.
    - The UI flow's menu-ready check also waits for the cross-fade.
- **Bugs found on the way (content build):**
  - **Tori ignored their material ID.** Geometry Script's `AppendTorus` does not apply `PrimitiveOptions.MaterialID` in UE 5.8, so every torus in the project was built in slot 0. Both bugs date from the first generated content, before Phase A. Affected:
    - the reactor's lip, collar and crown lights, and the reactor ring's rim and inner edge;
    - Tower B's deck rim and azure rings, and the facility's balcony rings;
    - the spire's base ring, halo edge and crown ring;
    - the station's crown ring, which now follows the station state (amber unpowered, azure powered);
    - the console bezel and the platform rim;
    - the drone's equator seam, housing lip and rotor inner ring.
  - **Bevels reset chamfer faces to slot 0.** The polygroup bevel gives its new chamfer faces material ID 0, while the original faces keep theirs. 120 bevelled parts with a non-zero slot (112 boxes, 8 cylinders) had chamfers in the mesh's first material. Examples: navy edges on the steel crate corners, and graphite edges on the stone gateway pylons and on the drone's white arm caps.
  - **Fix:** both helpers now remap the part to its slot. `build_content.py` checks every primitive part and warns when it does not carry exactly the material ID it was built with. The full content build reports 0 such parts.
  - **Correction:** the Phase C note "the halo's azure inner edge tonemaps toward white" was a misdiagnosis. The edge was a torus, so it rendered in the white facade material.
- **Review:** an independent code review and three capture-review rounds. Round 1 was checked by hand; round 2, round 3 and the code review had a sceptic check each finding.
  - The code review found:
    - the swirl phase `Time × Speed` jumped while the speed ramped during the unlock, by an amount that grew with the time already spent in the level;
    - fill-scaling would mis-frame the backdrop on wider screens;
    - the line filtering widened lines with distance;
    - the icon's block tilt was mirrored.
  - The capture review found:
    - flecks of the lit city showing through the portal's soft edge;
    - a grey locked core and a near-white open rim;
    - a halo underside that read as one flat neon hoop and left grainy reflections on the wet plaza floor;
    - a dashed reactor collar light (its torus sat inside the 48-sided collar);
    - the planet sliver in the menu.

  The second round found that the halo's unlit underside read navy, and that the glossy gateway pylons reflected it as dark blotches. It also found that the platform's newly lit rim glittered in the floor's reflections.

  All of these are fixed, except two that are only reduced: grainy azure reflections on a few wet plaza tiles, and the rim's glitter on the menu floor (see Known limitations in IMPLEMENTATION_STATUS.md). Round 3, on the final build, found only cosmetic items. They are recorded in the captures README.
- **Rejected:**
  - A ChatGPT planet map or portal swirl now: the code-side fixes come first, and shipping AI images needs the user's decision.
  - A bundled pipeline cache instead of the backdrop: not tried. This driver compiles the pipelines at every launch either way, so the gain is unclear. The still covers the wait, however long it is.
  - Keeping the portal alpha-composite with full occlusion: it looks the same as opaque, but it costs a translucent pass and still let the scene through at its soft edge.
- **Result (measured on the development PC):**
  - Content build: 0 errors, 0 parts with a wrong material ID. Bake: 0 errors, the same 79 warnings (36 lightmap-UV overlaps on the wall and stairs modules, 42 film-grain texture notices, 1 Lightmass quality-level notice). Compile: 0 errors.
  - Tests 7/7. Headless autopilot PASS in 88.1 s. UI flows in the editor and in Win64 Shipping: `menus` 62/62, `replay` 18/18.
  - GPU perf probe, same 9 district views, same day: 36.71 ms before, 36.25 ms after on the final build. That is within the probe's noise, so the static views cost nothing measurable.
  - Rendered autopilot (editor FPS chart): 21.09 FPS on the build before the last two material tweaks (halo panel glow, softer platform rim). For comparison, 21.68 FPS on 2026-11-26. No same-day rendered baseline was run, so this gap cannot be split between the pass and day-to-day variation; the same-day GPU probe above shows no measurable cost. The first iteration, with an alpha-composite portal, ran at 20.60 FPS twice. The final build's FPS runs overlapped heavy CPU load from other applications (game thread 10–16 ms instead of 5–7 ms), so they are not comparable.
  - Win64 Shipping, final build: 718 packages, 0 errors, 0 warnings, 640 MB. Autopilot PASS at 22.69 FPS (its own count). The icon extracted from both packaged executables matches the 32 px frame of `Application.ico` pixel for pixel.
  - **Warm-up cost:** the menu's first warm-up now takes 11.2–12.7 s (3 runs; 3,286–3,326 pipeline requests), against 8.4–10.0 s before (5 launches; 2,992–3,157 requests in the 2 traced ones). There are more pipelines, and the shaders are heavier to compile. The backdrop covers the wait, and the menu is usable throughout it.
  - Evidence: [captures/2026-11-27_polish](art/captures/2026-11-27_polish/README.md).

## ADR-023: Live gameplay checks close T05 and T11–T13; trailer capture and photo mode; the AI bugs they found
- **Problem:** two acceptance tests had never run, T05 (interaction prompt) and T11 (drone patrol). T12 and T13 passed on the AI decision function alone; nobody had checked them live. The portfolio deliverables (`docs/PORTFOLIO_DELIVERABLES.md`) lacked the trailer, the curated screenshots, and the overview and technical write-ups.
- **Gameplay QA (`Dev/NexusGameplayQASubsystem`, a world subsystem):** it runs the shipped systems together in the real district: perception, NavMesh movement, the interaction scan, Enhanced Input and the HUD. Each step is an action plus a check polled every frame, with a timeout in game seconds; the result goes to `Saved/Autopilot/GameplayQAResult.txt`.
  - Set-ups teleport the player. God mode stays on except during the two laser checks: the hit that checks damage and the sidestep shot that must miss.
  - During the interaction and patrol checks the AI ignores the player: the security AI and the laser react only to actors tagged `Player`, and the tag is removed. While one drone is measured, the other units' sight is switched off.
  - Obstacles are spawned box colliders that do not affect navigation: surprises the NavMesh does not know about.
  - Patrol visits come from the AI's own progression: its patrol index moves on, after a closest approach of at most 1.7 m to the waypoint. A NavMesh path can pass near another waypoint, so positions alone mis-ordered the visits in the first runs. The check also requires the expected units: both drones and the hub robot on routes, the bay robot guarding a post.
  - Laser set-ups need a clear sight line (visibility channel) and a clear laser line (the laser traces static, dynamic and pawn objects). The locked gateway's barrier stops the laser but not sight, so a spot behind it is rejected.
  - T13 breaks the line of sight with a wall, as a player hiding would, then moves the player away. It reads where the drone believes the player is and checks that the search goes there.
  - Keys go through Slate when the game viewport has keyboard focus, otherwise through the game viewport client; the result file names the route.
  - `Nexus.ps1 gameplaytest [visual]` runs it in the editor's game mode; `-NexusUIFlow=gameplay` (`package-test gameplay`) starts a mission from the menu and runs it in the packaged Shipping build.
  - Production classes gained read-only accessors only: the drone's shot count and last-hit flag; the AI controller's patrol index, stalled-move count, target visibility and last known position; the hero's jog and sprint speeds; the gateway's portal centre.
- **AI bugs found and fixed:**
  1. **The first-sighting alert lasted 0.39 s instead of 1.0 s.** The controller computed `bRecentlyAware` every update from `LastAwareTime`, which the sighting itself refreshes, and only Patrol and Idle were excluded; during Alert it was always true, so a first sighting used the 0.35 s re-acquire telegraph. The decision function's unit test could not catch it: the rule was right, the input was wrong. The telegraph length is now chosen once, when Alert begins. It is short only when re-acquiring the same player from Search or Return within 12 s, or after being hit.
  2. **The lane drone skipped a waypoint on every loop.** Waypoint 1 of `Route_LaneDrone` lay 1 m from the cover barrier at (7700, -3500), inside its NavMesh hole: no path, so the AI skipped it each loop (8 times in one run; in play only a log warning). Moved to (7650, -3150), 3.5 m clear. The levels were regenerated and re-baked (0 errors, the same 79 warnings).
  3. **A leashed unit could bounce between Return, Alert and Pursue** (from before this work, found by the code review). The leash was measured from the spawn point, and the lane drone's far waypoint sat exactly at its 45 m leash; a sighting during Return started a new chase straight back into the leash. The leash is now measured from the nearest stretch of the unit's own route, and a Return ignores sightings until the unit is back within 80 % of its leash (unit-tested).
  4. **After the player's death,** units kept attacking the body for the 3 s before respawn, and the respawned player could get the short re-acquire telegraph. A defeated player is no longer a target, a hit that lands after the death changes nothing, and the short telegraph needs the same actor (code review, both rounds).
  5. **A hit during a full-length Alert did not shorten it** (code review): a unit seen at close range stood still for 1 s while being hit. A hit now ends the Alert at the short telegraph's length.
  6. **Sightings a leash Return ignores still counted as awareness** (code review, round 2): the next sighting inside the area got the 0.35 s re-acquire telegraph, although the unit had ignored the player all the way home. Ignored sightings no longer count; one constant (`NexusReturnReacquireFraction`) holds the 80 % rule for the decision function and the controller.
  7. **A hit could leave the player "visible" behind walls** (from before this work, code review round 2). A hit set the visibility flag from one line trace, and the sight sense reports changes only: if the sense had never seen the player (a punch from below the drone's view cone), no event ever cleared the flag. A player who then slipped behind cover was tracked through it, and the chase never gave up. The sense's own state is now kept apart, and a hit reveals the attacker for `LoseTargetGrace` (1.5 s), only while the line of sight is clear.
  - Also seen and kept: the locked gateway's barrier stops the drone's laser but not its sight. A player behind it can be seen but not hit, which only protects the player.
- **Trailer capture (`Dev/NexusCaptureSubsystem`, `-NexusRecord=<dir>`):**
  - The game runs on a fixed 30 fps step (`FApp::SetUseFixedTimeStep`). A PC that renders about 20 FPS records smooth 30 fps footage of real gameplay.
  - UMG widgets do not follow that step on their own: in UE 5.8 `Slate.UseFixedDeltaTime` does not reach a widget's `NativeTick`, which still receives the real frame time (code review, round 2; measured before the fix: a 5 s banner lasted 2.13 s of game time, 4.18 s of real time). The HUD and menu widgets now take their timers and fades from `NexusUI::FrameDelta`: the game's step when it is fixed, Slate's delta otherwise, so normal play is unchanged.
  - Frames come from the window's back buffer as Slate presents it (`FFrameGrabber`, the engine's MovieSceneCapture module), so the UI is painted once per frame. The first version requested a UI screenshot every frame; that repainted the window and ticked every widget twice on a real-time clock, so banners and fades played several times too fast (code review). JPEGs are written on worker threads, and the recorder waits for every write before it reports.
  - The grabber pairs requests with presented frames in order, so a frame Slate does not present (a minimised window) is not requested: later images keep their index, and `summary.txt` counts the skipped frames. PNGs are written opaque (the back buffer's alpha is not coverage).
  - `frames.csv` logs the camera per frame. `sounds.csv` logs every sound the game starts (a hook in `NexusVisuals`, the one place sounds are played, plus the game modes' music and ambience loops), every sound game code stops early (`NexusVisuals::StopSound`, e.g. a laser charge the drone abandons), and the position, volume and pitch of each looping emitter every third frame. Audio runs in real time, so the soundtrack is rebuilt rather than recorded.
  - The folder is read up to whitespace only: UE passes an argument without spaces unquoted, and the default parser cut a path at its first `)` (the project path has several). `Nexus.ps1 record` resolves a relative folder from PowerShell's location and trims a trailing backslash, which escaped the closing quote.
  - `Nexus.ps1 record` runs it in the editor's game mode with DPI awareness switched on for that process only, so frames are native 1920×1080. Shipping builds cannot override ini settings from the command line (`ALLOW_INI_OVERRIDE_FROM_COMMANDLINE` is off in Shipping), and the project's DPI setting stays the user's open decision.
  - The autopilot's `-NexusAutopilotCinematic` eases the camera onto the running direction instead of snapping it; test runs keep the old behaviour.
- **Trailer edit (`Scripts/Video/make_trailer.py`, the cut in `Scripts/Video/trailer_cut.json`):** it cuts the chosen beats with short dissolves, adds four captions and a closing card, and rebuilds the soundtrack from the game's own WAVs at the frames where each sound played. One-shots get the game's distance falloff (SA_World) and a stereo position from the camera; looping emitters follow their logged position, volume and pitch frame by frame (a station's hum steps up inside its activation beat); a sound the game stopped early ends there; the district ambience runs under the district beats and the menu music under the whole trailer. A hand-picked cut is checked against the capture's length before anything is rendered.
- **Photo mode (`Dev/NexusPhotoDirector`, `-NexusPhotos=WxH`):** the autopilot asks for stills at story moments. Time is frozen with global time dilation, not pause: a paused world does not update the camera manager. The HUD is hidden, a camera frames the player and the subject with line-of-sight checks, and `HighResShot` renders the view. Each subject has its own aim point (the portal centre, an interactable's focus point, a drone's hovering body). The first version aimed at the actor bounds, which include the gateway's 90 m beacon and the drone's stretched laser beam, and pointed several photos at the sky. During a cinematic (the ending) the photo uses the cinematic's view and leaves its camera alone.
- **Review:** two independent code reviews, each finding checked by a sceptic before it was fixed.
  - Round 1, all of the above in 5 areas: 20 findings confirmed and fixed (one from before this work, the leash), 2 refuted.
  - Round 2, the round-1 fixes and the new tools: 16 findings, all confirmed and fixed (one from before this work, the hit reveal). Among them: the UMG clock above; the QA's own E presses counted as real input by the UI flow's watcher (they are now marked synthetic); a chase-speed check that could not fail (the drone was already in range and never moved; the player now starts 16–19 m away in clear view, and the check needs a measured top speed above 1 m/s and at most the hero's jog speed); station photos taken after the autopilot had walked away (it now holds still until the photo is done); the ending photo taken during the gateway's camera blend; and the recorder issues above.
- **Limits:**
  - The checks teleport the player between set-ups instead of walking.
  - The trailer is played by the autopilot. Its closing card said so until 2026-11-28; it now credits the creator, Sude Karatas, and makes no claim about who played. The capture notes keep the record.
  - The new tools are off unless their switches are given; normal play is unchanged apart from the AI fixes above.

## ADR-024: A five-sector campaign of large levels, built from the same kit
- **Request (owner, 2026-11-27):** "so many levels", "map must be large", "make the game perfect", then "decide by yourself end to end". Multiple levels were optional scope in CLAUDE.md §4; the owner has now asked for them.
- **Decision:** five sectors played in order, each a classic level with baked lighting (World Partition is still ruled out by static lighting, ADR-010):

  | # | Map | Walkable bounds | Stations | Security | Character |
  |---|---|---|---|---|---|
  | 1 | `L_ResearchDistrict` | 168 × 110 m | 3 | 2 drones, 2 robots | the original slice, unchanged |
  | 2 | `L_FoundryYards` | 262 × 224 m | 3 | 3 drones, 3 robots | open yards, cargo containers, gantry cranes, tanks, pipe racks, a 134 m gantry walkway, concrete floors, amber haze |
  | 3 | `L_SkybridgeTransit` | 332 × 166 m | 3 | 4 drones, 2 robots | tower decks joined by 60–76 m spans over the void on support pylons; the terminus gateway is in sight from the first span |
  | 4 | `L_CryoArchive` | 422 × 260 m | 3 | 3 drones, 3 robots | walled halls with ceiling beams, a hub with the reactor, north and south archive wings, cryo pods, the vault |
  | 5 | `L_NexusCore` | 302 × 240 m | 4 | 3 drones, 3 robots | a 100 × 100 m core around the last gateway, four satellite decks, the NEXUS spire behind it |

  The bounding areas of sectors 2–5 are 3.0–5.9 times the district's. A headless autopilot needs 154–244 s of game time per new sector (Foundry Yards 161 s, Skybridge Transit 154 s, Cryo Archive 244 s, Nexus Core 197 s; the district 85 s), 840 s for the whole campaign, with no patrol waypoint reported unreachable.
- **Campaign flow (C++):**
  - The level list is `CampaignLevels` in Project Settings > NEXUS (`DefaultGame.ini`): map, title, intro line and a summary, so the sector select can show every level without loading it. `GameplayMap` remains the one-level fallback.
  - `UNexusGameInstance` owns the flow: `StartMission` (NEW GAME), `StartLevel` (sector select; locked levels refused), `ContinueCampaign`, `RestartLevel` (pause RESTART SECTOR and end-screen REPLAY SECTOR reload the current level, not level 1) and `AdvanceToNextLevel` (NEXT SECTOR). The current level comes from the loaded map's name, so a level started from the editor or the command line knows its place.
  - The campaign is set up before `Super::Init()`: that call initialises the game instance subsystems, and the UI flow QA builds its step lists there (code review: with the list still empty, the replay flow was built for a one-level game).
  - Progress is a separate save, `UNexusProgressSave` in slot `NexusProgress`: the highest unlocked level, the level CONTINUE opens (the one after the last level completed, or the last level started), the best time per level, and whether the campaign is complete. It is not in the settings save, which is rewritten from scratch on every settings change.
  - Run totals live on the game instance, because each level's game mode is destroyed on travel. A replay replaces the level's earlier result, so the final screen never counts a level twice.
  - The gateway ending is unchanged. At its end the player controller records the level and shows either **SECTOR n / N SECURED** (the level's stats, NEXT SECTOR, REPLAY SECTOR, MAIN MENU) or, after the last level, **MISSION COMPLETE / SIGNAL RESTORED** with the run's totals.
  - Menu: CONTINUE (only when there is progress; it then has the focus), NEW GAME, SELECT SECTOR (a page listing the five sectors with their summary and best time; locked ones disabled), SETTINGS, CONTROLS, QUIT. Each sector button routes its click through a small proxy object carrying its index (UMG click handlers take no arguments).
  - While a level's shaders warm up, a title card (SECTOR n / N, title, summary) sits over the black hold; the intro banner and a HUD line show the sector name.
  - The hard-coded "3 stations" left in the game mode and the district-only texts were removed.
- **Sector builder (`Scripts/Editor/campaign_levels.py`):** a small vocabulary on top of the district's helpers: `deck`, `bridge`, `raised_deck`, `bay`, `station`, `drone`, `robot`, `guard`, `gateway_plaza`, `lamp`, `fills`, `container`, `crane`, `tank`, `pipe_rack`, `cryo_pod`, `pylons`, `sector_sky`. Each sector is one function of placements in one coordinate system. The builder records every walkable rectangle and derives from them the NavMesh and Lightmass volumes, the reflection captures, the skyline's keep-clear zones and the city floor.
  - Rail and wall gaps are cut **exactly** to the bridge or hall that meets them (`_intervals`). The first version skipped whole 400 cm modules near an opening, which could leave up to 1 m of open edge beside a bridge.
  - `Nexus.ps1 levels [maps]` builds only the maps named (every rebuilt map loses its bake); `bake [maps] [Preview|Production]` bakes each map with its own log (default: every gameplay map); `autopilot [map|campaign]`; `package-test campaign`.
- **New props (Geometry Script):** `SM_Container_600` (corrugated, four paints), `SM_Tank`, `SM_PipeRack_800`, `SM_CryoPod`, and support pylons under long bridges. Sector floors: worn concrete in the foundry, a satin panel floor elsewhere. The district's glossy floor gives each 2 m panel a random roughness of 0.11–0.29; on the sectors' wide decks every other panel mirrored the bright sky, a checkerboard seen in the first review renders and still there after the Production bake.
- **QA:**
  - `-NexusAutopilotCampaign` plays every sector through the real NEXT SECTOR button. It writes `AutopilotResult_Level<n>.txt` per level, plus the final verdict with one line per level; screenshots carry the level number. Without the switch a run ends at the first level's end screen, as before. If NEXT SECTOR cannot be pressed, or the next map has not loaded 120 s later, the run fails. A campaign run that falls back to the main menu also fails, instead of starting sector 1 again.
  - `-NexusStartLevel=N` makes NEW GAME start at sector N (packaged builds ignore a map on the command line, ADR-020).
  - QA runs use their own progress slot (`NexusProgress_QA`), reset at boot. They never touch a player's campaign and always see the menu a new player sees.
  - The UI flow: NEW GAME replaces START MISSION, and the focus order includes SELECT SECTOR. A new sector-select step checks that only sector 1 is open. The replay flow secures sector 1, replays it, returns to the menu and checks that CONTINUE opens sector 2. The station count is read from the level (POWER 0/n).
- **Code review (one round, three areas, each finding checked by a sceptic):** 15 findings: 12 confirmed (11 distinct; the QA progress carry-over was found twice) and 3 refuted. All 11 were fixed. High: the replay UI flow was built before the level list existed and would always fail; the Cryo Archive vault's exit was 12 m wide but its bridge 8 m, leaving two 2 m holes into the void. Medium: a failed NEXT SECTOR travel made the campaign autopilot loop through sector 1 forever; a Foundry robot spawned inside a cargo container. Low: QA progress carried over between runs, so captures showed CONTINUE focused while the autopilot pressed NEW GAME; campaign screenshots overwrote each other; a plain `bake` restored only the district after a plain `levels` had cleared every map; a patrol waypoint inside a container; raised-deck pillars entirely below the floor; a lamp post in a bridge mouth; a lamp base clipping a cover barrier.
- **Limits:** the sectors are built from the slice's kit and new primitive props, not hand-modelled environments. The live gameplay checks (T05, T11–T13) still run in the district only. Each sector's first load pays its own shader warm-up.

## ADR-025: A realistic planet and a sky that stays at infinity
- **Request (owner):** "the planet must be realistic".
- **Before:** the planet was a gas giant drawn from sums of sines in the material, in the sky's own colours. Height fog veiled it by about 40 %, and a hand-placed light 85° off the moon light lit it. It was a real 400 m sphere 3 km away, so it drifted as the player walked.
- **Generated maps (`Scripts/Art/make_planet.py`):** system Python with numpy and Pillow, deterministic; the PNGs are committed in `SourceArt/Planet`. The planet is a 2048 × 1024 terrestrial world with invented continents:
  - albedo: oceans with shelves, biomes by temperature and moisture, ice caps and sea ice;
  - clouds: latitude belts and cyclones;
  - masks: ocean (for glint), city lights, land height;
  - a relief normal (east, north, up).
  A 4096 × 2048 star field with a Milky Way band goes with it. Every map is evaluated on the 3D unit-sphere point, so there is no longitude seam and no pole pinch. Three rounds, each checked by an independent reviewer: fail, fail (better), pass (better). The rounds fixed: bimodal cotton-wool clouds (area at 0.1–0.5 opacity 9.6 % to 22.4 %, at 0.9 and above 34.7 % to 22.9 %); cyclones that looked like a twirl filter (radial streak coherence 0.84 to 0.60); city lights merged into orange smears (largest bright region 3,177 to 74 px); relief embossed along every coast (coast/inland tilt 2.95 to 0.38); a canal-like mountain stripe; caustic-like desert veins; ice edges along a line of latitude (edge std 2.9° to 5.4°/7.2°); snow specks; torn-paper dust lanes in the Milky Way. Left, per the last review: cloud shapes are generic noise apart from the two hurricanes, both poles are at winter-maximum whiteness, and the night lights are dots rather than road and coast networks.
- **Planet material v3 (`M_Nexus_Planet`):** lit in the planet's own frame (the light and view vectors are turned into local space). It has:
  - relief lighting from the normal map;
  - a sharp terminator with twilight reddening;
  - ocean glint;
  - drifting clouds, lit past the terminator, with their shadows on the ground;
  - city lights on the night side;
  - a blue limb haze.
  Equirect lookups use seam-safe derivatives (`SampleGrad`), so no one-pixel line appears at the date line.
- **Atmosphere shell v2:** single scattering along the view ray through an exponential shell (Rayleigh phase plus a small forward Mie lobe), drawn only outside the disc.
- **Sky v2:** the same gradient, with the generated, pre-filtered star field instead of hashed cells.
- **`ANexusSkyAnchor`:** after the camera has moved (`TG_PostUpdateWork`), it places the dome and the planet at the camera plus their starting offset. Their direction and size never change on 400 m sectors, and nobody can walk to the dome's edge. It also gives the planet its sun direction and a slow spin. Each sector places the planet in a different part of its sky, lit from a different side.
- **Import:** BC7 albedo, BC5 normal, the masks, and uncompressed grayscale clouds and stars. None are streamed: the material computes its own UVs, so the streamer cannot judge which mip is needed.

## ADR-026: Characters: a suit instead of a bare mannequin, textured armour, a real helmet
- **Request (owner):** "the characters are not realistic yet". The subsystem map found the cause:
  - the hero and the robot were the UE5 mannequin under 36–48 floating rigid primitives;
  - they had flat colours and no textures;
  - the grey mannequin showed between the plates: back, legs, hands, chin, and the robot's face.
- **Route:** no Blender and no licensed assets, because both need the owner's approval (CLAUDE.md §1, §8). Everything is generated: Geometry Script meshes, numpy textures, materials.
- **Suit body (`M_Nexus_SuitBody`, on the mannequin mesh):**
  - **Regions:** the body is split into suit regions by its rest-pose position: gloves past the wrist, cuffs, sleeves, elbow and knee joint pads, thigh and shin panels, boots, a belt and a hood. The position is pre-skinned, so the regions ride with the skin. UE 5.8 offers it only in the vertex shader, so it goes through vertex interpolators.
  - **Per region:** its own colour, roughness and detail normal (a technical-fabric weave or armour panelling), with seams where regions meet.
  - **Piping:** thin emissive lines at the cuffs, the boot tops, the belt, the collar and down the outer seams.
  - **Hero:** navy with azure piping and a matte hood.
  - **Robot:** graphite with red piping, and a gloss-black faceplate where the mannequin's face used to show.
- **Armour and props (`M_Nexus_ArmorPBR`):**
  - **Detail maps:** generated panel, brushed-metal and mask maps, applied triplanar in each piece's own frame at its real size (object position times object scale). The pieces are stretched unit meshes, so their UVs cannot carry a texture.
  - **Wear:** grunge in the roughness, scratches that show bare metal, and dirt in the recesses.
  - **Normal:** built in object space and output in world space.
  - **Finish:** the hero's silver and navy armour went from mirror chrome to satin (roughness 0.44 and 0.42).
- **Helmet v3 (`SM_Hero_Helmet`):** one real-size mesh instead of two intersecting spheres. It has an ellipsoid shell, a wrap-around dark visor band with an azure slit at eye level, a silver chin guard, a flared rear neck guard, a segmented crest and ear modules. `AppendRevolvePolygon` ignores the primitive's material ID in UE 5.8 (like `AppendTorus`), so the builder remaps it.
- **More cover:** three segmented abdomen plates and two flank plates hide the mannequin's torso anatomy. The robot shell lost its pink cast and is now a neutral white-grey.
- **Pass 2 (2026-11-29):** real-size **pauldrons** for both characters replace three or four stretched ellipsoids per shoulder. Each is a domed cap and three overlapping lames revolved about the arm's own axis over the outer side, with a trim strip; the left arm mirrors it (Y scale −1). Real-size **breastplates** have a sculpted side profile, a centre keel and pectoral ridges. Each part is saved once per palette, because a piece's material override would paint every slot. The robot's eye light now sits 60 cm out at 0.25 strength (it was 35 cm and 0.4) and no longer washes the white head pink. The armour material samples its triplanar wear masks once instead of three times (9 to 3 texture samples per pixel for those maps).
- **Detail maps (`Scripts/Art/make_detail_textures.py`, `SourceArt/Textures`):** armour panelling, technical fabric, brushed metal, concrete and packed masks, all tileable. An independent check after each of two rounds (pass, then pass and clearly better). The second round fixed: aliased concrete grain (curl/div 0.50 to 0.03; sparkle gone); a fabric weave that vanished by mip 2 (mip-2 relief 26 % to over 90 % of mip 0); armour seams that striped when tiled; two-tone roughness; and big repeating dirt pools (texels above 0.4: 28 % to 9 %). Left: the fabric may shimmer at mip 2, and the concrete's spall clusters and the roughness blotches still give the tile period away at a distance.
- **Limits:** this is still the mannequin's skeleton, proportions and animation set under generated armour. It is far closer to a finished character than before, but it is not a sculpted, hand-textured hero. A production-quality hero needs Blender (sculpt, retopology, bake) or a licensed or commissioned model, and both are approval-gated (roadmap Phase D). The B4 design lock is still the owner's.

## ADR-027: Daily push and a daily ten-minute improvement session
- **Request (owner, 2026-11-29):** "push the src file to the github ... everyday by yourself", then "develop small step with your rich imagination for 10 minutes only everyday to make perfectly this project".
- **Daily push (Windows scheduled task "NEXUS Daily GitHub Push", 20:00):** `Scripts/Build/DailyPush.ps1` commits any project changes as "Daily sync <date>" and pushes `main` with the repository's own credential helper. On days without changes it still pushes, and GitHub reports "Everything up-to-date"; it makes no empty commits. It checks afterwards that GitHub's `main` matches the local head. It skips on another branch or during a merge or rebase. Log: `Saved/Logs/DailyPush.log`. Verified twice by starting the task by hand (result 0, hashes matched).
- **Daily improvement (task "NEXUS Daily Improvement", 18:13):** `Scripts/Build/DailyImprove.ps1` runs Claude Code headless: the `claude.exe` that ships with the VS Code extension, the newest version found. It works from the instructions in `Scripts/Build/DailyImprove_prompt.md`, with a 12-minute hard stop.
  - The session takes the top item of `docs/IMPROVEMENT_BACKLOG.md`, or a better idea of its own. It implements it, verifies it with the project's own checks, ticks the backlog, logs a row in `docs/CHANGELOG_DAILY.md`, and commits and pushes only verified work.
  - **Guards:**
    - The wrapper skips the day when the project already has uncommitted changes or Unreal or the game is running.
    - Anything the session leaves uncommitted goes into a git stash, so the 20:00 push never publishes unverified work.
    - The prompt forbids installs, downloads, purchases, settings or visibility changes, force pushes and history rewrites. A tool deny list blocks force pushes, hard resets, rebases, amends, `gh`, recursive deletes and web access.
    - Map rebuilds must be re-baked at Production quality within the time box.
  - Checked with `-DryRun`: the scheduled wrapper started the CLI headless and got a reply in 4 s, with no tools used and no changes made.
- **Cost and limits:**
  - Each daily session uses the owner's Claude usage.
  - Both tasks run only while the owner is signed in to Windows (a disconnected Remote Desktop session counts); after a missed time they run at the next sign-in.
  - The session has shell access in the owner's account. The rules above are instructions and a partial deny list, not a sandbox.
  - Removal: `Unregister-ScheduledTask -TaskName "NEXUS Daily Improvement" -Confirm:$false`, and likewise for "NEXUS Daily GitHub Push".

## ADR-028: Blender-built characters on the mannequin skeleton
- **Request (owner, 2026-11-29):** "use blender to make the character models perfectly end to end". This is the owner's explicit approval for Blender, the route CLAUDE.md §8 (c) and the hero spec CH-01 §10 kept for "version 3".
- **Install (no system changes):**
  - Blender **5.2.5 LTS**, the official portable zip from download.blender.org. Its SHA-256 (`1fad54a6…bb29a`) matched the official `.sha256` list.
  - Extracted to `..\Tools\blender-5.2.5-windows-x64`, next to the project and outside the repository: no installer, registry entries or system settings. The downloaded zip (406 MB) is kept in `..\Tools\_download` and can be deleted.
  - Everything runs in background mode (`blender -b --factory-startup`, Cycles on the CPU), so the iGPU over Remote Desktop is no obstacle.
  - `Nexus.ps1 blender <script>` runs a script from `Scripts/Blender` (or the Blender that `NEXUS_BLENDER` names). `Nexus.ps1 py <script> [rhi|editor]` runs any editor script.
- **Pipeline (all scripted, reproducible):**
  1. `Scripts/Editor/export_mannequin.py` exports `SKM_Manny_Simple` and the ten animations the armour must survive to FBX in `Saved/BlenderExchange` (git-ignored: it is Epic's content). It has to run inside the full editor (`py export_mannequin.py editor`): in a commandlet the skeletal-mesh FBX exporter asserts on a missing `MeshObject` (UE 5.8).
  2. In Blender, `build_hero.py` and `build_robot.py` model the characters on the mannequin in its reference pose, skin them, unwrap them, bake their masks and export FBX. The shared modules are `nexus_common` (FBX in and out), `nexus_hs` (modelling toolkit), `nexus_export` (UVs and bakes) and `nexus_render` (Cycles previews and the game's animations).
  3. `Scripts/Editor/import_characters.py` imports them with Interchange onto `SK_Mannequin` with `PA_Mannequin`, and **re-checks the reference pose bone by bone** on every import.
  4. `Scripts/Editor/build_characters.py` (also part of a full `content` build) creates the mask textures, `M_Nexus_CharBaked` and its instances by slot name, three generated LODs, and the data-asset switch.
- **Round trip proven first** (`roundtrip_test.py`, then `NEXUS_IMPORT=roundtrip`): the unchanged mannequin went UE → Blender → UE and matched all 89 bones of `SKM_Manny_Simple` within 0.0002 cm and 0.0003°. What it took:
  - bone axes left as stored (primary Y, secondary X, no automatic orientation);
  - the armature object named `root`: Blender turns the weightless root bone into the object, a different name adds a bone, and `Armature` drops it, leaving the IK bones unparented ("cannot merge bone tree");
  - working at an identity world transform, and restoring the importer's hidden 0.01 scale just before export;
  - stripping object-level channels from animation clips posed in Blender.
- **Hero (spec CH-01):** the mannequin body becomes the undersuit. The 118 armour parts are *plates*.
  - **Plate method:** an outline is drawn in the domain of a projection (a cylinder around the torso or a limb, a polar cap, a sphere). A dense triangulation is cast onto the body, lifted by a clearance, smoothed and domed, then thickened with bevelled rims and weighted normals.
  - **Designed shells:** the helmet, knee and elbow caps and the layered pauldrons ride on super-ellipsoid shells rather than the body. The pauldron sphere is centred on the shoulder joint, so it turns about the joint with the arm.
  - **Details:** the helmet has a navy dome, a silver faceplate, a black visor with the azure V slits, swept crests and ear rings. The chest has a two-plate breastplate, a keel and a core. Further down are chevron abdomen plates, a power pack, a belt with pouches, gauntlets, hand plates, thigh, knee and shin armour, and boots, plus azure lines and panel grooves.
  - **Skinning:** weights transfer from the body under each plate and are smoothed across it. The helmet, caps, hands, pauldrons (upper arm 75 %, clavicle 25 %) and pack are rigid.
  - **Body:** the head inside the helmet is removed and the body is decimated from 84k to 42k triangles.
  - **Mesh:** 124,536 triangles, 64,597 vertices, six slots (`Suit`, `ArmorNavy`, `ArmorSilver`, `Trim`, `Visor`, `Energy`).
- **Robot (spec EN-02):** a machine, so there is no body. **127 rigid parts**, each on one bone, give clean articulation with no skin stretch:
  - an angular head with a red eye slit, two-layer chest shells with a ringed core, a finned back plate;
  - an exposed spine with three lit rib rings, a pelvis with hip plates, superellipsoid shoulder guards with red stripes;
  - armoured limbs with joint hubs, pistons and red joint lights, articulated three-segment fingers, heavy feet.
  - **Mesh:** 36,884 triangles, five slots (`Shell`, `Frame`, `Joint`, `RedEnergy`, `RedPaint`). Each robot used to be the full 92k-triangle mannequin plus its armour pieces.
- **Textures:** one 2048² mask per texture set, baked with Cycles in the reference pose: `T_Hero_Suit_M`, `T_Hero_Armor_M` and `T_Robot_M`, with R = occlusion, G = bevelled-edge mask, B = cavity (`SourceArt/Characters`). There is no high-to-low normal bake: the bevels are real geometry.
- **Material `M_Nexus_CharBaked`:** UV-mapped, so detail sticks to the skinned surface.
  - **Masks:** occlusion and cavity darken the colour and feed the ambient-occlusion output.
  - **Edge wear (`Wear`):** bare metal shows on the bevelled rims.
  - **Detail:** a tiling detail normal (brushed metal, panelling or fabric) and grunge from the existing detail maps.
  - **Rim:** the same rim as the other character materials.
  - **Energy slots:** these use the existing energy instances.
  - **Slot assignment:** it needs new `SkeletalMaterial` structs; editing the ones `get_editor_property` returns only changed copies, and the slots stayed on `WorldGridMaterial`.
- **Code (`ANexusCombatRobot`):**
  - **State colour:** the robot's energy slots get the state-colour instances, as the separate pieces did.
  - **Eye light:** without an eye piece it is placed from the head bone, and its intensity factor drops from 0.25 to 0.1, since the mesh's own slots glow (0.25 washed the new head and chest pink).
  - The hero needed no code change: an empty armour list and an empty body-material list are no-ops.
- **Fallback:** without the imported meshes, `build_content.py` keeps the mannequin with the Geometry Script armour (those assets stay in `Content`).
- **Checks:** Blender renders in eight of the game's own animations (jog, three attacks, charged strike, dash, heavy hit, jump, death), in-engine turnarounds, and the attack poses on `L_PoseStage`. The menu backdrop still was re-captured with the new hero, and the trailer was re-recorded with both characters the same day (TEST_PLAN, "Trailer re-record"). Test results are in TEST_PLAN "Blender characters build (2026-11-29)".

## ADR-029: Public code, private Claude sessions, and a push after every reply
- **Requests (owner, 2026-11-30):**
  - First: "push all source files to the GitHub (logged in VS Code) as private including Claude Session everyday whenever I give you any prompt or command or although I don't give you any command once the this session is active".
  - Then the same request with "as public". Asked which setup was meant, the owner chose **code public, Claude conversations private**.
- **Account:** the account signed in to VS Code is `skdreamdev-src`. It is the project account `sudedreamdev-source`, renamed (same GitHub user id). Each repository's own credential helper takes the token `gh` holds for that account; the PC's active `gh` account is untouched.
- **Repositories:**
  - **`skdreamdev-src/nexus-beyond-the-future` (public):** the game's code, docs, content and trailer.
  - **`skdreamdev-src/nexus-claude-sessions` (private):** the Claude Code sessions, in `NexusClaudeSessions/` next to this repository (a git repository of its own, with LFS).
  - **How the switch was made:** for about an hour the sessions sat in this repository while it was private. Removing them from the history and force-pushing would have left the old commits reachable on GitHub (its activity page lists force pushes). So the history after `6f2105e` was rewritten without them, the old GitHub repository was renamed `nexus-beyond-the-future-archive` and kept private, and the clean history went to a new public repository under the old name.
- **Session export:** `Scripts/Build/export_claude_sessions.py` copies the Claude Code sessions of the VS Code workspace (`workspace/`) and of the daily improvement sessions (`nexus/`): main transcripts, subagent and workflow transcripts, tool results and the memory notes.
  - **Images:** screenshots inside the transcripts go to `blobs/<sha256>.<ext>` through LFS, and the text keeps an `@blob:` reference. `Scripts/Build/restore_claude_session.py` rebuilds a session byte for byte; checked on the 27,268-line main transcript and an 85 MB subagent transcript, with 0 lines differing apart from the redactions.
  - **Redaction:** email addresses (the Claude account emails in the session context) and token-shaped strings (GitHub, Anthropic, AWS, Google, Slack, private keys, bearer tokens) are replaced before anything is written. A final check on every output stops the sync if a token pattern survives. First export: 93 addresses redacted, no tokens found; all 62,130 JSON lines still parse.
  - **Layout:** files over 10 MB are split at line boundaries into parts that never change once full. Only files whose size or time changed are processed again (about 25 s while a long session grows).
  - **Size at the first export:** 211 MB of text and 2,441 images (453 MB in LFS).
  - Sessions that Claude Code later deletes on this PC (it cleans up old transcripts) stay in the sessions repository.
- **When it runs:** `Scripts/Build/SyncPush.ps1` exports and pushes the sessions repository, then commits everything that changed here and pushes the current branch and `main`, and compares both with GitHub.
  - **After every Claude reply** in the VS Code workspace: a `Stop` hook in `<workspace>\.claude\settings.local.json` (the folder above this repository, so not in Git) runs `SyncHook.ps1`, which starts the sync hidden and returns at once.
  - **Daily at 20:00:** the existing task "NEXUS Daily GitHub Push"; `DailyPush.ps1` now calls `SyncPush.ps1 -Trigger daily`. It also runs on days without a prompt, and packs loose objects once a day.
  - **Guards:**
    - One sync at a time (named mutex).
    - Skipped while the daily improvement session runs (that session also sets `NEXUS_NO_AUTOSYNC=1`), during a merge or rebase, or while Git holds its index lock.
    - It refuses to export when `NexusClaudeSessions` is not its own git repository, so the sessions cannot fall into this public one.
    - Log: `Saved/Logs/SyncPush.log`.
- **Consequences:**
  - The sessions repository must stay private: it holds whole conversations, local folder paths, other account names and tool output.
  - The private archive repository still contains the sessions in its history. It can be deleted on GitHub when no longer wanted.
  - Each reply makes an "Auto-sync …" commit in the sessions repository, and in this one when project files changed.
  - Fourteen texture assets in this repository still store their import source path (this project's own folder on the development PC). That was already public before this change.

## ADR-030: Completion pass: the DPI default, sector ambiences, pause and result screens, cosmetic feedback
- **Request (owner, 2026-12-01):** "complete this project end to end by yourself". This pass closes what could be closed without the owner: the open DPI decision (taken with a default that costs no frame rate), the improvement backlog's player-facing items, and a fault in the daily session. The gates that stay with the owner are unchanged: the character design lock (B4), a human playtest (T04), sharing the player zip and deleting old captures.
- **High-DPI displays (the open decision since ADR-021), decided:**
  - The game is now DPI-aware (`bAllowHighDPIInGameMode=True`, and `bAllowHighDpiWhenUnattended=True` so the automated runs test what players get). Its UI and text are drawn at the display's native resolution instead of being upscaled by Windows.
  - The cost that kept this open, 1.6 times the pixels at 125 %, is avoided: in fullscreen, `UNexusGameInstance::ApplyRenderScale` sets the 3D resolution to the quality preset's screen percentage divided by the DPI scale. At Epic on a 1920×1080 display at 125 % the scene renders 1536×864 pixels, the same as the DPI-unaware build, and the engine's temporal upscaler fills the native frame.
  - It runs on every viewport resize, window-mode change and map load, and after a quality change (an overall quality level resets the 3D resolution). A window renders at the preset's percentage, as before. On a display at 100 %, nothing changes.
  - The DPI scale is the monitor's effective DPI under the window's centre (`FPlatformApplicationMisc::GetDPIScaleFactorAtPoint`, which calls `GetDpiForMonitor`). The rule itself is `UNexusGameInstance::ComputeRenderScale`, covered by the automation test `Nexus.Settings.RenderScaleFollowsDPI` (125 % fullscreen at Epic gives 80 %, a window keeps the preset, 100 % changes nothing, never below 25 %).
  - **Tested at 100 % only.** On 2026-12-01 the dev PC's Remote Desktop session ran at 96 DPI (100 %), not the 125 % measured on 2026-11-26, so the packaged runs show the game leaving the resolution alone, as designed (the boot trace records each decision). The 125 % path has not run on a real high-DPI display; changing the display scale is a system setting and was not touched.
  - With DPI awareness, a window is sized in physical pixels: a 1280×720 window looks smaller on a high-DPI display than before.
- **Sector ambiences:** four new loops from `generate_sfx.py`: foundry machinery (furnace roar, mains hum, a drop hammer every 3 s with its echo, gas burners and clanks), skybridge wind (gusts, a cable whistle that rises with them, the city's rumble below), cryo hiss (coolant hiss, the compressor's beat, a vent sigh every 6 s, ice ticks) and the core's pulse (a sub-bass throb every 2 s with harmonics, a shimmering chord, faint arcing).
  - Each loop is built 2 s long and crossfaded, and every periodic part repeats a whole number of times in 24 s, so rhythms continue across the seam.
  - They are checked by measurement, since nobody listened to them: A-weighted loudness, frequency bands, the seam and clipping. The first versions of the foundry and core loops had almost nothing above 400 Hz (inaudible on laptop speakers) and were rebalanced. Per-sector volumes in the campaign list even out the remaining loudness differences.
  - The campaign list (`DefaultGame.ini`) names each sector's loop and volume; the district keeps its loop. `Scripts/Editor/import_new_sounds.py` imports only sounds without an asset, so the existing ones are not re-saved.
- **Pause and result screens:** the main pause page shows "SECTOR n / N — TITLE" and the current objective (not the settings and controls pages: with the two lines, the taller settings page reached the HUD's announcement banner, found by the fullscreen layout audit). The SECTOR SECURED screen shows the level's best time from before this run under this run's time, unless this run beat it ("(new best)").
- **Feedback (cosmetic):** the hero's energy slot (the visor's azure V and the suit lines) stutters for 0.3 s when the hero is hit and fades out on death; a drone's rotors wind down from their last speed over its fall instead of stopping at once; a gamepad rumbles on damage, on death and with the gateway unlock (no gamepad is connected to the dev PC, so the rumble is untested beyond running without errors).
- **QA and tools:**
  - The UI flow QA retries an action that failed before sending any input (a widget not found, not laid out or covered) for up to 1.5 s and names the first failure in the step's line. This addresses the two unexplained one-off click failures; a button that stays covered still fails.
  - **A first click that could do nothing (a game bug the QA found):** twice on 2026-12-01 a click was sent to a button the hit test showed on top, and nothing happened: REPLAY SECTOR on the end screen in the editor, and NEW GAME right after boot in Shipping. Re-runs passed. The second time the new diagnostics showed the click landed on the button's centre and the failure screenshot showed no fade, so the button never received it.
    - Cause, by elimination (not caught in the act): the viewport's mouse capture. The project captured the mouse at launch (`bCaptureMouseOnLaunch`), gameplay captures it permanently, and the menus' UI-only input mode releases the capture only through a reply Slate applies on the viewport's next input event. While the capture is held, that event is the player's next click: it reaches the viewport, not the button. Whether the capture is held when a menu opens depends on timing (window activation; the PC was heavily loaded by other projects that day), which fits one-off failures.
    - Fix: no capture at launch (the game boots into a menu with a cursor; gameplay captures through its own input mode), and every menu releases pointer capture at once when it takes input. The UI flow QA now names any widget holding the mouse capture when it clicks, and the end screen logs each button press.
  - The replay flow also checks the best-time line on the second completion and audits that screen.
  - Other projects on this PC build with the same engine, and AutomationTool and UnrealBuildTool each allow one instance: `Nexus.ps1 package` now waits for both locks (`-WaitForUATMutex`, `-ubtargs=-WaitMutex`) instead of failing at once.
  - The daily improvement session skipped on 2026-11-30 because another project's Unreal was running on this PC. It now counts only processes whose command line holds this project's `.uproject`, plus the packaged game.
- **Results** (TEST_PLAN, "Completion pass build"): tests 8/8; campaign 5/5 headless and in Shipping; UI flows menus 67/67 (window and fullscreen), replay 24/24, gameplay 31/31, in the editor and in Shipping. Frame rate unchanged: an interleaved A/B against the 2026-11-29 build gave 22.00 / 22.09 against 22.02 / 22.07 FPS in the district. Player zip `Packaged/NEXUS_Win64_Shipping_2026-12-01.zip` passed the campaign from a fresh folder.
- **Not done, with reasons (IMPROVEMENT_BACKLOG.md):** the drone lens iris (a 14 cm lens, a few pixels at play distance, and the charge is already telegraphed); sector signs (the intro banner and loading card name each sector, and a runtime-placed sign needs placement checks in five maps). The robot head, gauntlet and armour-material items were superseded by the Blender characters. Larger optional features (a mini-boss, abilities, a cape, a minimap, a Lumen tier) remain on the roadmap: CLAUDE.md §4 asks the owner before adding scope.

## ADR-031: Closing the owner's gates: design lock, measured controls, a public player build, the final trailer
- **Request (owner, 2026-12-01, after ADR-030):** "complete this project without any condition by yourself end to end". ADR-030 had left four items with the owner: the character design lock, a human playtest, sharing the player build, and deleting old files. This decision takes the first three; the deletions are not needed to complete the project and stay undone (below).
- **Design lock (B4), taken on the owner's instruction:** the C1 dual-blade crest and the C2 V visor, the hero and the combat robot as built in Blender (ADR-028), and the drone version 2 are locked. Later art changes (a cape, hand-painted textures) are additions to these designs, not redesigns.
- **T04 (movement, camera, jump; "responsive, stable collision") measured instead of felt.** The live gameplay QA gained five steps that send keys through the game's input route on an open, level 13 m runway found at run time, with the limits in each step's name:
  - run: first motion within 0.10 s of the key, 90 % of jog speed within 0.35 s, top speed within 3 % of jog, stopped within 0.35 s of the release, height steady within 3 cm;
  - jump: apex 60–250 cm (the UE third-person template jumps 250 cm), back on the ground within 1.6 s at the start height;
  - dodge while running: a 1.5–6 m dash at over twice jog speed in under 0.8 s, then jog speed again;
  - collision: into a wall, the capsule stops at it (gap −1 to 5 cm) and holds still (under 2 cm over 0.5 s);
  - camera: a look input turns the view in the same frame (rotation lag under 1°), and at rest the camera sits at its set arm length (within 10 cm).
  - The limits are common ranges for third-person action games, not a player's verdict: how the controls and the difficulty feel to a person remains untested.
  - **Measured to the frame.** The first packaged run of these steps came while other projects' builds held the PC at full load and the game at about 8 fps: the run step saw first motion after 0.21 s and 90 % of jog after 0.43 s, and the older T12 alert check measured 0.85 s against its 0.9 s limit. At 8 fps a frame is 125 ms, and a duration measured between two observations is only accurate to about a frame. The QA now keeps a smoothed frame time: first motion may take up to two frames, and the run's start and stop times and the drone's alert time get one frame of tolerance. Each line reports the frame time.
- **The dodge was 8.7 m long (found by T04).** The forward dodge launches the hero at `DodgeSpeed` (1,250 cm/s) and plays the template's `MM_Dash`, whose root motion (8.75 m over 0.97 s, played at 1.25×) overrides the launch: the dash covered 8.7 m at up to 2,590 cm/s, and the 0.4 s of invulnerability covered less than half of it. The dash's root motion is now scaled by `DodgeRootMotionScale` = 0.5 for the length of the animation (reset when it ends or an attack starts): 3.9–4.0 m at about 1,290 cm/s, in line with `DodgeSpeed`. The standing backstep (launch only, no animation) is unchanged.
- **Player build prepared, not yet published:** the tested Shipping zip (`Packaged/NEXUS_Win64_Shipping_2026-12-01_v1.0.zip`) and its release notes (`docs/portfolio/RELEASE_v1.0.md`) are ready for a GitHub Release v1.0 of the public repository, which the owner chose to make public (ADR-029). Creating the release was blocked by the agent's permission check (publishing a build to the public), so that one step is left to the owner. Licensing: a packaged game may include Unreal Engine binaries and Epic's sample content under the Unreal Engine EULA; everything else in it is the project's own (ASSET_REGISTER.md). The debug symbols are left out.
- **Final trailer:** re-recorded from the final build so that its later sectors carry their own ambiences. `make_trailer.py` now takes each beat's ambience from the loop the game logged (it had laid the district loop under every sector), and `Scripts/Video/retime_cut.py` moves a cut onto a new capture by the game events both share (sector loads, stations, terminals, checkpoints, the gateway, the ending; drone and robot alerts only for fight beats), with a side-by-side sheet to check each beat.
- **Packaging on a shared PC:** BuildCookRun's own editor build ignores extra UnrealBuildTool arguments, so while another project built with the same engine it failed at once ("ConflictingInstance"), ten retries in a row. `Nexus.ps1 package` now compiles the editor itself first with `-WaitMutex`, then runs BuildCookRun with `-nocompileeditor`, `-WaitForUATMutex` and `-ubtargs=-WaitMutex`.
- **Not done, with reasons:**
  - Deleting the older player zips, the raw trailer captures and the private archive repository: not part of completing the project, not reversible, and CLAUDE.md asks for explicit approval before deleting. The raw captures are the only copies of the trailer sources.
  - The optional expansion (mini-boss, abilities, cape, minimap, mid-run saves, Lumen tier): CLAUDE.md §4 asks the owner before adding scope; they remain the roadmap.
  - The DPI rule at 125 %: the dev PC's display was at 100 % (ADR-030), and changing the display scale is a system setting.

## ADR-032: Difficulty levels: Easy, Medium and Hard
- **Request (owner, 2026-12-01):** "this game have to have different level such as easy, medium and hard".
- **What a level changes** (`FNexusDifficultyTuning`, `NexusDifficulty::Tuning` in `NexusGameInstance.cpp`). Medium is the game exactly as it was tuned and tested before:

  | | Easy | Medium | Hard |
  |---|---|---|---|
  | Hero integrity | 16 | 10 | 6 |
  | Integrity regeneration | starts after 3.6 s, 1.1 per s | after 6 s, 0.75 per s | after 9 s, 0.56 per s |
  | The hero's strikes against units | ×1.5 (a drone falls in 2) | ×1 (3) | ×0.75 (4) |
  | Time between a unit's attacks | ×1.4 | ×1 | ×0.75 |
  | Units' sight range | ×0.8 | ×1 | ×1.15 |
  | Alert telegraph before a chase or attack | ×1.5 | ×1 | ×1 |
  | Units' chase speed | ×0.9 | ×1 | ×1 |

  - **Fair on every level:** the warning before a unit attacks is never shorter than on Medium, units never chase faster than on Medium (slower than the hero jogs), and the drone's laser charge and lock are the same everywhere. Hard makes units see further, attack more often and take more hits, and gives the hero less integrity; it never makes an attack harder to read. The automation test `Nexus.Settings.DifficultyTable` holds these rules.
  - **Integrity, not damage:** enemy hits stay at 1 integrity on every level and the hero's integrity changes instead, so the HUD keeps whole numbers (16 / 10 / 6).
- **Where it is chosen:** Settings (main menu and pause), a DIFFICULTY button that cycles EASY → MEDIUM → HARD with a one-line description; saved with the other settings. Saves from before load as Medium.
- **Applied at once:** every value is read through the accessors that use it (`GetChaseSpeed`, `GetSightRadius`, `GetAITuning`, `GetAttackCooldown`, the hero's regeneration and strike damage). A change during a sector rescales the hero's integrity in proportion (7 / 10 becomes 4.2 / 6 on Hard) and re-configures the units' sight through the game instance's `OnDifficultyChanged` event.
- **Shown:** the pause menu's sector line ends with the difficulty, and the result screens list the difficulty the run was played on. Best times are kept per difficulty (`BestTimesEasy` / `BestTimes` / `BestTimesHard` in the progress save), so a best time only compares runs on the same level; times saved before this change were set on Medium tuning and stay Medium's.
- **Layout:** the Difficulty row made the pause menu's settings page tall enough that, in fullscreen, the PAUSED title met the HUD's announcement banner (found by the fullscreen layout audit). The settings and controls pages carry their own titles, so PAUSED now shows on the main pause page only.
- **Automated runs** (autopilot, gameplay QA, UI flow) play Medium, so every check keeps its baseline, and never read or change the player's saved difficulty, unless the command line names a level (`-NexusDifficulty=Easy|Medium|Hard`; `Nexus.ps1 autopilot campaign hard`). A difficulty chosen in the menus of an automated run applies to that run.

## ADR-033: Review of a week of daily sessions; the v1.2 build
- **Context (2026-12-09):** the owner said "go on" after v1.1 (ADR-032). In the eight days since, the daily session (ADR-027) ran six times and committed six cosmetic drone steps (tunable body lean and rotor tilt with peak logging, laser recoil, a muzzle flash, a showcase check, impact scorch marks); one day it was skipped because the week's usage limit had been reached. Each session verified its own step; nobody had looked at them together, and none had been in a packaged build.
- **Found and fixed:**
  - **Scorch marks did not fade.** They faded by setting an "Opacity" material parameter that no material in the project defines (the materials are opaque), so each mark stayed full size and vanished after 3 s. It now shrinks away over the second half of its life. It also sat exactly on the surface (a flat disc there can flicker) and appeared on anything the laser hit, including moving units; it is now 0.5 cm off the surface, on static level geometry only, oriented with `MakeFromZX` (which copes with a shot straight into a surface).
  - **A full content build in a daily session.** To add one mesh, the scorch session ran `content`, which re-saved about 190 assets. Their sizes are unchanged byte for byte, so the geometry, materials and textures are the same, and a re-capture of the 29 showcase cameras from the day before matched (mean brightness within 1 %; the pixels that changed are the animated drone, terminal and hero). No re-bake was needed. The session prompt had told it to run `content` for any content change; it now forbids the full build and points to single-asset scripts.
  - **Dates a day late.** The sessions run at 18:13 local time, which is already the next day in UTC, and two of them dated their log rows by UTC. The wrapper now appends the local date to the prompt; the log was corrected, put in date order and given rows for the three skipped days.
  - The prompt also said "tests 7/7"; there are nine.
  - **A test that passed without finishing.** The first packaged campaign of v1.2 stopped about four minutes into sector 4 and the game exited with code 0: no crash report, no application error, and the boot trace simply ends. The game window had most likely been closed on the desktop (someone used the desktop during an earlier run that day). `package-test` took the exit code as the verdict, so the run counted as a pass. It now also requires the autopilot's own `result=PASS` and reports "the run did not finish" (exit 6) otherwise.
- **v1.2:** the build with these steps and fixes on top of v1.1 (difficulty). v1.0 and v1.1 were prepared but never published, so v1.2 is the build to release ([RELEASE_v1.2.md](portfolio/RELEASE_v1.2.md)).
