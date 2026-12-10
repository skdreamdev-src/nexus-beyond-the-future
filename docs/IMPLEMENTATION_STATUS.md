# Implementation Status

_Last updated: 2026-12-09 (review of the daily sessions and v1.2, ADR-033; difficulty levels, ADR-032, on 2026-12-01). Verified results are in [TEST_PLAN.md](TEST_PLAN.md)._

## Inspection
- [x] Exact Unreal Engine version and path identified: 5.8.3, `C:\Program Files\Epic Games\UE_5.8`
- [x] Project created: `Nexus/Nexus.uproject`, from the UE 5.8 Third Person C++ template
- [x] Compiler and build tools identified: VS Build Tools 2022, MSVC 14.44.35229, SDK 10.0.22621
- [x] Hardware constraints recorded: Intel UHD 630, SM5 ([M0 report](M0_INSPECTION_REPORT.md))
- [x] Git and LFS set up
- [x] Architecture decisions recorded: [ARCHITECTURE_DECISIONS.md](ARCHITECTURE_DECISIONS.md)

## Core milestones

| Milestone | State | Notes |
|---|---|---|
| M0 Inspection, source control, setup | Done | |
| M1 Project opens; startup flow; third-person player | Done | 0 compile errors; asset load check passes |
| M2 District and navigation | Done | Generated level with 5 zones; navmesh baked |
| M3 Interaction and three power nodes | Done | Automation tests pass |
| M4 Objectives, HUD, menu, pause | Done | Settings persist. Every menu button tested by mouse, keyboard and gamepad in Shipping; 9 UI bugs fixed (ADR-021) |
| M5 Security drone and combat robot AI | Done | State-logic tests pass; live checks in the district cover patrol, detection, the laser's fairness, search and return, and stall recovery (ADR-023). They found and fixed a too-short first alert, a waypoint skipped on every loop and (with the code review) a leash loop |
| M6 Gateway, ending, restart | Done | Autopilot reaches the end screen |
| M7 Art, lighting, VFX, audio pass | Version 2 built; polish pass done | Phases A and C done and Phase B built, then the polish pass (planet, facades, portal, halo, material-ID fixes; ADR-022). The B4 character design lock was locked on 2026-12-01 on the owner's instruction "complete this project without any condition by yourself end to end" (ADR-031) |
| M8 QA and optimization | Done (2026-11-27) | Every acceptance test passes. T04 (movement, camera, jump, collision) is measured by the live gameplay QA since 2026-12-01 (ADR-031); how the controls feel to a person was never judged by one. Performance measured on the dev PC. Details: [TEST_PLAN](TEST_PLAN.md) |
| M10 Campaign expansion (owner request, 2026-11-27) | Done (2026-11-28) | Five sectors with 3.0–5.9 times the district's area each (Foundry Yards, Skybridge Transit, Cryo Archive, Nexus Core), a campaign flow with saved progress (CONTINUE, NEW GAME, SELECT SECTOR, SECTOR SECURED screen, NEXT SECTOR), a realistic generated planet and a camera-anchored sky, and a character pass (suit material, textured armour, new helmet). The packaged Shipping build played all five sectors from the menu: 16/16 stations, 22.7–27.9 FPS after character pass 2 (2026-11-29). A 102 s campaign trailer replaces the district-only one; it was re-recorded on 2026-11-29 with the Blender characters. Daily: a 10-minute improvement session at 18:13 and a push at 20:00 (ADR-027). ADR-024 to ADR-027 |
| M11 Completion pass (owner request "complete this project end to end by yourself", 2026-12-01) | Done (2026-12-01) | The open DPI decision taken with a default that keeps the 3D pixel count; an ambience per sector; the pause menu names the sector and objective; the result screen shows the best time to beat; suit-light flicker, rotor spin-down and rumble; a game bug found by the QA fixed (a first menu click could go to the viewport while it held the mouse capture). Packaged campaign 5/5 at 22.6–27.2 FPS, unchanged from 2026-11-29 in an A/B run; player zip `Packaged/NEXUS_Win64_Shipping_2026-12-01.zip` tested from a fresh folder. ADR-030 |
| M14 Daily sessions reviewed, v1.2 (owner: "go on", 2026-12-09) | Done (2026-12-09) | A week of daily drone steps (lean and tilt tunables, laser recoil, muzzle flash, scorch marks) reviewed together: the scorch fade fixed, the session rules tightened (no full content builds, local dates), a test harness gap closed (a closed window passed as a finished campaign). Full regression and player zip v1.2. ADR-033 |
| M13 Difficulty levels (owner request "this game have to have different level such as easy, medium and hard", 2026-12-01) | Done (2026-12-01) | Easy, Medium and Hard in Settings (main menu and pause), applied at once: the hero's integrity 16 / 10 / 6, regeneration and strike power, and the security units' sight, attack rate, chase and alert, with Medium exactly the tuning every earlier check used. No level shortens a telegraph or lets units outrun the hero. Shown on the pause line and the result screens; best times kept per difficulty. The player build became v1.1, then v1.2 (ADR-033). ADR-032 |
| M12 v1.0 (owner request "complete this project without any condition by yourself end to end", 2026-12-01) | Done (2026-12-01) | The character designs locked (B4); T04 measured by the live gameplay QA (movement, jump, dodge, wall contact, camera), which found and fixed an 8.7 m dodge; the trailer recorded again from the final build with each sector's ambience; the tested player zip and its release notes prepared for a GitHub Release v1.0 (publishing it is left to the owner: the agent's permission check blocked it). ADR-031 |
| M9 Package and portfolio capture | Done (2026-11-27) | Win64 Shipping packaged and tested end to end (boot, menu, mission, end screen): [captures/2026-11-26_shipping](art/captures/2026-11-26_shipping/README.md). Since 2026-11-27 the game has its own icon, and the first menu shows a still of its scene during the pipeline warm-up. Portfolio deliverables ([docs/portfolio](portfolio/README.md)): a 73 s gameplay trailer, 9 screenshots, a project overview and a technical breakdown; the playable Shipping build is zipped locally (`Packaged/NEXUS_Win64_Shipping_2026-11-27.zip`, 279 MiB, tested after extraction; not uploaded) |

## Art direction from the image library
Documents are in [docs/art/](art/). Roadmap: [ASSET_PRODUCTION_ROADMAP.md](art/ASSET_PRODUCTION_ROADMAP.md).

| Phase | State | Content |
|---|---|---|
| 0 | Done | Inventory (61 entries), style guide with measured palette, individual specs, missing-reference list |
| A | Done (2026-11-26) | Azure palette, kit version 2, power station version 2, kiosk terminal version 2, props, health pickup, gateway version 2 |
| B | Built (2026-11-26); design lock: B4, locked on 2026-12-01 on the owner's instruction "complete this project without any condition by yourself end to end" (ADR-031) | Hero, drone and robot version 2. Turnarounds: [captures/2026-11-26_phaseB](art/captures/2026-11-26_phaseB/README.md) |
| C | Done (2026-11-26) | Skyline version 2 (towers A/B/D/E, NEXUS spire with halo and beam), research facility and modular-block backdrop, street props (bench, planter trees, kiosk, info pillar, portrait holo board, lamp version 2), hub reactor version 2 (`ANexusHubReactor`, follows the power network). Captures: [captures/2026-11-26_phaseC](art/captures/2026-11-26_phaseC/README.md) |
| Polish | Done (2026-11-27) | Planet lit toward the district, facades with glass ribbons, opaque portal vortex, halo version 2, two material-ID bugs fixed in the content build, application icon, menu warm-up backdrop (ADR-022). Captures: [captures/2026-11-27_polish](art/captures/2026-11-27_polish/README.md) |
| Campaign art | Done (2026-11-28) | Generated planet and star field (three reviewed rounds), detail maps (two rounds), suit and armour materials, helmet version 3, abdomen plates, containers, tanks, pipe racks, cryo pods, bridge pylons, sector floors (ADR-024 to ADR-026) |
| D | Hero and robot done in Blender (2026-11-29, ADR-028); designs locked on 2026-12-01 on the owner's instruction "complete this project without any condition by yourself end to end" (ADR-031) | Blender 5.2.5 LTS (portable, owner's request "use blender ... end to end"): the hero with 118 armour parts on the mannequin undersuit and a full helmet, and the robot with 127 rigid parts, both skinned to the UE5 skeleton with baked masks. Captures: [captures/2026-11-29_blender_characters](art/captures/2026-11-29_blender_characters/README.md). The trailer was re-recorded with them ([captures/2026-11-29_blender_trailer](art/captures/2026-11-29_blender_trailer/README.md)). Still open: cloth cape, heavy mech, licensed NPCs and vehicles |

Phase A evidence:
- Compile: 0 errors.
- Automation tests: 6/6 pass.
- Headless autopilot: PASS in 94.4 s.
- Rendered autopilot: PASS in 91.4 s, at 19.55 FPS average (720p, Epic scalability, baked lighting).
- Captures: [docs/art/captures/2026-11-26_phaseA](art/captures/2026-11-26_phaseA/README.md).

Phase C evidence:
- Compile: 0 errors.
- Automation tests: 7/7 pass, including the new `Nexus.World.HubReactorFollowsPower`.
- Bake: success, 0 errors. Warnings are the same 79 lightmap-UV overlaps on the wall and stairs modules; the new props add none.
- Headless autopilot: PASS in 88.0 s.
- Rendered autopilot: PASS in 94.3 s, at 18.01 FPS average (Phase B: 19.53).
- Captures: [docs/art/captures/2026-11-26_phaseC](art/captures/2026-11-26_phaseC/README.md).

Performance pass (ADR-018), evidence:
- New tool: `Nexus.ps1 perfprobe` measures GPU time per asset group and per console variable on fixed district views.
- Compile: 0 errors. Tests: 7/7 pass. Bake: success, 0 errors, the same 79 warnings.
- Headless autopilot: PASS in 92.7 s. Rendered autopilot: PASS in 94.0 s at **21.31 FPS** (Phase C: 18.01; Phase B: 19.53), 0 errors.
- Visual check: district and showcase captures compared with the Phase C set. The skyline, reactor (dormant and full power) and street views match; see [captures/2026-11-26_perf](art/captures/2026-11-26_perf/README.md).

Packaged build (ADR-020), evidence:
- `Nexus.ps1 package`: Win64 Shipping, 707 packages cooked, 0 errors, 0 warnings, 636 MB, built in about 2–4 min.
- `Nexus.ps1 package-test`: PASS twice. Boot, then the menu, the warm-up (8.5 s), Start Mission, the mission (80–84 s) and the end screen, at 22.5–22.8 FPS.
- Found and fixed through this test: the packaged world stayed empty for about 10 s after each map load (pipeline compilation), and Shipping ignores a map on the command line.
- Editor regression after the change: tests 7/7; headless autopilot PASS in 88.0 s; rendered autopilot PASS in 90.9 s at 21.34 FPS.

Menu and flow QA (ADR-021), evidence ([captures/2026-11-26_uiflow](art/captures/2026-11-26_uiflow/README.md)):
- `Nexus.ps1 uitest menus|replay` (editor) and `package-test menus|replay [fullscreen]` (Shipping) press every button: mouse clicks with a hit test, keyboard, gamepad. Each effect is checked against game state, and a layout audit runs on every screen.
- Final build: `menus` 62/62 and `replay` 18/18 in the editor and in Shipping, in a 1280×720 window and in fullscreen at 1536×864.
- Fixed:
  - the quality label showed LOW at Epic;
  - changing quality made a windowed game fullscreen;
  - the display-mode label and the restored window size were wrong;
  - RESUME, PLAY AGAIN and START had no keyboard/gamepad focus after pausing or a map load;
  - the focused control was invisible;
  - 7 texts were under 12 px at 720p (now 14 pt minimum);
  - the controls header columns ran together;
  - the terminal text spilled out of its panel when it opened;
  - the main menu shade had a hard edge.
- Regression after the fixes: tests 7/7; headless autopilot PASS in 87.9 s; rendered autopilot PASS in 91.0 s at 21.68 FPS; Shipping autopilot PASS at 22.89 FPS; Shipping package 714 packages, 0 errors, 0 warnings.

Polish pass (ADR-022), evidence ([captures/2026-11-27_polish](art/captures/2026-11-27_polish/README.md)):
- Compile: 0 errors. Content build: 0 errors, 0 parts with a wrong material ID. Bake: 0 errors, the same 79 warnings.
- Tests 7/7. Headless autopilot: PASS in 88.1 s.
- UI flows, in the editor and in Win64 Shipping: `menus` 62/62, `replay` 18/18. The menu-ready check now also waits for the backdrop's cross-fade.
- GPU perf probe, same 9 views, same day: 36.71 ms before, 36.25 ms after (within noise). Rendered autopilot: 21.09 FPS on the build before the last two material tweaks (21.68 FPS on 2026-11-26; no same-day rendered baseline was run). The final build's FPS runs overlapped heavy CPU load from other applications and are not comparable.
- Win64 Shipping, final build: 718 packages, 0 errors, 0 warnings, 640 MB. Autopilot PASS at 22.69 FPS. Both packaged executables carry the new icon. The menu warm-up took 11.2–12.7 s (8.4–10.0 s before), with the backdrop on screen.
- Found and fixed through this pass:
  - every torus and every bevel chamfer had been built in material slot 0 since the first generated content (version 1, before Phase A);
  - the portal's swirl phase jumped while the gateway unlocked;
  - the facade's line filtering widened lines with distance.
- Independent reviews: code (9 agents, each finding checked by a sceptic) and captures in three rounds (round 1 checked by hand, rounds 2 and 3 with a sceptic per finding; round 3, on the final build, found only cosmetic items). A docs-against-evidence check corrected the docs. The fixes are listed in ADR-022 and the captures README.

Live gameplay checks and the portfolio (ADR-023), evidence ([captures/2026-11-27_gameplay](art/captures/2026-11-27_gameplay/README.md)):
- `Nexus.ps1 gameplaytest` / `package-test gameplay`: 31 live steps in the district (T05 prompt, T06/T07 E key, T11 patrols and stall recovery, T12 detection and the laser's fairness, T13 search and return). The final build passed all 31 in 3 headless runs, a rendered run and the Win64 Shipping build. (A first Shipping run failed 29/31 while someone used the game window: the input watcher logged 130 desktop inputs. The re-run without them passed.)
- Found and fixed through them: the first-sighting Alert lasted 0.39 s instead of 1.0 s (now 0.97–1.03 s), and the lane drone skipped a waypoint inside a cover barrier's NavMesh hole on every loop (moved; levels regenerated and re-baked: 0 errors, the same 79 warnings).
- Two independent code reviews of the new work, each finding checked by a sceptic:
  - Round 1 (5 areas) confirmed 20 findings, all fixed, and refuted 2. Among them: an AI leash loop from before this work (the leash is now measured from the unit's route; a returning unit ignores the player until it is back within 80 % of the leash, unit-tested), units attacking the player's body before respawn, a hit during Alert not shortening it, the recorder's UI clock, the photo framing and the trailer's fades.
  - Round 2 (the fixes and the new tools) confirmed 16 findings, all fixed. Among them: HUD and menu timers still ran on real time in recordings (UMG widgets ignore Slate's fixed delta in UE 5.8; they now use the game's step), a chase-speed check that could not fail, the QA's key presses counted as real input, station photos taken after the autopilot had walked on, and from before this work a hit that could leave the player "visible" behind walls.
- Portfolio: a 73 s gameplay trailer recorded from the running game at a fixed 30 fps step, 9 screenshots, a project overview and a technical breakdown ([docs/portfolio](portfolio/README.md)). The playable Shipping build is zipped locally: `Packaged/NEXUS_Win64_Shipping_2026-11-27.zip`, 279 MiB without the debug symbols, not uploaded. Extracted to a new folder, it played to the end screen twice.
- Regression on the final build (after both review rounds): compile 0 errors, 0 warnings; tests 7/7; headless autopilot PASS in 87.9 s; Win64 Shipping 718 packages, 0 errors, 0 warnings, 641 MiB; packaged autopilot PASS at 22.47 FPS; packaged UI flows `menus` 62/62, `replay` 18/18, `gameplay` 7/7 (its live gameplay checks 31/31); the extracted zip PASS at 23.18 and 23.12 FPS.

Completion pass (ADR-030), evidence ([TEST_PLAN](TEST_PLAN.md), section "Completion pass build"):
- Compile 0 errors, 0 warnings; tests 8/8 (new: the DPI render-scale rule); headless district autopilot and campaign PASS (5/5, 16/16 stations), with each sector's ambience loaded.
- UI flows in the editor and in Win64 Shipping: menus 67/67 (window and fullscreen), replay 24/24 (now also checking the best-time line), gameplay 31/31.
- Found and fixed through them: the pause menu's settings page reaching the HUD banner in fullscreen, and a first menu click that could reach the viewport instead of the button while it held the mouse capture (two one-off failures; every run after the fix passed).
- Packaged campaign 5/5 at 22.62 / 27.24 / 25.93 / 25.16 / 26.58 FPS on a quiet PC; an interleaved A/B against the 2026-11-29 build gave 22.00 / 22.09 against 22.02 / 22.07 FPS (no change).
- Player zip `Packaged/NEXUS_Win64_Shipping_2026-12-01.zip`: 365.4 MiB, campaign PASS 5/5 from a freshly extracted folder.
- Not seen or felt: the suit-light flicker, the rotor spin-down and the rumble (they ran without errors; no capture was taken and no gamepad is connected). The DPI rule ran only at 100 % (the display was at 96 DPI that day); its 125 % case is covered by the automation test.

## Optional expansion (not started)
- [ ] Heavy security mech mini-boss
- [ ] Q/R energy abilities
- [ ] Cloth cape
- [ ] Mid-run checkpoint save/load. Settings persistence is done.
- [ ] Minimap
- [ ] Lumen tier for discrete GPUs

## Known limitations
- **Editor-only overlay in captures:** the first run after a content rebuild shows "Preparing Mesh Distance Fields / Cards" while the editor compiles the new meshes. Packaged builds are cooked, so it does not appear there.
- **Combat clipping (checked again 2026-11-29 on the Blender characters):** no clipping was seen in the 20 pose-stage shots or in the Blender renders of eight of the game's animations. The armour is now part of the skinned mesh, so the earlier per-piece overlap count no longer applies; the check is visual ([captures/2026-11-29_blender_characters](art/captures/2026-11-29_blender_characters/README.md)).
- **Packaged warm-up:** on this GPU the pipelines compile at every launch, because the 2020 driver keeps no cache between runs. The first menu waits about 7–13 s for its live scene (7.0–8.7 s in the final build's packaged runs, 11–13 s after the polish pass, 8.4–10 s before it). On the first launch from a freshly extracted folder it ran to its 30 s limit, then continued normally; the next launch took 7.0 s. First-access file scanning is a likely cause, not confirmed. Since ADR-022 the menu shows a real still of its scene during the wait instead of black, and its buttons work throughout. A newer driver (needs approval) might shorten the wait.
- **Reflection grain (since ADR-022):** some newly lit azure rings show as grainy screen-space reflections on glossy surfaces at this GPU's reflection quality. The clearest case is a line at the reactor drum's foot at full power; it also shows on a few wet plaza tiles and, faintly, on the menu floor.
- **Facade grid:** the bay grid is world-aligned, so a narrow tower face can end in a cut bay or show a blank strip beside its light strip.
- **Performance headroom:** the rendered run is about 21 FPS at 720p Epic on the UHD 630 (21.09 FPS on 2026-11-27, on the build before the polish pass's last two material tweaks). SSR is still the largest pass (about 5–7 ms). `r.SSR.Quality=2` would save about 5.4 ms at the cost of glossy reflections (ADR-018); a lower quality preset could use it.
- **Intermittent GPU hang:** 2 rendered runs on 2026-11-26 stopped with `DXGI_ERROR_DEVICE_HUNG`: one rendered autopilot run during Phase A, and 1 of 4 district capture runs during Phase C. Every Phase B and Phase C rendered autopilot run passed.
  - Both happened right after a screenshot capture. The first was in the TAA pass; the second left only an `EndDrawingViewport` breadcrumb.
  - Setup: Intel UHD 630, driver 26.20.100.7642 (2020), over Remote Desktop.
  - Reruns passed both times. A newer Intel driver may fix it; installing one needs the user's approval.
- **Art fidelity:** the hero and the robot are Blender-built skinned meshes (ADR-028), modelled by scripts on the UE5 mannequin's skeleton and proportions, with baked occlusion and edge masks. They are not hand-sculpted or hand-textured, they use the template's animation set, and the hero has no cape. The drone is still a Geometry Script assembly. Any of them can be replaced through `DA_NexusGame` without code changes ([MODEL_BRIEFS.md](MODEL_BRIEFS.md)).
- **Combat style:** energy-gauntlet melee instead of the concept's sword, because no sword animation set is available.
- **Integrated GPU:** this GPU rules out Nanite, Lumen and Virtual Shadow Maps. Lighting is baked with Lightmass.
- **High-DPI displays (decided 2026-12-01, ADR-030):** the game is DPI-aware, so menus and text are drawn at the display's native resolution. In fullscreen the 3D scene renders at the quality preset's percentage divided by the DPI scale (1536×864 at Epic on this 1920×1080 display at 125 %, as before), and the temporal upscaler fills the native frame, so the 3D pixel count is unchanged. A window is now sized in physical pixels: a 1280×720 window looks smaller on a 125 % display than it used to. Tested only at 100 % (the dev PC's Remote Desktop session ran at 96 DPI on 2026-12-01), where nothing changes; the rule is covered by an automation test, but the 125 % path has not run on a real high-DPI display.
- **Menu QA uses synthetic input:** it enters Slate where Windows input enters, but no physical mouse or gamepad was used, and no gamepad is connected to this PC.
- **Control feel:** measured, not felt. Since 2026-12-01 the gameplay QA measures movement, jump, dodge, wall contact and camera through the game's input route (T04, ADR-031); it found and fixed an 8.7 m dodge. How the controls and the difficulty feel to a person has not been tested with a player.
- **Mission length:** a first-time player is estimated at roughly 6–10 minutes. This has not been measured with real players.
- **Live checks teleport the player** between set-ups and press keys synthetically; they verify the systems, not how the game feels to play (that is T04).
- **Trailer and stills come from the editor's game mode** at native 1920×1080. The trailer (recorded again on 2026-12-01 from the final build, ADR-031) is played by the autopilot, as its capture notes say; the closing card credits the creator and makes no claim about who played. Nobody listened to its soundtrack: the ambiences and levels were checked against the game's sound log and by measurement.
- **The locked gateway's barrier stops the drone's laser but not its sight:** a player behind it can be seen but not hit. It only protects the player, so it is kept.
