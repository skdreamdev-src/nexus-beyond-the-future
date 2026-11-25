# QA and Acceptance Criteria

## Startup and build
- Opens in the installed engine version with no blocking missing module/content errors.
- Startup map is configured and playable.
- Build/package success is verified with exit code/log evidence.

## Gameplay
- Player movement, camera, jump and collision behave reliably.
- No falling through floor, leaving bounds or unrecoverable stuck states.
- Interaction prompt appears/disappears correctly.
- Every node activates exactly once; progress increments once.
- Gate remains locked until 3/3 and unlocks after 3/3.
- Drone patrol/detection/pursuit/search works and recovers from path failure.
- Ending triggers once; restart and menu flow work.

## UI and polish
- Menu, HUD, pause and end UI readable at target resolution.
- Objective understandable without spoken instructions.
- Important interactions have visual/audio feedback.
- No missing fonts, materials or sounds.

## Stability/performance
- No known blocking crashes or persistent severe runtime errors.
- Measure actual performance on user's PC at documented settings and resolution.
- Do not state target FPS until measured.
- Test packaged build on target PC if packaging is part of delivery.
