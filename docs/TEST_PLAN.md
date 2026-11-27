# Test Plan and Results

Tests are marked only after they have actually been run.

**Environment for every result below:**

| | |
|---|---|
| Engine | UE 5.8.3, NexusEditor Development (and Shipping where noted) |
| PC | i7-8700, 64 GB RAM, Intel UHD 630 (SM5) |
| OS | Windows 11 25H2 |
| Session | Remote Desktop |

**Status values:**

| Status | Meaning |
|---|---|
| **Pass (auto)** | Verified by an automated test or tool run, with log evidence |
| **Pass (visual)** | Verified from in-engine screenshots inspected by the developer |
| **Pending** | Not yet run |
| **Needs human** | Requires a person at the PC (input feel, readability, difficulty) |

## Automated suites

| Suite | Command | Last result |
|---|---|---|
| Compile | `Nexus.ps1 compile` | **Pass:** 0 errors (2026-11-27, after the polish pass) |
| Asset load | `Nexus.ps1 verify` | **Pass:** template project 197/197 (2026-11-25); NEXUS content: see the latest run |
| Unit/integration | `Nexus.ps1 tests` | **7/7 pass** (2026-11-27, after the polish pass, ADR-022). Earlier: 7/7 after the UI flow fixes |
| End-to-end autopilot | `Nexus.ps1 autopilot` (headless) | **PASS** in 88.1 s (2026-11-27, after the polish pass). Earlier: PASS in 87.9 s (2026-11-26, after the UI flow fixes). Earlier: PASS in 92.7 s (after the performance pass); PASS in 88.0 s (after Phase C): 3/3 stations, the mezzanine stairs and the gateway stairs climbed, end screen shown. The hub reactor logged 0.30 → 0.50 → 1.00 as the stations came on. Earlier: PASS in 91.9 s (after Phase B) |
| GPU perf probe | `Nexus.ps1 perfprobe` | Fixed district views, GPU time per asset group (see ADR-018). 2026-11-27, 9 views, same day: 36.71 ms before the polish pass, 36.25 ms after on the final build (ADR-022). Earlier: 7-view average 36.14 ms after the performance pass (43.4 ms before) |
| Packaged build | `Nexus.ps1 package` | **Pass:** Win64 Shipping, 718 packages cooked, 0 errors, 0 warnings, 640 MB (2026-11-27, after the polish pass); both executables carry the project icon. Earlier: 714 packages, 638 MB; 707 packages, 636 MB |
| Packaged end to end | `Nexus.ps1 package-test` | **PASS** twice (2026-11-26): Shipping boots into the menu, the autopilot presses Start Mission and plays to the end screen. Runs took 113 s and 125 s. The verdict comes from the exit code plus `BootTrace.txt` and `AutopilotResult.txt` (ADR-020) Rerun after the UI flow fixes: PASS at 22.89 FPS. After the polish pass (2026-11-27): PASS at 22.69 FPS; the menu showed its warm-up backdrop for the 12.7 s warm-up |
| UI flow: menus | `Nexus.ps1 uitest menus`; `package-test menus [fullscreen]` | **PASS 62/62** in the editor and in Shipping, in a 1280×720 window and in fullscreen at 1536×864 (2026-11-26); again in the editor and in Shipping at 1280×720 after the polish pass (2026-11-27). Every main-menu and pause-menu button is pressed by mouse, keyboard or gamepad and its effect checked (the settings panel is left with Escape or gamepad B, which run the same handler as its BACK button), with a layout audit on each screen (ADR-021). [captures/2026-11-26_uiflow](art/captures/2026-11-26_uiflow/README.md) |
| UI flow: replay | `Nexus.ps1 uitest replay`; `package-test replay` | **PASS 18/18** in the editor and in Shipping (2026-11-26, and again on 2026-11-27 after the polish pass): two full missions, the end screen's Play Again and Main Menu, and Quit to Desktop from the pause menu |
| Rendered autopilot | `Nexus.ps1 autopilot-visual` | **PASS** in 91.0 s at 21.09 FPS (2026-11-27, polish pass before its last two material tweaks; GPU 43.07 ms). The final build also passed (91.0 s and 91.4 s), but its FPS runs overlapped heavy CPU load from other applications and are not comparable. Earlier: PASS in 91.0 s at 21.68 FPS (2026-11-26, after the UI flow fixes; GPU 41.76 ms). Earlier: PASS in 90.9 s at 21.34 FPS (after the warm-up gate); PASS in 94.0 s (after the performance pass, baked lighting, 0 errors). Earlier on the same day: PASS in 89.6 s, 94.3 s, 89.4 s and 91.4 s, and 1 run stopped with a GPU hang (see IMPLEMENTATION_STATUS) |

Automation tests (`Source/Nexus/Tests/NexusGameplayTests.cpp`):
- `Nexus.Objectives.NodeActivationCountsOnce`: Pass
- `Nexus.Objectives.StagesOnlyMoveForward`: Pass
- `Nexus.Objectives.AnyOrderActivation`: Pass
- `Nexus.Gateway.LockedUntilAllNodesActive`: Pass
- `Nexus.AI.StateTransitions` (25 assertions): Pass
- `Nexus.World.HubReactorFollowsPower`: Pass. Checks:
  - the station-to-level mapping: dormant at 0/3, rising at 1/3 and 2/3, at most half power at 2/3, full at 3/3 (and at 1/1)
  - the delegate wiring: a reactor in a test world with 3 stations steps up on each activation and reaches 1.0 only at 3/3
- `Nexus.Pickups.HealthPackHealsOnce`: Pass. Checks:
  - a full-health player does not consume the pack
  - an injured player is healed by 4
  - healing caps at max health
  - a consumed pack never heals again

## Acceptance tests (from the package)

| ID | Test | Expected | Status | Evidence |
|---|---|---|---|---|
| T01 | Open project | No blocking load/module errors | Pass (auto) | Headless editor loads; asset verify |
| T02 | Main menu | Appears; buttons respond | Pass (auto) | `uitest menus` / `package-test menus`: every button pressed by mouse click, plus gamepad D-pad/A/B and keyboard arrows/Enter/Escape; each result checked. Settings: both sliders, invert, 4 quality levels, display mode both ways, saved and restored. Quit closes the game (exit 0) (ADR-021) |
| T03 | Start game | Player spawns at the arrival platform | Pass (auto) | Packaged Shipping: the first gameplay frame is the arrival platform, objective 0/3 |
| T04 | Movement, camera, jump | Responsive; stable collision | Needs human | Code paths exercised by the autopilot |
| T05 | Interaction detection | Prompt appears and disappears correctly | Pending | |
| T06 | Activate node | Count increments once | Pass (auto) | NodeActivationCountsOnce |
| T07 | Reactivate same node | No duplicate progress | Pass (auto) | NodeActivationCountsOnce |
| T08 | Activate all nodes | Count reaches 3/3 | Pass (auto) | Unit test |
| T09 | Gate before 3/3 | Remains locked | Pass (auto) | LockedUntilAllNodesActive |
| T10 | Gate after 3/3 | Unlocks; feedback plays | Pass (auto) | Unit test (state) |
| T11 | Drone patrol | Patrol route works | Pending | |
| T12 | Drone detection | Alert and pursuit work fairly | Pass (auto) | State logic; live behavior pending |
| T13 | Lose drone | Search/return recovery works | Pass (auto) | State logic |
| T14 | Reach gateway | Ending triggers once | Pass (auto) | Autopilot log: one "ending sequence started", then the end screen |
| T15 | Restart | Fresh run state | Pass (auto) | After one station: Restart Mission from the pause menu. After a full mission: Play Again on the end screen. Both times: stations 0/3, nodes inactive, gateway locked, briefing unread, stats and timer reset, hero at the start, HUD POWER 0/3, game input (ADR-021) |
| T16 | Return to menu | Menu reloads correctly | Pass (auto) | Main Menu from the pause menu (mouse) and from the end screen (gamepad): the menu map loads, warm-up done, START MISSION focused, cursor shown, not paused; Start Mission works again afterwards (ADR-021) |
| T17 | Resolution | UI readable at the target resolution | Pass (auto) | Layout audit on 8 screens at 1280×720 (7 of them also in fullscreen at 1536×864): nothing outside, clipped, overlapping or crowded; smallest text 12.4 px at 720p, 14.9 px at 1536×864. A 1920×1080 window does not fit this 125 % desktop; there the UI scale is 1.0 and the smallest text 18.7 px. Final judgement by eye: screenshots in [captures/2026-11-26_uiflow](art/captures/2026-11-26_uiflow/README.md) |
| T18 | Packaged build | Launches and completes on the target PC | Pass (auto) | `Nexus.ps1 package-test`: Win64 Shipping, boot to menu to end screen, PASS twice (2026-11-26) and again after the polish pass (2026-11-27). [captures/2026-11-26_shipping](art/captures/2026-11-26_shipping/README.md), [captures/2026-11-27_polish](art/captures/2026-11-27_polish/README.md) |

## Visual QA

| Area | Status | Evidence |
|---|---|---|
| Hero, robot, drone, node, terminal turnarounds, version 1 | Pass (visual) | Inspected from `Saved/Screenshots` (not committed) |
| Kit, props, station, terminal and gateway, version 2 | Pass (visual) | [captures/2026-11-26_phaseA](art/captures/2026-11-26_phaseA/README.md) |
| District zones, baked | Pass (visual) | Same folder (`Shot_*`, `InGame_*`) |
| Hero, robot and drone, version 2 turnarounds | Pass (visual); design lock pending | [captures/2026-11-26_phaseB](art/captures/2026-11-26_phaseB/README.md) |
| Skyline v2, spire halo, backdrop, street props, hub reactor v2 | Pass (visual) | [captures/2026-11-26_phaseC](art/captures/2026-11-26_phaseC/README.md) |
| Menus, HUD, terminal, pause and end screen at 1280×720 and 1536×864 (T17) | Pass (audit and visual); 9 UI bugs fixed (ADR-021) | [captures/2026-11-26_uiflow](art/captures/2026-11-26_uiflow/README.md), `BeforeAfter_UIFixes.png` |
| Polish pass: planet, facades, portal, halo, material-ID fixes, menu warm-up backdrop (ADR-022) | Pass (visual): three capture-review rounds (round 1 checked by hand, rounds 2 and 3 with a sceptic per finding); round 3, on the final build, found only cosmetic items | [captures/2026-11-27_polish](art/captures/2026-11-27_polish/README.md) |
| Combat poses, hero and robot: combo strikes 1–3, charged wind-up and strike (G4) | Pass: robot 0 overlap candidates in 5 poses; hero 0 in 4 poses, 6 joint-area candidates in the charged strike, which read as layering on screen | [captures/2026-11-26_poses](art/captures/2026-11-26_poses/README.md) |

## Performance (measured on the dev PC)

| Date | Build state | Settings | Result |
|---|---|---|---|
| 2026-11-26 | Before Phase A, unbaked lighting | 1280×720, Epic, over RDP | 16.86 FPS average; GPU 54.6 ms |
| 2026-11-26 | After Phase A, baked lighting | 1280×720, Epic, over RDP | **19.55 FPS** average; GPU 46.5 ms; game thread ~8 ms |
| 2026-11-26 | After Phase B (characters version 2) | 1280×720, Epic, over RDP | **19.53 FPS** average; GPU 46.2 ms |
| 2026-11-26 | After Phase C (skyline v2, backdrop, street props, reactor v2) | 1280×720, Epic, over RDP | **18.01 FPS** average; GPU 50.6 ms; game thread 7.8 ms; 96 % GPU-bound. The added GPU cost was about 4.4 ms |
| 2026-11-26 | Packaged Win64 Shipping (ADR-020) | 1280×720, Epic, over RDP | **22.49 and 22.78 FPS** over the mission. This is the autopilot's own frame count: Shipping has no FPS chart, so it is not measured the same way as the editor rows |
| 2026-11-26 | After the performance pass (ADR-018) | 1280×720, Epic, over RDP | **21.31 FPS** average; GPU 42.5 ms; game thread 6.6 ms; 97 % GPU-bound. A second run measured 21.22 FPS. Changes: translucency lighting volume off, SSR cut-off on distant facades, smaller reactor core light |
| 2026-11-26 | After the UI flow fixes (ADR-021) | 1280×720, Epic, over RDP | Editor: **21.68 FPS** (FPS chart), GPU 41.76 ms, game thread 6.57 ms, 96.7 % GPU-bound. Shipping: **22.89 FPS** (autopilot's own count). The UI changes cost nothing measurable |
| 2026-11-27 | After the polish pass (ADR-022) | 1280×720, Epic, over RDP | Editor: **21.09 FPS** (FPS chart), GPU 43.07 ms, game thread 7.25 ms, on the build before the last two material tweaks. The replay flow's two missions ran at 22.35 and 22.67 FPS (22.91 and 23.08 on 2026-11-26). Shipping, final build: **22.69 FPS** (autopilot's own count). The same-day perf probe shows no measurable GPU cost: 36.71 ms before, 36.25 ms after on 9 views, on the final build. The final build's editor FPS runs overlapped heavy CPU load from other applications (game thread 10–16 ms) and are not listed as results. No same-day rendered baseline was run. The 2026-11-27 baseline probe (commit 55a690c) averaged 37.26 ms on the 7 earlier views; the last 2026-11-26 probe measured 36.14 ms, but at the performance-pass commit, three commits earlier. Day-to-day variance is likely but not verified. The first iteration, with an alpha-composite portal, measured 20.60 FPS twice |
