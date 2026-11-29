# Blender characters (2026-11-29, ADR-028)

The hero and the combat robot, version 3: modelled in Blender by `Scripts/Blender/build_hero.py` and `build_robot.py`, skinned to the UE5 mannequin skeleton, and shown here in Blender and in the engine. **The design is not locked:** locking the hero design (B4) waits for the owner's approval.

| File | Shows |
|---|---|
| `Hero_Blender_Turnaround.jpg` | Blender preview (Cycles, studio light): front, three-quarter, back, left |
| `Hero_Blender_Head.jpg` | Helmet close-up: navy dome, silver faceplate, black visor with the azure V slits, crests, ear ring |
| `Hero_Blender_Poses.jpg` | The hero in eight of the game's own animations (jog, attack 1 and 3, charged strike, dash, heavy hit, jump, death), from the front-left and the back-right |
| `Robot_Blender_Turnaround.jpg` | Blender preview of the robot: front, three-quarter, back |
| `Robot_Blender_Poses.jpg` | The robot in six of the game's animations |
| `Hero_InEngine.jpg` | `Nexus.ps1 showcase`: the hero in the engine with `M_Nexus_CharBaked` and the baked masks |
| `Robot_InEngine.jpg` | The same for the robot |
| `Poses_InEngine.jpg` | `Nexus.ps1 showcase L_PoseStage`: both characters frozen at the combo and charged-strike frames, front and back |
| `MenuBackdrop.jpg` | The re-captured main-menu still with the new hero (`SourceArt/Captures/MenuBackdrop.png`) |

## Numbers

| | Hero | Robot |
|---|---|---|
| Parts | 118 armour parts on the mannequin body (undersuit) | 127 rigid parts, no body |
| LOD0 | 124,536 triangles, 64,597 vertices | 36,884 triangles |
| Material slots | Suit, ArmorNavy, ArmorSilver, Trim, Visor, Energy | Shell, Frame, Joint, RedEnergy, RedPaint |
| Baked masks (2048²) | `T_Hero_Suit_M`, `T_Hero_Armor_M` | `T_Robot_M` |
| Skeleton check | 89 of 89 bones match `SKM_Manny_Simple` within 0.0002 cm and 0.0003° | same |

The trailer was re-recorded with both characters: [2026-11-29_blender_trailer](../2026-11-29_blender_trailer/README.md).

Rebuild: see the "Characters" commands in the [README](../../../../README.md#build-and-run).
