# PR-02: Info terminal (kiosk)

| | |
|---|---|
| Tier | Core+ |
| Priority | **6** |
| Instances | 4 (briefing + 3 data logs) |

## 1. Purpose
Readable story terminals. It must invite interaction: a lit portrait screen at eye level.

## 2. References (`docs/art/reference/terminal/`)

| Crop | Shows |
|---|---|
| `S3__scifi_terminal` | **Canonical:** tall kiosk, portrait screen in a dark bezel, narrow base |
| `S4__kiosk` | Stand with a tilted screen |
| `U__kiosk` | Compact kiosk |
| `T__terminal` | Desk console (used for the node console instead) |

## 3. Dimensions (cm)
- **Overall:** 190 tall. Body 60 W × 35 D. Foot plate 70 × 50 × 6.
- **Screen:** portrait 52 × 88, tilted back 8°, centered at 140 height.
- **Lower front panel:** keypad slab with 2 small status lights.

## 4. Construction

| Part | Material |
|---|---|
| Body (beveled, tapered toward the base) | `MAT-ENV-FRAME` |
| Side trims | Panel white |
| Bezel | `MAT-ENV-FRAME` |
| Screen | `MAT-ENERGY` (state: unread amber / read azure) |
| Status lights | Energy |

## 5. Technical
- **Pivot:** base center; +X faces the reader.
- **Collision:** a box around the body.
- **Budget:** about 2k triangles.

## 6. Gap vs version 1

| Version 1 | Required |
|---|---|
| Low pedestal; small landscape screen at 128 cm | Tall portrait kiosk |

## Status (2026-11-26): version 2 built

| Part | Asset |
|---|---|
| Kiosk body | `SM_Terminal_Body`, about 192 cm tall, head tilted back 8° |
| Portrait screen, 52 × 88 | `SM_Terminal_Screen` with `MI_Holo_Terminal`: title bar, text rows and scanlines, driven amber or azure by `ANexusInfoTerminal` |

Measured deviation: the screen center is at 135 cm, not 140. Capture: `Terminal_ThreeQuarter.png`.
