# NEXUS: Beyond the Future — project overview

**A game by Sude Karatas.**

A third-person sci-fi action game in **Unreal Engine 5.8**: a five-sector campaign that grew out of a vertical slice, built in C++ with fully scripted content, and tested end to end, including the packaged Windows build.

[![Gameplay trailer: the hero at the open gateway](trailer_poster.jpg)](NEXUS_Trailer.mp4)

**[Gameplay trailer](NEXUS_Trailer.mp4)** (102 s, 1920×1080, 30 fps, 68 MB): all five sectors with the Blender-built hero and combat robot, from the main menu to the final screen, recorded from the final build (2026-12-01). Real gameplay from the running game: Unreal Engine rendered every frame during one campaign playthrough by the project's autopilot, recorded at a fixed 30 fps game step ([capture notes](../art/captures/2026-12-01_final_trailer/README.md)). The soundtrack is the game's own music, sound effects and each sector's ambience, placed at the frames where they played.

## The slice

You arrive in an abandoned research district whose power grid has failed. A security AI still runs its drones and combat robots. A briefing terminal explains the job: restore three power stations, then walk through the reawakened gateway. The mission has a beginning, a middle and an end: main menu, briefing, three objectives under watch, an unlock sequence, an ending cinematic and an end screen with stats, plus pause, restart and return to menu.

| | | |
|---|---|---|
| ![Arrival](screenshots/01_Arrival.jpg)<br>Arrival: the district under its gas giant | ![The hero at the briefing terminal](screenshots/02_Hero_At_The_Terminal.jpg)<br>The hero at the briefing terminal | ![Interaction prompt at a power station](screenshots/03_Station_Prompt_HUD.jpg)<br>A power station and its prompt (HUD) |
| ![A power station on the mezzanine, the locked gateway behind](screenshots/04_Station_And_Locked_Gateway.jpg)<br>A power station on the mezzanine; the locked gateway behind | ![A drone firing its laser](screenshots/05_Drone_Laser.jpg)<br>A security drone fires its telegraphed laser | ![Melee against a drone](screenshots/06_Drone_Melee.jpg)<br>Fighting back: energy-gauntlet melee |
| ![Fighting a combat robot](screenshots/07_Robot_Fight_HUD.jpg)<br>A combat robot as the grid comes back (HUD) | ![The open gateway](screenshots/08_Gateway_Open.jpg)<br>The gateway, open | ![Mission complete](screenshots/09_Mission_Complete.jpg)<br>The end screen |

Stills 1, 2, 4, 5, 6 and 8 are photo-mode frames from a real playthrough: time frozen, the HUD hidden, a camera framed on the player and the subject, rendered at 1920×1080. Stills 3, 7 and 9 are frames of the first trailer's capture, with the game's HUD.

## The campaign (2026-11-28)

The slice grew into five sectors played in order: **Research District**, **Foundry Yards**, **Skybridge Transit**, **Cryo Archive** and **Nexus Core**. Each sector is a large elevated megastructure (up to 422 × 260 m) with its own stations, security and gateway, built by the same scripts from one kit plus new props. Progress is saved (CONTINUE, NEW GAME, SELECT SECTOR), each gateway leads to a SECTOR SECURED screen and NEXT SECTOR, and the last one ends the game with the run's totals. The planet is a generated terrestrial world with clouds, oceans, ice and city lights, and the characters wear a textured suit and armour with a real helmet ([ADR-024 to ADR-026](../ARCHITECTURE_DECISIONS.md)).

| | | |
|---|---|---|
| ![Foundry Yards: the gantry](screenshots/campaign/10_Foundry_Gantry.jpg)<br>Foundry Yards: the 134 m gantry | ![Foundry Yards: the gateway under the planet](screenshots/campaign/11_Foundry_Gateway_Planet.jpg)<br>Foundry Yards: the gateway plaza | ![Skybridge Transit: spans over the void](screenshots/campaign/12_Skybridge_Spans.jpg)<br>Skybridge Transit: spans on pylons over the city |
| ![Skybridge Transit: the first span](screenshots/campaign/13_Skybridge_First_Span.jpg)<br>Skybridge Transit: the first span | ![Cryo Archive: Hall A](screenshots/campaign/14_Cryo_Hall.jpg)<br>Cryo Archive: Hall A | ![Cryo Archive: the courtyard and the planet](screenshots/campaign/15_Cryo_Courtyard_Planet.jpg)<br>Cryo Archive: the courtyard |
| ![Nexus Core: the last gateway](screenshots/campaign/16_Core_Gateway.jpg)<br>Nexus Core: the last gateway | ![Nexus Core: vista](screenshots/campaign/17_Core_Vista.jpg)<br>Nexus Core: the core and its decks | ![The hero: suit and helmet](screenshots/campaign/18_Hero_Suit_And_Helmet.jpg)<br>The hero: suit material and armour |
| ![The helmet](screenshots/campaign/19_Hero_Helmet.jpg)<br>Helmet version 3 | ![The combat robot](screenshots/campaign/20_Robot.jpg)<br>The combat robot | |

These are in-engine renders from the sectors' review cameras (1600×900, Production lighting). Stills 1–9 above show the first sector before the campaign art pass. The trailer shows the five-sector campaign; it was re-recorded after the Blender characters went in, so it shows them.

## The characters in Blender (2026-11-29)

The hero and the combat robot are modelled in **Blender 5.2** by scripts and skinned to the UE5 mannequin skeleton, so every template animation plays on them. The hero wears 118 armour plates fitted to the body under a full helmet: navy dome, silver faceplate, black visor with the azure V. The robot is 127 rigid machine parts with articulated fingers. Both use baked occlusion and edge-wear masks ([ADR-028](../ARCHITECTURE_DECISIONS.md), [captures](../art/captures/2026-11-29_blender_characters/README.md)).

| | | |
|---|---|---|
| ![The hero: suit and armour](screenshots/campaign/21_Hero_Blender_Suit.jpg)<br>The hero: armour and undersuit | ![The helmet](screenshots/campaign/22_Hero_Blender_Helmet.jpg)<br>The helmet | ![The combat robot](screenshots/campaign/23_Robot_Blender.jpg)<br>The combat robot |


## Features

- **Third-person hero:** orbit camera, sprint, a dodge with brief invulnerability, energy-gauntlet melee (a three-hit combo and a charged strike), hit reactions, health regeneration, checkpoint respawn.
- **Interaction:** a timer-based scanner (reach, facing, line of sight) with a context prompt; stations activate exactly once.
- **Objectives:** one owner of mission state; idempotent reports; the HUD, gateway and hub reactor react to events and never poll.
- **Security AI:** one shared state machine for drones and robots (patrol, alert, pursue, attack, search, return) with visible telegraphs, a dodgeable drone laser, stall recovery and a leash.
- **Gateway and ending:** locked until every station of the sector is online, an unlock sequence, a scripted ending, then SECTOR SECURED or, after the last sector, the end screen with the run's totals.
- **Campaign:** five sectors in order, saved progress and best times (each sector's result screen shows the best to beat), sector select, a title card while a sector loads, and an ambience of its own in every sector: foundry machinery, high-altitude wind, the archive's coolant hiss, the core's pulse.
- **Difficulty:** Easy, Medium and Hard. The hero's integrity (16 / 10 / 6), regeneration and strike power change, and so do the security units' sight, attack rate and toughness; no level shortens the telegraphs (Easy lengthens them), so Hard is harder, never less readable. Best times are kept per difficulty.
- **UI:** main menu, settings (saved), controls, pause (with the sector and the current objective), HUD and end screen, all built in C++; keyboard, mouse and gamepad (with rumble) through Enhanced Input. On high-DPI displays the menus are drawn at native resolution while the 3D keeps its pixel budget.
- **Look:** white-and-azure megastructures over a city at night: modular kit, power stations, a skyline with a 280 m spire, a generated terrestrial planet with clouds, oceans and city lights, a star field with a Milky Way, containers, cranes, tanks, cryo pods. Every mesh, material and texture is generated by script.

## Built and verified

| | |
|---|---|
| Engine | Unreal Engine 5.8.3, C++ gameplay, data-only Blueprints |
| Target PC | Intel UHD 630 (Shader Model 5): baked Lightmass lighting; no Nanite, Lumen or Virtual Shadow Maps on this hardware |
| Performance | packaged Shipping build, 1280×720 at Epic settings, measured over whole playthroughs on that PC: 20.5–23.3 FPS in the district and 24.6–28.1 FPS in the four larger sectors (two full campaign runs) |
| Automated checks | 8 automation tests; an autopilot that plays a sector or the whole campaign end to end (5/5 sectors, 16/16 stations, in the editor and in Shipping); a UI driver that presses every menu button by mouse, keyboard and gamepad (67/67 and 24/24 steps, including sector select, CONTINUE and the best-time line, in a window and in fullscreen); live gameplay checks of the interaction prompt and the AI (31/31 steps) |
| Packaging | Win64 Shipping, tested from launch through all five sectors to the final end screen, also from the extracted player zip |
| Tools | C++, editor Python with Geometry Script (meshes, materials, levels), PowerShell build commands, Python (numpy, Pillow) for the generated planet, star and detail textures, the icon and the trailer edit, ffmpeg, Git with LFS |

Details: [technical breakdown](TECHNICAL_BREAKDOWN.md) · [test plan and results](../TEST_PLAN.md) · [architecture decisions](../ARCHITECTURE_DECISIONS.md) · [status](../IMPLEMENTATION_STATUS.md)

## Role

Created by **Sude Karatas**: concept, scope, art direction, references and approvals. Implementation: built with Claude Code, Anthropic's AI coding agent, working in the owner's repository: the C++ gameplay code, the scripted content and levels, the build, QA and capture tools, and the documentation. Every result on this page was checked by the automated tests, the autopilot and the in-engine captures listed in the test plan.

## Assets and licences

The UE5 mannequins and their animations (the hero's undersuit is the mannequin body under the project's own armour), the combat template code and montages, the Niagara hit effect and the life bar widget come from Epic Games' UE 5.8 templates (Unreal Engine EULA). Everything else is original to the project: meshes, materials, levels, audio, UI and gameplay code. No marketplace, Fab, Megascans or downloaded assets. The trailer's soundtrack is the game's own synthesised music and sound effects. Full list: [ASSET_REGISTER.md](../ASSET_REGISTER.md).

## Known limitations

- **Art fidelity:** the hero and the robot are Blender-built skinned meshes made by scripts on the UE5 mannequin's skeleton and proportions, not hand-sculpted or hand-textured, and they use the template's animation set. The hero has no cape, and the drone is still a Geometry Script assembly.
- **Sectors:** built from the slice's kit and new primitive props, not hand-modelled environments; the planet's clouds are generated noise rather than real weather systems.
- **Hardware:** tuned for an integrated GPU, so reflections, lighting and frame rate are budgeted for it; on this PC the packaged game compiles its pipelines at each launch (about 7–13 s, covered by a still of the menu scene; on the first launch from a freshly extracted folder it ran to its 30 s limit). Later sectors then open in about 0.5 s.
- **Not measured with players:** movement, jumps, dodges, collision and the camera are measured by the automated checks, but how the controls and the difficulty feel has not been tested with players. The autopilot needs about 14 minutes for the whole campaign; a first-time player will take longer.
- **Combat style:** energy-gauntlet melee instead of the concepts' sword, because no sword animation set is available.

## Roadmap

Optional next steps, none started: a heavy mech mini-boss, Q/R energy abilities, a cloth cape, mid-run checkpoint saves, a minimap, and a Lumen tier for discrete GPUs. The character designs were locked on 2026-12-01; next for them: a cloth cape and hand-authored texture passes.
