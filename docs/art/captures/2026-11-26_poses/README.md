# Combat poses: armour clearance check (2026-11-26)

Real in-engine renders from UE 5.8.3 on the development PC (Intel UHD 630, SM5, over Remote Desktop). Map `L_PoseStage`, captured with `Nexus.ps1 showcase L_PoseStage`.

## Method
- `ANexusPoseDriver` plays the attack montage that the game uses (`AM_ComboAttack`, `AM_ChargedAttack`) on a placed hero or combat robot, then freezes it.
  - It freezes at the trigger time of each `DoAttackTrace` notify, which is the frame where the hit lands.
  - Combo strikes freeze at 0.47 s, 1.47 s and 2.40 s, and the charged strike at 1.16 s.
  - The charged wind-up freezes 0.35 s before its strike.
- Each pose has a full-body front three-quarter camera and a closer back three-quarter camera.
- **Numeric check:** the driver tests every pair of armour pieces as oriented bounding boxes (separating-axis test).
  - It measures the overlap in the idle pose and again at the frozen frame.
  - It reports pairs that gain more than 1.5 cm of overlap.
  - Boxes are larger than rounded pieces, so a reported pair is a candidate to inspect, not proof of visible clipping.

## Results

| Character | Poses | Pairs tested | Pairs above 1.5 cm | Visual verdict |
|---|---|---|---|---|
| Combat robot | Combo 1–3, charged wind-up, charged strike | 283 per pose | **0** in all 5 poses | Pass |
| Hero | Combo 1–3, charged wind-up | 448 per pose | **0** | Pass |
| Hero | Charged strike | 448 | 6 | Pass, see below |

Hero charged strike, the 6 flagged pairs:
- **Right shin plate against the foot plate: +8.0 cm.** The ankle is strongly flexed and the shin plate's lower edge tucks into the boot. On screen it reads as a greave over a boot (`Hero_ChargedStrike_Closeups.png`, left). The box of the boot plate inflates the number.
  - Optional tweak for the design-lock review: shorten the shin plate by about 4 cm.
- **Right shoulder shell against the collar (+4.2 cm) and the helmet (+2.4 cm), helmet against the collar (+2.1 cm).** The shoulder rises toward the head. The collar overlap is hidden under the helmet; the shell sits beside the helmet (close-ups, middle and right).
- **Pelvis plate against the right thigh plate (+2.7 cm), left upper-arm plate against the forearm tube (+1.9 cm).** These are joint flexion at the hip and elbow, and the pieces overlap where the suit already bends.

In the robot close-ups (`Robot_Closeups.png`), the forearm guard crosses in front of the chest plate in the charged strike and the high kick. The numeric check confirms there is no interpenetration.

## Files

| File | Shows |
|---|---|
| `Robot_AttackPoses.png` | Robot, five poses: front three-quarter (top) and back three-quarter (bottom) |
| `Hero_AttackPoses.png` | Hero, the same five poses |
| `Robot_Closeups.png` | Combo 2 guard (front), charged strike (back), high kick (back) |
| `Hero_ChargedStrike_Closeups.png` | Hero charged strike: right ankle, shoulder and helmet from the front and from the back |
