# Packaged Win64 Shipping build: end-to-end run (2026-11-26)

Real frames from the packaged **Shipping** build (`Nexus.ps1 package`, then `Nexus.ps1 package-test`) on the development PC: Intel UHD 630, SM5, over Remote Desktop. No editor was involved.

## How the run works
- Shipping ignores a map given on the command line; that is an engine rule (see ADR-020). So the build starts the way a player starts it, in the main menu.
- With `-NexusAutopilot`, the menu waits for its warm-up gate, takes a screenshot and presses **Start Mission** through the same handler the button uses. The autopilot then plays the mission.
- Shipping writes no log. The game writes two files instead, both copied here from the passing run:
  - `BootTrace.txt`: timestamped boot, map loads, warm-up gates and the verdict.
  - `AutopilotResult.txt`: the result, timings, frame count and average FPS.

## Result
**PASS**, in two consecutive runs of the same build:

| | Run 1 | Run 2 (files in this folder) |
|---|---|---|
| Process run time | 125 s | 113 s |
| Menu warm-up gate | 8.5 s | 8.5 s |
| District loaded at | 14.9 s | 14.5 s |
| District warm-up gate | 0.5 s (the menu already compiled the shared pipelines) | 0.5 s |
| Mission time | 80.4 s | 84.1 s |
| Average FPS during the mission | 22.49 | 22.78 |

The FPS is the autopilot's own count (frames divided by real seconds). The editor runs use the engine's FPS chart, which Shipping does not include, so the two numbers are close but not measured the same way.

| File | Shows |
|---|---|
| `Shipping_MainMenu.png` | Main menu with the full 3D backdrop, captured by the autopilot just before it pressed Start Mission |
| `Shipping_Arrival.png` | The first gameplay frame: arrival platform, HUD, objective 0/3 |
| `Shipping_Midrun.png` | A power station being activated mid-run (objective 2/3, security alert active) |
| `Shipping_GatewayOpen.png` | The hero entering the open gateway |
| `Shipping_EndScreen.png` | End screen: MISSION COMPLETE / SIGNAL RESTORED with the mission stats |
| `BeforeAfter_PackagedMenu.png` | The bug this test found, the diagnosis, and the fix (below) |

## Bug found by this test: empty world for about 10 s after each map load
- **Symptom:**
  - The first packaged menu showed only fog colour behind the UI.
  - With fog off, the frame was black: no geometry was drawn at all.
  - The editor never showed this.
- **Cause:** in packaged UE 5.8 builds, an object is only created for rendering once its pipeline states (PSOs) are compiled. On this GPU that takes 8–10 s after a map load.
  - The showcase director logged how many visible objects had actually been drawn: 0 of 128 at 4 s and 73 at 21 s on the menu; 0 of 582 at 6 s and 178 at 12.5 s on the district.
  - In the editor the pipelines are already cached.
- **Fix:** `UNexusWarmupComponent` (ADR-020).
  - It holds the screen black until the pipeline queue has been empty for 0.5 s (30 s cap), then fades in.
  - The gameplay map is paused meanwhile, and the intro title waits for the fade-in.
  - The menu UI stays usable during the wait.
- `BeforeAfter_PackagedMenu.png` shows the bug and the diagnosis from the Development package (Shipping looked the same), and the fixed Shipping menu.

## Known limits
- The first menu after launch is black behind the UI for about 8.5 s on this GPU while pipelines compile. It happens on every launch, because the 2020 driver does not keep its pipeline cache between runs. A bundled pipeline cache, or a newer driver, could shorten it; the driver update needs approval.
- Only the Start Mission button is pressed automatically. Settings, Controls, Quit and the pause menu buttons still need a human pass (TEST_PLAN T02, T15, T16).
