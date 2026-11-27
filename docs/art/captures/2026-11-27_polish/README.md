# Polish pass: planet, facades, portal, halo, material-ID fixes, icon, warm-up backdrop (2026-11-27)

The screenshots are real in-engine renders from UE 5.8.3 on the development PC: Intel UHD 630, SM5, over Remote Desktop. None of them are concept images. The two icon images are not renders: `Icon_Preview.png` is the sheet that `Scripts/Art/make_icon.py` draws, and `Icon_FromPackagedExe.png` shows the icons Windows extracts from the packaged executables. What changed and why: ADR-022.

- **"Before" (district and menu):** the build at commit 55a690c, captured the same day with the same cameras (1600×900).
- **"Before" (showcase stage):** the Phase A, B or C captures of 2026-11-26. Other changes happened after some of them (for example, the Phase A robot was version 1). Only the differences named below come from this pass.
- **"After":** the final build of this pass.

## District and menu

| File | What to check |
|---|---|
| `Compare_Shot_17_SpireHalo.png` | Plaza toward the spire.<br>**Planet:** was a flat navy disc; now a lit gas giant with bands, two storm ovals and an atmosphere rim.<br>**Portal (locked):** the city no longer shows through. It is a dark amber vortex with sparks and a warm core.<br>**Halo:** the ring body keeps its pale slate tone (a white panel, unlit from below at night) and now has deep-azure trim and a row of lights |
| `Compare_Shot_11_GatewayStairs.png` | The locked portal close up. Before, the spire showed through a pale blob |
| `Compare_Shot_09_Gateway.png` | The gate from the side, with the halo's light modules and strut strips |
| `Compare_Shot_10_Vista.png` | Arrival vista: facades with glass ribbons instead of black squares, and the towers' azure deck rings (material-ID fix) |
| `Compare_Shot_14_ArrivalStreet.png` | The player's first view: the planet's lit face, the facility's balcony rings, the platform's azure rim (material-ID fix) |
| `Compare_Shot_16_BackdropNorth.png` | Research facility: glazing, piers, plant floors, balcony rings |
| `Compare_Shot_06_Lane.png` | Facades at many distances. Thin lines keep their average tone instead of turning to noise |
| `Compare_Shot_13_HubReactor.png` | Hub reactor (dormant). The dais lip lights are lit now. Its halo rings show graphite rims and azure inner edges, so they read darker from below than before |
| `Compare_Shot_00_MainMenu.png` | Main menu: the open portal is an azure vortex with a hot core. The planet is no longer in the menu map |

Detail crops:
- `Detail_Planet.png` and `Detail_Halo.png`: 2×.
- `Detail_Facade.png`: about 1.8× (2×, capped at 900 px wide).
- `Detail_PortalLocked.png`: a wider crop, shown at about 0.9×.
- `Detail_PortalOpen.png`: from the 1920×1080 menu frame.

## Material-ID fixes on the showcase stage
Two content-build bugs gave parts the wrong material from the first generated content on, before Phase A. Every torus was built in slot 0, and so was every bevel chamfer (ADR-022).

| File | What changed |
|---|---|
| `Compare_Reactor_ThreeQuarter.png` | Reactor at full power. The dais lip lights, the collar ring and the crown ring now glow, and the halo rings get their graphite rims and azure inner edges |
| `Compare_Props_PanelCrates.png` | **Supply box** (centre): its steel lid band and end handles are fully steel; their chamfers were graphite. **Long crate** (sliver at the left edge): the corner caps are fully steel; their chamfers were navy |
| `Compare_Drone_Front.png`, `Compare_Drone_ThreeQuarter.png` | Drone: steel lens lip and equator seam, fully white arm caps, graphite inner rotor ring and rotor hub |
| `Drone_Front.png`, `Drone_Side.png`, `Drone_ThreeQuarter.png` | Refreshed drone turnarounds for the design review (B4). The hero and the robot were not affected |

## Warm-up backdrop and icon (Win64 Shipping)

| File | Shows |
|---|---|
| `Shipping_MenuWarmup.png` | 7.5 s after launch, while the pipelines are still compiling. The menu stands on the still of its own scene; before this pass, this frame was black behind the buttons |
| `Shipping_MenuLive.png` | 2 s after the warm-up gate opened: the live scene after the cross-fade. The camera has started its slow drift |
| `Icon_Preview.png` | `Build/Windows/Application.ico` at every size. 16–32 px use a simplified drawing |
| `Icon_FromPackagedExe.png` | Left: the icon's 32 px frame. Middle and right: the icons Windows extracts from `Nexus.exe` and `Nexus-Win64-Shipping.exe`. They match pixel for pixel |
| `BootTrace_Shipping_autopilot.txt`, `BootTrace_Shipping_menus.txt` | `menu warm-up backdrop shown for 12.7 s, cross-fading to the live scene` (autopilot launch) and 12.1 s (menus launch), plus the warm-up gate times |

## Numbers

| Check | Result |
|---|---|
| Compile, content build, bake | 0 errors. The content build reports 0 parts with a wrong material ID. The bake has the same 79 warnings as before: 36 lightmap-UV overlaps on the wall and stair modules, 42 film-grain texture notices and 1 Lightmass quality-level notice |
| Automation tests | 7/7 |
| Headless autopilot | PASS in 88.1 s |
| UI flows, editor | `menus` 62/62, `replay` 18/18 (`UIFlowResult_Editor_*.txt`) |
| UI flows, Win64 Shipping | `menus` 62/62, `replay` 18/18 (`UIFlowResult_Shipping_*.txt`) |
| GPU perf probe, same 9 views, same day | 36.71 ms before, **36.25 ms** after, within the probe's noise (`PerfProbe_BeforeAfter.txt`) |
| Rendered autopilot (editor FPS chart) | **21.09 FPS** on the build before the last two material tweaks (game thread 7.25 ms). The final build's runs (21.24 and 20.59 FPS) overlapped heavy CPU load from other applications, so they are not comparable (`FPSCharts.txt`). For reference: 21.68 FPS on 2026-11-26. No same-day rendered baseline was run |
| Win64 Shipping | 718 packages, 0 errors, 0 warnings, 640 MB. Autopilot PASS at **22.69 FPS**, the autopilot's own count (`AutopilotResult_Shipping.txt`) |
| Menu warm-up, Shipping | 11.2, 12.1 and 12.7 s in 3 launches (3,286–3,326 pipeline requests). Before this pass: 8.4–10.0 s in 5 launches (2,992–3,157 requests in the 2 traced ones). The backdrop covers it, and the menu works during it |

## Reviews
- **Code review:** 9 agents, each finding checked by an independent sceptic.
  - Five findings were confirmed and fixed:
    - the swirl phase jumped while the gateway unlocked;
    - fill-scaling would mis-frame the backdrop on wide screens;
    - the facade's line filtering widened lines with distance;
    - the icon's block tilt was mirrored;
    - two code comments repeated the halo misdiagnosis.
  - One finding was refuted with measurements: a shader-cost estimate. The base pass at the arrival view measured 5.34 ms before and 5.36 ms after.
- **Capture review, round 1:** 4 reviewers, findings checked by hand. All of these were fixed, except the plaza-floor grain, which was only reduced:
  - city flecks at the portal's soft edge;
  - a grey locked core;
  - a broad bright band inside the locked rim and a near-white open rim;
  - a flat neon halo underside, and the grainy reflections it left on the wet plaza floor;
  - a dashed reactor collar light;
  - a planet sliver in the menu's corner.
- **Capture review, round 2:** 25 agents with sceptics. It confirmed the other round 1 fixes. It also found that the halo's unlit underside now read navy, and that glossy surfaces near it reflected that dark underside: dotted seams on the gateway pylons, dots on the stair lips, blotchy floor tiles. A faint self-light on the halo body removed the navy and all three reflection artefacts; the final frames are clean there.
- **Capture review, round 3:** on the final build, with sceptics. It found only cosmetic items, all listed under Known limits below.
- **Docs check:** every number and claim in the changed docs was checked against the logs and result files, with sceptics. Its confirmed corrections were applied before the commit.

## Known limits (honest)
- **Warm-up:** the first menu warm-up after launch is about 3 s longer on average than before this pass (11.2–12.7 s against 8.4–10.0 s), because there are more pipelines and heavier shaders. A newer GPU driver might cache them between launches; installing one needs the user's approval.
- **Screen-space reflections:** the azure rings that now light up show as grainy reflections on some glossy surfaces at this GPU's reflection quality:
  - a line at the reactor drum foot (stage, full power);
  - a few wet plaza tiles;
  - faint blotches on the hub's railing glass;
  - a faint blue weave on the menu's floor grating right under the platform rim. A softer rim light reduced it, and it no longer reads as glitter at 1:1.

  Not from this pass: dark specks along a glossy floor panel's edge under the drone on the showcase stage.
- **Reactor collar light:** its upper edge against the white dais top has a broken 1-px seam of darker dots at some angles.
- **Halo body:** from below it reads pale slate grey, not white, because it is unlit there at night; it is trimmed in azure.
- **Facade grid:** the bay grid is world-aligned, so narrow faces can end in cut bays or a blank strip beside a light strip.
- **Locked core:** warm but dim; the gate still reads as locked.
- **Open portal rim:** a near-white hairline at 1080p. It was already there, with the same values, before this pass, so it does not come from the new vortex. Most likely it is the rotating inner rim light, which is not verified.
- **Motion:** shimmer and temporal noise were judged on still frames only. A human look in motion is still needed.
