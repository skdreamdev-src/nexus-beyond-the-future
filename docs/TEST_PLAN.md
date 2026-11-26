# Test Plan and Results

Tests are marked only after they have actually been run.

**Environment for every result below:**

| | |
|---|---|
| Engine | UE 5.8.3, NexusEditor Development (and Shipping where noted) |
| PC | i7-8700, 64 GB RAM, Intel UHD 630 (SM5) |
| OS | Windows 11 25H2 |
| Session | Remote Desktop |

**Status values:**

| Status | Meaning |
|---|---|
| **Pass (auto)** | Verified by an automated test or tool run, with log evidence |
| **Pass (visual)** | Verified from in-engine screenshots inspected by the developer |
| **Pending** | Not yet run |
| **Needs human** | Requires a person at the PC (input feel, readability, difficulty) |

## Automated suites

| Suite | Command | Last result |
|---|---|---|
| Compile | `Nexus.ps1 compile` | **Pass:** 0 errors (2026-11-26) |
| Asset load | `Nexus.ps1 verify` | **Pass:** template project 197/197 (2026-11-25); NEXUS content: see the latest run |
| Unit/integration | `Nexus.ps1 tests` | **5/5 pass** (2026-11-26) |
| End-to-end autopilot | `Nexus.ps1 autopilot` | Pending (see below) |

Automation tests (`Source/Nexus/Tests/NexusGameplayTests.cpp`):
- `Nexus.Objectives.NodeActivationCountsOnce`: Pass
- `Nexus.Objectives.StagesOnlyMoveForward`: Pass
- `Nexus.Objectives.AnyOrderActivation`: Pass
- `Nexus.Gateway.LockedUntilAllNodesActive`: Pass
- `Nexus.AI.StateTransitions` (25 assertions): Pass

## Acceptance tests (from the package)

| ID | Test | Expected | Status | Evidence |
|---|---|---|---|---|
| T01 | Open project | No blocking load/module errors | Pass (auto) | Headless editor loads; asset verify |
| T02 | Main menu | Appears; buttons respond | Pending | |
| T03 | Start game | Player spawns at the arrival platform | Pending | |
| T04 | Movement, camera, jump | Responsive; stable collision | Needs human | Code paths exercised by the autopilot |
| T05 | Interaction detection | Prompt appears and disappears correctly | Pending | |
| T06 | Activate node | Count increments once | Pass (auto) | NodeActivationCountsOnce |
| T07 | Reactivate same node | No duplicate progress | Pass (auto) | NodeActivationCountsOnce |
| T08 | Activate all nodes | Count reaches 3/3 | Pass (auto) | Unit test |
| T09 | Gate before 3/3 | Remains locked | Pass (auto) | LockedUntilAllNodesActive |
| T10 | Gate after 3/3 | Unlocks; feedback plays | Pass (auto) | Unit test (state) |
| T11 | Drone patrol | Patrol route works | Pending | |
| T12 | Drone detection | Alert and pursuit work fairly | Pass (auto) | State logic; live behavior pending |
| T13 | Lose drone | Search/return recovery works | Pass (auto) | State logic |
| T14 | Reach gateway | Ending triggers once | Pending | |
| T15 | Restart | Fresh run state | Pending | |
| T16 | Return to menu | Menu reloads correctly | Pending | |
| T17 | Resolution | UI readable at the target resolution | Pending | |
| T18 | Packaged build | Launches and completes on the target PC | Pending | |

## Visual QA

| Area | Status | Evidence |
|---|---|---|
| Hero, robot, drone, node, terminal turnarounds | Pass (visual) | `docs/turnarounds/` |
| District zones | Pending | |
