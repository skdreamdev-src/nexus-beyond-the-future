# NEXUS Asset Inventory

**Primary visual references:** the *NEXUS Ultimate Design Image Library* (7 boards). It was inspected in full on 2026-11-26.

**About the library:**
- **4 boards are byte-identical** to the first package's references: T, S3, S4 and G.
- **3 boards are new:** E (environment), U (overview) and P (professional asset reference).
- The `01_overall_concept/` folder named in the library README is **empty**.

**Reference crops:** every asset below has crops in `docs/art/reference/<asset>/`. Each folder holds the individual crops, a `_sheet.png` contact sheet and, where measured, a `_palette.png`. Crops are made by `Scripts/Art/extract_references.py`.

## Board key

| Key | File | Content |
|---|---|---|
| T | `02_character_and_enemy_turnarounds/01_character_enemy_vehicle_turnarounds.png` | Hero turnaround, enemies, NPCs, vehicles, props, environment models, UI |
| E | `03_environment_and_architecture/01_environment_design_asset_library.png` | **New.** City, research district, power chamber, modular kit, doors, stairs, towers, interiors, street props, vegetation |
| U | `04_full_asset_boards/01_ultimate_design_asset_overview.png` | **New.** Hero, enemies, vehicles, weapons, props, environment assets, NPCs, UI, materials, scenes |
| P | `04_full_asset_boards/02_professional_game_asset_reference.png` | **New.** Hero with color swatches, enemies, vehicles, weapons, NPCs, UI, props, environment, buildings, portal FX, animation poses, materials |
| S3 | `04_full_asset_boards/03_full_asset_reference_sheet.png` | Hero, enemy robots, NPCs, vehicles, weapons, props, environment assets, boss monster, HUD, animations |
| S4 | `04_full_asset_boards/04_expanded_game_asset_sheet.png` | Hero, enemies, boss, NPC scientists, robots and drones, vehicles, environment models, props, trees, weapons, power-ups, portal |
| G | `05_original_gameplay_concept/01_gameplay_storyboard_and_ui.png` | Key art and gameplay storyboard: city, combat, node activation, vista, boss fight, inventory, portal |

## Scope tiers

| Tier | Meaning |
|---|---|
| **Core** | Required for the vertical slice; it ships |
| **Core+** | Already in game, but must be upgraded to match the references |
| **Stretch** | Only after core acceptance |
| **Out** | Not in this project; listed so nothing on the boards is forgotten |

---

## 1. Characters

| ID | Asset | Boards (panels) | Variants on boards | Tier | Status in game |
|---|---|---|---|---|---|
| CH-01 | **Hero: NEXUS explorer** | T (front/left/back/right, head, upper body, cape), P (4 views, 3 head views, swatches), U (5 views, 3 details), S3 (4 views, head), S4 (4 views, head), G (key art, gameplay) | **Helmet crest conflict:** pointed "ear" crest on T, S3, P-1; smooth rounded dome on S4, P-2, P-3. **Weapon:** energy sword on G, P, S3; none in turnarounds | Core+ | Version 1: procedural armor on the UE5 mannequin; no cape. Below reference fidelity |
| CH-02 | Hero cape | T (cape detail), all hero turnarounds, G | Long dark cape split at the back | Stretch | Not built |
| NPC-01 | Scientist (male, white lab coat) | T, P, U, S4 (3 views) | Consistent | Stretch | — |
| NPC-02 | Scientist (female, white coat) | S4 (3 views), U | Consistent | Stretch | — |
| NPC-03 | Officer (navy bodysuit) | T (4 views), P, U | Consistent | Out | — |
| NPC-04 | Armored guard (silver) | T, S3 | Hero-like armor | Out | — |
| NPC-05 | Civilian, hooded figure, soldier | T, U, P, S3 | Several | Out | — |

## 2. Enemies

| ID | Asset | Boards | Variants | Tier | Status |
|---|---|---|---|---|---|
| EN-01 | **Security drone** | T (2 views), P (2), U (2), S4 (quad drone, sphere drones, winged), S3 (legged, winged) | **4 distinct designs.** The **ring-rotor drone with a red central eye** appears on T, P and U, and is the canonical choice | Core+ | Version 1 has the right concept but proportions and silhouette are off |
| EN-02 | **Combat robot** | T (3 views), P, U, S3, S4 (3 views), G (combat scene) | Consistent: white/grey plates on a dark frame, red eye and chest core | Core+ | Version 1: shell pieces on the mannequin; reads as a robot but blocky |
| EN-03 | Heavy security mech ("Guardian Mech") | T, P, U, S3, S4 (2 views), G (boss fight) | Consistent: hulking, huge forearms, red chest core | Stretch | — |
| EN-04 | Spider robot | T, P | Red-eyed quadruped | Out | — |
| EN-05 | Alien beast | T, P | Purple crystalline creature | Out (off-palette, not sci-fi security) | — |
| EN-06 | Boss monster (fire demon) | S3 | Orange/black demon | Out | — |

## 3. Interactive props

| ID | Asset | Boards | Tier | Status |
|---|---|---|---|---|
| PR-01 | **Power station node** | S3 (power core), U (energy tubes), G (node scene), E (power chamber), T (energy station) | Core+ | Version 1: console, glass core, pillars and rings. Matches the concept; colors need the azure correction |
| PR-02 | **Info terminal / kiosk** | T (console terminal), S3 (tall kiosk), S4 (kiosk), U (kiosk) | Core+ | Version 1: low pedestal. References agree on a **tall kiosk with a portrait screen** |
| PR-03 | Supply crate (navy, blue light bands) | T, U, P, S3 (storage crate), S4 | Core | Version 1 crate exists; needs the reference detail |
| PR-04 | Supply box (dark, amber markings) | T, U, P, S4 | Core | Not built |
| PR-05 | Health pack (white case, red cross) | T, U, P, S3, S4 | Core (as a pickup) | Not built. Would need a heal pickup (small feature) |
| PR-06 | Ammo box (olive) | T, U | Out (no guns) | — |
| PR-07 | Energy core crystal | T, S4 (power-up) | Stretch (collectible) | — |
| PR-08 | Lift platform (hex pad) | T | Stretch | — |
| PR-09 | Energy barrier (holo wall) | S3 | Core (reskin of the gateway barrier and lane blockers) | Not visible in version 1 |
| PR-10 | Control panel (twin screens) | S3 | Core (set dressing beside nodes) | Not built |

## 4. Environment: modular kit (research district)

| ID | Asset | Boards | Tier | Status |
|---|---|---|---|---|
| ENV-01 | **Building wall modules**: white panels, dark rounded-rectangle frames, inset blue windows; plain, window, door variants (10 shown) | E (building modules), P, U | Core+ | Version 1 wall is all-graphite: wrong value structure |
| ENV-02 | **Corridor / interior modules**: arched corridor segments, white panels, blue strips | E (corridor modules), P | Core+ | Version 1 corridor is box walls plus ceiling tiles |
| ENV-03 | **Doors and windows**: tall rounded-rectangle frames with blue (one amber) light edges | E, T (door), S3 | Core+ | Version 1 door frame is a simple portal frame |
| ENV-04 | **Stairs, bridges, platforms** (metal with railings, platforms on legs) | E | Core+ | Version 1 stairs and railings work but are plain |
| ENV-05 | Floor and street kit (panel floors, yellow-striped edges, chevron barriers) | E (street kits) | Core+ | Version 1 floor has world-aligned panels; no yellow markings |
| ENV-06 | Power station chamber (round stepped platform, central reactor column, ring) | E | Core+ (hub) | Version 1 hub reactor exists |
| ENV-07 | Portal plaza (stairs leading to the gate, flanking spires) | E, G | Core+ | Version 1 plaza is flat with the gate at one end |
| ENV-08 | Laboratory interior (desks, monitors, holo table) | E | Stretch (dressing the station ALPHA alcove) | — |
| ENV-09 | Maintenance tunnel (dark industrial, orange lights) | E | Out (tone variant) | — |
| ENV-10 | Landing platform (round pad, yellow markings, parked ship) | E | Stretch (vista dressing) | — |

## 5. Environment: architecture and skyline

| ID | Asset | Boards | Tier | Status |
|---|---|---|---|---|
| ARC-01 | **Spire towers**: white/grey, needle tops, vertical blue light strips (4 variants) | E (towers and structures), T, S3, S4, P | Core+ | Version 1 towers are dark boxes with lit windows |
| ARC-02 | **Central NEXUS spire with a horizontal halo ring** (city landmark) | E (city overview), G, S3 scenes | Core+ | Version 1 spire exists without the halo ring |
| ARC-03 | Research facility (multi-level, ring balconies) | T, E, P | Core (backdrop) | Not built |
| ARC-04 | Domed facility / UFO-disc structure | S4 | Stretch | — |
| ARC-05 | Modular building blocks (stacked white blocks with blue strips) | E (modular buildings) | Core (backdrop) | Not built |

## 6. Street props and nature

| ID | Asset | Boards | Tier | Status |
|---|---|---|---|---|
| ST-01 | Lamp post (slim pole, angled head) | E, S4 | Core+ | Version 1 lamp exists; shape is close |
| ST-02 | Bench | E, S4 | Core | Not built |
| ST-03 | Planter with tree (pink blossom and green variants) | E (vegetation), S4 (trees), G | Core (limited, as color accent) | Not built |
| ST-04 | Kiosk / vending / info pillar with blue screen | E (street props) | Core | Not built |
| ST-05 | Holo billboard (portrait, blue/magenta) | E, G | Core+ | Version 1 holo panels are animated, but landscape only |
| ST-06 | Cargo containers and cases | E | Core | Partly (crate) |
| ST-07 | Rocks, grass | E, S4 | Stretch | — |

## 7. Portal and VFX

| ID | Asset | Boards | Tier | Status |
|---|---|---|---|---|
| FX-01 | **Gateway portal vortex** (blue swirl, bright rim, sparks) | T, S4, P (portal FX), E, G | Core+ | Version 1 procedural swirl; tuned 2026-11-26 |
| FX-02 | Energy beam / pillar of light | P, E, G | Core+ | Version 1 beacon beam |
| FX-03 | Ground energy rings / sparks / burst | P (portal FX) | Core (node activation, hits) | Partly (template NS_Damage) |
| FX-04 | Sword slash arcs | P, S3, G | Out (no sword) → gauntlet strike trail is Stretch | — |

## 8. Vehicles and weapons

| ID | Asset | Boards | Tier |
|---|---|---|---|
| VH-01 | Hover bike | T, P, U | Stretch (static prop on the landing pad) |
| VH-02 | Spaceship / dropship | T, P, U, S4, E | Stretch (static vista prop / flyover) |
| VH-03 | Hover car / future car | P, U, S3, S4 | Out |
| WP-01 | Energy sword | P, U, S3, S4, G | Out for version 1. No sword animation set; re-evaluate with licensed animations |
| WP-02 | Rifles, pistol, energy cannon, grenade, bow, shield | P, U, S3, S4 | Out |

## 9. UI

| ID | Element | Boards | Tier | Status |
|---|---|---|---|---|
| UI-01 | Portrait + red health bar + blue energy bar | T, P, U, S3, S4, G | Core+ | Version 1 has a vitals panel; no portrait or energy bar |
| UI-02 | Quest panel with yellow diamond ("Main Quest … (0/3)") | All boards | Core | **Done**, matches |
| UI-03 | Circular minimap | T, P, U, S3, S4, G | Stretch | — |
| UI-04 | Q/E/R ability diamonds | T, P, U, S3, S4, G | Out (no abilities); a dodge and strike indicator is Stretch | — |
| UI-05 | Pause menu (Resume, Settings, Main Menu …) | P, U | Core | **Done** |
| UI-06 | Inventory / skills / equipment grids | P, U, G | Out | — |
| UI-07 | Interaction prompt ("E Activate") | G | Core | **Done**, matches |

## 10. Materials board

Material spheres (P, U): brushed steel, dark gunmetal, chrome, blue glass, glowing blue orb, white ceramic/marble, concrete, grass/moss, rust/copper, tiles. These map to the material library in [STYLE_GUIDE.md](STYLE_GUIDE.md#materials).

---

## Summary counts

| Tier | Entries | Notes |
|---|---|---|
| Core / Core+ | 34 | 25 already exist in some form in version 1; most need a reference-matching upgrade |
| Stretch | 13 | |
| Out | 14 | |

Production order and routes are in [ASSET_PRODUCTION_ROADMAP.md](ASSET_PRODUCTION_ROADMAP.md).
