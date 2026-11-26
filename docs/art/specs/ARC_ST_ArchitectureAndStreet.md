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
