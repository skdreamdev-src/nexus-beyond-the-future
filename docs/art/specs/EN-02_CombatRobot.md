# EN-02: AEGIS combat robot

| | |
|---|---|
| Tier | Core+ |
| Priority | **3** |

## 1. Purpose
Melee security unit. It guards areas, telegraphs every swing (amber eye flare), and is destroyed in four hits. It must read as clearly mechanical and hostile, and must never be mistaken for the hero.

## 2. References (`docs/art/reference/combat_robot/`)

| View | Crops |
|---|---|
| Front / 3/4 / back lineup | `T__three_views`, `S4__three_views` |
| Front | `P__front`, `U__front`, `S3__front` |
| In action | `G__combat_scene` |

The boards are **consistent**: white/grey armor over a dark frame, a red eye on a narrow head, a red chest core, broad layered shoulders, a slim waist and segmented limbs.

**Missing:** true side profile, back detail, head close-up, hand/claw detail.

## 3. Dimensions (cm)
- **Height:** 205 (scale the mannequin skeleton by 1.08–1.12; capsule half-height 100).
- **Shoulder width:** 70. Chest depth 32. Head 22 W × 26 H.

## 4. Silhouette and key features
1. A narrow, angular head with a horizontal red eye slit. It sits lower between raised shoulder guards.
2. A broad white chest shell with a circular red core.
3. Massive layered shoulder guards, white over graphite.
4. Exposed dark graphite joints and abdomen (the mechanical read).
5. Segmented white forearm and shin armor; heavy feet.

## 5. Construction breakdown

| Part | Material |
|---|---|
| Body suit (mannequin) | `MAT-EN-FRAME` |
| Head shell (angular, beveled box with a forward chin) | `MAT-EN-SHELL` |
| Eye slit | `MAT-EN-RED` |
| Chest shell (2 layers) + chest core | `MAT-EN-SHELL` + `MAT-EN-RED` |
| Abdomen ribs (3 stacked) | `MAT-EN-FRAME` |
| Shoulder guards (2 layers per side) | `MAT-EN-SHELL` / `MAT-EN-FRAME` |
| Upper-arm cylinders | `MAT-EN-FRAME` |
| Forearm armor (box with bevel) | `MAT-EN-SHELL` |
| Thigh plates, knee joints, shin armor | `MAT-EN-SHELL` / `MAT-EN-FRAME` |
| Foot shells | `MAT-EN-SHELL` |
| Red stripe accents (shoulders) | `MAT-EN-RED` paint (`EnemyRedPaint`) |

## 6. States
- **Patrol:** eye at tier 2 red.
- **Alert:** eye flashes amber.
- **Telegraph (0.45 s):** eye goes amber at tier 3, with a warning tone.
- **Attack:** red.
- **Destroyed:** ragdoll, lights off.

## 7. Technical
- **Rig:** UE5 mannequin skeleton with the template combat montages. Armor is attached per bone (as for the hero).
- **Collision:** capsule r 38–40. Armor pieces have none.
- **Budget:** about 22k triangles, 3 materials.

## 8. Acceptance
- Turnaround shows the head slit, chest core, layered shoulders and exposed joints.
- Silhouette is distinguishable from the hero: square head, no cape, white rather than navy, red rather than azure.

## 9. Gap vs version 1

| Version 1 | Required |
|---|---|
| Cube head | Angular head with chin and slit |
| Chest is a blob | Two-layer chest with a core |
| Shoulders single | Layered shoulders |
| — | Missing: abdomen ribs, foot shells |
| Same scale as the hero | Scale 1.1 |

## Status (2026-11-26): version 2 built

All section 9 gaps are closed.

| Part | As built |
|---|---|
| Head | Angular block, sized for the 1.1 scale, with brow, chin, ear discs and a horizontal red eye slit |
| Chest | Two layers with a ringed red core |
| Waist | 3 exposed abdomen ribs |
| Shoulders | Layered guards: graphite base, 2 white outer plates, red paint stripe |
| Arms | Upper-arm cylinders, white forearm armor, elbow joints |
| Legs | Thigh plates, knee joints, shin armor, heavy foot shells |

Code changes in `ANexusCombatRobot`:
- Mesh scale is 1.1, with a capsule of 40 × 100.
- The eye slit and core get runtime material instances, so they follow the AI state color (amber telegraph, red attack, off when destroyed).
- The eye light now sits in front of the slit. Its specular is set to 0, so it no longer leaves a hotspot on the faceplate.

Not yet verified: clipping in attack poses (no capture yet).
