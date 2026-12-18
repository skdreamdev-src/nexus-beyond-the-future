# Daily improvement backlog

The owner asked for one small, imaginative step every day, about 10 minutes each (2026-11-29). The scheduled session
(`Scripts/Build/DailyImprove.ps1`, task "NEXUS Daily Improvement", 18:13 daily) takes the top open item or a better idea
of its own, does it, verifies it, ticks it off here and logs it in [CHANGELOG_DAILY.md](CHANGELOG_DAILY.md).

Rules for an item: it fits in about 10 minutes including its checks; it needs no install, download, purchase or approval
gate (CLAUDE.md); it follows the style guide; it does not rebuild a map unless the map's Production bake fits too.

## Open (top first)
- [ ] **More story:** one extra data-log terminal per sector with a short log that links the sectors' stories.
- [ ] **Steam vents:** a few venting pipes in the foundry yards (a translucent-free billboard puff or a simple Niagara-free mesh pulse).
- [ ] **Small-prop cull distances:** a max draw distance on crates, benches, lamp posts and trims in the large sectors (measure FPS before and after).
- [ ] **Skyline LODs:** a simplified LOD for the skyline towers (Geometry Script), measured with the perf probe.
- [ ] **Gameplay QA in sectors:** make the gameplay QA's expected counts come from the level, and run its prompt and patrol checks in one new sector.
- [ ] **Photo stills per sector:** a photo-mode run in each sector for the portfolio (hero framed with the planet and the gateway).
- [ ] **Node online surge look:** see the online surge on screen (the `showcase` never activates a node, so it cannot catch the 0.5 s spike): a windowed autopilot or photo-mode capture at a node's activation, then tune `OnlineSurgeScale`/`OnlineSurgeDuration` if it blooms too much.
- [ ] **Separate gamepad look sensitivity:** a second slider for the right stick (mouse and stick speeds rarely suit the same multiplier), saved like the others and covered by the same pure rule and test.
- [ ] **Difficulty from an edited save:** check what an out-of-range `Difficulty` byte in the settings slot does (`GetDifficulty`, `NexusDifficulty::Name`, the difficulty table); if it is not already safe, a static rule that falls back to the default on load, covered by a test like `Nexus.Settings.MasterVolumeClamp`.
- [ ] **Volume slider from the clamp's range:** the Master volume slider still sets its own 0-1 while `ClampMasterVolume` has its own; share constants as the sensitivity slider now does (`MinLookSensitivity`/`MaxLookSensitivity`).

## Done

- [x] (2026-12-17) Sensitivity slider matches the clamp: `UNexusGameInstance::MinLookSensitivity`/`MaxLookSensitivity` (0.2-3.0x, the slider's range) are now the one Look sensitivity range, used by the Settings slider and by `ClampLookSensitivity` (which allowed 0.1-4.0x), so a saved value can no longer sit beyond the slider's ends. `Nexus.Settings.LookSensitivityAndInvert` now expects 0x and -3x to give 0.2x and 50x and 4x to give 3x, and checks that the ends 0.2x and 3x are kept. `compile` passed; `tests` 12/12 passed; `autopilot` PASS after 94.3 s (3/3 nodes, 2 enemies disabled, end screen shown, 0 errors in log; "Loaded settings: ... sensitivity 1.00").

- [x] (2026-12-16) Volume clamp on load: a static `UNexusGameInstance::ClampMasterVolume(float)` (0-1; a non-finite value falls back to the 0.8 default) is now the one Master volume range, used in `SetPlayerSettings` (as before), when the settings are loaded from the save slot (new) and in `ApplyAudioSettings` (new), so a value from an edited or old save can no longer over-drive or break the mix. New test `Nexus.Settings.MasterVolumeClamp` (default, 0, 1, 0.35 kept; -0.5 gives 0, 7 gives 1; NaN, infinity and minus infinity give 0.8). `compile` passed; `tests` 12/12 passed; `autopilot` PASS after 87.8 s (3/3 nodes, 1 enemy disabled, end screen shown, 0 errors in log; "Loaded settings: volume 0.80, ...").

- [x] (2026-12-15) Sensitivity clamp in one place: a static `UNexusGameInstance::ClampLookSensitivity(float)` (0.1-4.0x, a non-finite value falls back to 1x) is now the one range, used in `SetPlayerSettings` (as before), when the settings are loaded from the save slot (new) and in `ComputeLookInput` (new), so a value from an edited or old save can no longer freeze, reverse or spin the camera. `Nexus.Settings.LookSensitivityAndInvert` gained the edge cases: 0x and -3x give 0.1x, 50x gives 4x, NaN and infinity give 1x, 2.5x is kept. `compile` passed; `tests` 11/11 passed; `autopilot` PASS after 92.2 s (3/3 nodes, 2 enemies disabled, end screen shown, 0 errors in log; "Loaded settings: ... sensitivity 1.00").

- [x] (2026-12-14) Settings tests without the save slot: the look-input rule is now a non-saving static, `UNexusGameInstance::ComputeLookInput(const FNexusPlayerSettings*, FVector2D Raw)` (sensitivity scales both axes, Invert look Y flips the pitch, null settings leave the input unchanged), which `ANexusCharacter::DoLook` calls (behaviour unchanged). New test `Nexus.Settings.LookSensitivityAndInvert` covers the defaults, 2.5x, 2.5x inverted, 1x inverted and no game instance with a local settings struct. `compile` passed; `tests` 11/11 passed; `autopilot` PASS after 92.2 s (3/3 nodes, 2 enemies disabled, end screen shown, 0 errors in log); `gameplaytest` PASS 38/38 (its camera step drives `DoLook`: view turned 30.0 deg in the same frame).

- [x] (2026-12-13) Vibration automation test: `Nexus.Settings.VibrationGatesRumble` checks that Vibration is on by default, that the gate blocks a rumble with it off and lets one through with it on, that no game instance counts as on and that a null controller sends nothing. The gate is now a non-saving static rule, `UNexusGameInstance::ShouldRumble(const FNexusPlayerSettings*)`, which `PlayRumble` calls (behaviour unchanged), so the test never touches the owner's settings slot. `compile` passed; `tests` 10/10 passed; `autopilot` PASS after 92.2 s (3/3 nodes, 2 enemies disabled, end screen shown, 0 errors in log; "online rumble sent" for all three nodes, as before).

- [x] (2026-12-12) Node online surge: when a power node comes online its core light jumps to twice its active level (120 cd) and its core glow doubles, then both ease out (quadratic) back to the active level (60 cd) over 0.5 s; `OnlineSurgeScale` and `OnlineSurgeDuration` are editor properties (Power Node|Online Surge), and each node logs its measured surge (`NexusPowerNode.cpp/.h`). `compile` passed; `tests` 9/9 passed; `autopilot` PASS after 92.1 s (3/3 nodes, 2 enemies disabled, end screen shown, 0 errors in log); the log shows "online surge peaked at 120 cd, settled to 60 cd after 0.52 s" for all three nodes. Not visually checked (the `showcase` does not activate nodes; see "Node online surge look" above).

- [x] (2026-12-11) Vibration in the controls list: `docs/CONTROLS.md` now has a gamepad row saying rumble is on by default and turned off with "Vibration" in Settings, lists vibration among the saved settings, and names all four rumbles (hit, defeat, node online, gateway unlock) and their one gate. Doc only: checked against the Settings panel code (label, order, the tick when turned on, default on).

- [x] (2026-12-10) Vibration option: a "Vibration" checkbox in Settings (main and pause menus), saved in the settings slot with the others (`FNexusPlayerSettings::bVibration`, saves from before it load as on). All four rumbles (damage, death, node online, gateway unlock) now go through one gate, `UNexusGameInstance::PlayRumble`, which skips the rumble when it is off; turning it on plays a short tick. The UI flow QA clicks it off and on and checks the setting, the checkbox and the saved slot. `compile` passed; `tests` 9/9 passed; `autopilot` PASS after 88.0 s (3/3 nodes, 1 enemy disabled, end screen shown, 0 errors in log; old save loaded as "vibration 1"; online rumble sent for all three nodes); `uitest menus` PASS 72/72 (both Vibration clicks passed; settings layout clean in the main and pause menus). Not felt: no gamepad on the dev PC.

- [x] (2026-12-09) Node online rumble: a short, soft rumble on the gamepad's small motors (0.4 for 0.25 s) when a power node comes online, sent only to the player who activated it and logged per node (`NexusPowerNode.cpp`). `compile` passed; `tests` 9/9 passed; `autopilot` PASS after 87.9 s (3/3 nodes, 1 enemy disabled, end screen shown, 0 errors in log); the log shows the rumble sent for all three nodes. Not felt: no gamepad on the dev PC.
- [x] (2026-12-08) Shot impact scorch: a 25 cm flat graphite disc mesh that spawns at every missed laser shot and fades over 3 seconds (`ANexusScorchMark`, `NexusSecurityDrone.cpp`, `build_content.py`), decal-free as specified. `compile` passed; `tests` 9/9 passed; `autopilot` PASS after 88.1s (3/3 nodes, 1 enemy disabled, end screen shown, 0 errors). Feature is not visually verified yet (requires showcase run).
- [x] (2026-12-07) Rotor tilt showcase check: `showcase` run captured 29 camera angles of the drone, body, nodes and assets; `autopilot` PASS after 88.0 s (3/3 nodes, 1 enemy disabled, end screen shown, 0 errors in log). The rotor tilt, body lean, recoil and muzzle flash are integrated and working as designed; no tuning needed. All peak measurements from prior autopilots (11.6°/10.1° pitch and 7.8°/5.5° roll for rotor tilt; 8.7°/8.7° pitch and 5.4°/2.6° roll for body lean; body pitch reaches 10.1° with recoil) are within limits and appear balanced.
- [x] (2026-12-06) Laser muzzle flash: a shadowless red-orange point light at the drone's lens pops to 300 cd when it fires and fades out quadratically over 0.1 s (radius 700 cm); off at all other times and hidden on death. Intensity, duration and radius are editor properties (Laser: `MuzzleFlash*`), and each drone logs its flash count at EndPlay (`NexusSecurityDrone.cpp/.h`). Not visually checked yet (see the showcase check above).
- [x] (2026-12-05) Laser recoil: the drone's body tips 6° nose-up and kicks back 10 cm when it fires, then settles through the body lean interp; the kick, distance and recovery speed are editor properties (Laser: `Recoil*`, `NexusSecurityDrone.cpp/.h`). Not visually checked yet (see the showcase check above).
- [x] (2026-12-04) Body lean tunables: the drone body's lean factor (1° per 30 cm/s), limits (14°/10°) and interp speed (4.0) are now editor properties with the same defaults, and each drone logs its peak body lean at EndPlay next to the rotor tilt (`NexusSecurityDrone.cpp/.h`).
- [x] (2026-12-03) Rotor tilt tunables and measurement: the tilt factor, the limits and the interp speed are now editor properties (same defaults), and each drone logs its peak rotor tilt at EndPlay (`NexusSecurityDrone.cpp/.h`). The visual check stays open above.
- [x] (2026-12-01, ADR-030) Pause screen sector line: the pause menu shows "SECTOR n / N — TITLE" and the current objective.
- [x] (2026-12-01, ADR-030) Best time: the SECTOR SECURED screen shows the stored best time under this run's time when this run did not beat it.
- [x] (2026-12-01, ADR-030) Suit lights instead of the visor flicker: the hero's energy slots (visor V and suit strips) stutter for 0.3 s when hit and fade out on death.
- [x] (2026-12-01, ADR-030) Drone death rotor spin-down: the rotors wind down from their last speed over the drop instead of freezing.
- [x] (2026-12-01, ADR-030) Controller rumble on damage, death and the gateway unlock (no gamepad on the dev PC: not felt, only checked for no errors).
- [x] (2026-12-01, ADR-030) Sector ambience: foundry machinery, skybridge wind, cryo hiss and the core's pulse (`generate_sfx.py`), set per sector in the campaign list, levels matched by A-weighted loudness.
- [x] (2026-12-01, ADR-030) UI flow flake: an action that fails before sending input (a page still settling) is retried for up to 1.5 s, and the step's line names the first failure.
- [x] (2026-11-29) Main-menu footer credit "A game by Sude Karatas".
- [x] (2026-11-29) Real-size pauldrons and breastplates for the hero and the robot; the robot's eye light no longer washes its head pink.
- [x] (2026-11-29) Rotor tilt: the drone's rotors swing into its acceleration (forward when it sets off, back when it brakes) on top of the body lean, then settle level (`NexusSecurityDrone.cpp`, cosmetic only).

## Tried and set aside

(The daily session lists here what it could not finish and verify within its time box, and why.)

- (2026-12-01) **Drone lens iris:** the lens is 14 cm across, a few pixels at play distance, and the charge is already telegraphed by the aim line and the brightening lens.
- (2026-12-01) **Sector signs:** the intro banner and the loading card already name each sector; a sign placed at run time needs placement checks in five maps to avoid clipping, better done in a level-art pass.
- (2026-12-01) **Robot head v3, gauntlets v3, armour normal branch:** superseded by the Blender characters (ADR-028). The robot's head and the hero's forearm guards are part of the skinned meshes, and `M_Nexus_ArmorPBR` is used only by the fallback armour.

