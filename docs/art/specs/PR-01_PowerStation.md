# PR-01: Power station node

| | |
|---|---|
| Tier | Core+ |
| Priority | **4** |
| Instances | 3 (ALPHA, BETA, GAMMA) |

## 1. Purpose
The objective interactable. The player restores it at its console. It must be the brightest, most inviting object in its zone, with unmistakable "off" (amber) and "on" (azure) states.

## 2. References (`docs/art/reference/power_station/`)

| Crop | Shows |
|---|---|
| `S3__power_core` | Canonical form: stepped dark base, glass tube with azure energy column, metal top cap with ring band |
| `U__power_cores` | Variants: short canister, tall tube with lightning, pedestal with ring platform |
| `G__node_activation_scene` | In context: tall energy column with an **angled console with a round screen** in front ("E Activate") |
| `E__power_station_chamber` | Monumental version (the hub reactor) |
| `T__energy_station_building` | Building-scale version (backdrop) |
| `S3__control_panel` | Twin-screen console style |

**Missing:** back and top views, interior of the cap, console close-up, scale reference.

## 3. Dimensions (cm)

| Part | Size |
|---|---|
| Stepped base | Ø 150 / 130 / 110 tiers, each 12 high (36 total) |
| Glass tube | Ø 70 outer, 190 tall (z 36 → 226), dark glass shell with 4 vertical frame ribs |
| Energy column (inside) | Ø 34, 180 tall |
| Ring bands | Ø 86 at z 60 and z 200 (rotate when powered) |
| Top cap | Ø 90 → 70 tapered, 34 tall, with an azure ring light; total height ≈ 260 |
| Console | Separate block in front at +X 110: pedestal 40 × 60 × 85; angled top 70 × 50 at 35° with a **round screen** Ø 36 |

## 4. Construction breakdown

| Part | Material |
|---|---|
| Base tiers | `MAT-ENV-FRAME` + `MAT-ENV-STEEL` edges |
| Tube ribs ×4 | `MAT-HERO-SILVER`-like steel (`MI_Char_Steel`) |
| Tube shell | `MAT-GLASS` (opaque dark glass with fresnel; real translucency avoided for performance) |
| Energy column | `MAT-ENERGY` (state-driven) |
| Ring bands ×2 | Steel + energy inner edge |
| Top cap + ring light | `MAT-ENV-FRAME` + `MAT-ENERGY` |
| Console | `MAT-ENV-FRAME` + panel white trim; round screen in `MAT-ENERGY` |

## 5. States

| State | Column | Rings | Light | Other |
|---|---|---|---|---|
| Inactive | Amber, tier 1, slow flicker | Still | Amber 2 cd | Console screen amber |
| Activating (1.6 s) | Flickers amber → azure | Spin up | — | Activation sound |
| Active | Azure, tier 2, gentle pulse | Counter-rotate | Azure 60 cd | Linked zone lights turn on |

## 6. Technical
- **Pivot:** base center; +X faces the console side.
- **Collision:** base, tube and console block. Rings and screen have none.
- **Interaction:** the focus point is the console screen; the approach point is 170 cm in front of the console.
- **Budget:** about 6k triangles, 4 materials.

## 7. Gap vs version 1

| Version 1 | Required |
|---|---|
| Four corner pillars and a top plate (a "cage") | Glass tube with ribs, stepped base, capped top |
| Screen on the pedestal | Separate angled console with a round screen |
| Teal energy | Azure energy |

## Status (2026-11-26): version 2 built

All gaps from section 7 are closed.

| Part | Asset |
|---|---|
| Stepped base, ribs and cap | `SM_Node_Base` |
| Energy column | `SM_Node_Core` |
| Glass shell | `SM_Node_Glass` with `M_Nexus_Glass` (additive fresnel, follows the station state) |
| Ring bands, Ø86 | `SM_Node_Ring` |
| Console | `SM_Node_Console` |
| Round screen | `SM_Node_Screen` |

The C++ component layout is in `ANexusPowerNode`. Captures: `Node_ThreeQuarter.png`, `Node_Console.png`, `Shot_03_StationAlpha.png`.
