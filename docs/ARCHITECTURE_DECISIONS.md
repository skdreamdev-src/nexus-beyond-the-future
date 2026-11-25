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
