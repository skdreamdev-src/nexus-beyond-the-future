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
| Master materials: surface, character, energy, portal (version 3, opaque vortex), glass, hologram, sky, windows (facade version 3), beam, planet (version 3, textured, ADR-025), planet atmosphere (version 2), suit body, armour PBR. Plus their instances, using the measured style-guide palette | `Scripts/Editor/build_content.py`, procedural HLSL custom nodes; the planet, sky and character materials sample the generated textures below | `Content/NEXUS/Materials/` |
| Environment kit: floor, wall (version 2), window wall, corridor rib, pillar, beam, railing (version 2), stairs (version 2) with ramp collision, platform, floor edge trim, chevron barrier, barrier, light strip, door frame, lamp post (version 2), hub reactor version 2 (base, glass, core, halo ring), holo sign, blocker. Props: crate (version 2), long crate, supply box, control panel. Built from the specs in `docs/art/specs/` | Geometry Script, same script | `Content/NEXUS/Environment/Modular/` |
| Skyline version 2: towers A, B, D, E; NEXUS spire with halo and beam; research facility; modular blocks A and B; sky dome; planet | Geometry Script | `Content/NEXUS/Environment/Skyline/` |
| Street props: bench, planter with tree (green, pink), vending kiosk, info pillar, portrait holo board | Geometry Script | `Content/NEXUS/Environment/Street/` |
| Gateway, version 2: threshold base, front stairs, block ring, inner ring, portal, beacon | Geometry Script | `Content/NEXUS/Environment/Gateway/` |
| Power station version 2 (base, core, glass, ring, console, screen), kiosk terminal version 2, health pack, pickup ring, light fixture | Geometry Script | `Content/NEXUS/Interactables/` |
| Drone parts, version 2 (body, Ø80 ring rotor, lens) and laser beam | Geometry Script | `Content/NEXUS/Characters/Enemies/Drone/` |
| Armor unit shapes: plate, shell, smooth shell, tube, fin. Hero and robot version 2 layouts are in `DA_NexusGame` (since ADR-028 only the fallback) | Geometry Script | `Content/NEXUS/Characters/Armor/` |
| **Hero, Blender version (ADR-028):** `SKM_Nexus_Hero`: 118 armour parts and helmet, skinned to `SK_Mannequin`. The undersuit is Epic's `SKM_Manny_Simple` body, decimated and with the head removed, so that part stays under the UE EULA like the mannequin row above | `Scripts/Blender/build_hero.py` (Blender 5.2.5 LTS, scripted), imported by `Scripts/Editor/import_characters.py` | `Content/NEXUS/Characters/Player/` |
| **Combat robot, Blender version (ADR-028):** `SKM_Nexus_Robot`: 127 rigid parts on `SK_Mannequin`, with no mannequin geometry | `Scripts/Blender/build_robot.py` | `Content/NEXUS/Characters/Enemies/` |
| Baked character masks `T_Hero_Suit_M`, `T_Hero_Armor_M` and `T_Robot_M` (occlusion, edge, cavity) | Cycles bakes in `Scripts/Blender/nexus_export.py` | `SourceArt/Characters/` → `Content/NEXUS/Characters/Textures/` |
| `M_Nexus_CharBaked` and the `MI_HeroB_*` and `MI_RobotB_*` instances | `build_content.py` (`build_blender_characters`) | `Content/NEXUS/Materials/` |
| 26 sound effects, ambiences and menu music, including the health pickup and, since 2026-12-01 (ADR-030), one ambience loop per later sector (`SW_Amb_Foundry_Loop`, `SW_Amb_Skybridge_Loop`, `SW_Amb_Cryo_Loop`, `SW_Amb_Core_Loop`) | `Scripts/Audio/generate_sfx.py` (procedural synthesis, standard library only); new sounds are imported by `Scripts/Editor/import_new_sounds.py` | `SourceArt/Audio/` → `Content/NEXUS/Audio/` |
| `DA_NexusGame` (asset wiring, armor layouts) | `build_content.py` | `Content/NEXUS/Data/` |
| `BP_NexusHero`, `BP_NexusCombatRobot` | Epic template Blueprints, renamed and re-parented to NEXUS C++ classes | `Content/NEXUS/Characters/` |
| Maps `L_ResearchDistrict`, `L_MainMenu`, `L_Showcase` | `Scripts/Editor/build_levels.py` | `Content/NEXUS/Maps/` |
| Story text (briefing, data logs) | Written for this project | `build_levels.py` |
| Generated textures (ADR-025, ADR-026): planet albedo, clouds, masks and relief normal (2048 × 1024, invented continents); star field with Milky Way (4096 × 2048); tileable detail maps (armour panelling, technical fabric, brushed metal, concrete, packed wear masks) | `Scripts/Art/make_planet.py`, `Scripts/Art/make_detail_textures.py` (numpy and Pillow, seeded, procedural; no photos or downloaded data) | `SourceArt/Planet/`, `SourceArt/Textures/` → `Content/NEXUS/Textures/` |
| Character materials (ADR-026): suit body on the mannequin mesh (body regions, fabric and panel detail, piping) and triplanar armour/prop material; hero helmet version 3 (shell, visor band and slit, chin and neck guards, crest, ear modules); abdomen and flank plates | `build_content.py` (Geometry Script, procedural HLSL) | `Content/NEXUS/Materials/`, `Content/NEXUS/Characters/Armor/` |
| Campaign props (ADR-024): corrugated cargo container (four paints), industrial tank, pipe rack, cryo pod; sector floor instances | Geometry Script, `build_content.py` | `Content/NEXUS/Environment/Industrial/` |
| Maps `L_FoundryYards`, `L_SkybridgeTransit`, `L_CryoArchive`, `L_NexusCore` and their story text (briefings, data logs) | `Scripts/Editor/campaign_levels.py` | `Content/NEXUS/Maps/` |
| Application icon (16–256 px), drawn from the gateway's own seeded block layout | `Scripts/Art/make_icon.py` (Pillow and numpy, procedural) | `Build/Windows/Application.ico` |
| Gameplay trailer (102 s, all five sectors, recorded again on 2026-12-01 from the final build with each sector's ambience; earlier versions 2026-11-29 and the 73 s district trailer; 1920×1080, 30 fps): frames the game rendered during an autopilot playthrough, with the soundtrack rebuilt from the project's own sounds and menu music. It shows project content plus the UE5 mannequin body as the hero's undersuit and the mannequin animations (Epic content, listed above). The captions and closing card use Roboto (listed above) | `Nexus.ps1 record`, then `Scripts/Video/make_trailer.py` with the cut in `Scripts/Video/trailer_cut_final.json`, moved from `trailer_cut_blender.json` by `Scripts/Video/retime_cut.py` (earlier cuts: `trailer_cut.json`, `trailer_cut_campaign.json`) | `docs/portfolio/NEXUS_Trailer.mp4` |
| Portfolio screenshots: in-engine renders from the running game, photo-mode stills (`Nexus.ps1 photos`) and frames of the trailer capture with the HUD | `Dev/NexusPhotoDirector`, `Dev/NexusCaptureSubsystem` | `docs/portfolio/screenshots/` |
| Menu warm-up backdrop `T_MenuBackdrop`: a 1920×1080 in-engine render of the main menu view without UI. It shows project content plus the UE5 mannequin under the hero armour (Epic content, listed above) | `Nexus.ps1 showcase L_MainMenu "NexusShowcaseHighRes=1920x1080"`, imported by `build_content.py` | `SourceArt/Captures/MenuBackdrop.png` → `Content/NEXUS/UI/` |

**Tools used to make assets:** Blender 5.2.5 LTS (GPL-3.0; the program's licence does not cover what it outputs), portable, at `..\Tools\blender-5.2.5-windows-x64` outside the repository (ADR-028). The FBX exchange files in `Saved/BlenderExchange` are not committed: the mannequin exports are Epic content, and the character FBX files are rebuilt by the scripts.

No third-party marketplace, Fab, Megascans or downloaded assets are used.
