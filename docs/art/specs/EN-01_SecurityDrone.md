# EN-01: AEGIS security drone

| | |
|---|---|
| Tier | Core+ |
| Priority | **2** |

## 1. Purpose
Patrolling ranged enemy. It hovers about 1.7 m above the floor, scans with a red sensor light and fires a telegraphed laser. It must be readable at 10–20 m as "flying security sensor".

## 2. References (`docs/art/reference/security_drone/`)

| View | Crops | Notes |
|---|---|---|
| Front / 3/4 (ring-rotor) | `T__drone_front_side` (top), `P__drone_pair`, `U__drone_pair` | **Canonical design**, 3 agreeing boards |
| Smaller variant | `T__drone_front_side` (bottom) | Compact winged/rotor version |
| Quad ring drone (blue, friendly) | `S4__flying_drone_quad` | Not used (blue = player faction) |
| Sphere drones (white, blue eye) | `S4__robots_drones_spheres` | Not used |
| Legged / winged drones | `S3__security_drone_legged`, `S3__flying_drone_winged`, `S4__winged_drones` | Rejected variants |

**Missing views:** back, top-down, underside, close-up of the sensor. See [MISSING_REFERENCES.md](../MISSING_REFERENCES.md).

## 3. Dimensions (cm)
- **Core body:** sphere-capsule 60 W × 55 L × 45 H.
- **Rotor rings:** Ø 80, ring section 8, mounted at ±110 from center on arms. Total span 220.
- **Sensor:** front, Ø 22 housing with a Ø 14 red lens.
- **Hover height:** body center 165–175 above the floor.

## 4. Silhouette and key features
1. Horizontal "dumbbell": two big ring rotors either side of a compact armored sphere.
2. A single large red sensor eye in front, set in a dark ring housing (the focal point).
3. White armor caps on top of the body and on the arm roots (T board). Graphite core body.
4. Small red running lights on the rotor rings (T, P).
5. Underslung sensor/emitter pod (the laser source).

## 5. Construction breakdown

| Part | Material | Notes |
|---|---|---|
| Core sphere | `MAT-EN-FRAME` | Ellipsoid with a horizontal equator seam |
| Top shell cap | `MAT-EN-SHELL` | Dome segment over the top third |
| Side arms ×2 | `MAT-EN-FRAME` + `MAT-EN-SHELL` caps | Tapered boxes reaching the rings |
| Rotor ring ×2 | `MAT-EN-SHELL` outer, `MAT-EN-FRAME` inner | Torus plus 3 thin spokes and a hub; spins in code |
| Running lights ×4 | `MAT-EN-RED` | Small boxes on the ring rims |
| Sensor housing | `MAT-EN-FRAME` | Short cylinder ring |
| Sensor lens | `MAT-EN-RED` (state-driven) | Hemisphere |
| Emitter pod | `MAT-EN-FRAME` + red tip | Under the eye; laser origin |

## 6. States (code-driven, `ANexusSecurityDrone`)

| State | Lens | Scan light | Rotors |
|---|---|---|---|
| Patrol | Red tier 2 | Red, low | Normal |
| Alert | Amber flash | Amber | Fast |
| Pursue / attack | Bright red | Bright red | Fast |
| Laser charge | Lens ramps to tier 3, aim line thin → thick | — | — |
| Destroyed | Lights off | Off | Body falls |

## 7. Technical
- **Pivot:** body center. X forward.
- **Collision:** invisible character capsule r 42. Visual parts have none.
- **Budget:** about 4k triangles, 3 materials, no textures.
- **Rig:** none. Rigid parts animated in code: bob, lean, rotor spin.

## 8. Acceptance
- Turnaround shows the dumbbell silhouette, the red eye and the white top caps.
- Distinct from every humanoid at 20 m.
- The laser telegraph is visible in gameplay screenshots.

## 9. Gap vs version 1

| Version 1 | Required |
|---|---|
| Rotors Ø 60, close to the body (span 136) | Rotors Ø 80 on longer arms (span 220) |
| Bulbous navy body | White top cap, proper sensor housing |
| Eye too large and blown out | Smaller lens in a housing; tier 2 at rest |
| — | Missing running lights |

## Status (2026-11-26): version 2 built

All section 9 gaps are closed.

| Part | As built |
|---|---|
| Body | Ellipsoid 55 × 60 × 45 with an equator seam and a white top shell (upper third) |
| Arms and rotors | Arms out to Ø80 ring rotors at ±110 (span 220). Each rotor has a white outer ring, a graphite inner ring, 3 spokes, a hub and 2 red running lights |
| Sensor | Housing with a Ø14 lens |
| Underside and rear | Emitter pod with a red tip, rear vents, antenna |

The lane patrol's lateral offsets were reduced (±420 → ±280) so the wider rotors clear the lamp posts.

Turnarounds: `Drone_*.png` in [captures/2026-11-26_phaseB](../captures/2026-11-26_phaseB/README.md).
