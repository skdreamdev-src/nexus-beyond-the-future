# NEXUS: Beyond the Future — v1.1

**A game by Sude Karatas.** A third-person sci-fi action game made in Unreal Engine 5.8.

The power network of a futuristic city has failed, and its security AI still guards it. Across five sectors you restore the power stations, deal with security drones and combat robots, and open each sector's gateway: Research District, Foundry Yards, Skybridge Transit, Cryo Archive and Nexus Core.

**New in v1.1: difficulty levels.** Choose Easy, Medium or Hard in Settings (also from the pause menu; it applies at once):

| | Easy | Medium | Hard |
|---|---|---|---|
| Your integrity | 16 | 10 | 6 |
| Regeneration | sooner and faster | normal | later and slower |
| Your strikes | stronger (a drone falls in 2) | normal (3) | weaker (4) |
| Security units | see less far, attack less often, slower chase | as designed | see further, attack more often |

No level shortens the warnings before an attack (Easy lengthens them), so Hard is harder, never less readable. Best times are kept per difficulty.

[Gameplay trailer](https://github.com/skdreamdev-src/nexus-beyond-the-future/blob/main/docs/portfolio/NEXUS_Trailer.mp4) · [Project overview](https://github.com/skdreamdev-src/nexus-beyond-the-future/blob/main/docs/portfolio/README.md)

## Download and play

1. Download **`NEXUS_Win64_Shipping_2026-12-01_v1.1.zip`** (365 MiB) from the assets below.
2. Unzip it anywhere and run **`NEXUS\Nexus.exe`**.

- **Windows 10 or 11 (64-bit)** with a DirectX 12 graphics card. The game was tuned on an integrated Intel UHD 630: at 1280×720 and Epic quality it runs at about 22 FPS in the first sector and 25–27 FPS in the others. Lower the quality in Settings on similar hardware.
- **First launch:** the game compiles its graphics shaders while a still image of the menu is shown. From a freshly unzipped folder this can take up to 30 seconds; later launches are quicker.
- **Windows SmartScreen** may warn that the app is from an unknown publisher, because the build is not code-signed. Choose "More info", then "Run anyway".
- If Windows reports a missing Visual C++ runtime, run `NEXUS\Engine\Extras\Redist\en-us\vc_redist.x64.exe`.
- Progress and settings are saved under `%LOCALAPPDATA%\Nexus\Saved`.

## Controls

| Action | Keyboard / mouse | Gamepad |
|---|---|---|
| Move | W A S D | Left stick |
| Look | Mouse | Right stick |
| Jump | Space | A |
| Sprint (hold) | Left Shift | L3 |
| Dodge | Left Ctrl | B |
| Strike / combo | Left mouse | X |
| Charged strike (hold) | Right mouse | Y |
| Interact | E | RB |
| Pause | Esc or P | Menu |

## What was tested

This exact build was checked automatically on the development PC before release:
- the whole campaign played from the menu to the final screen by the project's autopilot (5/5 sectors, 16/16 stations), also from a freshly unzipped copy of this zip;
- every menu button pressed by mouse, keyboard and gamepad, in a window and in fullscreen;
- live gameplay checks of the interaction prompt, the security AI, the movement, jump, dodge, collision and camera, and the three difficulty levels;
- the whole campaign also on Easy and on Hard, in the editor build.

It has not been tested by players: how the controls and the difficulty feel is untested, no physical gamepad was connected (rumble is untested), and high-DPI displays were tested at 100 % scaling only.

## Credits and licences

The UE5 mannequins and their animations, the combat template code and montages, a hit effect and a life-bar widget come from Epic Games' Unreal Engine 5.8 templates and are used under the Unreal Engine EULA; the build contains Unreal Engine binaries under the same licence. Everything else is original to the project: meshes, materials, levels, audio, UI and gameplay code. No marketplace or downloaded assets. The project was built with Claude Code, Anthropic's AI coding agent.

SHA-256 of the zip: `2253f3f8b3f32bf4b609c623e3587e7aa4717bcc982fed06a902d43a72f4aeff`
