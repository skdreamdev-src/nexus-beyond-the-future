# EN-03: Guardian heavy mech

| | |
|---|---|
| Tier | **Stretch.** Build only after core acceptance |
| Priority | 9 |

## 1. Purpose
An optional mini-boss in the gateway plaza ("Guardian Mech", G storyboard): a slow, heavy, telegraphed ground-slam and swipe attacker with a health bar.

## 2. References (`docs/art/reference/heavy_mech/`)
`T__front`, `P__front`, `U__front`, `S3__big_mech`, `S4__boss_two_views`, `G__guardian_mech_fight`.

The boards are consistent:
- hulking gorilla stance
- enormous forearms with clawed hands
- a small head sunk between the shoulders
- a big circular red chest core
- white/grey plates over graphite, with red lights at the joints

**Missing:** side, back, top, hand detail, scale reference. The S4 boss is the only one with two angles.

## 3. Dimensions
- **Height:** 430 cm; shoulder span 330 cm. Forearms 70 cm Ø.
- **Collision:** capsule r 120, half-height 215, plus physics bodies on the arms if a skeletal rig is used.

## 4. Production notes
- **Needs a custom skeleton.** Mannequin proportions do not fit the gorilla stance. Route: Blender rig + 6–8 animations (idle, walk, slam, swipe, hit, death), or a licensed rigged mech. **Requires approval** (software install or purchase).
- **Fallback without approval:** a stationary "turret mech" built from rigid parts with code-driven arm swings. Lower quality; not recommended for the portfolio.
- **Budget:** 40k triangles, 4 materials.
