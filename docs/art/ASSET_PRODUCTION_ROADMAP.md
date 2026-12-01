# NEXUS Asset Production Roadmap

**Principle (from the brief):** quality and consistency over quantity.

**Rules:**
- Every asset is built from its spec in `docs/art/specs/`.
- Every asset is checked in-engine through showcase turnarounds and gameplay screenshots before it counts as done.
- Every asset is recorded in `docs/ASSET_REGISTER.md`.

## Production routes

| Route | Tooling | Approval | Used for |
|---|---|---|---|
| **R1 Procedural** | Geometry Script via `Scripts/Editor/build_content.py` (headless, reproducible) | None | Kit, props, architecture, rigid enemies, armor plates |
| **R2 Blender** | Blender scripted modeling, sculpting, skinning; FBX import | **Install approval** | Hero sculpted armor and skinned cloth cape; heavy mech rig |
| **R3 Licensed** | Fab / marketplace assets compatible with the UE5 skeleton | **Purchase/license approval** | Optional: NPCs, vehicles, higher-fidelity hero |

## Quality gates (every asset)

| Gate | Check |
|---|---|
| **G1 Spec** | Spec exists, references cropped, conflicts resolved |
| **G2 Build** | Asset generated; correct pivot, scale and collision; materials from the style guide |
| **G3 Turnaround** | Showcase renders (front, side, back, 3/4) match the spec features and palette |
| **G4 In-game** | Seen in gameplay screenshots at the gameplay camera; readable; no clipping |
| **G5 Performance** | Triangle and material budget met; FPS chart not regressed (baseline 16.9 FPS @ 720p, unbaked, Epic; to be re-measured baked at Medium) |
| **G6 Register** | Source and license recorded |

---

## Phase 0: Done (version 1, 2026-11-26)

- Procedural version 1 of hero, drone, robot, node, terminal, gateway, kit and skyline.
- Gameplay verified by the rendered autopilot: **PASS**.
- Gaps against the new library are listed in each spec's last section.

## Phase A: Consistency foundation (R1, no approvals)

| # | Item | Spec | Effort | Depends | Status |
|---|---|---|---|---|---|
| A1 | Palette correction: azure energy everywhere; new `MAT-ENV-PANEL`, `MAT-GLASS`, `MAT-STONE`; warning yellow; brighter twilight sky | STYLE_GUIDE | S | — | **Done** (sky unchanged: baked frames read well) |
| A2 | Kit v2: wall solid/window/door modules, corridor arch module, railing v2, stairs v2 (ramp collision rule), floor edge stripes, chevron barrier | ENV_ModularKit | L | A1 | **Done**, with 2 deviations: corridor arch built as rib frames; door wall module not built |
| A3 | Power station v2: glass tube on a stepped base with cap, plus separate angled console with a round screen. C++ component layout update | PR-01 | M | A1 | **Done** |
| A4 | Info terminal v2: tall portrait kiosk | PR-02 | S | A1 | **Done** (hologram screen material) |
| A5 | Props: crate v2, supply box, health pack (+ heal pickup feature), control panel | PR-03 | M | A1 | **Done** (+ long crate; `ANexusHealthPickup` with an automation test) |
| A6 | Gateway v2: irregular block ring, raised threshold with front stairs, amber energy barrier while locked | FX-01 | M | A1, A2 (stairs rule) | **Done**, except the separate lock-field mesh (the locked portal already shows amber) |

**Exit criteria (all met on 2026-11-26):**
- Showcase sheet for the kit and props.
- District screenshots show white panels in graphite frames with azure strips.
- Autopilot PASS.

Evidence is in [captures/2026-11-26_phaseA](captures/2026-11-26_phaseA/README.md):
- Headless autopilot PASS in 94.4 s.
- Rendered autopilot PASS in 91.4 s, at 19.55 FPS average (720p, Epic scalability, baked lighting).
- Automation tests: 6/6 pass.

## Phase B: Characters v2 (R1)

| # | Item | Spec | Effort | Status |
|---|---|---|---|---|
| B1 | Hero armor v2: jaw guard, V visor, dual crest, segmented chest, 3-layer pauldrons, silver thighs, hand plates, boots, collar | CH-01 | M | **Built** (proposal for B4) |
| B2 | Drone v2: 220 span, Ø 80 rings with spokes, white top cap, sensor housing, running lights | EN-01 | S | **Built** |
| B3 | Combat robot v2: angular head with slit, 2-layer chest with core, layered shoulders, abdomen ribs, foot shells, scale 1.1 | EN-02 | M | **Built** (+ eye slit and core follow the AI state) |
| B4 | **Design lock review:** turnarounds of B1–B3 presented for user approval (C1/C2 decisions) | MISSING_REFERENCES §4 | S | **Locked (2026-12-01, ADR-031)** on the owner's instruction "complete this project without any condition by yourself end to end": C1 dual-blade crest, C2 V visor, and the hero and robot as built in Blender (ADR-028), the drone version 2. Sheet: [captures/2026-11-26_phaseB](captures/2026-11-26_phaseB/README.md) |

**Exit criteria:**
- Turnarounds pass G3.
- Combat screenshots show no clipping (G4). **Checked 2026-11-26:** [captures/2026-11-26_poses](captures/2026-11-26_poses/README.md).

## Phase C: Architecture and dressing (R1)

| # | Item | Spec | Effort | Status |
|---|---|---|---|---|
| C1 | Spire towers v2: white facades, fins, full-height azure strips, needle tops | ARC-01 | M | **Built** (A, B, D, E) |
| C2 | NEXUS spire with halo ring and beam | ARC-02 | S | **Built** |
| C3 | Research facility and modular blocks backdrop | ARC-03/05 | M | **Built** (6 backdrop pieces) |
| C4 | Street props: bench, planters with trees (pink/green), kiosks, portrait holo boards, lamp v2 | ST-01–06 | M | **Built** (placed at arrival, hub, plaza) |
| C5 | Hub reactor v2 with power-state hook | ENV-06 | S | **Built** (`ANexusHubReactor`, tested) |

## Polish pass (2026-11-27, ADR-022)

Code-side fixes for the weakest parts of the captures. No new assets from outside the project.

| # | Item | Spec | Status |
|---|---|---|---|
| P1 | Planet: lit face toward the district, bands and storms, atmosphere rim and shell | Style guide 2.5 | **Done** |
| P2 | Facades v3: glass ribbons, mullions, pier columns, plant floors, filtered edges | ARC-01 | **Done** |
| P3 | Portal v3: opaque vortex, hot core, sparks, phase integrated by the gateway | FX-01 | **Done** |
| P4 | Spire halo v2: panel body, deep-azure underside band and edge, light modules | ARC-02 | **Done** |
| P5 | Material-ID fixes: tori and bevel chamfers now use their slots; every part is checked at build time | All Geometry Script assets | **Done** |
| P6 | Application icon from the gateway layout | — | **Done** |
| P7 | Menu warm-up backdrop: real capture, cross-fade to the live scene | ADR-020 follow-up | **Done** |

## Phase D: Approval-gated upgrades (stretch)

| # | Item | Route | Needs |
|---|---|---|---|
| D1 | Hero sculpted armor and **cloth cape** | R2 | Blender install |
| D2 | Guardian heavy mech: rig, 6–8 animations, boss encounter | R2 or R3 | Blender install or purchase |
| D3 | NPC scientists (idle props in the lab alcove) | R3 | Purchase/license |
| D4 | Static vehicles (hover bike, dropship on the landing pad) | R1 (simplified) or R3 | — / purchase |
| D5 | Energy sword moveset | R3 (animations) | Purchase/license |

## Phase E: Verification (after each phase)

1. `Nexus.ps1 content` → `levels` → `bake` → `tests` → `autopilot` (headless) and `autopilot-visual`.
2. `Nexus.ps1 showcase` (turnarounds) and `Nexus.ps1 showcase L_ResearchDistrict` (district shots).
3. FPS chart compared with the previous phase.
4. Update the asset register, the gaps in each spec, and this roadmap.

## Out of scope

Listed in [ASSET_INVENTORY.md](ASSET_INVENTORY.md):
- alien beast, spider robot, demon boss
- cars, firearms, bow, shield
- inventory, skills, equipment UI
- officer, civilian and hooded NPCs
- maintenance tunnel tone variant
- snow and day variants
