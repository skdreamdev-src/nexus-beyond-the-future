# NEXUS: Beyond the Future — M0 Inspection Report

**Date:** 2026-11-25 · **Phase:** Milestone 0 (inspection only) · **Status:** awaiting your approval

Nothing in this folder has been changed except this report. The package was extracted to a temporary scratch folder for reading only. No software installed, no settings changed, no project created.

---

## 1. Headline findings

| # | Finding | Impact |
|---|---|---|
| 1 | **Unreal Engine 5.8.3** is installed and working. A UE 5.8 C++ project compiled successfully on this PC on 2026-11-15 (UnrealBuildTool log). | Ready to build. |
| 2 | **No NEXUS project exists yet.** The working folder contains only the package ZIP. | A new project must be created (M1). |
| 3 | **The GPU is the main constraint.** The only active GPU is an **Intel UHD Graphics 630** (integrated, 128 MB dedicated VRAM, 2020 driver). UE 5.8 runs it at **Shader Model 5** ("atomic64 unsupported"). | **No Nanite, no Virtual Shadow Maps, no hardware ray tracing.** Lumen is technically possible but too heavy for this GPU. Lighting will be baked. The concept-art look cannot be matched in real time on this PC. |
| 4 | **The UE 5.8 Third Person C++ template includes a Combat variant**: melee combo, charged attack, dash, hit reactions, deaths, damage interfaces, and an enemy AI. | Most required animations already exist and are licensed for UE projects. This saves a lot of time. |
| 5 | **Blender is not installed.** | Needed for the best path to final hero/robot armor (by M7). Requires your approval to install. |
| 6 | You are working over **Remote Desktop**. UE still renders on the Intel GPU in RDP sessions (confirmed in logs), but the RDP display runs at ~32 Hz. | Fine for development. Performance measurement and control-feel testing should be done at the PC itself. |

---

## 2. Development package review

Everything was read: `README_FIRST.md`, `CLAUDE.md`, all 10 files in `docs/`, all 5 `prompts/`, both `templates/`, the visual references README and `.gitignore`.

Rules adopted from the package:
- Core scope first; optional features only after core acceptance.
- Placeholders before final art.
- Every external asset goes in `docs/ASSET_REGISTER.md` with its license.
- Tests are marked only after they are actually run, and FPS is never stated before it is measured.
- One milestone at a time, with a stop after each.

### Where your master prompt and the package's CLAUDE.md disagree

| Topic | Master prompt | Package `CLAUDE.md` | Proposed resolution |
|---|---|---|---|
| Enemies | Drone + combat robot + heavy mech "if achievable" | One drone; robots/mech optional | **Core:** drone + one combat robot type. **Stretch:** heavy mech mini-boss |
| Combat | Attacks, dodge, hit reactions, health | Full combat optional | **Core:** melee + dodge + health (the template supplies the animations) |
| Inventory / skills | "Only if they fit" | Optional | Out of the first release (no decorative UI) |
| Save/load | "If practical" | Not mentioned | **Core:** settings persist. **Stretch:** checkpoint save |
| `E` key | References show E as an ability | E = interact | E = interact. Q/R abilities only if actually implemented |

---

## 3. Visual reference analysis

All four boards are AI-generated collages. They are useful for mood and shape language, but they are not production drawings.

**Consistent across boards (lock these):**
- **Hero:** athletic human proportions.
  - Dark navy/black undersuit with layered silver-steel plates on shoulders, chest, forearms and shins.
  - Helmet with an angular crest and a narrow cyan visor.
  - Cyan emissive chest core and seams.
  - Long dark cape.
  - Board 01 shows an energy sword.
- **Combat robot:** white/grey humanoid robot with a red eye and red chest core (boards 02 and 04 agree).
- **Heavy mech:** bulky, forward-leaning, red core (all boards; "Guardian Mech" boss in 01).
- **Gateway:** monumental circular stone/metal ring on a stepped base with a swirling blue vortex (01, 02 and 04 agree).
- **HUD language:**
  - Portrait with a red health bar and a cyan energy bar.
  - Circular minimap, top right.
  - Quest panel with a yellow diamond: "Main Quest — Activate all Power Stations (0/3)".
  - Diamond ability icons.
- **Environment:** spire towers, a ring structure over a central plaza, wet reflective floors, cool blue palette.

**Inconsistencies that need a decision:**
- **Drone:** four different designs appear: ring-rotor (02, 04), spider-legged (03 "Security Drone"), winged (03, 04) and a bat-wing type. **Recommendation:** the ring-rotor hovering drone with the red central eye from board 02. It matches the package spec ("ring/rotor silhouette, central red/orange sensor") and reads clearly at gameplay distance.
- **Power station:** it appears as a console with a glass energy column (01), an "Energy Station" tower (02) and a "Power Core" cylinder (03/04). **Recommendation:** console plus glass energy cylinder, as one reusable configurable asset.
- **Neon:** board 01 uses magenta billboards and pink trees, but the package says "restrained cyan, avoid noisy neon". **Recommendation:** keep magenta only as a rare accent.
- **Hero helmet crest** varies between boards. A dedicated turnaround sheet will fix it before modeling.
- **Missing information:** no true orthographic views, no scale, unreadable text, and hidden geometry. All of this must be specified in model briefs (package prompt 02) before final modeling.

---

## 4. Machine inspection (evidence)

| Item | Result | Source |
|---|---|---|
| OS | Windows 11 Pro 25H2, build 26200 | CIM + UE log |
| Machine | Gigabyte B360 HD3P-LM desktop (physical, no hypervisor) | CIM |
| CPU | Intel Core i7-8700, 6 cores / 12 threads, 3.2 GHz | CIM |
| RAM | 64 GB (4 × 16 GB DDR4-2666); ~30 GB free at check time | CIM |
| GPU | **Intel UHD Graphics 630**, driver 26.20.100.7642 (2020-01-22) | PnP + UE log |
| GPU capability | D3D12 FL 12_1, SM 6.5, **atomic64 unsupported** → UE selects **SM5**. 128 MB dedicated + shared system memory | BlackSite.log (UE 5.8) |
| Other GPU | NVIDIA GeForce GT 710 was installed once but is **not present** now (it would not have helped: it is weaker and also lacks SM6) | PnP |
| Session | Remote Desktop (`rdp-tcp#0` active); RDP display 1920×1080 @ 32 Hz | `query session`, CIM |
| Storage | C: NVMe, **375.6 GB free** of 954 GB · D: NVMe, **625.4 GB free** of 954 GB | CIM |
| Unreal Engine | **5.8.3** (CL 58210709) at `C:\Program Files\Epic Games\UE_5.8` (launcher build, ~30 GB) with the Fab and Quixel Bridge plugins. No other UE5 version. A stale registry entry for "UE 4.0" points to a missing folder (harmless). | Build.version, LauncherInstalled.dat |
| Compiler | Visual Studio **Build Tools 2022** 17.14 (no IDE). MSVC **14.44.35229**, which is allowed: UE 5.8 bans ≤14.44.35210. | `cl.exe` version, `Windows_SDK.json` |
| Windows SDK | 10.0.22621.0 (UE-preferred) and 10.0.26100.0 | Windows Kits |
| Build proof | UBT 2026-11-15: "Using Visual Studio 14.44.35229 toolchain … Result: Succeeded" | `%LOCALAPPDATA%\UnrealBuildTool\Log.txt` |
| Git | Git 2.55.0, Git LFS 3.7.1, GitHub CLI (signed in) | PATH |
| Other tools | VS Code, Python 3.12.10, GIMP 3.2.6 | PATH, uninstall registry |
| Not installed | Blender, full Visual Studio IDE, Rider, Clang, any audio tool | — |
| Long paths | Windows `LongPathsEnabled = 0`; `git core.longpaths = true`. Working-folder path is 84 characters | Registry |
| UE engine plugins available | Enhanced Input, Niagara, MetaSound, StateTree, Python Editor Scripting, Editor Scripting Utilities, Geometry Script, Modeling Tools, Movie Render Queue, Chaos Cloth | Engine/Plugins |

**Other UE projects on this PC:** there are many UE 5.8 projects on D: (client work, some sci-fi). I will **not** reuse their code or assets unless you confirm you own the rights.

---

## 5. What this hardware means

| Feature | On this PC | Decision |
|---|---|---|
| Nanite | ❌ Not supported (SM5, no 64-bit atomics) | Traditional static meshes with LODs |
| Virtual Shadow Maps | ❌ Same hardware requirement as Nanite | Cascaded shadow maps + baked shadows |
| Hardware ray tracing | ❌ | — |
| Lumen (software) | ⚠️ Technically runs at SM5, far too expensive on this iGPU | Off by default. Possible optional "Epic" tier for stronger PCs, tested later |
| CPU Lightmass (baked GI) | ✅ Uses the CPU (12 threads) | **Primary lighting method** |
| GPU Lightmass | ❌ Needs ray tracing | — |
| World Partition | Not compatible with baked lighting | Compact single map, no World Partition |
| Volumetric fog | ⚠️ Expensive | Height fog + light shafts by default; volumetric only at high settings |
| Niagara VFX | ✅ At modest particle counts | CPU-simulated systems + material-driven effects |

**Template defaults to change in M1:** the UE 5.8 Third Person template ships with Lumen GI, Lumen reflections and Virtual Shadow Maps on, and **static lighting disabled** (`r.AllowStaticLighting=False`). For this PC we will set:
- static lighting on
- no dynamic GI by default
- screen-space reflections plus reflection captures
- regular shadow maps

**What to expect visually:** a clean, atmospheric, well-lit sci-fi district with cyan emissive energy, fog, bloom and reflective floors. It will be considerably simpler than the concept art, which has offline-render lighting.

**Frame rate is unknown until it is measured in M8.** For a big visual upgrade, a discrete DX12 GPU with SM 6.6 support and 8 GB or more of VRAM (e.g. RTX 3060 12 GB class) would unlock Nanite, Lumen and VSM and make the editor much faster. That is your call; the slice can be built without it.

---

## 6. Proposed architecture

### 6.1 Project creation (M1)
- **New C++ project `Nexus`** from the **UE 5.8 Third Person C++ template**. The C++ version includes the Combat variant code and content.
- **Location:** `…\(26.11.26)Nexus(For me)\Nexus\Nexus.uproject` (about 91 characters, which is fine).
- **Method:** I replicate what the Project Browser does with a script:
  1. Copy the template.
  2. Rename the `TP_ThirdPerson` module to `Nexus`.
  3. Add the shared content packs (Characters, Input, LevelPrototyping).
  4. Add the class redirects.

  I then verify by compiling and by a headless editor load that must show **zero missing-class or missing-asset errors**. If that fails, the fallback is that you create the project in the Project Browser yourself, which takes about 2 minutes, and I continue from there.
- **Pruning:** the unused Platforming and SideScrolling variants are removed. The Combat code we keep is adapted into NEXUS systems, so there are no parallel template systems.

### 6.2 How content gets authored: an important practical constraint
I can't click inside the Unreal Editor. Everything I produce goes through:
1. **C++**, compiled with UnrealBuildTool.
2. **Editor Python scripts** run headless with `UnrealEditor-Cmd`. These create assets, data-only Blueprints and materials, place actors, and build navigation and lighting.
3. **Config `.ini` files.**
4. **Blender Python**, if Blender is installed.

As a result:
- **Gameplay logic lives in C++.**
- **Blueprints are thin data-only subclasses** that hold meshes, sounds, materials and tuning values. You can open them and tweak numbers in the editor, and no logic is duplicated between C++ and Blueprint.

Some polish work is much faster by hand: Niagara effect authoring, Sequencer camera polish, animation tweaks. For those I'll script what is practical and give you click-by-click guides for the rest.

### 6.3 C++ / Blueprint split

| Layer | C++ (logic, reusable) | Blueprint (data, assembly) |
|---|---|---|
| Player | `ANexusCharacter`: movement, camera, sprint, dodge, combo/charged attacks, death/respawn | `BP_NexusHero`: mesh, anim BP, montages, tuning |
| Components | `UNexusHealthComponent`, `UNexusInteractionComponent` | Values per actor |
| Interaction | `INexusInteractable` interface | — |
| Objectives | `UNexusObjectiveSubsystem`: the **single source of truth**, event-driven | — |
| World | `ANexusPowerNode`, `ANexusGateway`, `ANexusInfoTerminal`, `ANexusCheckpoint`, `ANexusPatrolRoute` | `BP_PowerNode`, `BP_Gateway`, etc.: meshes, VFX, sounds |
| AI | `ANexusEnemyCharacter` base, `ANexusSecurityDrone`, `ANexusCombatRobot`, `ANexusSecurityAIController` (state machine + AI Perception), `UNexusEnemyConfig` data asset | `BP_SecurityDrone`, `BP_CombatRobot`, `DA_DroneConfig`, … |
| Game flow | `ANexusGameMode`, `ANexusPlayerController`, `UNexusGameInstance`, `UNexusSaveGame` | Map/class assignments |
| UI | Widgets built in C++ (HUD, main menu, pause, settings, end screen, interact prompt) styled from one `UNexusUIStyle` data asset | `DA_UIStyle`: colors, fonts, sizes |
| Debug | `nexus.AI.Debug` console variable showing AI state above enemies; log categories | — |
| Tests | `NexusTests` editor module with automation tests | Test map |

### 6.4 Key event flow
```
Player presses E on PowerNode
  → PowerNode: Inactive → Activating (~1.5 s, light/sound) → Active
  → ObjectiveSubsystem.ReportNodeActivated(node)   // ignored if already counted
  → OnProgressChanged(n, 3) → HUD "Power Nodes n/3"
  → at 3/3: OnAllNodesActivated → Gateway unlock sequence (light, sound, portal VFX)
  → Player enters portal → GameMode.CompleteGame() (fires once)
  → final cinematic → End screen (Restart / Main Menu)
```

### 6.5 Enemy AI: one shared state machine for both drone and robot
```
Patrol ──sees player──► Alert (0.6–1.0 s telegraph: light amber→red + sound)
  ▲                         │
  │                         ▼
Return ◄── Search ◄──lost── Pursue ──in range──► Attack (telegraphed, avoidable)
  (nearest     (last known
  patrol pt)    position, ~6 s)
Failsafes:
  - path failure or no progress for 3 s → Search/Return
  - target unreachable → hold position
  - leash radius keeps each enemy in its zone
```
- **Drone movement:** the drone *looks* like it hovers but *navigates* on the ground NavMesh, with its body floating above and bobbing. This gives reliable pathfinding without complex 3D flight navigation.
- **Drone attack:** the sensor brightens and an aim line appears for ~1 s, then a short laser burst. It can be avoided by dodging or breaking line of sight.
- **Robot attack:** melee with a readable wind-up, reusing the template's animations.
- **Player death:** respawn at the last checkpoint and keep activated nodes, so there is no soft lock.

### 6.6 Maps
- `L_MainMenu`: menu backdrop.
- `L_ResearchDistrict`: the playable slice. No World Partition, baked lighting. Five zones:
  1. Arrival platform
  2. Research corridors (node 1 + story terminal)
  3. Power chamber hub (node 2)
  4. Security lane with the drone patrol (node 3 in a side area, guarded by a robot)
  5. Gateway plaza with the portal

  Skyline towers are non-walkable backdrop.
- `L_Test_Systems`: automated tests.

### 6.7 Folders and naming
```
Nexus/                         ← Git repo root
  Nexus.uproject
  docs/                        ← package docs, status, decisions, asset register, test plan
  docs/visual_references/
  Scripts/Editor/              ← editor Python (asset/level builders)
  Scripts/Blender/             ← Blender Python (if approved)
  Source/Nexus/{Core,Player,Components,Interaction,Objectives,World,Combat,AI,UI,Debug}/
  Source/NexusTests/
  Content/NEXUS/{Characters/Player, Characters/Enemies, Environment/Modular,
                 Environment/SetDress, Environment/Skyline, Interactables, Gameplay,
                 Materials, UI, Audio, VFX, Maps, Cinematics, Data, Input}/
  Content/Characters, Content/Input, Content/LevelPrototyping  ← template packs, kept in place
```
- **Naming:** standard UE prefixes: `BP_`, `SM_`, `SK_`, `M_`, `MI_`, `T_` (with `_D`/`_N`/`_ORM`/`_E` suffixes), `ABP_`, `AM_`, `NS_`, `DA_`, `IA_`, `IMC_`, `L_`, `LS_`.
- **C++ prefix:** `Nexus`.

### 6.8 Plugins (all ship with UE 5.8, Epic-licensed; enabling them needs your approval)
- **Already on by default:** Enhanced Input, Niagara, MetaSound, Chaos Cloth, Level Sequence.
- **Required by the template:**
  - StateTree and GameplayStateTree, for its demo enemy. I'll remove that dependency once our AI replaces it in M5.
  - Modeling Tools (editor only).
- **Want to enable:**
  - **Python Editor Script Plugin** + **Editor Scripting Utilities** (editor only), for automation.
  - **Geometry Script** (editor only), for procedural greybox and kit meshes.
- **Later:** Movie Render Queue (M9 cinematic captures).
- **Not planned:** GAS, Mass, CommonUI, any third-party plugin.

### 6.9 Source control and backups
- `git init` in `Nexus/` using the package `.gitignore`, plus a `.gitattributes` that routes `.uasset`, `.umap`, `.png`, `.fbx`, `.wav` and `.blend` through **Git LFS**.
- One commit per meaningful step and a tag per milestone (`m1-foundation`, …).
- Off-machine backup is your choice (see decisions):
  - **(a)** Local Git plus periodic `git bundle` copies to the C: drive.
  - **(b)** Private GitHub repo. Note that free LFS quota is 1 GB storage and 1 GB bandwidth per month, which UE content can exceed.

### 6.10 Testing strategy
- **Automated (headless, I run these):**
  - Automation tests for objective counting (including no double-count), interaction validation, health/damage, gateway lock/unlock and AI state transitions.
  - NavMesh presence checks.
  - An **end-to-end "autopilot" test** in which a bot walks the route, activates all nodes and reaches the gateway. This proves the game can be completed with no soft locks.
  - A log scan for errors.
- **Visual (I run these):** scripted `-game` launches with camera points and screenshots that I inspect.
- **Manual (you, ~5–10 min per milestone):** control feel, camera and difficulty. I can't judge feel without hands on mouse and keyboard, and mouse-look over RDP is unreliable, so playtest at the PC itself.
- **Performance:** CSV profiler / `stat unit` on this PC at documented settings (M8).

---

## 7. Scope

| Tier | Contents |
|---|---|
| **Core (first release)** | Main menu (Play, working Settings: volume / mouse sensitivity / graphics quality, saved; Quit) · third-person hero (move, camera, jump, sprint, dodge, melee combo + charged attack, hit reactions, death → checkpoint respawn) · health HUD · interaction prompt · story terminal · 3 power nodes · objective tracker · security drone (full state machine, telegraphed attack) · one combat robot type · gateway lock/unlock · final cinematic · end screen · pause · restart / return to menu · audio · packaged Windows build |
| **Stretch (only after core is accepted)** | Heavy security mech mini-boss · Q/R energy abilities (e.g. EMP pulse that stuns drones) · cloth cape · mid-run checkpoint save/load · circular minimap · optional Lumen tier for strong PCs |
| **Out** | Vehicles, NPCs, alien beasts, spider robots, guns, inventory/skill tree, multiple levels, open world, multiplayer |

**Length:** 10–15 minutes is a target to validate with real playtests, not a promise. A compact district with three nodes may land around 8–12 minutes for a first-time player. Pacing levers if needed: a power-routed door between zones, a second robot encounter, and a terminal puzzle.

---

## 8. Asset strategy

| Asset | First-pass placeholder | Final route (options) | Feasibility |
|---|---|---|---|
| **Hero** | UE5 mannequin (Manny) with NEXUS navy/cyan materials | Armor on the **UE5 mannequin skeleton**, so all template animations work. **(A)** I build armor plates in Blender via scripts, bound to bones, plus a suit material: clean and consistent, but below concept-art detail. **(B)** A licensed Fab sci-fi armored character that is UE5-skeleton compatible: you choose and buy it, and the license is recorded. Best fidelity per hour. **(C)** Commission an artist. | A: medium · B: high · C: highest |
| Cape | — | Chaos Cloth (stretch) | Medium |
| **Security drone** | Primitive assembly | Rigid parts animated in code (rotor spin, hover bob, eye light). Blender scripts or Geometry Script | High |
| **Combat robot** | Manny with red/white robot materials | Rigid plates on the mannequin skeleton (same pipeline as the hero); reuses attack, hit and death animations | High |
| Power node, gateway, environment kit, skyline | Greybox primitives | Hard-surface modeling: Geometry Script (no install needed) or Blender (better bevels) | High |
| Materials | Simple colors | Procedural master materials (edge wear, panel lines, emissive masks); GIMP for painted textures. Optional Megascans surfaces via Fab (free for UE use) if you approve downloads | High |
| Animations | Template mannequin set | Same set. **A sword needs sword animations, which we don't have.** v1 uses energy-gauntlet strikes that fit the existing attack animations | — |
| Audio | — | Original SFX synthesized by script (you own them) + MetaSounds; music optional | Medium |
| Font | Roboto (bundled with UE) | An OFL-licensed sci-fi font, only if you approve a download | — |

Every external asset goes in `docs/ASSET_REGISTER.md` with source and license.

---

## 9. Milestone plan

Each milestone ends with a build, tests, updated docs and a report, and then **I stop for your go-ahead**.

| Milestone | Goal | Main deliverables | Acceptance (verified how) |
|---|---|---|---|
| **M0** ✅ inspection / ⏳ setup | Safe foundation | This report. On approval: create `Nexus/`, copy package docs into `Nexus/docs/`, `git init` + LFS, status/decision docs | Repo exists; first commit; docs present |
| **M1** | Project opens; architecture skeleton | Project from template; module renamed; unused variants pruned; approved plugins; **rendering config for this PC**; folder structure; Enhanced Input mappings; core C++ class shells; test module; first automation test | Development Editor build 0 errors; headless load with no missing classes/assets; automation test passes; player moves/jumps/attacks in a test map (screenshot) |
| **M2** | Playable hero + greybox district | `ANexusCharacter` (sprint, dodge, combo, charged attack, health, hit reacts, death/respawn); generated greybox kit; `L_ResearchDistrict` with all 5 zones; NavMesh; kill-Z/checkpoints; blocking volumes | Route fully traversable (autopilot walk); no fall-throughs; NavMesh covers patrol zones; screenshots of each zone; your playtest |
| **M3** | Interaction + power nodes | Interaction component + interface; prompt; `ANexusPowerNode` (3 instances of one asset); story terminal | Tests T05–T08 (prompt, once-only activation, 3/3) |
| **M4** | Objectives + UI + flow | Objective subsystem; HUD; main-menu map + menu; pause; working settings (saved); game-flow transitions | T02–T03, T09, T17; menu → game → pause → menu loop works |
| **M5** | Enemies + combat encounters | Shared security AI; drone; combat robot; patrol routes; encounters placed; debug visualization; AI tests | T11–T13; fairness checks (telegraph time, escape possible); your playtest |
| **M6** | Gateway + ending | Gateway unlock sequence; final cinematic (Level Sequence); end screen; restart / menu; **end-to-end autopilot test** | T10, T14–T16; bot completes the game from a fresh start |
| **M7** | Art, animation, VFX, audio | Model briefs → **your approval of hero and drone design** → production of hero, drone, robot, node, gateway and env kit; lighting bake; materials; VFX; audio | Assets imported and checked in-engine; asset register complete; before/after screenshots |
| **M8** | Optimization + full QA | Profiling on this PC; scalability presets; complete test plan run; bug fixing | All T01–T17 results recorded with evidence; **measured** performance |
| **M9** | Package + portfolio | Win64 Shipping build; packaged playthrough; real in-game screenshots; trailer capture plan; project and technical breakdown docs | T18 passes; deliverables list complete |

**Recommendation:** start the **model briefs and turnaround sheets** (package prompt 02) right after M2, so your design approval isn't on the critical path at M7.

---

## 10. Risks

| Risk | Impact | Mitigation |
|---|---|---|
| **Integrated GPU (UHD 630, SM5)** | High: visual ceiling, editor speed, frame rate | Baked lighting; art direction built on emissive, fog and silhouettes; LODs; measured scalability presets; optional GPU upgrade |
| **3D art production** (hero/robot quality) | High: "AAA-looking" hero not achievable by scripted modeling alone | Clean stylized in-house route, or a licensed Fab asset, or an artist (your decision before M7) |
| I can't drive the editor GUI | Medium: some tasks are slower | Code- and script-first pipeline; guides for manual steps |
| Control feel can't be judged by me | Medium | Your short playtests per milestone; tunable values in data assets |
| Shader compiles / lightmap bakes on a 6-core CPU | Medium: slower iteration | Compact level; batch bakes; measure and report times |
| Scope creep from reference boards | Medium | Core / stretch / out tiers above; ask before adding |
| Slice shorter than 10–15 min | Low–Medium | Pacing levers (power-routed door, extra encounter, terminal puzzle) |
| Concept shows a sword; no sword animations | Low | Energy-gauntlet melee in v1, or source licensed sword animations |
| Windows long paths disabled | Low | Short names; optional enable (global setting, needs your OK) |

---

## 11. Missing or optional prerequisites

| Item | Needed by | Required? | Action |
|---|---|---|---|
| Blender (free, GPL; your outputs are yours) | M7 (useful from M2) | For in-house hero/robot route | **Your approval to install** |
| Discrete GPU (DX12, SM 6.6, 8 GB+ VRAM) | Visual quality | No | Your decision (hardware) |
| Intel graphics driver update (current: Jan 2020; UE logs "Intel Extensions Framework not supported by driver") | Stability / performance | No | Optional, needs your approval. Unlikely to enable Nanite/VSM on this GPU |
| Full Visual Studio IDE | C++ crash debugging | No (Build Tools + VS Code are enough to build) | Optional |
| Clang, .NET 4.6.2 targeting pack, Game workload | — | No (C++ build already proven) | None |
| Windows long paths | — | No | Optional |
| A monitor at the PC for final playtests and performance runs | M5–M8 | Recommended | — |

---

## 12. Decisions needed before I continue

1. **Approve the architecture** (sections 6–9), **M0 setup** (create `Nexus/`, copy docs, Git + LFS) and **M1**.
2. **Project location:** `…\(26.11.26)Nexus(For me)\Nexus\`? (recommended)
3. **Scope:** combat robot in core and heavy mech as stretch? (recommended)
4. **Combat style:** energy-gauntlet melee, which fits the existing animations (recommended), or energy sword, which needs extra licensed animations?
5. **Drone design:** ring-rotor drone from board 02? (recommended)
6. **Plugins:** approve Python Editor Script Plugin, Editor Scripting Utilities and Geometry Script (all bundled with UE, editor-only).
7. **Hero art route (needed before M7):** A (in-house via Blender), B (licensed Fab asset) or C (artist). Also approve the Blender install if A.
8. **Backups:** local Git + bundle copies on C:, or a private GitHub repo?
9. **Optional:** Intel driver update, Windows long paths.
