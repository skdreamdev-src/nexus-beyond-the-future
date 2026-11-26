# ENV-01 to ENV-06: Research district modular kit

References: `docs/art/reference/modular_kit/` and `docs/art/reference/street_props/`.

**Grid:** 400 cm horizontal modules, 500 cm wall height, 100 cm sub-grid.

**Value rule (the main version 1 correction):**
- **White/grey panels** (`MAT-ENV-PANEL`) set inside **dark graphite rounded-rectangle frames** (`MAT-ENV-FRAME`).
- Azure light strips run in the frame grooves.
- Version 1 used graphite everywhere.

## ENV-01a: Wall module, solid (`SM_Wall_Panel_400`)
| | |
|---|---|
| References | `E__building_modules` (top-left two modules) |
| Size | 400 W × 50 D × 500 H; pivot at the base center |
| Form | Graphite outer frame (chamfered corners, 30 cm border). Two stacked white inset panels (rounded rectangles, inset 4 cm). Horizontal azure strip in the groove at 300. Kick plate at the bottom |
| Collision | Box |
| Lightmap | 128 |

## ENV-01b: Wall module, window (`SM_Wall_Window_400`)
| | |
|---|---|
| References | `E__building_modules` (window variants) |
| Form | As 01a, but the upper panel is replaced by a rounded-rectangle **window** 300 × 160 of dark blue glass (`MAT-GLASS`) with an inner azure edge light |

## ENV-01c: Wall module, door (`SM_Wall_Door_400`)
| | |
|---|---|
| References | `E__building_modules` (door variants), `E__doors_windows` |
| Form | Frame with a recessed closed double door (graphite leaves, azure seam); decorative and not passable |

## ENV-02: Corridor arch module (`SM_Corridor_Arch_400`)
| | |
|---|---|
| References | `E__corridor_interior_modules` |
| Size | 400 long; interior clear 800 W × 520 H |
| Form | Ring frame (octagonal profile with chamfered top corners): graphite ribs, white side panels between ribs, azure strip along the rib inner edge. Replaces separate walls, ceiling tiles and beams in the corridor |
| Collision | Complex-as-simple (walls and ceiling); the floor is separate |

## ENV-03: Doors and windows
See the door entry in [PR-03_Props.md](PR-03_Props.md). Standalone window frame `SM_Window_Frame` (300 × 160) for the alcove.

## ENV-04: Stairs, bridges, platforms
| ID | Spec |
|---|---|
| `SM_Stairs_300` (version 2) | Steel stringers, white treads with azure nosing strips, railings both sides. Collision via the hidden ramp `SM_Stairs_300_Ramp` (**rule:** all stairs use ramp collision) |
| `SM_Railing_400` (version 2) | Posts every 100 with a rounded top rail, glass-like mid panel (`MAT-GLASS`, dark), azure strip under the rail |
| `SM_Bridge_400` | Deck 400 × 400 on two graphite beams, yellow edge stripes (`MAT-WARN`) |

## ENV-05: Floor and street kit
| ID | Spec |
|---|---|
| `MAT-ENV-FLOOR` | Darker panel floor (wet) |
| `SM_Floor_Edge_400` | Edge trim with yellow warning stripes, used along platform edges and the plaza perimeter (E street kits) |
| `SM_Chevron_Barrier` | Low barrier 200 × 40 × 90 with yellow/black chevrons (geometry stripes) |

## ENV-06: Power chamber hub reactor (`SM_Reactor`, version 2)
| | |
|---|---|
| References | `E__power_station_chamber` |
| Form | Stepped circular dais (3 tiers); a thick glass column with an energy core; two horizontal halo rings around the column at 6 m and 9 m; a crown cap. Visual match to PR-01 at monumental scale |
| States | Dim until 2/3, bright at 3/3 (new: hook to the objective subsystem like `ANexusPoweredLight`) |

## Status (2026-11-26)

| Spec | Status |
|---|---|
| ENV-01a `SM_Wall_400` | Built (version 2). Kept 40 deep, not 50, so the existing layout still fits |
| ENV-01b `SM_Wall_Window_400` | Built. Used for every 2nd corridor module and every 3rd bay module |
| ENV-01c door module | Not built |
| ENV-02 corridor | **Reduced:** `SM_Corridor_Rib` frames (graphite, azure inner edge) stand over the v2 walls instead of full arch modules, so the station ALPHA opening stays clear |
| ENV-04 stairs and railing | Built: `SM_Stairs_300` version 2 (white treads, azure nosings, handrails) and `SM_Railing_400` version 2 (dark glass panel, azure strip) |
| ENV-05 edge trim and barrier | Built: `SM_Floor_Edge_400` (plaza perimeter) and `SM_Chevron_Barrier` (beside the gateway stairs) |
| ENV-06 reactor | **Version 2 built (Phase C):** `ANexusHubReactor`. 3-tier dais with azure lips, column collar, 6 ribs with light strips, glass column, energy core with filaments, 2 rotating halo rings at 6 m and 9 m, crown. Hooked to the power network: dim until 3/3, full at 3/3 (ADR-016) |

Known issue: Lightmass reports 1.9–2.9 % lightmap-UV overlap on the wall modules. No artifacts are visible in the baked captures.
