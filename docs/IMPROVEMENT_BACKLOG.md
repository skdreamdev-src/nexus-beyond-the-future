# Daily improvement backlog

The owner asked for one small, imaginative step every day, about 10 minutes each (2026-11-29). The scheduled session
(`Scripts/Build/DailyImprove.ps1`, task "NEXUS Daily Improvement", 18:13 daily) takes the top open item or a better idea
of its own, does it, verifies it, ticks it off here and logs it in [CHANGELOG_DAILY.md](CHANGELOG_DAILY.md).

Rules for an item: it fits in about 10 minutes including its checks; it needs no install, download, purchase or approval
gate (CLAUDE.md); it follows the style guide; it does not rebuild a map unless the map's Production bake fits too.

## Open (top first)

- [ ] **Rotor tilt showcase check:** look at the new rotor tilt in a `showcase` run (or a short capture) and tune the 1° per 40 cm/s² factor and 5.0 interp speed if it reads too subtle or too twitchy. The factors are now editor properties on the drone (Hover: `RotorTiltAccelPerDegree`, `RotorTiltMaxPitch/Roll`, `RotorTiltInterpSpeed`), and each drone logs its peak tilt at EndPlay. Measured in the 2026-12-03 autopilot: peaks of 11.6° and 10.1° pitch, 7.8° and 5.5° roll, so the 16°/12° limits are never reached. A short `record` clip of a drone setting off shows it best, because the static ShowcaseCam stills cannot show tilt. The body lean is tunable the same way now (Hover: `BodyLean*`); its 2026-12-04 autopilot peaks were 8.7° pitch for both drones and 5.4°/2.6° roll (limits 14°/10°). Since 2026-12-05 the body pitch peak includes the laser recoil kick (Laser: `RecoilPitch` 6°, `RecoilDistance` 10 cm, `RecoilRecoverSpeed` 6.0); check the recoil in the same clip. Since 2026-12-06 a shot also pops a red-orange muzzle light (Laser: `MuzzleFlashIntensity` 300 cd, `MuzzleFlashDuration` 0.1 s, `MuzzleFlashRadius` 700 cm); check in the same clip that it lights the floor in a darker sector without blowing out the exposure.
- [ ] **Shot impact scorch:** a small dark decal-free scorch (a flat dark disc mesh that fades over a few seconds) where a missed laser shot hits the floor or a wall, so a dodged shot leaves a readable mark.
- [ ] **More story:** one extra data-log terminal per sector with a short log that links the sectors' stories.
- [ ] **Steam vents:** a few venting pipes in the foundry yards (a translucent-free billboard puff or a simple Niagara-free mesh pulse).
- [ ] **Small-prop cull distances:** a max draw distance on crates, benches, lamp posts and trims in the large sectors (measure FPS before and after).
- [ ] **Skyline LODs:** a simplified LOD for the skyline towers (Geometry Script), measured with the perf probe.
- [ ] **Gameplay QA in sectors:** make the gameplay QA's expected counts come from the level, and run its prompt and patrol checks in one new sector.
- [ ] **Photo stills per sector:** a photo-mode run in each sector for the portfolio (hero framed with the planet and the gateway).

## Done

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

