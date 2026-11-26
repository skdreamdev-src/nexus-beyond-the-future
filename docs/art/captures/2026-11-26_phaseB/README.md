# Phase B: character version 2 turnarounds (2026-11-26)

Real in-engine renders from UE 5.8.3 (`Nexus.ps1 showcase`, map `L_Showcase`) on the development PC. These turnarounds are for the **design-lock review (B4)**. The lock decision belongs to the project owner.

| Character | Files | Spec |
|---|---|---|
| Hero | `Hero_Front`, `Hero_ThreeQuarter`, `Hero_Left`, `Hero_Right`, `Hero_Back`, `Hero_Head`, `Hero_Upper` | [CH-01](../../specs/CH-01_Hero.md) |
| Combat robot (scale 1.1) | `Robot_Front`, `Robot_Side`, `Robot_ThreeQuarter` | [EN-02](../../specs/EN-02_CombatRobot.md) |
| Security drone | `Drone_Front`, `Drone_Side`, `Drone_ThreeQuarter` | [EN-01](../../specs/EN-01_SecurityDrone.md) |
| In game | `InGame_HeroLane` (rendered autopilot, baked lighting) | — |

## How they are built
All three are procedural (route R1). Rigid armor pieces made with Geometry Script are attached per bone to the UE5 mannequin, so every template animation works unchanged. The drone is a rigid assembly animated in code.

## Known limits (honest)
- **Material and form.** Plates are scaled primitives: beveled boxes, ellipsoids, cylinders and wedges. Nothing is sculpted, there are no textures, and there is no cape.
- **What a higher-fidelity hero needs.** Blender (R2) or a licensed character (R3). Both need approval.
- **Attack poses** were checked later the same day: robot clean in 5 strike frames, hero clean in 4 with layering at the ankle in the charged strike. See [2026-11-26_poses](../2026-11-26_poses/README.md).
