# Test Plan

Claude must mark tests only after actually running them. Record engine version, build config, hardware, resolution, settings, date and result.

| ID | Test | Expected | Status |
|---|---|---|---|
| T01 | Open project | No blocking load/module errors | Not run |
| T02 | Main menu | Appears and buttons respond | Not run |
| T03 | Start game | Player spawns at arrival platform | Not run |
| T04 | Movement/camera/jump | Responsive; collision stable | Not run |
| T05 | Interaction detection | Prompt appears/disappears correctly | Not run |
| T06 | Activate node | Count increments once | Not run |
| T07 | Reactivate same node | No duplicate progress | Not run |
| T08 | Activate all nodes | Count reaches 3/3 | Not run |
| T09 | Gate before 3/3 | Remains locked | Not run |
| T10 | Gate after 3/3 | Unlocks and feedback plays | Not run |
| T11 | Drone patrol | Patrol route works | Not run |
| T12 | Drone detection | Alert/pursuit works fairly | Not run |
| T13 | Lose drone | Search/return recovery works | Not run |
| T14 | Reach gateway | Ending triggers once | Not run |
| T15 | Restart | Fresh run state | Not run |
| T16 | Return to menu | Menu reloads correctly | Not run |
| T17 | Resolution | UI readable at target resolution | Not run |
| T18 | Packaged build | Launches and completes on target PC | Not run |
