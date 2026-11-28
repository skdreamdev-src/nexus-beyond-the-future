# NEXUS: Beyond the Future — technical breakdown

How the slice is built, and what was measured. Every number below comes from a logged run on the development PC (Intel UHD 630, Unreal Engine 5.8.3); the logs and result files are listed in [TEST_PLAN.md](../TEST_PLAN.md). Design decisions are in [ARCHITECTURE_DECISIONS.md](../ARCHITECTURE_DECISIONS.md) (ADR-001 to ADR-023).

## 1. Architecture

Gameplay foundations are C++; Blueprints only hold data (ADR-004). Systems talk through events, not polling.

```mermaid
flowchart LR
  subgraph Player
    Char[ANexusCharacter] --> Scan[UNexusInteractionComponent]
  end
  Scan -- "focus changed (delegate)" --> HUD[UNexusHUDWidget]
  Scan -- "Interact()" --> Node[ANexusPowerNode]
  Scan -- "Interact()" --> Term[ANexusInfoTerminal]
  Node -- "ReportNodeActivated" --> Obj[UNexusObjectiveSubsystem]
  Term -- "NotifyBriefingRead" --> Obj
  Obj -- "OnNodeProgress / OnStageChanged" --> HUD
  Obj -- events --> Gate[ANexusGateway]
  Obj -- events --> Reactor[ANexusHubReactor]
  Gate -- "ending" --> GM[ANexusGameMode] --> End[End screen]
  AI[ANexusSecurityAIController x4] -- "ReportState" --> Enc[UNexusEncounterSubsystem] -- "threat level" --> HUD
```

| Folder | Contents |
|---|---|
| `Source/Nexus/Core` | game modes, controllers, game instance (settings, boot trace), Enhanced Input, the data asset, the pipeline warm-up gate |
| `Player`, `Interaction` | the hero; the interaction interface and scanner |
| `Objectives` | the single owner of mission progress |
| `World` | stations, gateway, terminals, checkpoints, patrol routes, the hub reactor, powered lights |
| `AI` | the pure decision function, the shared controller, drone, combat robot, encounter subsystem |
| `UI` | menus and HUD, built in C++ (ADR-009) |
| `Dev`, `Tests` | the QA and capture tools (section 7) and the automation tests |

## 2. Interaction

`UNexusInteractionComponent` scans every 0.1 s on a timer, never per frame:

1. sphere overlap (240 cm) for actors implementing `INexusInteractable`;
2. `CanInteract()` (a used station drops out);
3. facing: within 80° of the hero's forward vector;
4. line of sight from chest height to the target's focus point: anything else in between blocks it;
5. the best score (distance plus a facing penalty) wins.

A change of focus, or of the focused actor's prompt, is broadcast once; the HUD shows or hides the prompt from that event.

**Verified live (T05/T06/T07, `Nexus.ps1 gameplaytest`):** in the real district, the prompt appears when the player faces a station in reach, hides when the player turns away, when a wall is dropped between the player and the station, and 4 m back (547 cm from the focus point against a 240 cm reach), and reappears each time the condition clears. The E key activates the station: 0/3 to 1/3, and the prompt hides because a used station is no longer interactable. A second press adds nothing. The briefing terminal shows "Access control terminal" the same way. In the rendered and Shipping runs the key goes through Slate to the focused game viewport, as a key press from Windows does. Headless, with no drawn viewport, it enters at the game viewport client, the step below. These checks pass in 3 headless runs, a rendered run and the Win64 Shipping build.

## 3. Objective flow

`UNexusObjectiveSubsystem` (a world subsystem) is the only owner of mission state (ADR-008):

- stages move forward only: `FindTerminal` → `RestorePower` → `ReachGateway` → `Complete`;
- `ReportNodeActivated` is idempotent: an unregistered or already counted station is ignored;
- listeners (HUD, gateway, hub reactor, game mode) subscribe to `OnNodeProgress`, `OnAllNodesActivated` and `OnStageChanged`.

Unit tests: `Nexus.Objectives.NodeActivationCountsOnce`, `StagesOnlyMoveForward`, `AnyOrderActivation`, `Nexus.Gateway.LockedUntilAllNodesActive`, `Nexus.World.HubReactorFollowsPower`.

## 4. Security AI

Drones and robots share one controller (ADR-006). A pure function decides the next state from a snapshot, so the rules are unit-tested; the controller gathers the snapshot at 10 Hz and runs the movement.

```mermaid
stateDiagram-v2
  [*] --> Patrol
  Patrol --> Alert: player seen
  Alert --> Pursue: still seen after the telegraph
  Alert --> Search: lost during the telegraph
  Pursue --> Attack: in range, attack ready
  Attack --> Pursue: attack finished
  Pursue --> Search: unseen for 1.5 s, or path failed
  Search --> Alert: seen again (short telegraph)
  Search --> Return: 6 s, or path failed
  Return --> Patrol: back on the route
  Return --> Alert: seen again, back inside 80 % of the leash
  Pursue --> Return: leash (drone 45 m, robot 32 m from its route)
```

- **Perception:** UE AI Perception sight; per unit radius and half-angle (drone 20 m, 50°).
- **Fair warnings:** the Alert state is a visible telegraph (drone 1.0 s, robot 0.9 s) before the unit acts. The drone's laser tracks for 0.7 s, then locks its aim for 0.4 s and fires along the locked line, so a sidestep or a dodge during the lock avoids it. Re-acquiring the same player while still hunting, or being hit, shortens the telegraph to 0.35 s.
- **Recovery:** a move that makes no progress for 2.5 s is aborted; a waypoint with no path is skipped; Search gives up after 6 s; a leash, measured from the unit's own patrol route, returns units that chase too far, and a returning unit ignores the player until it is back within 80 % of the leash. A defeated player is no longer a target.
- **The drone** walks the ground NavMesh with its capsule while its body hovers and banks above it (ADR-007), so pathfinding stays reliable.

**Verified live (T11–T13):** the gameplay QA watches the shipped AI in the real level. The ranges below cover 5 runs: 3 headless, 1 rendered and 1 inside the packaged Shipping build.

| Check | Result |
|---|---|
| Patrol | The hub robot and both drones complete a full loop (hub robot 23.4–23.5 s, lane drone 43.7 s, plaza drone 50.4–50.5 s), each waypoint reached within 106 cm, in route order, without stalling or leaving Patrol; the bay guard stays at its post |
| Detection | not seen from 7 m behind; not seen through a wall 9–12 m ahead; seen 0.04–0.08 s after the wall goes |
| Alert telegraph | 0.97–1.03 s (setting 1.0 s) |
| Laser | 1.10–1.11 s from Attack to the shot; a player standing still is hit (HP 10 → 9); stepping 3.5 m aside 0.85–0.88 s into the charge makes it miss |
| Speed | with the player 16–19 m away in clear view, the drone chases at 430 cm/s at most (measured), below the player's 450 cm/s jog and 680 cm/s sprint |
| Losing it | a wall cuts the line of sight (lost 0.02–0.04 s later) and the player gets away; the drone's last known position is where the player stood; Search starts 1.47–1.61 s after the wall (grace 1.5 s); it searches 6.1 s within 122–124 cm of that spot, returns to its route and reaches its next waypoint |
| Stall recovery | trapped by walls the NavMesh does not know about, the drone stalls, aborts the blocked moves (the first 2.5–2.6 s into the stall) and reaches a waypoint it can get to 7.9–8.1 s later |

**Bugs found and fixed** (ADR-023). The live checks found the first two. Two rounds of independent code review, with a sceptic checking each finding, found the other five:

1. *The first alert was too short.* The controller passed "recently aware" to the decision function from a timestamp that the sighting itself refreshes, so a first sighting from Patrol got the 0.35 s re-acquire telegraph instead of the drone's 1.0 s. The unit test of the decision function could not see it, because the inputs were wrong, not the rules. The telegraph length is now decided once, when Alert begins. Measured before: 0.39 s; after: 0.97–1.03 s.
2. *A drone skipped a waypoint on every loop.* The lane drone's second waypoint lay inside the NavMesh hole of a cover barrier, so it had no path and was skipped on every loop (8 skips in one run); in play this only showed as a log warning. The waypoint moved 4.5 m, to a spot 3.5 m clear of the barrier.
3. *A leashed unit could bounce between Return, Alert and Pursue.* The leash was measured from the spawn point, and the lane drone's far waypoint sat exactly on its 45 m leash; a sighting while returning started a new chase straight back into it. The leash is now measured from the unit's own route, with the 80 % rule above (unit-tested).
4. *Units kept attacking the player's body* for the 3 s before respawn, and the respawned player could get the short telegraph.
5. *A hit during a full-length Alert did not shorten it*, so a unit seen at close range stood still for 1 s while being hit.
6. *Sightings ignored on the way home still counted as awareness*, so the next sighting inside the area got the short telegraph.
7. *A hit could leave the player "visible" behind walls* (from before this work). A hit set the visibility flag from one line trace, and the sight sense only reports changes: if the sense had never seen the player (a punch from below the drone's view cone), nothing cleared the flag. A hit now reveals the attacker for 1.5 s, only while the line of sight is clear; after that the sight sense decides.

## 5. Environment workflow

Everything in the five sectors is generated from scripts, so every level can be rebuilt from source (ADR-013, ADR-015, ADR-024):

- **Meshes:** `Scripts/Editor/build_content.py` builds every prop, the modular kit, the stations, the gateway, the skyline, the hero's armour pieces, the robot and the drone with Geometry Script primitives (boxes, cylinders, tori, sweeps, bevels). A build-time check makes sure every primitive carries the material slot it was built with (ADR-022).
- **Materials:** 13 master materials with procedural HLSL custom nodes (facades, energy, portal vortex, the planet and its atmosphere, a suit body split into regions by its rest pose, triplanar armour) and their instances in the measured style-guide palette.
- **Textures:** generated, not photographed: `make_planet.py` builds a terrestrial planet (continents, oceans, clouds, ice, city lights, relief) and a star field on the 3D unit sphere, so there is no seam or pole pinch; `make_detail_textures.py` builds tileable armour, fabric, metal, concrete and wear maps. Each set went through independent review rounds with measured acceptance gates (ADR-025, ADR-026).
- **Levels:** `build_levels.py` places the district (5 zones), the AI routes, the menu stage and the showcase stages. `campaign_levels.py` builds sectors 2–5 from a small vocabulary (deck, bridge, raised deck, station, patrol, gateway plaza, ...) that records every walkable rectangle and derives the NavMesh and Lightmass volumes, captures, cameras and the skyline's keep-clear zones from them; rail gaps are cut exactly to the bridges that meet them. `bake` runs Lightmass per map (baked lighting: the UHD 630 rules out Lumen and Nanite, ADR-003) and the reflection captures.
- **Sky:** `ANexusSkyAnchor` keeps the sky dome and planet at a fixed offset from the camera after it moves, so the planet stays at infinity on 400 m maps (ADR-025).
- **Audio:** synthesised by `Scripts/Audio/generate_sfx.py` (ADR-012).
- **Art direction:** a 61-entry reference inventory and a style guide with a measured palette drive per-asset specs (`docs/art/`).

## 6. Measured optimisation

The PC is about 96 % GPU-bound at 1280×720 Epic, so GPU frame time decides. `Nexus.ps1 perfprobe` measures the GPU cost of each asset group and each console variable on fixed views (ADR-018).

| Change | Measured effect |
|---|---|
| Translucency lighting volume off (every translucent material is unlit) | 5.75 ms per frame |
| SSR fade on distant facades (roughness above the SSR cut-off from 25–45 m) | SSR pass 7.8 → 6.1 ms on the arrival view |
| Hub reactor light: smaller radius, off while dormant | up to 1.5 ms on two views |
| **Total** (rendered autopilot) | **18.01 → 21.31 FPS**; 7-view probe 43.4 → 36.14 ms |

Rejected after measuring: a matte floor (no measurable saving) and `r.SSR.Quality=2` (5.4 ms saved, but it removes glossy reflections; kept as an option for a lower preset).

Packaged Win64 Shipping: 22.3–23.2 FPS over the whole mission across the packaged runs (the autopilot's frame count; 22.47–23.18 FPS on the final build, including the extracted player zip). Pipelines compile at every launch with this GPU's driver, which keeps no cache between runs: the warm-up gate holds the world until they are ready (ADR-020), and the menu shows a capture of its own scene meanwhile (ADR-022).

## 7. QA and capture tools

| Tool | Command | What it proves |
|---|---|---|
| Automation tests | `Nexus.ps1 tests` | objective rules, AI decision function, gateway lock, reactor wiring, health pickup (7 tests) |
| Autopilot | `autopilot`, `autopilot-visual`, `package-test` | the mission can be completed end to end, in the editor and in the packaged Shipping build |
| UI flow driver | `uitest menus/replay`, `package-test menus/replay` | every menu button pressed by mouse, keyboard and gamepad through Slate's entry points, each effect checked (ADR-021) |
| Gameplay QA | `gameplaytest`, `package-test gameplay` | the interaction prompt and the live AI (section 2 and 4, ADR-023) |
| Perf probe | `perfprobe` | GPU cost per asset group and console variable (ADR-018) |
| Pose QA | `showcase L_PoseStage` | armour overlap at real strike frames (ADR-019) |
| Recorder | `record` + `Scripts/Video/make_trailer.py` | the gameplay trailer: every frame of an autopilot playthrough at a fixed 30 fps step, with the soundtrack rebuilt from the game's sounds at the frames they played (ADR-023) |
| Photo director | `photos` | photo-mode stills at story moments (ADR-023) |
