# ARC-01 to ARC-05, ST-01 to ST-06: Architecture, skyline and street props

References: `docs/art/reference/architecture_skyline/` and `docs/art/reference/street_props/`.

**Shared rules:**
- Skyline pieces are **movable, have no collision and no lightmaps**.
- They are 2–5k triangles each and use world-aligned materials.

## ARC-01: Spire towers (4 variants)
| | |
|---|---|
| References | `E__towers_structures`, `E__city_overview`, `S4__environment_models`, `T__tower_facility` |
| Form | White/grey layered shafts with graphite vertical fins. **Vertical azure light strips** running the full height. Stepped setbacks, needle tops, occasional balcony rings |
| Material | Panel white facade with sparse lit windows (`M_Nexus_Windows` with a white base; currently dark) |
| Version 1 gap | Version 1 towers are dark glass boxes and cylinders with warm/blue windows. Needs white facades, fins, vertical strips and needle tops |

## ARC-02: NEXUS spire with halo ring
| | |
|---|---|
| References | `E__city_overview`, `G__gameplay_city` |
| Form | Tallest structure, about 250 m: tapered spire with a **horizontal halo ring** (Ø 120 m) around the mid-section on struts, and a vertical light beam from the top |
| Version 1 gap | Version 1 spire has rings close to the shaft and no halo |

## ARC-03: Research facility
| | |
|---|---|
| References | `T__tower_facility` (Research facility), `E__research_district` |
| Form | 3–4 stacked cylindrical and rectangular blocks with wraparound balcony rings, white panels and azure strips; 60 m tall backdrop |

## ARC-05: Modular building blocks
| | |
|---|---|
| References | `E__modular_buildings` |
| Form | Stacked white blocks with graphite frames, mid-rise (20–40 m), used near the district edges to frame the walkways |

## ST-01: Lamp post
| | |
|---|---|
| References | `S4__lamp_bench`, `E__street_props_details` |
| Form | Slim steel pole 450 tall, curved neck, elongated head with an azure underside light; a small base plate |
| Version 1 | Close; refine the neck curve |

## ST-02: Bench
| | |
|---|---|
| References | `S4__lamp_bench`, `E__street_props_details` |
| Form | 180 × 50 × 45 seat; graphite frame with **warm wood slats** (the only warm material; adds life); backrest |

## ST-03: Planter with tree
| | |
|---|---|
| References | `E__vegetation`, `S4__trees_nature`, `G__gameplay_city` |
| Form | Graphite octagonal planter 160 Ø × 60. Stylized tree: trunk plus clustered sphere canopy. **Pink blossom** (accent) or green |
| Note | The procedural canopy is a cluster of low-poly spheres with a two-tone foliage material. Limit to about 6 in the district |

## ST-04: Kiosk / vending / info pillar
| | |
|---|---|
| References | `E__street_props_details` |
| Form | Vending kiosk 120 × 70 × 200 with a lit screen and slot; info pillar 50 × 50 × 260 with a vertical holo screen |

## ST-05: Holo billboard (portrait)
| | |
|---|---|
| References | `G__gameplay_city`, `E__street_props_details` |
| Form | Portrait holo panel 160 × 300 on a slim post, `MAT-HOLO` cyan or magenta. Magenta stays a rare accent |

## ST-06: Cargo cases and containers
| | |
|---|---|
| References | `E__street_props_details` |
| Form | Reuses PR-03 and PR-04 with scale variants |

## Status (2026-11-26): Phase C built

| Spec | As built | Asset |
|---|---|---|
| ARC-01 towers | 4 variants on a white facade material with floor lines and dark glass window slots (10–14 % lit). A: square setback tower, corner fins, full-height azure strips, two satellite shafts, needle tops. B: round shaft, 8 fins, saucer deck with azure underside ring, crown, needle. D: wide grey mid-rise, banded strips, roof masts. E: glowing azure core between 4 stepped diagonal wings, needle | `SM_Tower_A/B/D/E`, `MI_Sky_Facade`, `MI_Sky_FacadeGrey` |
| ARC-02 NEXUS spire | 280 m, 3 tapered sections with leaning buttress fins and azure edge strips, **120 m halo ring on 6 struts at 120 m**, crown ring, needle, plus a 600 m additive light beam that fades with height. Halo version 2 (2026-11-27): white panel body with the skyline's faint uplight, a deep-azure underside band and inner edge, 72 light modules, azure strips under the struts | `SM_Nexus_Spire`, `SM_Nexus_Beam`, `M_Nexus_Beam` |
| ARC-03 research facility | Plinth, main drum with 3 wraparound balcony decks (azure edge lights), upper drum, crown and mast, framed side tower and side block. 68 m tall from the city floor | `SM_Facility` (×2 in the district, one far) |
| ARC-05 modular blocks | A: three stacked framed blocks with band strips. B: grey L-shape with vertical strips. 4 placed around the district edges | `SM_Block_A`, `SM_Block_B` |
| ST-01 lamp post | Version 2: slim pole with an azure strip, curved 5-segment neck, long graphite head with a white cap and azure underside light. Same light anchor as version 1, so level lights still line up | `SM_LampPost` |
| ST-02 bench | 180 × 50, graphite frames, 4 warm wood seat slats, 3 back slats leaning 12°, armrests | `SM_Bench`, `MI_Char_Wood` |
| ST-03 planter with tree | Octagonal graphite planter, white rim, azure base strip, tapered trunk, 3 branches, 11-sphere canopy in two foliage tones. Pink and green variants, 6 in the district. Each has a hidden 170 × 170 × 420 blocker | `SM_Planter_Tree_Green/Pink` |
| ST-04 kiosk and info pillar | Vending kiosk 120 × 70 × 200 with a holo screen, dark product window, slot and keypad. Info pillar 50 × 50 × 260 with a vertical holo screen | `SM_Kiosk_Vending`, `SM_InfoPillar` |
| ST-05 portrait holo board | 160 × 300 panel in a graphite frame on a steel post. Slot 0 is the panel, so a magenta instance can be swapped in | `SM_HoloBoard`, `MI_Holo_Portrait(_Magenta)` |
| ST-06 cargo | Reuses PR-03/PR-04 (unchanged) | — |

Facade material: `FacadeGlow` adds a faint city uplight to the panels. It is strongest near the city floor and fades with height. Without it, faces turned away from the moon read as dark navy instead of white. This is a deliberate night-scene choice for distant, unlit skyline meshes.

**Facade version 3 (2026-11-27, ADR-022):** the window slots became bays.
- Each bay has a white spandrel and a blue glass ribbon (0.34–0.82 of the floor height), split by mullions at the bay edge and mid-bay.
- Per building, seeded by its position: about 18 % of the bay columns are solid piers and 8 % of the floors are louvered plant floors.
- The window head is shaded, lit rooms vary in level, and unlit glass shows a faint sky reflection.
- Thin lines are filtered by their screen size, so they fade to their average at a distance instead of shimmering.

**Material-ID fix (2026-11-27, ADR-022):** every torus in these meshes was built in slot 0 until this date, and bevel chamfers too. These azure rings first render as specified from 2026-11-27: Tower B's underside and crown rings, the facility's balcony lights, and the spire's base ring, halo edge and crown ring.

The hologram master gained a `Center` parameter, so a screen can sit anywhere inside a prop mesh. The default is 0, which leaves the existing instances unchanged.

Not done: ARC-04 landing platform (it belongs with the D4 vehicles), and balcony railings on the facility (below the resolution of the backdrop).
