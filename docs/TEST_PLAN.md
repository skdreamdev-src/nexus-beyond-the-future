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
| Compile | `Nexus.ps1 compile` | **Pass:** 0 errors, 0 warnings (2026-11-27, the final build: the live gameplay checks and both code-review rounds of ADR-023; the Shipping compile in `package` too). Earlier: 0 errors after the polish pass |
| Asset load | `Nexus.ps1 verify` | **Pass:** template project 197/197 (2026-11-25); NEXUS content: see the latest run |
| Unit/integration | `Nexus.ps1 tests` | **7/7 pass** (2026-11-27, after ADR-023; `StateTransitions` now also checks the leash rule for Return). Earlier: 7/7 after the polish pass and after the UI flow fixes |
| End-to-end autopilot | `Nexus.ps1 autopilot` (headless) | **PASS** in 87.9 s (2026-11-27, the final build after both ADR-023 review rounds), with no skipped waypoint in the log; the hub robot aborted one stalled move during a search and recovered, as designed. Earlier: PASS in 87.9 s (after the first ADR-023 AI fixes). Earlier: PASS in 88.1 s (2026-11-27, after the polish pass). Earlier: PASS in 87.9 s (2026-11-26, after the UI flow fixes). Earlier: PASS in 92.7 s (after the performance pass); PASS in 88.0 s (after Phase C): 3/3 stations, the mezzanine stairs and the gateway stairs climbed, end screen shown. The hub reactor logged 0.30 → 0.50 → 1.00 as the stations came on. Earlier: PASS in 91.9 s (after Phase B) |
| GPU perf probe | `Nexus.ps1 perfprobe` | Fixed district views, GPU time per asset group (see ADR-018). 2026-11-27, 9 views, same day: 36.71 ms before the polish pass, 36.25 ms after on the final build (ADR-022). Earlier: 7-view average 36.14 ms after the performance pass (43.4 ms before) |
| Packaged build | `Nexus.ps1 package` | **Pass:** Win64 Shipping, 718 packages cooked, 0 errors, 0 warnings, 641 MiB including the 223 MiB debug-symbol file (2026-11-27, the final build). The zip for players, `Packaged/NEXUS_Win64_Shipping_2026-11-27.zip`, leaves the symbols out: 279 MiB; extracted to a new folder and launched twice, it played to the end screen both times (see T18). Earlier: 641 MB after the first ADR-023 fixes. Earlier: 718 packages, 640 MB after the polish pass; both executables carry the project icon. Earlier: 714 packages, 638 MB; 707 packages, 636 MB |
| Packaged end to end | `Nexus.ps1 package-test` | **PASS** twice (2026-11-26): Shipping boots into the menu, the autopilot presses Start Mission and plays to the end screen. Runs took 113 s and 125 s. The verdict comes from the exit code plus `BootTrace.txt` and `AutopilotResult.txt` (ADR-020) Rerun after the UI flow fixes: PASS at 22.89 FPS. After the polish pass (2026-11-27): PASS at 22.69 FPS; the menu showed its warm-up backdrop for the 12.7 s warm-up. After ADR-023 (2026-11-27): PASS at 22.32 FPS; menu warm-up 9.8 s with the backdrop. Final build after both review rounds: PASS at 22.47 FPS (1,944 frames in 86.5 s); menu warm-up 8.3 s with the backdrop |
| UI flow: menus | `Nexus.ps1 uitest menus`; `package-test menus [fullscreen]` | **PASS 62/62** in the editor and in Shipping, in a 1280×720 window and in fullscreen at 1536×864 (2026-11-26); again in the editor and in Shipping at 1280×720 after the polish pass (2026-11-27), and in Shipping after each ADR-023 review round. Every main-menu and pause-menu button is pressed by mouse, keyboard or gamepad and its effect checked (the settings panel is left with Escape or gamepad B, which run the same handler as its BACK button), with a layout audit on each screen (ADR-021). [captures/2026-11-26_uiflow](art/captures/2026-11-26_uiflow/README.md) |
| UI flow: replay | `Nexus.ps1 uitest replay`; `package-test replay` | **PASS 18/18** in the editor and in Shipping (2026-11-26, and again on 2026-11-27 after the polish pass; in Shipping after each ADR-023 review round): two full missions, the end screen's Play Again and Main Menu, and Quit to Desktop from the pause menu |
| Gameplay QA (live) | `Nexus.ps1 gameplaytest [visual]`; `package-test gameplay` | **PASS 31/31** in 3 headless runs, a rendered run and the Win64 Shipping build (2026-11-27, the final build after both ADR-023 review rounds): the interaction prompt (T05), the E key (T06/T07), patrols and stall recovery (T11), detection and the laser's fairness (T12), search and return (T13). Keys went through the game viewport client headless and through Slate in the rendered and Shipping runs. A first Shipping run on the final build failed 29/31 while someone used the game window (the input watcher logged 130 desktop inputs; the robot under test was destroyed and the player moved during the laser charge); the re-run without desktop input passed. [captures/2026-11-27_gameplay](art/captures/2026-11-27_gameplay/README.md) |
| Rendered autopilot | `Nexus.ps1 autopilot-visual` | **PASS** in 91.0 s at 21.09 FPS (2026-11-27, polish pass before its last two material tweaks; GPU 43.07 ms). The final build also passed (91.0 s and 91.4 s), but its FPS runs overlapped heavy CPU load from other applications and are not comparable. Earlier: PASS in 91.0 s at 21.68 FPS (2026-11-26, after the UI flow fixes; GPU 41.76 ms). Earlier: PASS in 90.9 s at 21.34 FPS (after the warm-up gate); PASS in 94.0 s (after the performance pass, baked lighting, 0 errors). Earlier on the same day: PASS in 89.6 s, 94.3 s, 89.4 s and 91.4 s, and 1 run stopped with a GPU hang (see IMPLEMENTATION_STATUS) |

Automation tests (`Source/Nexus/Tests/NexusGameplayTests.cpp`):
- `Nexus.Objectives.NodeActivationCountsOnce`: Pass
- `Nexus.Objectives.StagesOnlyMoveForward`: Pass
- `Nexus.Objectives.AnyOrderActivation`: Pass
- `Nexus.Gateway.LockedUntilAllNodesActive`: Pass
- `Nexus.AI.StateTransitions` (28 assertions): Pass. Since ADR-023 it includes the leash rule: a unit returning from its leash ignores a sighting until it is back within 80 % of the leash
- `Nexus.World.HubReactorFollowsPower`: Pass. Checks:
  - the station-to-level mapping: dormant at 0/3, rising at 1/3 and 2/3, at most half power at 2/3, full at 3/3 (and at 1/1)
  - the delegate wiring: a reactor in a test world with 3 stations steps up on each activation and reaches 1.0 only at 3/3
- `Nexus.Pickups.HealthPackHealsOnce`: Pass. Checks:
  - a full-health player does not consume the pack
  - an injured player is healed by 4
  - healing caps at max health
  - a consumed pack never heals again

### Campaign build (2026-11-28, ADR-024 to ADR-026)

The five-sector campaign, the generated planet and sky, and the character pass, after the code review's fixes. Every run below is on this build.

| Suite | Command | Result |
|---|---|---|
| Compile | `Nexus.ps1 compile`; Shipping in `package` | **Pass:** 0 errors, 0 warnings |
| Unit/integration | `Nexus.ps1 tests` | **7/7 pass** |
| Content and maps | `content`; `levels`; `bake` (Production) | **Pass:** no Python errors, no material compile errors in the rendered runs (the first suit material did not compile: rest-pose data is vertex-shader only in UE 5.8; fixed with vertex interpolators). Lightmass 2:33–5:41 min per map, 0 bake errors. One bake failed to save its map while a game process had the same map open; re-baked alone, clean |
| Campaign autopilot, headless | `Nexus.ps1 autopilot campaign` | **PASS 5/5** sectors through NEXT SECTOR, 16/16 stations, 840 s of game time (District 85 s, Foundry Yards 161 s, Skybridge Transit 154 s, Cryo Archive 244 s, Nexus Core 197 s). No patrol waypoint reported unreachable (the review had found a robot inside a container and a waypoint inside one; both moved) |
| Campaign, packaged Shipping | `Nexus.ps1 package-test campaign` (1280×720, rendered) | **PASS 5/5** from the main menu: NEW GAME, then NEXT SECTOR four times, 16/16 stations, 909 s real time. FPS per sector: District 20.54, Foundry Yards 26.35, Skybridge Transit 25.25, Cryo Archive 24.60, Nexus Core 25.88. Menu warm-up 8.0 s; every sector's warm-up 0.5–0.6 s afterwards |
| Packaged autopilot (district only) | `Nexus.ps1 package-test` | **PASS** at 21.70 FPS (1,877 frames in 86.5 s), against 22.47 FPS before this work |
| UI flow: menus | `uitest menus`; `package-test menus` | **PASS 67/67** in the editor and in Shipping (twice in a row in Shipping). Now includes the sector select page (only sector 1 open, the others shown locked) and the new focus order. A first Shipping run straight after the long campaign run failed at step 16 of 67; its detail was overwritten before it was read, and it did not happen again |
| UI flow: replay | `uitest replay`; `package-test replay` | **PASS 21/21** in the editor and in Shipping: sector 1 secured, REPLAY SECTOR, secured again with its own stats, MAIN MENU, then CONTINUE opens sector 2. Earlier failed runs, both with desktop input: in the editor a real mouse click hit NEXT SECTOR and the Remote Desktop session then stalled (67 frames in 120 s); in Shipping one desktop input during a failed 6/21 run. The re-runs had no desktop input |
| Gameplay QA (live, district) | `gameplaytest`; `package-test gameplay` | **PASS 31/31** headless and in Shipping |
| Player zip | `Packaged/NEXUS_Win64_Shipping_2026-11-28.zip` (not in git) | **PASS:** 356.5 MiB, 31 files, zip test OK, the 223 MiB debug-symbol file left out; sha256 7d967fa65c8d1f60452cb6c45b5eedd6f930ed6c248146af4efa31ec17991042. Extracted to a new folder and launched with the campaign autopilot: 5/5 sectors, 16/16 stations, 894 s; FPS District 23.27, Foundry Yards 28.14, Skybridge Transit 26.16, Cryo Archive 25.94, Nexus Core 27.59. On this first launch from a fresh folder the menu warm-up ran to its 30 s limit with the backdrop shown, as with the previous zip; the district then took 8.8 s, every later sector 0.5 s |
| GPU probe (district cameras) | `Nexus.ps1 perfprobe` | Average 38.00 ms over 7 views (before: 36.25 ms). The sky, planet and city floor group costs 1.14 ms (before 0.96 ms). The probe has no group for the characters and props, so the rest of the +1.75 ms is not broken down; the new character and prop materials are the main change in view |

### Character pass 2 build (2026-11-29)

Real-size pauldrons and breastplates, the robot eye-light fix, the armour material's single mask lookup, the main-menu credit and the re-captured menu backdrop (ADR-026 pass 2).

| Suite | Result |
|---|---|
| Compile; tests | 0 errors, 0 warnings; **7/7** |
| Headless autopilot (district) | **PASS**, mission 83.3 s |
| UI flow: menus (editor) | **PASS 67/67** on the re-run. The first run failed at step 65 of 67 (the pause menu's CONTROLS click did not open the list within 8 s); it did not repeat. With the earlier one-off at step 16 in Shipping, this points to a timing weakness in the driver's clicks right after a page change (listed in the improvement backlog) |
| Campaign capture for the trailer | `record` with `-NexusAutopilotCampaign`: **PASS** 5/5 sectors, 16/16 stations, 27,247 frames, 908 s of game time |
| Packaged build | Shipping, 755 packages (748 cooked, 7 skipped by platform), **0 errors, 0 warnings** |
| Campaign, packaged Shipping | **PASS 5/5**, 16/16 stations, 919 s. FPS: District 22.70, Foundry Yards 27.87, Skybridge Transit 26.52, Cryo Archive 25.52, Nexus Core 27.42 (previous build: 20.54 / 26.35 / 25.25 / 24.60 / 25.88). Runs on this PC vary by about ±1 FPS, so the gain is not attributed to one change |
| UI flow, Shipping | menus **67/67**, replay **21/21**, gameplay **31/31** (UI flow 7/7); no desktop input in any run |
| Player zip | `Packaged/NEXUS_Win64_Shipping_2026-11-29.zip` (not in git): 356.5 MiB, 31 files, zip test OK, debug symbols left out; sha256 147fc15536675a41b70044a4a74ba69ba856b46554c083fac71355b856c0fd64. Extracted to a new folder and launched with the campaign autopilot: **PASS 5/5**, 16/16 stations, 828 s; FPS 22.68 / 27.16 / 26.14 / 25.70 / 27.98. First launch from the fresh folder: the menu warm-up ran to its 30 s limit (as with both earlier zips), the district then took 11.8 s, every later sector 0.5 s |

### Blender characters build (2026-11-29, ADR-028)

The hero and the combat robot modelled in Blender and skinned to the UE5 mannequin skeleton; `M_Nexus_CharBaked` with baked masks; the robot's energy slots and eye light; the re-captured menu backdrop.

| Suite | Result |
|---|---|
| Blender round trip | The unchanged mannequin, UE → Blender → UE: **89/89 bones** match `SKM_Manny_Simple` within 0.0002 cm and 0.0003° |
| Character import (`import_characters.py`) | `SKM_Nexus_Hero` and `SKM_Nexus_Robot` on `SK_Mannequin` with `PA_Mannequin`: reference pose **PASS** (89/89 bones, same tolerances); 6 and 5 material slots, every slot assigned |
| Compile; tests | 0 errors; **7/7** |
| Poses in Blender (the game's exported animations) | Hero in 8 animations, robot in 6, from two sides each: no clipping or tearing seen ([captures](art/captures/2026-11-29_blender_characters/README.md)) |
| Poses in the engine (`showcase L_PoseStage`) | 20 shots (combo 1–3, charged wind-up and strike, front and back, both characters): no clipping seen. The old armour-overlap count no longer applies, because the armour is part of the skinned mesh |
| Headless autopilot (district) | **PASS**, mission 83.1 s |
| Gameplay QA (editor) | **31/31** |
| Campaign, headless | **PASS 5/5**, 16/16 stations, 837.5 s |
| Packaged build | Shipping, 714 packages (707 cooked, 7 skipped by platform), **0 errors, 0 warnings**. That is 41 packages fewer than before: the Geometry Script armour pieces and the mannequin materials are no longer referenced |
| Campaign, packaged Shipping | **PASS 5/5**, 16/16 stations, 914 s. FPS: District 22.99, Foundry Yards 28.10, Skybridge Transit 26.58, Cryo Archive 25.79, Nexus Core 27.45 (previous build: 22.70 / 27.87 / 26.52 / 25.52 / 27.42). The hero is heavier (124.5k triangles at LOD0), each robot much lighter (36.9k, against the mannequin's 92k plus armour pieces); runs vary by about ±1 FPS |
| UI flow, Shipping | gameplay **31/31** (UI flow 7/7), menus **67/67**; no desktop input in either run |
| Player zip | `Packaged/NEXUS_Win64_Shipping_2026-11-29_blender.zip` (not in git): 363.6 MiB, 31 files, zip test OK, debug symbols left out; sha256 f9b3c369f905dba30cccc59d9b96d6cf25d1ff2f6642686ad57e35af1eed2eb6. Extracted to a new folder and launched with the campaign autopilot: **PASS 5/5**, 16/16 stations, 948 s; FPS 23.58 / 28.64 / 27.16 / 26.46 / 27.96. First launch from the fresh folder: the menu warm-up ran to its 30 s limit (as with every earlier zip), the district then took 14.5 s, every later sector 0.5 s. The morning's `2026-11-29` zip is kept (older build, earlier armour) |

### Trailer re-record (2026-11-29, with the Blender characters)

The portfolio trailer recorded again from a new campaign playthrough, so that it shows the Blender-built hero and robot ([captures/2026-11-29_blender_trailer](art/captures/2026-11-29_blender_trailer/README.md)).

| Suite | Result |
|---|---|
| Campaign capture (`record` with `-NexusAutopilotCampaign`) | **PASS** 5/5 sectors, 16/16 stations, mission time 830.4 s. 26,972 of 26,972 frames at 1920×1080, none skipped; 899.1 s of game time recorded in 1,700.7 s; no errors in the log |
| Cut | The morning's 21 beats re-timed from the game events they show (sector loads, the first drone alert, station activations, the ending sting): shifts of 0 to −9.2 s. In a side-by-side sheet, 20 beats showed the same moments as before. In this run the last Nexus Core robot never spotted the hero, so `core_robot` gave way to a Cryo Archive fight (`cryo_robot`). Cut: `Scripts/Video/trailer_cut_blender.json` |
| Trailer | 101.8 s, 3,054 frames, 1920×1080, 30 fps, H.264 with stereo AAC, 67 MB; audio mean −16.1 dB, peak −0.3 dB (previous trailer −16.4 / −0.6 dB). Contact sheet checked beat by beat. The closing card now reads "scripted Blender and Geometry Script art" (was "procedural Geometry Script art") |

### Completion pass build (2026-12-01, ADR-030)

DPI-aware game with a 3D resolution rule for high-DPI displays, sector ambiences, the pause menu's sector line, the result screen's best time, suit-light, rotor and rumble feedback, the mouse-capture fix, and QA robustness. Other projects were building and rendering on this PC for much of the day: frame rates measured under that load are left out, and the comparable numbers below come from runs while the PC was quiet (CPU 9–19 %).

| Suite | Result |
|---|---|
| Compile; tests | 0 errors, 0 warnings; **8/8**, including the new `Nexus.Settings.RenderScaleFollowsDPI` |
| Headless autopilot (district) | **PASS**, mission 79.0 s, 0 new warnings |
| Campaign, headless | **PASS 5/5**, 16/16 stations, 835.6 s; each sector loaded its ambience at its volume (district 0.55, foundry 0.55, skybridge 0.35, cryo 0.50, core 0.95) |
| UI flow: menus (editor) | **67/67**; the pause screenshot shows "SECTOR 1 / 5 — RESEARCH DISTRICT" and the objective |
| UI flow: replay (editor) | **24/24**: the second completion shows "Best time 01:23" under "Sector time 01:26", and that screen passes the layout audit. The first run failed at step 7 (REPLAY SECTOR clicked, nothing happened); see the mouse-capture finding below |
| Gameplay QA (editor) | **31/31** |
| Ambience loops | Measured, not listened to: A-weighted loudness, bands, seam and clipping for all five loops; foundry and core rebalanced after the first check (almost nothing above 400 Hz); no clipping |
| Packaged build | Shipping, 774 packages, **0 errors, 0 warnings** |
| Packaged UI flows, final build | gameplay **31/31** twice, replay **24/24** twice, menus **67/67** in a 1280×720 window and in fullscreen (1920×1080); no desktop input in any run; no click met a mouse captor |
| Fullscreen layout audit | Found the pause menu's settings page overlapping the HUD banner once the sector lines were added (66/67, soft failure); fixed by showing the lines on the main pause page only |
| Mouse-capture finding | A packaged gameplay run failed at its second step: NEW GAME clicked at the button's centre, no fade, no level opened. Fixed in the game (no capture at launch; menus release capture). Every run after the fix passed: 3 editor flows, 6 packaged flows and 2 packaged campaigns. A one-off failure cannot be proven gone by a dozen runs; the QA now names any mouse captor if it happens again |
| Campaign, packaged Shipping (final build, quiet PC) | **PASS 5/5**, 16/16 stations, 909 s. FPS: District 22.62, Foundry Yards 27.24, Skybridge Transit 25.93, Cryo Archive 25.16, Nexus Core 26.58 (2026-11-29: 22.99 / 28.10 / 26.58 / 25.79 / 27.45) |
| Frame rate A/B (quiet PC) | The 2026-11-29 player build and this build, district autopilot, interleaved: **22.02 / 22.07 FPS** against **22.00 / 22.09 FPS**. No change; the campaign's 2–3 % differences are run-to-run variation |
| DPI rule | Only the 100 % path ran live: the dev PC's Remote Desktop session was at 96 DPI that day. The boot trace records "monitor DPI scale 1.00 … 3D wanted 0 % (engine default)" in a window and in fullscreen. The 125 % path is covered by the automation test, not by a run on a high-DPI display |
| Player zip | `Packaged/NEXUS_Win64_Shipping_2026-12-01.zip` (not in git): 365.4 MiB, 31 files, CRC test OK, debug symbols left out, every extracted file identical to the package; sha256 6377139caeab1e5876357d26dc8ab0a1d6320456fa2c251f587236a9084c50da. From a fresh folder, campaign autopilot **PASS 5/5**, 16/16 stations, 833.7 s; FPS 22.33 / 27.20 / 25.75 / 24.98 / 26.32. The first launch from the new folder hit the menu warm-up's 30 s cap, as with earlier zips |
| Not checked | The suit-light flicker, the rotor spin-down and the rumble were not seen or felt: they ran without errors in every run (the gameplay QA's laser hits trigger the flicker), but no capture was taken of them and no gamepad is connected |

### v1.0 build (2026-12-01, ADR-031)

The released build: the T04 movement checks, the dodge fix, and the final trailer. Other projects kept this PC busy most of the time (up to 100 % CPU, game at about 8 fps in one run), so frame rates below are as measured under that load; the clean A/B in the completion pass section shows the game code's frame rate unchanged.

| Suite | Result |
|---|---|
| Compile; tests | 0 errors, 0 warnings; **8/8** |
| Gameplay QA, editor | **37/37** headless (three runs) and rendered, where keys go through Slate to the focused game viewport, as real keys do |
| Gameplay QA, Shipping (the released build) | **37/37**. T04: first motion 0.061 s after the key, 90 % of jog after 0.222 s, top 450 cm/s, stopped 0.099 s after release, no height change; jump apex 196 cm, 1.31 s in the air; dodge 3.68 m in 0.40 s at 1,294 cm/s, then jog again; wall gap 0.3 cm, no movement over 0.5 s; camera lag 0.00°, arm 388.1 cm. T12 alert 1.01 s (setting 1.0 s) |
| Dodge before and after the fix | Before: 8.66 m in 0.52 s at up to 2,591 cm/s (the dash animation's root motion). After: 3.68–3.97 m in 0.40–0.42 s at 1,281–1,296 cm/s |
| A run under load | The first Shipping run of the new checks came at about 8 fps: 35/37 (the run step's start time, 0.21 s, and the T12 alert, 0.85 s, each off by under a frame). The QA now allows one frame of measuring tolerance and reports the frame time; the run above passed at 40–45 ms frames |
| Packaged build | Shipping, 774 packages, **0 errors, 0 warnings**, built with the editor compiled first (`-nocompileeditor`) after BuildCookRun's own editor build failed ten times on another project's build lock |
| Packaged UI flows (the released build) | gameplay **37/37**, replay **24/24**, menus **67/67** in a 1280×720 window and in fullscreen; no desktop input |
| Campaign, packaged (the released build) | **PASS 5/5**, 16/16 stations, 965 s; FPS under outside load 16.98 / 26.47 / 23.97 / 18.78 / 22.67 |
| Trailer capture | `record` with the campaign autopilot: **PASS** 5/5, 16/16 stations, 27,026 of 27,026 frames at 1920×1080, none skipped; each sector logged its own ambience |
| Trailer cut | 21 beats re-timed by `retime_cut.py` (−1.8 to +3.0 s), all 21 matched side by side; 101.8 s, mean −16.8 dB, peak −1.0 dB; each beat's ambience checked against the logged loops ([capture notes](art/captures/2026-12-01_final_trailer/README.md)) |
| Player zip v1.0 | `Packaged/NEXUS_Win64_Shipping_2026-12-01_v1.0.zip`: 365.4 MiB, 31 files, CRC test OK, every extracted file identical to the package, debug symbols left out; sha256 d74a2f14738b736fec3aa696707d0eaad477f71c36e9b5a1a1f880f79a533037. From a fresh folder: campaign **PASS 5/5**, 16/16 stations, 831.8 s (FPS under outside load 10.89 / 26.51 / 20.47 / 24.76 / 26.16) |

### Difficulty levels and v1.1 build (2026-12-01, ADR-032)

Easy, Medium and Hard. Medium is the tuning every earlier check used, and automated runs play it unless told otherwise. Three other projects were rendering on this PC's GPU for much of the time (up to about 95 % of it between them), so packaged frame rates are not comparable.

| Suite | Result |
|---|---|
| Compile; tests | 0 errors, 0 warnings; **9/9**, including the new `Nexus.Settings.DifficultyTable` (ordering of the three levels, the fairness limits, parsing) |
| Gameplay QA, editor | **38/38**, including the new live difficulty step: Easy integrity 16/16, drone sight 1,600, chase 387, alert 1.50 s; Medium 10/10, 2,000, 430, 1.00 s; Hard 6/6, 2,300, 430, 1.00 s; back to Medium afterwards |
| UI flow: menus | **70/70** in the editor; in Shipping in a window and in fullscreen. The Difficulty button cycles MEDIUM → HARD → EASY → MEDIUM; each press changes the label, the saved setting and the applied integrity scale. Both settings pages pass the layout audit |
| Fullscreen layout audit | Found the PAUSED title meeting the HUD banner once the Difficulty row made the pause menu's settings page taller (69/70, soft failure); fixed by showing PAUSED on the main pause page only, then **70/70** |
| UI flow: replay | **24/24** in the editor and in Shipping |
| Campaign on Hard, editor | **PASS 5/5**, 16/16 stations, 847.7 s; the log confirms "Difficulty for this run: HARD". The autopilot plays shielded, so this shows every sector can be completed on Hard (units fall to the weaker strikes); it says nothing about how hard Hard feels |
| Campaign on Easy, editor | **PASS 5/5**, 16/16 stations, 817.2 s ("Difficulty for this run: EASY") |
| A first try of the Hard run | `Nexus.ps1 autopilot campaign hard` ran the district alone on Medium: PowerShell had glued the two switches into one. Fixed in the script; the runs above are the corrected ones |
| Packaged build v1.1 | Shipping, 774 packages, **0 errors, 0 warnings** |
| Packaged gameplay QA (v1.1) | **38/38** (UI flow 7/7, no desktop input), including T04 and the difficulty step. Two earlier runs did not count: one at under 1 FPS while three other projects held the GPU (the outer step timed out at 494 frames in 601 s), one with 204 inputs from someone using the desktop during the run |
| Campaign, packaged (v1.1) | **PASS 5/5**, 16/16 stations, 847.5 s, at about 5.5 FPS while three other projects held the GPU |
| Player zip v1.1 | `Packaged/NEXUS_Win64_Shipping_2026-12-01_v1.1.zip`: 365.4 MiB, 31 files, CRC test OK, every extracted file identical to the package, debug symbols left out; sha256 2253f3f8b3f32bf4b609c623e3587e7aa4717bcc982fed06a902d43a72f4aeff. From a freshly extracted folder: campaign **PASS 5/5**, 16/16 stations, 831.5 s |

### Review of the daily sessions and v1.2 build (2026-12-09, ADR-033)

The six daily drone steps of 2026-12-03 to 2026-12-08 together, with the review's fixes, on top of v1.1.

| Suite | Result |
|---|---|
| Content rebuild check | The 12-08 session's full `content` build re-saved about 190 assets with unchanged sizes. The 29 showcase cameras re-captured and compared with the 12-07 captures: brightness within 1 % on every angle; the changed pixels (up to 8.7 %) are the animated drone, terminal screen and hero. Lighting intact, no re-bake needed |
| Compile; tests | 0 errors, 0 warnings; **9/9** |
| Gameplay QA | **38/38** in the editor and in Shipping (its laser-miss step spawns the fixed scorch marks) |
| UI flows | menus **70/70** in the editor and in Shipping (window and fullscreen), replay **24/24** in the editor and in Shipping; no desktop input |
| Campaign | **PASS 5/5**, 16/16 stations, in the editor (839.3 s) and in Shipping (835.1 s) |
| A run that did not finish | The first Shipping campaign stopped 4 minutes into sector 4 with exit code 0 and no result (no crash report or application error; most likely the window was closed). `package-test` had taken exit 0 as a pass; it now needs the autopilot's PASS. The run above is the re-run |
| Packaged build | Shipping, **0 errors, 0 warnings** |
| Player zip v1.2 | `Packaged/NEXUS_Win64_Shipping_2026-12-09_v1.2.zip`: 365.4 MiB, 31 files, CRC test OK, every extracted file identical to the package, debug symbols left out; sha256 eb8c30b09c01bc3f589932f981cc909237dd47a9f40d3f0a6c9582cf47c520b7. From a freshly extracted folder: campaign **PASS 5/5**, 16/16 stations, 832.9 s |

## Acceptance tests (from the package)

| ID | Test | Expected | Status | Evidence |
|---|---|---|---|---|
| T01 | Open project | No blocking load/module errors | Pass (auto) | Headless editor loads; asset verify |
| T02 | Main menu | Appears; buttons respond | Pass (auto) | `uitest menus` / `package-test menus`: every button pressed by mouse click, plus gamepad D-pad/A/B and keyboard arrows/Enter/Escape; each result checked. Settings: both sliders, invert, 4 quality levels, display mode both ways, saved and restored. Quit closes the game (exit 0) (ADR-021) |
| T03 | Start game | Player spawns at the arrival platform | Pass (auto) | Packaged Shipping: the first gameplay frame is the arrival platform, objective 0/3 |
| T04 | Movement, camera, jump | Responsive; stable collision | **Pass (auto)** (2026-12-01) | Live gameplay QA, 5 measured steps through the game's input route, headless and rendered (Slate key route): first motion 0.03-0.08 s after the key, 90 % of jog speed after 0.21-0.26 s, top speed 450 cm/s (= jog), stopped 0.09-0.11 s after release, 0 cm height change; jump apex 196 cm, 1.28-1.33 s in the air, landed at the start height; dodge 3.9-4.0 m in 0.40-0.42 s at about 1,290 cm/s, then jog again; into a wall: 0.1-0.4 cm gap, no movement over 0.5 s; camera follows a look input with 0.00 deg lag, arm 388.1 cm (as set). Found and fixed: the dodge dashed 8.7 m (ADR-031). Limits are stated in each step's name; how the controls feel to a person is not measured |
| T05 | Interaction detection | Prompt appears and disappears correctly | Pass (auto) | `gameplaytest`, live in the district (ADR-023): facing a station in reach shows "Activate Power Station ALPHA"; facing away, a wall dropped between player and station, and 4 m back (547 cm from the focus point, reach 240 cm) each hide it, and it returns when the condition clears; after use it hides. The briefing terminal shows "Access control terminal" the same way. 8/8 checks in each of 5 final runs (3 headless, 1 rendered, 1 in Win64 Shipping) |
| T06 | Activate node | Count increments once | Pass (auto) | NodeActivationCountsOnce. Live (`gameplaytest`): the E key takes the station from 0/3 to 1/3, through Slate in the rendered and Shipping runs and through the game viewport client headless |
| T07 | Reactivate same node | No duplicate progress | Pass (auto) | NodeActivationCountsOnce. Live (`gameplaytest`): a second E press at the used station leaves 1/3 |
| T08 | Activate all nodes | Count reaches 3/3 | Pass (auto) | Unit test |
| T09 | Gate before 3/3 | Remains locked | Pass (auto) | LockedUntilAllNodesActive |
| T10 | Gate after 3/3 | Unlocks; feedback plays | Pass (auto) | Unit test (state) |
| T11 | Drone patrol | Patrol route works | Pass (auto) | `gameplaytest`, live (ADR-023): both drones and the patrolling hub robot each complete a full loop (hub robot 23.4–23.5 s, lane drone 43.7 s, plaza drone 50.4–50.5 s), every waypoint reached within 106 cm and in route order, without stalling or leaving Patrol; the bay guard (no route) holds its post. Path failure: trapped by walls the NavMesh does not know about, the lane drone stalls 0.8–0.9 s after they appear, aborts 3 blocked moves (the first 2.5–2.6 s into the stall), reaches a waypoint it can get to 7.9–8.1 s later, and patrols normally once the walls go. **Found and fixed:** the lane drone's second waypoint lay inside a cover barrier's NavMesh hole, so it was skipped on every loop (8 times in one run). 4/4 checks in each of 5 final runs (3 headless, 1 rendered, 1 Shipping) |
| T12 | Drone detection | Alert and pursuit work fairly | Pass (auto) | State logic (unit test), and live (`gameplaytest`): not detected 7 m behind the drone or through a wall 9–12 m ahead; detected 0.04–0.08 s after the wall goes; Alert telegraph 0.97–1.03 s (setting 1.0 s); 1.10–1.11 s from Attack to the laser shot; a player standing still is hit (HP 10 → 9), and stepping 3.5 m aside during the 0.4 s aim lock (0.85–0.88 s into the charge) makes the next shot miss; with the player 16–19 m away in clear view, the drone chases at 430 cm/s at most (measured), below the player's jog (450) and sprint (680). **Found and fixed:** the first-sighting Alert lasted 0.39 s, because it used the short re-acquire telegraph. The code reviews also fixed a hit that could leave the player "visible" behind walls (from before this work). 10/10 checks in each of 5 final runs |
| T13 | Lose drone | Search/return recovery works | Pass (auto) | State logic (unit test), and live (`gameplaytest`): a wall drops between the drone and the player and the drone loses sight 0.02–0.04 s later; its last known position is where the player stood (0 cm off); the player gets away, and Search starts 1.47–1.61 s after the wall (grace 1.5 s, checked every 0.1 s); the drone searches 6.1 s and comes within 122–124 cm of that spot, returns to its route in 4.3–4.4 s, enters Patrol and reaches its next waypoint. 4/4 checks in each of 5 final runs |
| T14 | Reach gateway | Ending triggers once | Pass (auto) | Autopilot log: one "ending sequence started", then the end screen |
| T15 | Restart | Fresh run state | Pass (auto) | After one station: Restart Mission from the pause menu. After a full mission: Play Again on the end screen. Both times: stations 0/3, nodes inactive, gateway locked, briefing unread, stats and timer reset, hero at the start, HUD POWER 0/3, game input (ADR-021) |
| T16 | Return to menu | Menu reloads correctly | Pass (auto) | Main Menu from the pause menu (mouse) and from the end screen (gamepad): the menu map loads, warm-up done, START MISSION focused, cursor shown, not paused; Start Mission works again afterwards (ADR-021) |
| T17 | Resolution | UI readable at the target resolution | Pass (auto) | Layout audit on 8 screens at 1280×720 (7 of them also in fullscreen at 1536×864): nothing outside, clipped, overlapping or crowded; smallest text 12.4 px at 720p, 14.9 px at 1536×864. A 1920×1080 window does not fit this 125 % desktop; there the UI scale is 1.0 and the smallest text 18.7 px. Final judgement by eye: screenshots in [captures/2026-11-26_uiflow](art/captures/2026-11-26_uiflow/README.md) |
| T18 | Packaged build | Launches and completes on the target PC | Pass (auto) | `Nexus.ps1 package-test`: Win64 Shipping, boot to menu to end screen, PASS twice (2026-11-26), again after the polish pass (2026-11-27) and on the final build (22.47 FPS). The player zip, extracted to a new folder, booted and played to the end screen twice (PASS at 23.18 and 23.12 FPS). On its first launch the menu warm-up ran to its 30 s limit with the backdrop shown, then continued normally; the second launch warmed up in 7.0 s. [captures/2026-11-27_gameplay](art/captures/2026-11-27_gameplay/README.md), [captures/2026-11-26_shipping](art/captures/2026-11-26_shipping/README.md), [captures/2026-11-27_polish](art/captures/2026-11-27_polish/README.md) |

## Visual QA

| Area | Status | Evidence |
|---|---|---|
| Hero, robot, drone, node, terminal turnarounds, version 1 | Pass (visual) | Inspected from `Saved/Screenshots` (not committed) |
| Kit, props, station, terminal and gateway, version 2 | Pass (visual) | [captures/2026-11-26_phaseA](art/captures/2026-11-26_phaseA/README.md) |
| District zones, baked | Pass (visual) | Same folder (`Shot_*`, `InGame_*`) |
| Hero, robot and drone, version 2 turnarounds | Pass (visual); design locked 2026-12-01 (ADR-031) | [captures/2026-11-26_phaseB](art/captures/2026-11-26_phaseB/README.md) |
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
| 2026-11-27 | After ADR-023 (AI fixes; the QA and capture tools are off unless switched on) | 1280×720, Epic, over RDP | Shipping: **22.32 FPS** (autopilot's own count, 2,037 frames in 91.3 s). No editor FPS-chart run this round: the recording runs use a fixed time step, so they measure nothing about frame rate |
| 2026-11-27 | Final build (both ADR-023 review rounds) | 1280×720, Epic, over RDP | Shipping: **22.47 FPS** (autopilot's own count, 1,944 frames in 86.5 s). The extracted player zip: 23.18 and 23.12 FPS |
