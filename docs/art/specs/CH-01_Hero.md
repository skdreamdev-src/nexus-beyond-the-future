# CH-01: Hero, the NEXUS explorer

| | |
|---|---|
| Tier | Core+ (upgrade of version 1) |
| Priority | **1** |
| Production route | See §10 |

## 1. Purpose
The player character. Seen from behind at 3.8 m in gameplay, in close-up in the menu and ending, and in portfolio turnarounds. It must read as an original, heroic armored explorer, consistent across every view.

## 2. References (`docs/art/reference/hero/`)

| View | Crops | Quality |
|---|---|---|
| Front | `T__front`, `P__turnaround` (1st), `U__turnaround` (1st), `S3__turnaround` (1st), `S4__turnaround` (1st) | Good: 5 agreeing sources |
| Left side | `T__left`, `P__turnaround` (2nd), `U__turnaround` (2nd) | Good |
| Back (with cape) | `T__back`, `P`, `U`, `S3`, `S4` turnarounds | Good |
| Right side | `T__right`, `P`, `S3` | Good |
| 3/4 | `G__title_key_art`, `G__gameplay_city` | Partial (cape covers the body) |
| Head close-ups | `T__head_closeup`, `P__head_views` (3), `S3__head_closeup`, `S4__head_closeup` | Good, but **conflicting** (§3) |
| Upper body detail | `T__upper_body`, `U__detail_views` | Good |
| Cape | `T__cape` | Partial |
| Palette swatches | `P__color_swatches` | Good |
| Poses | `P__animation_poses`, `S3__animation_poses` | Reference for poses only |

## 3. Conflicts and decisions

| Item | Board A | Board B | Decision |
|---|---|---|---|
| Helmet crest | Pointed, swept-back "ear" crest (T, S3, P head 1) | Smooth rounded dome (S4, P heads 2–3) | **Swept dual crest, low profile**: two short blades sweeping back from the temples. It keeps the T/S3 silhouette without copying any franchise cowl |
| Visor | Narrow V-shaped glow (T, S3) | Wide band (S4) | **V-shaped visor**, two slits meeting at the nose bridge |
| Weapon | Energy sword (G, P, S3 poses) | None (turnarounds) | Energy gauntlets for version 2 (animation set available); sword is stretch |
| Cape | Long cape, all boards | — | Stretch: needs cloth simulation or skinned bones |

## 4. Dimensions (cm)
- **Height:** 185 total. Mannequin 180, plus helmet 4, plus soles 1.
- **Shoulder width:** 62 with pauldrons, 46 body. Waist 30. Hip 36.
- **Pauldrons:** 22 L × 18 W × 16 H, 3 overlapping layers.
- **Chest plate:** 38 W × 30 H × 10 deep. Core disc Ø 7 cm at the sternum.
- **Gauntlets:** forearm sleeve 24 long × 11 Ø; armored hand backs.
- **Leg armor:** shin guards 34 long, knee caps Ø 11. Boots armored with toe cap and heel spur.

## 5. Silhouette and key features (priority order)
1. Inverted-triangle torso: layered silver pauldrons that rise above the shoulder line.
2. Helmet: navy dome, silver cheek and jaw guard, azure V visor, swept dual crest.
3. Chest: silver segmented plate with a central azure core and two azure seam lines running down to the abdomen.
4. Gauntlets: silver forearm sleeves with an azure top strip; knuckle plates.
5. Legs: silver thigh-front plates, knee caps, shin guards with azure strips; navy undersuit visible at the joints.
6. Back: navy spine plate with a power pack and a vertical azure slot. A cape (stretch) hangs from the shoulder anchors.

## 6. Construction breakdown

| Part | Socket / bone | Material | Version 1 → version 2 |
|---|---|---|---|
| Undersuit | Skin mesh | `MAT-HERO-SUIT` | Manny body + suit material → keep; add panel normal detail |
| Helmet dome | head | `MAT-HERO-NAVY` | Ellipsoid → dome **plus** separate jaw guard |
| Jaw / cheek guard | head | `MAT-HERO-SILVER` | **new** |
| Visor V (2 slits) | head | `MAT-ENERGY` | Single bar → two angled slits |
| Crest blades ×2 | head | `MAT-HERO-SILVER` | Single fin → two swept blades |
| Collar ring | neck_01 | `MAT-HERO-NAVY` | **new** |
| Chest plate (3 segments) | spine_04 / spine_03 | `MAT-HERO-SILVER` | One shell → segmented upper and lower plates |
| Chest core | spine_04 | `MAT-ENERGY` | Keep |
| Abdomen plates (2) | spine_02 | `MAT-HERO-NAVY` | Keep, refine |
| Pauldrons (3 layers per side) | clavicle / upperarm | `MAT-HERO-SILVER` + `MAT-HERO-NAVY` | One shell → 3 stacked plates |
| Upper-arm plates | upperarm | `MAT-HERO-NAVY` | Keep |
| Gauntlet sleeves | lowerarm | `MAT-HERO-SILVER` | Keep, add an azure top strip and an elbow cap |
| Hand plates | hand | `MAT-HERO-NAVY` | **new** |
| Hip / tasset plates | pelvis / thigh | `MAT-HERO-NAVY` | Keep |
| Thigh front plates | thigh | `MAT-HERO-SILVER` | Navy → silver |
| Knee caps | calf (start) | `MAT-HERO-SILVER` | Keep |
| Shin guards + strips | calf | `MAT-HERO-SILVER` + `MAT-ENERGY` | Keep |
| Boot shells | foot | `MAT-HERO-NAVY` | **new** |
| Back plate + power pack | spine_04 | `MAT-HERO-NAVY` + `MAT-ENERGY` | Keep |

## 7. Materials and emissive
- Palette: [STYLE_GUIDE §2.1](../STYLE_GUIDE.md#21-hero).
- **Emissive states:**

| State | Behavior |
|---|---|
| Idle | Visor, core and strips at tier 1–2 (intensity 6) |
| Strike | Gauntlet lights to 30–60, decaying over 0.3 s |
| Damage | Visor flickers |
| Death | All emissives off |

## 8. Technical
- **Pivot:** at the capsule base (mannequin root). X forward, Z up.
- **Collision:** character capsule r 35, half-height 90. Armor pieces have none.
- **Budget:** about 25k triangles total including the mannequin body (≈ 15k) and armor (≤ 10k). Materials ≤ 5. **No textures** in version 2 (procedural); optional 1k normal maps later. No LODs needed at this triangle count on the target.

## 9. Rig and animation
- **Skeleton:** UE5 `SK_Mannequin`. Armor is attached rigidly per bone.
- **Required animations, all available in the template:**

| Animation | Source |
|---|---|
| Idle, walk/jog blendspace | Locomotion set |
| Jump / fall / land | Locomotion set |
| 3-hit combo | Unarmed attacks 1–3 |
| Charged strike | MM_ChargedAttack |
| Dash (dodge) | MM_Dash |
| Hit reactions (8) | HitReact set |
| Deaths (6) | Death set |

- **Deformation risk:** armor clipping at extreme poses. Mitigate with shorter plates near joints. Verify in the showcase and combat screenshots.

## 10. Production route and acceptance

**Version 2 (no approval needed):** refine the procedural armor in `build_content.py` (`hero_armor`) using the breakdown above. Verify with `Nexus.ps1 showcase` turnarounds (front, left, back, right, 3/4, head, upper body).

**Version 3 (recommended; needs approval):** Blender, for sculpted plates and a skinned cloth cape. Or a licensed armored character with the UE5 skeleton, which only needs `DA_NexusGame.HeroMesh` to swap.

**Acceptance:**
- Silhouette passes the black-fill test.
- Front, back and side turnarounds show every §5 feature.
- No visible clipping in idle, jog, attack and dodge screenshots.
- Colors are within the style guide.

## 11. Gap vs version 1 (from showcase screenshots, 2026-11-26)

| Version 1 | Required |
|---|---|
| Single ellipsoid helmet | Separate jaw guard, V visor, dual crest |
| One chest shell, sitting low | Segmented chest |
| Pauldrons: one shell | 3 layers |
| Navy thighs | Silver thighs |
| — | Missing: hand plates, boot shells, collar |
| Teal energy | Azure energy |

## Status (2026-11-26): version 2 built; design lock pending (B4)

Every section 5 feature is present in `hero_armor()` (`build_content.py`).

| Part | As built |
|---|---|
| Helmet | Two-tone: a navy dome over a silver lower shell, which forms one cheek-to-cheek jaw guard. Smooth `SM_Armor_ShellHi` keeps the seam clean |
| Visor | Azure V: two angled slits meeting at the nose bridge |
| Crest | Two swept blades |
| Collar | Navy collar |
| Chest | Silver breastplate on `spine_05` (the bone dump showed `spine_04` sits at upper-abdomen height). Sternum ridge, azure core, and a lower segment with two azure seams |
| Abdomen | 2 navy plates |
| Back | Spine plate and power pack with a vertical azure slot |
| Pauldrons | 3 stacked plates on the outer shoulder: silver, silver, navy |
| Gauntlets | Silver sleeves with an azure strip, elbow caps, navy hand plates |
| Legs | Silver thigh plates, knee caps, shin guards with azure strips, navy boots with silver toe caps |

Material change: `MI_Char_HeroArmor` roughness 0.34. At 0.26 the silver mirrored the dark set and read black.

Not done: cloth cape (D1), panel normal detail.

Turnarounds: [captures/2026-11-26_phaseB](../captures/2026-11-26_phaseB/README.md).

## Status (2026-11-29): version 3 built in Blender (ADR-028); design lock still with the owner

The owner asked for Blender ("use blender to make the character models perfectly end to end"). Version 3 is one skinned mesh, `SKM_Nexus_Hero`, on the UE5 skeleton, built by `Scripts/Blender/build_hero.py`. Every §5 feature is modelled; the cape is still not done.

| Part | Version 3 |
|---|---|
| Helmet | Navy dome with a silver brow trim, silver faceplate with a jaw keel and cheek vents, black glass visor with the azure V (two slits meeting at the nose bridge), two swept crests, dark ear hubs with azure rings, neck seal |
| Chest | Upper and lower silver breastplates per side with a panel groove and an azure line, gunmetal keel, ringed azure core at the sternum |
| Abdomen and back | Three rows of navy chevron plates with two azure seams; silver flanks; silver upper back plate with grooves, navy lower rows, spine ridge; navy power pack with a silver frame, a vertical azure slot and two vents |
| Shoulders | Layered pauldrons on a sphere about the shoulder joint: a silver cap with a ridge and an azure edge line, a navy lame, a silver lame |
| Arms | Navy upper-arm plates, silver elbow caps, silver gauntlets with a navy top plate, an azure line and a cuff groove, navy hand plates, silver knuckle guards |
| Legs | Silver thigh front plates with an azure line, navy outer thigh plates and tassets, silver knee caps with an azure ring, silver shin guards with a ridge and an azure line, navy calf plates |
| Boots and belt | Navy boot uppers, silver toe caps, gunmetal soles; navy belt with a silver buckle and hip pouches; navy codpiece and collar plates |
| Undersuit | The mannequin body (head removed inside the helmet, decimated to 42k triangles) in `MI_HeroB_Suit`: dark navy fabric with a woven detail normal and baked occlusion |

Budget and checks: 124,536 triangles at LOD0, plus generated LOD1 and LOD2. It was checked in eight of the game's animations in Blender and in the attack poses on `L_PoseStage`; no clipping was seen. Turnarounds and pose sheets are in [captures/2026-11-29_blender_characters](../captures/2026-11-29_blender_characters/README.md).
