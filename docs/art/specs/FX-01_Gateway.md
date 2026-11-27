# FX-01 / ENV-07: NEXUS gateway and portal plaza

| | |
|---|---|
| Tier | Core+ |
| Priority | **5** |

## 1. Purpose
The landmark and the final goal. It is visible from the arrival platform (beacon), locked in amber until 3/3, then ignites in azure. The ending cinematic frames it.

## 2. References (`docs/art/reference/gateway/`)

| Crop | Shows |
|---|---|
| `T__gate` | Segmented stone-metal ring of angular blocks; azure vortex; wide stepped base with stairs in front |
| `S4__portal` | Ring of chunky blocks; stairs; vortex |
| `P__portal_and_fx` | Ring with an inner glowing edge; light pillar; ground rings; sparks |
| `E__portal_plaza` | Plaza context: broad stairs up to the gate, flanking spires and pylons, wet floor |
| `G__portal_scene` | Hero at the foot of the stairs; floating debris blocks around the ring |

**Consistent features:**
- a thick ring of **irregular angular blocks** (stone/graphite), not a smooth torus
- a bright inner rim
- a swirling azure vortex
- **wide stairs** leading up to a raised threshold

**Missing:** back side, top view, ring cross-section, scale (estimated from G).

## 3. Dimensions (cm)
- **Ring:** outer Ø 1380, inner Ø 1080. Ring depth 220. Center 720 above the plaza floor.
- **Threshold platform:** 1400 W × 700 D, 150 high, reached by **front stairs**: 6 steps of 25 rise × 60 run, 1000 wide.
- **Pylons:** 2 flanking pylons, as in version 1, aligned with the stairs.

## 4. Construction

| Part | Material |
|---|---|
| Ring core (torus, hidden mostly) | `MAT-STONE` |
| 18–24 angular blocks around the ring (varied 120–200 cm, rotated ±8°) | `MAT-STONE` |
| Inner rim light (torus) | `MAT-ENERGY` |
| Block gap lights | `MAT-ENERGY` |
| Portal disc | `MAT-PORTAL` |
| Threshold + stairs | `MAT-ENV-FRAME` + panel white treads + azure stair-edge strips |
| Floating debris (stretch) | `MAT-STONE`, slow orbit |

## 5. States
Unchanged from version 1:

| State | Behavior |
|---|---|
| Locked | Amber, dim |
| Unlocking | 3.5 s ramp |
| Open | Azure swirl at tier 2 |
| Ending | Swirl intensifies, then fades to white |

## 6. Gap vs version 1

| Version 1 | Required |
|---|---|
| Smooth torus with 12 even blocks | Irregular block ring |
| Base is three thin discs; the player walks in at floor level | Raised threshold with wide front stairs (uses the ramp-collision approach from the hub stairs) |
| Portal once blown out | Tuned to tier 2 (2026-11-26) |

## Status (2026-11-26): version 2 built

| Part | As built |
|---|---|
| Block ring | `SM_Gate_Frame`: 20 seeded irregular blocks in `MI_Env_Stone`, ±8° jitter, recessed azure gap lights. Outer Ø about 1380 to 1420 |
| Inner rim | `SM_Gate_InnerRing`, r 538 |
| Portal | `SM_Gate_Portal`, r 535. Version 3 (2026-11-27, ADR-022): opaque unlit vortex of spiral filaments around a deep centre with a small hot core tinted by the state colour, a soft rim and inward-drifting sparks. Its swirl phase is integrated by `ANexusGateway`. Version 2 was additive, so the city showed through it |
| Threshold platform | `SM_Gate_Base`: 760 × 1400 × 150, white inlay, pylons in stone |
| Front stairs | `SM_Gate_Stairs`: 5 steps × 60 run plus the platform lip. Visual only; collision is the hidden ramp box `StairsRamp` in `ANexusGateway` |
| Ring center | 720 |

The autopilot walks up the stairs and into the portal.

Not built: floating debris (stretch) and a separate amber lock-field mesh; the locked portal glows amber instead.

Captures: `Shot_08_Plaza.png`, `Shot_11_GatewayStairs.png`, `InGame_PortalOpen.png`.
