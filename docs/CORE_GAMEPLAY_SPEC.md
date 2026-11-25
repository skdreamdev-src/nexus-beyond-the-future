# Core Gameplay Specification

## Player controls (initial keyboard/mouse target)
- WASD: move.
- Mouse: camera look.
- Space: jump.
- Shift: optional sprint if it does not disrupt movement tuning.
- E: interact.
- Escape: pause/menu.
- Keep mappings centralized and extensible for controller support later.

## Interaction
- Detect valid interactables in a configurable forward range using trace or overlap plus line-of-sight validation.
- Display a contextual prompt only when a valid target is available.
- On E, validate target/state, execute once, play feedback and broadcast state change.
- Prompt disappears when target leaves range, is occluded (where appropriate), or becomes invalid.
- Avoid relying on widget overlap or per-frame actor scans.

## Three power nodes
- States: Inactive → Activating (optional short sequence) → Active.
- Each node activates once only.
- Each activation updates one authoritative objective tracker.
- Player may activate nodes in any order unless level design intentionally explains otherwise.
- Show `Power Nodes: n/3` and a clear visual state per node.
- Do not increment progress twice after repeated input or re-entry.

## Drone AI
- Patrol: route points in a defined zone.
- Alert: player detected; clear sound/light cue.
- Pursue: approach player within bounded radius.
- Attack/hazard: only if telegraphed, avoidable and tested; otherwise use a non-lethal detection/hazard encounter.
- Search/Return: if player escapes, search briefly then resume patrol.
- Use NavMesh where appropriate. Detect missing nav data. Recover from path failures and avoid permanent stuck states.

## Gateway
- Starts locked.
- Unlocks only when objective count equals three.
- Communicates locked/unlocked state with text, light, animation and sound.
- Triggers ending once; prevent repeated overlap triggering.

## UI
- Main menu: title, Play, Settings (implement basic master volume if feasible; otherwise clearly label unimplemented setting), Quit.
- HUD: objective, node count, interaction prompt; health only if damage is implemented.
- Pause: Resume, Restart, Main Menu.
- End: completion message, Restart, Main Menu.
- Use safe margins and test 16:9 common resolutions; readable contrast and font sizes.

## Audio and feedback
- Minimal ambient district loop, node activation cue, drone alert cue, gateway unlock cue and ending sting.
- Use original/licensed sounds only. Provide mute/volume control if feasible.
