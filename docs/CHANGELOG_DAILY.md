# Daily improvements

One line per daily session (`Scripts/Build/DailyImprove.ps1`): date, the step, and how it was verified. Sessions that
were skipped or could not verify their change are noted too.

| Date | Step | Verified by |
|---|---|---|
| 2026-11-29 | Set up the daily improvement session and this log | (setup) |
| 2026-11-29 | Drone rotor tilt: rotors tilt into acceleration on top of the body lean (cosmetic, `NexusSecurityDrone.cpp/.h`) | `compile` succeeded; `tests` 7/7 passed; `autopilot` PASS (3/3 nodes, drone engaged, end screen shown, 0 errors in log). Not visually checked (no `showcase` run). |
| 2026-12-03 | Rotor tilt tunables: the tilt factor, the limits and the interp speed are now drone editor properties (defaults unchanged), and each drone logs its peak rotor tilt at EndPlay (`NexusSecurityDrone.cpp/.h`) | `compile` succeeded; `tests` 9/9 passed; `autopilot` PASS after 92.2 s (3/3 nodes, end screen shown, 0 errors in log). The log line gave peaks of 11.6°/10.1° pitch and 7.8°/5.5° roll for the two drones (limits 16°/12°). Not visually checked (no `showcase` run). |
| 2026-12-04 | Body lean tunables: the drone body's lean factor, limits and interp speed are now editor properties (defaults unchanged), and each drone logs its peak body lean at EndPlay (`NexusSecurityDrone.cpp/.h`) | `compile` succeeded; `tests` 9/9 passed; `autopilot` PASS after 92.1 s (3/3 nodes, end screen shown, 0 errors in log). Peak body lean 8.7°/8.7° pitch and 5.4°/2.6° roll for the two drones (limits 14°/10°); the rotor tilt peaks matched 2026-12-03 exactly, so the defaults behave as before. Not visually checked (no `showcase` run). |
