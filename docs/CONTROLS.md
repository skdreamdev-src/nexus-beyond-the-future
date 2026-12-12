# Controls

Bindings are defined in one place: `Source/Nexus/Core/NexusInputSubsystem.cpp` (Enhanced Input, built at runtime).

| Action | Keyboard / mouse | Gamepad |
|---|---|---|
| Move | W A S D | Left stick |
| Look | Mouse | Right stick |
| Jump | Space | A |
| Sprint (hold) | Left Shift | L3 |
| Dodge (brief invulnerability) | Left Ctrl | B |
| Strike / combo (tap repeatedly) | Left mouse | X |
| Charged strike (hold, release) | Right mouse | Y |
| Interact | E | RB |
| Pause | Esc or P | Menu |
| Rumble (feedback, not an input) | — | On by default; turn it off with "Vibration" in Settings |

These settings are in the Settings panel, are saved between sessions, and apply immediately:
- master volume
- look sensitivity
- invert look Y
- vibration (gamepad rumble on or off; turning it on plays a short tick)
- difficulty (Easy / Medium / Hard): the hero's integrity (16 / 10 / 6) and how sharp the security units are; it applies at once, and best times are kept per difficulty (ADR-032)
- graphics quality (Low / Medium / High / Epic)
- display mode (fullscreen / windowed)

In menus, Escape or gamepad B goes back.

On a gamepad, the controller rumbles when the hero is hit or defeated, when a power node comes online (a short, soft
pulse) and when a gateway unlocks. Every rumble goes through one gate (`UNexusGameInstance::PlayRumble`), so the
"Vibration" setting turns all of them off.
