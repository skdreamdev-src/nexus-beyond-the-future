# Technical Architecture — Proposed, subject to inspection

## Suggested systems
- Player character + controller/input configuration.
- Interaction interface and interaction component.
- Power node actor/component.
- Single authoritative objective manager/subsystem or game-state owner.
- Drone character + AI controller/state logic.
- Gateway actor listening to objective completion.
- Game mode/state for flow.
- UI widgets for menu, HUD, pause and ending.

## Responsibilities
- Player: movement/camera and player-specific state.
- Interaction component: target detection, prompt target and interaction request.
- Interactable: contract for availability, prompt text and activation.
- Objective owner: count/state and completion event; no widget owns objective truth.
- Node: local state and visual feedback; reports activation once.
- Drone AI: state transitions and movement; no hard dependency on UI.
- Gateway: reacts to objective-complete event and triggers ending once.
- UI: displays state and sends player commands through controller/game flow.

## Blueprint/C++ guidance
Choose after examining project and user skill/toolchain. C++ is useful for reusable contracts/components/state; Blueprint is useful for visual assembly, tuning, widgets, VFX and sequencing. A Blueprint-only first slice is acceptable if it is clean and documented. Avoid unnecessary C++ merely to look advanced.

## Folder convention (adapt existing project)
`Content/NEXUS/Characters/Player/`, `Characters/Enemies/`, `Environment/Modular/`, `Environment/SetDress/`, `Interactables/`, `Gameplay/`, `UI/`, `Audio/`, `VFX/`, `Maps/`, `Cinematics/`, `Data/`.
Source folders should mirror logical systems if C++ is used. Do not move existing assets without checking references.
