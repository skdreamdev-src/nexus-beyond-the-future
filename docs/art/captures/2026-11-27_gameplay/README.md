# Live gameplay checks, trailer and stills (2026-11-27)

The evidence for ADR-023. The pictures are in-engine renders from UE 5.8.3 on the development PC (Intel UHD 630, SM5, over Remote Desktop); none are concept images. The portfolio itself is in [docs/portfolio](../../../portfolio/README.md).

All files here come from the final build, after both code-review rounds.

## Live gameplay checks (T05–T07, T11–T13)

`Nexus.ps1 gameplaytest` (editor game mode), `gameplaytest visual` (rendered, with screenshots) and `package-test gameplay` (the Win64 Shipping build, started from its menu by the UI flow driver). The final build passed all 31 steps in all 5 runs:

| File | Run | Result | Key route |
|---|---|---|---|
| `GameplayQA_headless_1.txt`, `_2`, `_3` | editor, no rendering | PASS 31/31 each | game viewport client (no drawn viewport) |
| `GameplayQA_rendered.txt` | editor, 1280×720 window | PASS 31/31 | Slate, to the focused game viewport |
| `GameplayQA_Shipping.txt`, `UIFlowResult_Shipping_gameplay.txt` | Win64 Shipping | PASS 31/31; UI flow 7/7 (menu, START MISSION, the checks, pause, quit); no input from the desktop | Slate |

Measured ranges over the 5 runs:
- **T05 prompt:** shown when facing a station in reach; hidden facing away, behind a dropped wall, 547 cm from the focus point (reach 240 cm) and after use; the briefing terminal likewise.
- **T06/T07 key:** E takes the station from 0/3 to 1/3; a second press leaves 1/3.
- **T11 patrol:** full loops in 23.4–23.5 s (hub robot), 43.7 s (lane drone) and 50.4–50.5 s (plaza drone), each waypoint reached within 106 cm and in order; the bay guard holds its post.
- **T11 stall recovery:** walls dropped around the lane drone's front (the NavMesh does not know them): it stalls 0.8–0.9 s later, aborts 3 blocked moves (the first 2.5–2.6 s into the stall) and reaches a waypoint it can get to 7.9–8.1 s later.
- **T12 detection and fairness:**
  - not seen 7 m behind the drone, or through a wall 9–12 m ahead; seen 0.04–0.08 s after the wall goes;
  - Alert lasts 0.97–1.03 s (setting 1.0 s);
  - the laser fires 1.10–1.11 s after Attack begins; a player standing still is hit (HP 10 → 9);
  - a 3.5 m sidestep 0.85–0.88 s into the charge (inside the 0.4 s aim lock) makes the shot miss;
  - from 16–19 m in clear view the drone chases at 430 cm/s at most (measured), slower than the player's jog (450) and sprint (680).
- **T13 search and return:**
  - a wall cuts the drone's view and it loses sight 0.02–0.04 s later; its last known position is where the player stood (0 cm off);
  - the player gets away, and Search starts 1.47–1.61 s after the wall (grace 1.5 s, checked every 0.1 s);
  - it searches 6.1 s within 122–124 cm of that spot, returns to its route in 4.3–4.4 s and reaches its next waypoint 12.9–13.0 s later.

Screenshots from the rendered run:

| File | Shows |
|---|---|
| `QA_T05_PromptShown.jpg` | the prompt "Activate Power Station ALPHA" in reach |
| `QA_T05_WallHidesPrompt.jpg` | the same spot with a wall (an invisible collider) between the player and the station: no prompt |
| `QA_T06_StationActive.jpg` | the station after the E key: active, no prompt |
| `QA_T12_DroneAlert.jpg` | the drone spots the player once the wall is gone: "SECURITY ALERT: DETECTED" |

**A disturbed run, kept for the record:** `UIFlowResult_Shipping_gameplay_disturbed.txt`. The first packaged gameplay run on the final build failed 29/31. Its input watcher logged 130 real inputs from the desktop: someone was playing in the game window (WASD, mouse clicks, E and Space from 35 s on). The hub robot was destroyed during the patrol check, and the player moved during the laser charge, so the shot missed. The re-run with no desktop input passed 31/31 (the files above). The first replay run also logged one desktop mouse click and passed; its clean re-run is the file below.

**Found and fixed through these checks** (ADR-023):
- **First-sighting alert:** it lasted 0.39 s instead of 1.0 s. This was measured in a run before the fix; that run's result file and log were overwritten by later runs.
- **Lane drone waypoint:** the drone skipped its second waypoint on every loop (8 "unreachable, skipping" warnings in one run before the fix). That waypoint lay inside a cover barrier's NavMesh hole.

Two rounds of code review then found five more AI issues: a leash loop, units attacking the player's body before respawn, a hit during Alert not shortening it, sightings ignored on the way home still counting as awareness, and (from before this work) a hit that could leave the player "visible" behind walls. All five are fixed, and the leash rule has unit-test assertions.

## Regression on the final build

| File | Check | Result |
|---|---|---|
| (log) | automation tests | 7/7 pass |
| `AutopilotResult_headless.txt` | headless autopilot | PASS in 87.9 s; no skipped waypoint. One stalled move aborted (the hub robot during a search) and recovered, as designed |
| `Package_Summary.txt` | Win64 Shipping package | 718 packages, 0 errors, 0 warnings, 641 MiB (with the 223 MiB debug-symbol file) |
| `AutopilotResult_Shipping.txt`, `BootTrace_Shipping_autopilot.txt` | packaged autopilot | PASS at 22.47 FPS (1,944 frames in 86.5 s); menu warm-up 8.3 s with the backdrop |
| `UIFlowResult_Shipping_menus.txt` | packaged menus | PASS 62/62 |
| `UIFlowResult_Shipping_replay.txt` | packaged replay | PASS 18/18 |
| `Zip_Check.txt` | the player zip (`Packaged/NEXUS_Win64_Shipping_2026-11-27.zip`, 279 MiB, not in git) extracted to a new folder and launched twice | PASS both times, at 23.18 and 23.12 FPS. On the first launch the menu warm-up ran to its 30 s limit with the backdrop shown, then continued normally; on the second it took 7.0 s |

## Trailer and stills

| File | Shows |
|---|---|
| `Record_Summary.txt` | the capture behind the trailer: 3,059 of 3,059 frames at 1920×1080, none skipped, a fixed 30 fps step, 102.0 s of game time recorded in 223 s. The raw capture (1.6 GB: the frames, `frames.csv`, `sounds.csv`) is kept on the development PC in `RawCaptures/2026-11-27_trailer_capture/`, which git ignores; `RawCaptures/README.txt` there gives the command to re-cut the trailer |
| `Trailer_Plan.txt` | the 11 beats of the cut (`Scripts/Video/trailer_cut.json`) and where each sits in the 72.8 s trailer |
| `Trailer_ContactSheet.jpg` | one frame per second of the finished trailer |
| `Trailer_AudioLevels.txt` | the rebuilt soundtrack: peak −1.0 dBFS, RMS −15.7 dBFS, left and right within 0.1 dB; it starts and ends in silence |
| `Photos_Run.txt` | the photo run: 10 stills, the camera each one used, and the autopilot's PASS |

In the recording, HUD banners run in game time: "POWER GRID RESTORED", a 5 s banner, is on screen from 57.5 s to about 62 s of the capture. Before the round-2 fix it lasted 2.1 s of game time.

The recording ran in the editor's game mode with DPI awareness switched on for that process, so the frames are native 1920×1080. Shipping builds cannot take that switch from the command line, and the project's DPI setting is still the owner's decision. The trailer and photo runs were played by the project's autopilot. (The trailer's closing card said so until 2026-11-28; it now carries the creator credit, "A game by Sude Karatas", and no claim about who played.)

## Limits
- **Teleports:** the checks move the player by teleporting between set-ups; they do not walk.
- **Laser line:** the locked gateway's barrier stops the drone's laser but not its sight, so spots behind it are not used for the laser checks.
- **Movement feel:** T04 (movement, camera and jump feel) still needs a person at the PC.
