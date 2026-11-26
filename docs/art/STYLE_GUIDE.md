# NEXUS Art Style Guide

This guide is the single source of truth for color, materials, proportions and silhouettes. It is derived from the 7 reference boards ([ASSET_INVENTORY.md](ASSET_INVENTORY.md)).

**How the palette was measured:** colors come from k-means clustering on the boards (`Scripts/Art/extract_references.py`, results in `docs/art/reference/palettes.json`). They are rendered concept colors, so the linear values below are tuned for use as UE base color or emissive.

## 1. Visual pillars

1. **Factions are told apart by light color.**
   - **Azure blue energy** = the player, the power network and the gateway.
   - **Red** = AEGIS security.
   - **Amber/yellow** = warnings, unpowered state and objectives.
   - Purple and magenta are rare accents only (holo signage, flowering trees).
2. **Value structure.**
   - **Architecture:** light white/grey panels in dark graphite frames, with blue light strips set into the frame grooves.
   - **Hero:** dark navy body with bright silver plates.
   - **Enemies:** off-white shells on dark frames.
3. **Shape language.**
   - **Architecture:** rounded-rectangle frames (chamfered corners), vertical light strips, layered setbacks and needle spires.
   - **Characters:** layered overlapping plates with clean silhouettes.
4. **Readable from the gameplay camera, at 4–8 m.** Every important object has one emissive focal point: the hero's chest core and visor, the enemy's red eye, the node's core, the portal.
5. **Restraint.** No noisy neon, no rainbow palettes. Bloom serves the energy accents, not the whole frame.

## 2. Palette

### 2.1 Hero

| Role | sRGB | Linear (UE) | Where |
|---|---|---|---|
| Navy deep | `#161A2B` | 0.008, 0.010, 0.024 | Undersuit in shadow, cape |
| Navy | `#262D48` | 0.019, 0.026, 0.065 | Undersuit, dark armor plates |
| Navy light | `#394261` | 0.041, 0.054, 0.120 | Dark plates catching light |
| Steel | `#576085` | 0.095, 0.117, 0.235 | Secondary plates, joints |
| Silver | `#859ECA` | 0.235, 0.342, 0.591 | Primary armor plates (blue-tinted silver) |
| Silver highlight | `#D1DDEE` | 0.638, 0.723, 0.855 | Edge highlights, polished trims |
| Trim blue (paint) | `#2261BA` | 0.016, 0.120, 0.491 | Painted accent panels on helmet and shoulders |
| **Energy azure** | `#3F8BE4` | 0.050, 0.258, 0.776 | Visor, chest core, seams, gauntlets |

The swatch strip on board P (hero panel) reads: white, azure, navy, near-black. This matches the table above.

### 2.2 Energy (all factions' power network)

| Role | sRGB | Linear | Notes |
|---|---|---|---|
| **Energy azure** (canonical) | `#3F8BE4` | 0.050, 0.258, 0.776 | Measured on hero `#4597E2`, node `#3089E1`, gateway `#3F7EE7`, kit `#4C90DA` |
| Energy hot core | `#C6E3EE` | 0.565, 0.768, 0.855 | Center of the glass core and portal |
| Unpowered amber | `#D89E55` | (≈0.69, 0.34, 0.09) | Inactive nodes; warnings |

**Correction to version 1:** version 1 used a teal-cyan energy color, `(0, 0.7, 1.0)` ≈ `#00B3FF`. The references are clearly **azure** (more blue, less green). All energy materials move to `EnergyAzure`.

### 2.3 AEGIS security (enemies)

| Role | sRGB | Linear | Where |
|---|---|---|---|
| Graphite dark | `#1F1D24` | 0.014, 0.012, 0.018 | Frame, joints, undersuit |
| Graphite | `#2B2B34` | 0.024, 0.024, 0.034 | Secondary plates, drone body |
| Shell mid | `#9A8DA7` | 0.323, 0.266, 0.386 | Shell plates in shade |
| **Shell white** | `#D3CCDE` | 0.651, 0.604, 0.730 | Primary shell plates (slightly cool/lilac white) |
| Red paint | `#B13433` | 0.440, 0.034, 0.033 | Painted warning stripes |
| **Red emissive** | `#E0413A` | 0.745, 0.053, 0.042 | Eyes, chest core, drone sensor |

### 2.4 Architecture

| Role | sRGB | Linear | Where |
|---|---|---|---|
| **Panel white** | `#CDD2DF` | 0.610, 0.644, 0.738 | Main wall and facade panels |
| Panel grey | `#9998AA` | 0.319, 0.314, 0.402 | Secondary panels, floors in light |
| Panel mid | `#767689` | 0.181, 0.181, 0.250 | Recessed panels |
| **Frame graphite** | `#1B212E` | 0.011, 0.015, 0.027 | Rounded frames, trims, door frames, structure |
| Frame mid | `#293247` | 0.022, 0.032, 0.063 | Secondary structure |
| Trim blue (paint) | `#3065AB` | 0.030, 0.130, 0.407 | Painted bands |
| Warning yellow | `#D3B353` | 0.651, 0.451, 0.087 | Floor edge stripes, chevrons, supply box markings |

### 2.5 Sky and atmosphere

| Role | sRGB | Linear |
|---|---|---|
| Night zenith | `#0B0F19` | 0.003, 0.005, 0.010 |
| Twilight | `#19253E` | 0.010, 0.019, 0.048 |
| Horizon blue | `#214E8B` | 0.015, 0.076, 0.258 |
| Haze | `#869DC7` | 0.238, 0.337, 0.571 |

**Time of day:** the boards show day, dusk, night and snow variants (E: environment variations). NEXUS uses **blue hour / early night**: twilight sky, bright horizon haze, emissive city. This keeps the energy accents readable and suits baked lighting on the target GPU. Version 1's sky is darker than the references; raise the horizon toward `Haze`.

### 2.6 UI (measured on T, P, U, S3)

| Role | sRGB | Use |
|---|---|---|
| Panel | `#171E2A` (≈ 78 % opacity) | All HUD panels |
| Panel deep | `#0D121C` | Menus |
| Panel highlight | `#1B3053` | Hovered rows, headers |
| Text | `#CCDDE8` | Body text |
| UI cyan | `#28B3F0` | Frames, energy bar, active elements |
| UI blue | `#258CED` | Buttons, icons |
| Health red | `#F02624` | Health bar |
| Objective yellow | `#EED417` | Quest diamond and title |
| Amber | `#D06920` | Warnings |

## 3. Materials

Material IDs used by the model specs. Version 1 equivalents are listed where they exist.

| ID | Description | Base color | Metallic | Roughness | Emissive | Notes |
|---|---|---|---|---|---|---|
| `MAT-HERO-SUIT` | Navy undersuit (technical fabric) | Navy | 0.2 | 0.6 | Faint azure rim ≤ 0.05 | `MI_Char_HeroSuit` |
| `MAT-HERO-SILVER` | Polished blue-silver armor | Silver | 1.0 | 0.25 | — | `MI_Char_HeroArmor` |
| `MAT-HERO-NAVY` | Dark lacquered armor | Navy light | 0.85 | 0.32 | — | `MI_Char_HeroArmorDark` |
| `MAT-ENERGY` | Azure energy (unlit) | — | — | — | Azure × 6–14 | `M_Nexus_Energy` (runtime-driven) |
| `MAT-EN-SHELL` | Enemy shell (ceramic-polymer) | Shell white | 0.3 | 0.38 | — | `MI_Char_RobotShell` |
| `MAT-EN-FRAME` | Enemy frame | Graphite dark | 0.8 | 0.5 | — | `MI_Char_RobotFrame` |
| `MAT-EN-RED` | Red sensor glow | — | — | — | Red × 8–40 (state-driven) | Energy material, red |
| `MAT-ENV-PANEL` | White architectural panel | Panel white | 0.1 | 0.45 | — | **New** (world-aligned panel lines) |
| `MAT-ENV-FRAME` | Graphite frame / structure | Frame graphite | 0.75 | 0.4 | — | `MI_Env_Graphite` |
| `MAT-ENV-FLOOR` | Wet paneled floor | Panel mid / graphite | 0.5 | 0.18–0.3 | — | `MI_Env_Floor` |
| `MAT-ENV-STEEL` | Brushed steel (railings, stairs) | Panel grey | 0.95 | 0.3 | — | `MI_Env_Steel` |
| `MAT-WARN` | Yellow warning paint | Warning yellow | 0.1 | 0.5 | — | `MI_Env_Warning` (recolor) |
| `MAT-GLASS` | Dark blue glass (windows, node core shell) | Frame mid | 0.9 | 0.08 | Optional inner glow | **New** |
| `MAT-HOLO` | Holo signage | — | — | — | Azure / magenta animated | `M_Nexus_Holo` |
| `MAT-PORTAL` | Portal vortex | — | — | — | Azure → hot core | `M_Nexus_Portal` |
| `MAT-STONE` | Gateway stone-metal blocks | Frame mid → Panel mid | 0.4 | 0.55 | — | **New** |

**Emissive intensity tiers** (exposure locked; see the post-process settings):

| Tier | Intensity | Examples |
|---|---|---|
| 1 Ambient | 1–3 | Strips, screens |
| 2 Focal | 6–14 | Cores, visors, eyes |
| 3 Event | 20–60, short | Activation, laser, unlock |

## 4. Proportions and scale (cm)

| Asset | Height / size | Reference basis |
|---|---|---|
| Hero | 185 (helmet included) | UE5 mannequin 180 plus armor; boards show heroic, slightly elongated legs |
| Combat robot | 200–210 | Taller than the hero on T and S4 lineups; broad shoulders, narrow waist |
| Heavy mech | 400–450 | About 2.3× robot height on P and U; huge forearms, small sunken head |
| Security drone | Body 60 wide, ring rotors 80 Ø, span 220; hovers at 160–180 | T: span ≈ 3.7 body widths, ring Ø ≈ 1.3 body widths |
| Power node | 340 tall, pedestal 145 Ø | S3 power core: core ≈ ⅔ of height |
| Info terminal (kiosk) | 190 tall, screen 55 × 90 portrait | S3 and S4 kiosks ≈ hero height |
| Supply crate | 120 × 80 × 70 | T: long crate |
| Door | 300 × 450 opening frame | E: doors ≈ 2.5× character height |
| Wall module | 400 wide × 500 high | Version 1 grid, kept |
| Gateway ring | Outer Ø 1380 | G: about 7× hero height |

## 5. Silhouette rules

- **Hero:** inverted triangle.
  - Broad layered pauldrons; narrow waist; long legs with knee and shin plates.
  - Helmet with a swept crest and a V-shaped visor glow.
  - The cape breaks the silhouette from behind.
  - Silhouette test: recognizable as a black fill at 64 px tall.
- **Combat robot:** squarer and more mechanical than the hero.
  - Exposed dark joints between white plates.
  - A single red eye slit is the focal point.
  - Never cyan.
- **Drone:** horizontal "dumbbell" silhouette: two ring rotors with a central sphere and a red eye. It must read as different from any humanoid at a glance.
- **Architecture:** vertical rhythm.
  - Frames every 200–400 cm; light strips along frame grooves.
  - Rounded-rectangle openings, never sharp plain boxes.

## 6. Lighting and color script by zone

| Zone | Key light | Accent | Mood |
|---|---|---|---|
| Arrival | Moonlight + city glow | Azure strips, holo welcome | Awe, vista |
| Corridor | Amber emergency until ALPHA; azure ceiling after | Blue window insets | Tension → relief |
| Power chamber hub | Reactor column (azure) | Mezzanine strips | Monumental |
| Security lane | Lamp pools (amber until BETA) | Red drone scan light | Danger |
| Gateway plaza | Portal glow (amber locked → azure open) | Lamp rows at 3/3 | Climax |

## 7. Do and don't

**Do:**
- One focal emissive per object.
- Bevel every hard edge (≥ 1 cm on props, ≥ 4 cm on architecture).
- Keep the light/dark value contrast between panels and frames.
- Reuse the same strip widths: 4 cm on props, 6 cm on architecture.

**Don't:**
- Use pure black or pure white albedo.
- Use cyan-green energy, or put purple on enemies.
- Use unlit grey boxes as final art, or place text in textures (UE text or UMG only).
- Copy any franchise design (helmet and armor are original and must stay that way).
