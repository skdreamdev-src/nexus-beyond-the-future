# NEXUS: Beyond the Future

**A game by Sude Karatas.**

A third-person sci-fi action game in **Unreal Engine 5.8** (C++): a five-sector campaign that grew out of a vertical slice.

You arrive in an abandoned research district whose power grid has failed. A security AI called AEGIS still patrols it. In each of five sectors:

1. Restore the sector's power stations (three, four in the last).
2. Survive security drones and combat robots.
3. Walk through the reawakened gateway into the next sector.

The sectors: **Research District**, **Foundry Yards**, **Skybridge Transit**, **Cryo Archive** and **Nexus Core**. Each is an elevated megastructure above a city, from 168 × 110 m (the district) up to 422 × 260 m. Progress is saved: CONTINUE, NEW GAME, SELECT SECTOR ([ADR-024](docs/ARCHITECTURE_DECISIONS.md)).

![Arrival vista](docs/screenshots/Showcase_Shot_10_Vista.png)

**Portfolio:** [project overview](docs/portfolio/README.md), with the gameplay trailer and screenshots, and a [technical breakdown](docs/portfolio/TECHNICAL_BREAKDOWN.md).

## Features

- **Hero:** third-person movement and orbit camera, sprint, and a dodge with brief invulnerability. Combat is energy-gauntlet melee: a 3-hit combo and a charged strike. The hero has hit reactions, regenerates health out of combat, and respawns at the last checkpoint.
- **Interaction:** a component scans for interactables on a timer, not every frame, and checks facing direction and line of sight. A context prompt shows what you can use.
- **Objectives:** one world subsystem owns all mission progress. Reports are idempotent, so a node can never be counted twice. Progress moves through three stages: briefing, then 0/3 → 3/3 stations, then the gateway. The HUD and the gateway only listen to events and never poll.
- **Security AI:** drones and robots share one state machine with patrol, alert (a visible telegraph), pursue, attack, search and return. It recovers from path failures and stuck movement, and a leash keeps units near their area. The decision function is pure, so it is unit-tested.
  - **Drone:** hovers above its ground navigation path and fires a telegraphed laser. The aim tracks you, then locks for 0.4 s before firing, which gives you a fair window to dodge.
  - **Combat robot:** telegraphs each melee attack, then swings using the template's montages.
- **Campaign:** levels in order from Project Settings; a SECTOR SECURED screen with NEXT SECTOR and REPLAY SECTOR and the best time to beat; saved progress and best times; a title card while a sector loads; an ambience of its own in each sector.
- **Difficulty:** Easy, Medium and Hard in Settings. They set the hero's integrity (16 / 10 / 6), regeneration and strike power, and how far security units see, how often they attack and how much they can take. No level shortens the telegraphs: the warning before an attack is never shorter than on Medium (Easy lengthens it) and units never outrun the hero (ADR-032).
- **Planet and sky:** a generated terrestrial planet (continents, oceans, clouds, ice, city lights on the night side) lit with a real terminator and atmosphere, and a star field with a Milky Way; the sky follows the camera so it stays at infinity on large maps ([ADR-025](docs/ARCHITECTURE_DECISIONS.md)).
- **Characters:** the hero and the combat robot are modelled in **Blender** by scripts and skinned to the UE5 mannequin skeleton, so every template animation plays on them. The hero has 118 armour plates fitted to the body and a full helmet; the robot has 127 rigid machine parts with articulated fingers. Both use baked occlusion and edge-wear masks ([ADR-028](docs/ARCHITECTURE_DECISIONS.md)).
- **Gateway:** stays locked until every station in the sector is online. It then plays an unlock sequence: rings spin up, the portal ignites, the beacon turns cyan and the barrier drops. Walking in starts a scripted ending cinematic and the end screen with mission stats.
- **UI:** main menu, pause (with the sector and the current objective), settings, controls, HUD and end screen, all built in C++. Settings for volume, look sensitivity, invert Y, graphics quality and window mode apply immediately and are saved. On high-DPI displays the UI is drawn at native resolution, and in fullscreen the 3D keeps the pixel count of a DPI-unaware build (ADR-030). While the packaged game compiles its pipelines at launch, the menu shows a real capture of its own scene and then cross-fades to the live view.
- **Input:** Enhanced Input, keyboard/mouse and gamepad. See [docs/CONTROLS.md](docs/CONTROLS.md).
- **Tooling:**
  - automation tests
  - an end-to-end **autopilot** that plays a level, or the whole campaign through NEXT SECTOR, and reports PASS/FAIL
  - a **showcase director** that captures turnaround and portfolio screenshots
  - a **UI flow driver** that presses the menu buttons by mouse, keyboard and gamepad and checks each result (the settings panel is left with Escape or gamepad B, which run the same handler as its BACK button)
  - a **gameplay QA** that checks the interaction prompt and the live AI in the real district: patrols, detection, the laser's fairness, search and return, stall recovery
  - a **recorder** that saves every frame of a playthrough at a fixed 30 fps step for the trailer, and a **photo mode** for stills
  - a content-build check that every generated part carries the material slot it was built with
  - fully scripted content and level generation

## Requirements

- Windows 10/11, Unreal Engine **5.8**, Visual Studio 2022 Build Tools (MSVC 14.44.35211 or newer).
- Only to rebuild the characters: Blender **5.2 LTS** (portable is fine; `Nexus.ps1 blender` looks in `..\Tools\blender-5.2.5-windows-x64` or the path in `NEXUS_BLENDER`). The game builds and runs without it.
- Tuned for and tested on an Intel UHD 630 integrated GPU (Shader Model 5) with baked lighting. On this hardware Nanite, Lumen and Virtual Shadow Maps are not used ([ADR-003](docs/ARCHITECTURE_DECISIONS.md)).

## Build and run

```powershell
.\Scripts\Build\Nexus.ps1 compile     # build the editor target
.\Scripts\Build\Nexus.ps1 content     # (re)generate materials, meshes, audio, data asset
.\Scripts\Build\Nexus.ps1 levels [maps]  # (re)generate maps (all, or e.g. L_FoundryYards,L_NexusCore)
.\Scripts\Build\Nexus.ps1 bake [maps] [Preview|Production]  # lightmaps + reflection captures (default: every gameplay map)
.\Scripts\Build\Nexus.ps1 tests       # automation tests
.\Scripts\Build\Nexus.ps1 autopilot [map|campaign]  # headless end-to-end playthrough of a level or of all five sectors
.\Scripts\Build\Nexus.ps1 package     # Win64 Shipping build into Packaged/
.\Scripts\Build\Nexus.ps1 package-test  # run the Shipping build end to end (menu, mission, end screen); package-test campaign = all five sectors
.\Scripts\Build\Nexus.ps1 uitest menus    # press every menu button (mouse, keyboard, gamepad) and check each result; also: replay
.\Scripts\Build\Nexus.ps1 package-test menus fullscreen  # the same in the Shipping build, launched like a player (also: replay)
.\Scripts\Build\Nexus.ps1 showcase L_MainMenu "NexusShowcaseHighRes=1920x1080"  # menu still for the warm-up backdrop
.\Scripts\Build\Nexus.ps1 gameplaytest    # live gameplay checks in the district (also: gameplaytest visual; package-test gameplay)
.\Scripts\Build\Nexus.ps1 record <folder> # every frame of an autopilot playthrough at a fixed 30 fps step, with camera and sound logs
python -I Scripts\Video\retime_cut.py <old capture> <new capture> <old cut.json> <new cut.json> --sheet check.jpg  # move a cut onto a new capture
python -I Scripts\Video\make_trailer.py <folder> NEXUS_Trailer.mp4 --beats Scripts\Video\trailer_cut_final.json  # cut the trailer (beat times belong to one capture)
.\Scripts\Build\Nexus.ps1 photos          # photo-mode stills at story moments of an autopilot playthrough
python -I Scripts\Art\make_icon.py .   # draw Build/Windows/Application.ico from the gateway's layout
python -I Scripts\Art\make_planet.py .          # planet and star maps into SourceArt/Planet (committed; content imports them)
python -I Scripts\Art\make_detail_textures.py . # tileable detail maps into SourceArt/Textures
# Characters (ADR-028), in this order:
.\Scripts\Build\Nexus.ps1 py export_mannequin.py editor       # mannequin + animations to FBX (Saved/BlenderExchange)
.\Scripts\Build\Nexus.ps1 blender build_hero.py "export"      # also "preview front,threequarter,back,head" or "preview poses"
.\Scripts\Build\Nexus.ps1 blender build_robot.py "export"
.\Scripts\Build\Nexus.ps1 py import_characters.py             # Interchange import on SK_Mannequin + bone-by-bone check
.\Scripts\Build\Nexus.ps1 py build_characters.py              # masks, materials by slot, LODs, data asset, menu still
```

Open `Nexus.uproject` in UE 5.8 to edit. `L_MainMenu` is the game's start map; `L_ResearchDistrict` is the mission.

## Project layout

| Path | Contents |
|---|---|
| `Source/Nexus/Core` | Game mode, controllers, game instance (settings, flow), input, data asset, types |
| `Source/Nexus/Player` | `ANexusCharacter` |
| `Source/Nexus/Interaction` | Interactable interface and interaction component |
| `Source/Nexus/Objectives` | `UNexusObjectiveSubsystem` |
| `Source/Nexus/World` | Power node, gateway, terminals, checkpoints, patrol routes, powered lights |
| `Source/Nexus/AI` | AI state logic, security AI controller, drone, combat robot, encounter subsystem |
| `Source/Nexus/UI` | HUD and menus (UMG built in C++) |
| `Source/Nexus/Combat` | Combat interfaces and anim notifies (from the Epic template) |
| `Source/Nexus/Dev`, `Tests` | Autopilot, showcase director, UI flow driver, gameplay QA, recorder, photo director, automation tests |
| `Scripts/` | Editor Python (content/levels), Blender character builds (`Scripts/Blender`), audio synthesis, build commands, the icon and the trailer edit |
| `docs/` | Design docs, architecture decisions, status, test plan, asset register, model briefs |

## Credits and licensing

The UE5 mannequins, animations, the combat template code and its montages, the Niagara hit effect and the life bar widget come from Epic Games' UE 5.8 templates and are used under the Unreal Engine EULA. The hero's undersuit is the mannequin body under the project's own armour. Everything else is original to this project: meshes, materials, audio, levels, UI and gameplay code. See [docs/ASSET_REGISTER.md](docs/ASSET_REGISTER.md).
