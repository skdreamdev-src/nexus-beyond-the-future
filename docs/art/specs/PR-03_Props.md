# PR-03 to PR-10: Interactive and set-dressing props

References: `docs/art/reference/props_containers/`. Each entry is an individual model.

**Shared rules for all props:**
- Bevel ≥ 1 cm.
- One focal light per prop.
- Pivot at the base center; +X is the front.
- Collision is a simple box unless stated otherwise.
- Budget ≤ 1.5k triangles each.

## PR-03: Supply crate (navy)
| | |
|---|---|
| Tier | Core |
| References | `T__crate_core_supply` (Crate), `S3__storage_crate…` (Storage crate), `U__containers`, `S4__props` |
| Size | 120 × 80 × 70 |
| Form | Box with chamfered silver corner caps (8). A recessed navy lid with a raised rim. An azure light band across the front face |
| Materials | Navy body (`MAT-HERO-NAVY`-like `MI_Char_DarkMetal`), steel corners, azure band |
| Gap vs version 1 | Version 1 cube 120³ has a band only. Needs corner caps, a lid rim and long proportions |

## PR-04: Supply box (amber markings)
| | |
|---|---|
| Tier | Core |
| References | `T__crate_core_supply` (Supply box), `U__containers`, `E__street_props_details` |
| Size | 90 × 60 × 55 |
| Form | Dark gunmetal case with handles on the ends and a front panel with a **yellow chevron/arrow icon** (modeled as raised geometry, not texture) |
| Materials | `MAT-ENV-FRAME`, `MAT-WARN` icon, steel handles |

## PR-05: Health pack
| | |
|---|---|
| Tier | Core (pickup: restores 4 HP; small new feature) |
| References | `T__health_ammo_door_lift`, `S3__storage_crate_healthpack_barrier`, `U__containers` |
| Size | 50 × 25 × 40 |
| Form | White/silver hard case, rounded edges, top handle and red side grips, a **raised red cross** on the front |
| Materials | `MAT-EN-SHELL` (white) — color only, not the enemy material instance; red paint cross; steel handle |
| Behavior | Slow bob and spin; azure-white pickup glow ring under it |

## PR-07: Energy core crystal
| | |
|---|---|
| Tier | Stretch (collectible) |
| References | `T__crate_core_supply` (Energy core), S4 power-ups |
| Form | Elongated octahedral crystal, 40 tall, azure, floating over a small emitter |

## PR-08: Lift platform
| | |
|---|---|
| Tier | Stretch |
| References | `T__health_ammo_door_lift` (Lift platform) |
| Form | Octagonal pad 240 Ø, 30 high, with a glowing azure rim and an inner ring |

## PR-09: Energy barrier
| | |
|---|---|
| Tier | Core (gateway lock visual) |
| References | `S3__…energy_barrier` |
| Form | Thin rectangular frame with a holographic azure field (`MAT-HOLO`) and a central emblem |
| Use | Shown across the gateway threshold while locked, in amber |

## PR-10: Control panel (twin screens)
| | |
|---|---|
| Tier | Core (dressing next to stations and in the lab alcove) |
| References | `S3__control_panel`, `power_station/S3__control_panel` |
| Size | 110 W × 60 D × 150 H |
| Form | Desk console with two upright screens and a sloped keyboard deck |
| Materials | `MAT-ENV-FRAME`, panel white trims, energy screens |

## Door (ENV-03, listed here because it is a prop-scale model)
| | |
|---|---|
| References | `T__health_ammo_door_lift` (Door), `E__doors_windows` |
| Size | Frame 360 W × 480 H × 60 D; double sliding leaves 2 × 150 × 400 |
| Form | Silver rounded-rectangle frame with azure light strips on the inner edge; navy door leaves with a vertical azure seam |
| Use | Corridor entry and exit (open state) and closed decorative doors in walls |

## Status (2026-11-26)

| Spec | Status | Assets |
|---|---|---|
| PR-03 Supply crate | Built | `SM_Crate_120` (version 2: navy body, corner caps, lid rim, azure band) and `SM_Crate_Long` (80 × 120 × 70) |
| PR-04 Supply box | Built | `SM_SupplyBox` |
| PR-05 Health pack | Built | Mesh `SM_HealthPack` with glow ring `SM_Pickup_Ring`. Gameplay `ANexusHealthPickup`: heals 4, single use, waits while the player is at full health. Covered by test `Nexus.Pickups.HealthPackHealsOnce` |
| PR-10 Control panel | Built | `SM_ControlPanel` |
| PR-07, PR-08, PR-09, door | Not built | Stretch or deferred |

All four built groups are placed in the district. Captures: `Props_*.png`.
