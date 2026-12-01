# Missing reference angles and details

The boards are AI concept collages. They show **no** orthographic views with scale, cross-sections, top views or material callouts, and several assets appear in conflicting versions.

This file lists, for every core asset:
- what is **available**
- what is **missing**
- how each gap is resolved

A resolution never invents a view as if it existed on the boards.

**Legend:**

| Mark | Meaning |
|---|---|
| ✅ | Clear view on at least 2 boards |
| ◐ | Partial: occluded, tiny or a single source |
| ❌ | Missing |

## 1. View coverage matrix

| Asset | Front | Back | Left | Right | 3/4 | Top | Under | Close-ups | Scale ref | Materials |
|---|---|---|---|---|---|---|---|---|---|---|
| CH-01 Hero | ✅ | ✅ (cape on) | ✅ | ✅ | ◐ (cape hides body) | ❌ | ❌ | ✅ head, ◐ upper body; ❌ hands, boots | ❌ | ◐ swatches (P) |
| CH-02 Cape | ◐ | ✅ | ◐ | ◐ | ◐ | ❌ | ❌ | ◐ (T cape panel) | ❌ | ❌ |
| EN-01 Drone | ✅ | ❌ | ◐ | ◐ | ◐ | ❌ | ❌ | ❌ sensor | ❌ | ❌ |
| EN-02 Combat robot | ✅ | ◐ (T 3rd figure) | ◐ | ◐ | ✅ | ❌ | ❌ | ❌ head, hands | ◐ (G scene) | ❌ |
| EN-03 Heavy mech | ✅ | ❌ | ❌ | ❌ | ◐ (S4) | ❌ | ❌ | ❌ | ◐ (G scene) | ❌ |
| PR-01 Power station | ❌ | ❌ | ❌ | ❌ | ✅ | ❌ | n/a | ◐ (G console) | ◐ (G scene) | ❌ |
| PR-02 Terminal | ◐ | ❌ | ◐ (S4) | ❌ | ✅ | ❌ | n/a | ❌ screen content | ❌ | ❌ |
| FX-01 Gateway | ✅ | ❌ | ❌ | ❌ | ✅ | ❌ | n/a | ◐ blocks | ◐ (G: hero at the stairs) | ❌ |
| PR-03–05 Crates, health | ❌ | ❌ | ❌ | ❌ | ✅ | ◐ | n/a | ❌ | ❌ | ❌ |
| ENV-01 Wall modules | ✅ (front/side board) | ❌ | ◐ | ◐ | ✅ | ❌ | n/a | ◐ | ❌ | ❌ |
| ENV-02 Corridor modules | ◐ | ❌ | ❌ | ❌ | ✅ | ❌ | n/a | ❌ | ❌ | ❌ |
| ENV-04 Stairs/bridges | ❌ | ❌ | ❌ | ❌ | ✅ | ❌ | n/a | ❌ | ❌ | ❌ |
| ARC-01 Towers | ✅ | ❌ | ❌ | ❌ | ◐ | ❌ | n/a | ❌ | ❌ | ❌ |
| ARC-02 Spire + halo | ◐ (overview) | ❌ | ❌ | ❌ | ◐ | ❌ | n/a | ❌ | ❌ | ❌ |

## 2. Conflicts between boards

| # | Asset | Conflict | Resolution |
|---|---|---|---|
| C1 | Hero helmet | Pointed "ear" crest (T, S3, P-1) vs smooth dome (S4, P-2/3) | Low swept **dual-blade crest** (original design; keeps the silhouette). **Locked 2026-12-01** (ADR-031) |
| C2 | Hero visor | Narrow V (T, S3) vs wide band (S4) | **V visor** (2 slits). **Locked 2026-12-01** (ADR-031) |
| C3 | Hero weapon | Sword in action shots; none in turnarounds | Gauntlets (animation-backed); sword is stretch |
| C4 | Drone | 4 designs (ring-rotor, legged, winged, sphere) | **Ring-rotor with red eye** (T, P, U agree) |
| C5 | Power station | Glass tube (S3, G) vs pedestal with dome (U) vs tower (T) | **Glass tube + separate console** (S3 + G gameplay shot) |
| C6 | Terminal | Desk console (T) vs tall kiosk (S3, S4, U) | Kiosk for story terminals; console for node control |
| C7 | Energy color | Concept art leans azure; package text says "cyan" | **Azure `#3F8BE4`**, measured from the images |
| C8 | Architecture value | Light white panels (E, P, U) vs dark scenes (G night shots) | White panels in dark frames; night lighting comes from the sky and emissives |
| C9 | Neon magenta | Magenta billboards (G) vs package rule "avoid noisy neon" | Magenta is a rare accent only (≤ 2 signs, pink trees) |
| C10 | Labels | Some board labels are wrong or garbled (e.g. "Drone" under a spider robot on P) | Classify by visual form, not by label |

## 3. Details we must design ourselves (marked as decisions in the specs)

| Asset | Missing detail | Decision |
|---|---|---|
| Hero | Hands, boots, back without cape, armor under the cape | Plates continue the front language; spine plate and power pack (CH-01 §6) |
| Drone | Back, underside | Mirror of the front housings; laser emitter pod underneath |
| Combat robot | Head close-up, back | Angular head with a slit; back = graphite spine and power cylinder |
| Power station | Back, cap interior | Rotationally symmetric; the console defines the front |
| Gateway | Back side | Same block ring as the front (rotationally symmetric); the plaza back is closed by railings and spires |
| All props | Exact dimensions | Derived from the hero (185 cm), as in the style guide §4 |

## 4. Targeted references to create (recommended before final art)

These are **not** on the boards. They would be produced as in-engine turnaround renders (`Nexus.ps1 showcase`), reviewed, and then locked:

1. Hero version 2 turnaround: front, back, left, right, 3/4, head, hands and boots, plus a back view **without** the cape. Needs approval of the C1/C2 decisions.
2. Drone version 2: front, side, back, top.
3. Combat robot version 2: front, side, back, head.
4. Power station version 2 and gateway version 2: 3/4 and top.
5. Kit sheet: every module side by side on a 1 m grid (scale validation).

The showcase stage (`L_Showcase`) and director already support this; version 1 turnarounds are in `Saved/Screenshots/WindowsEditor/Showcase_*.png`.
