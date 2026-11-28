# Asset Register

Every asset not created inside this project is listed here with its source and license.

| Asset / folder | Source | License | Redistribution note | Path in project |
|---|---|---|---|---|
| UE5 Mannequins (Manny/Quinn meshes, skeleton, materials, control rigs, all `MM_`/`MF_` animations) | Epic Games, UE 5.8 template shared pack "Characters" | Unreal Engine EULA (Epic content, usable in UE projects) | May ship inside a packaged UE game; raw source redistribution only as permitted by the UE EULA | `Content/Characters/Mannequins/` |
| Input actions and mapping contexts | Epic Games, UE 5.8 shared pack "Input" | Unreal Engine EULA | As above | `Content/Input/` |
| Level prototyping meshes/materials | Epic Games, UE 5.8 shared pack "LevelPrototyping" | Unreal Engine EULA | As above | `Content/LevelPrototyping/` |
| Combat variant content (ABP_Manny_Combat, AM_ComboAttack, AM_ChargedAttack, NS_Damage, camera shakes, UI_LifeBar, Lvl_Combat) | Epic Games, UE 5.8 TP_ThirdPerson template | Unreal Engine EULA | As above | `Content/Variant_Combat/` |
| Combat C++ code (character, enemy, interfaces, anim notifies) | Epic Games, UE 5.8 TP_ThirdPerson template, adapted | Unreal Engine EULA | Epic copyright headers retained | `Source/Nexus/` |
| Roboto font | Bundled with Unreal Engine | Apache 2.0 | Yes | Engine content |

## Project-original content
Created for NEXUS by project scripts or code; owned by the project.

| Asset group | How it was made | Path |
|---|---|---|
| Master materials: surface, character, energy, portal (version 3, opaque vortex), glass, hologram, sky, windows (facade version 3), beam, planet, planet atmosphere. Plus 45 instances, using the measured style-guide palette | `Scripts/Editor/build_content.py`, procedural HLSL custom nodes, no textures | `Content/NEXUS/Materials/` |
| Environment kit: floor, wall (version 2), window wall, corridor rib, pillar, beam, railing (version 2), stairs (version 2) with ramp collision, platform, floor edge trim, chevron barrier, barrier, light strip, door frame, lamp post (version 2), hub reactor version 2 (base, glass, core, halo ring), holo sign, blocker. Props: crate (version 2), long crate, supply box, control panel. Built from the specs in `docs/art/specs/` | Geometry Script, same script | `Content/NEXUS/Environment/Modular/` |
| Skyline version 2: towers A, B, D, E; NEXUS spire with halo and beam; research facility; modular blocks A and B; sky dome; planet | Geometry Script | `Content/NEXUS/Environment/Skyline/` |
| Street props: bench, planter with tree (green, pink), vending kiosk, info pillar, portrait holo board | Geometry Script | `Content/NEXUS/Environment/Street/` |
| Gateway, version 2: threshold base, front stairs, block ring, inner ring, portal, beacon | Geometry Script | `Content/NEXUS/Environment/Gateway/` |
| Power station version 2 (base, core, glass, ring, console, screen), kiosk terminal version 2, health pack, pickup ring, light fixture | Geometry Script | `Content/NEXUS/Interactables/` |
| Drone parts, version 2 (body, Ø80 ring rotor, lens) and laser beam | Geometry Script | `Content/NEXUS/Characters/Enemies/Drone/` |
| Armor unit shapes: plate, shell, smooth shell, tube, fin. Hero and robot version 2 layouts are in `DA_NexusGame` | Geometry Script | `Content/NEXUS/Characters/Armor/` |
| 22 sound effects, ambience and menu music, including the health pickup | `Scripts/Audio/generate_sfx.py` (procedural synthesis, standard library only) | `SourceArt/Audio/` → `Content/NEXUS/Audio/` |
| `DA_NexusGame` (asset wiring, armor layouts) | `build_content.py` | `Content/NEXUS/Data/` |
| `BP_NexusHero`, `BP_NexusCombatRobot` | Epic template Blueprints, renamed and re-parented to NEXUS C++ classes | `Content/NEXUS/Characters/` |
| Maps `L_ResearchDistrict`, `L_MainMenu`, `L_Showcase` | `Scripts/Editor/build_levels.py` | `Content/NEXUS/Maps/` |
| Story text (briefing, data logs) | Written for this project | `build_levels.py` |
| Application icon (16–256 px), drawn from the gateway's own seeded block layout | `Scripts/Art/make_icon.py` (Pillow and numpy, procedural) | `Build/Windows/Application.ico` |
| Gameplay trailer (73 s, 1920×1080, 30 fps): frames the game rendered during an autopilot playthrough, with the soundtrack rebuilt from the project's own sounds and menu music. It shows project content plus the UE5 mannequin under the hero and robot armour (Epic content, listed above). The captions and closing card use Roboto (listed above) | `Nexus.ps1 record`, then `Scripts/Video/make_trailer.py` with the cut in `Scripts/Video/trailer_cut.json` | `docs/portfolio/NEXUS_Trailer.mp4` |
| Portfolio screenshots: in-engine renders from the running game, photo-mode stills (`Nexus.ps1 photos`) and frames of the trailer capture with the HUD | `Dev/NexusPhotoDirector`, `Dev/NexusCaptureSubsystem` | `docs/portfolio/screenshots/` |
| Menu warm-up backdrop `T_MenuBackdrop`: a 1920×1080 in-engine render of the main menu view without UI. It shows project content plus the UE5 mannequin under the hero armour (Epic content, listed above) | `Nexus.ps1 showcase L_MainMenu "NexusShowcaseHighRes=1920x1080"`, imported by `build_content.py` | `SourceArt/Captures/MenuBackdrop.png` → `Content/NEXUS/UI/` |

No third-party marketplace, Fab, Megascans or downloaded assets are used.
