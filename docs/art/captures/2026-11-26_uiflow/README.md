# Menu and game-flow QA: every button pressed and checked (2026-11-26)

Real frames from the packaged **Win64 Shipping** build on the development PC: Intel UHD 630, over Remote Desktop, desktop 1920×1080 at 125 % scaling. The same flows also passed in the editor's game mode. How the driver works and why: ADR-021.

## What was tested
`Nexus.ps1 uitest` (editor) and `Nexus.ps1 package-test menus|replay` (Shipping) start the game at the main menu. They press the real buttons the way a player does, then check what each press did to the game.

- **Mouse:**
  - a click is a move, a button-down and a button-up at the button's centre, sent through the same Slate entry points that Windows input uses;
  - a hit test first confirms the button is the top widget under that point.
- **Keyboard and gamepad:** keys and pad buttons take the normal route, through the focused widget, then the game viewport and Enhanced Input.
- **Layout audit** on every screen: no text outside the screen, clipped, overlapping or crowded against its neighbour, with the smallest text measured in pixels.
- **Player settings:** the test takes a snapshot first and restores it afterwards, including after a failure.

| Flow | Steps | Covers |
|---|---|---|
| `menus` | 62 | Main menu: Settings (both sliders, invert, all 4 quality levels, display mode both ways), Controls, Back, Escape, gamepad D-pad/A/B, keyboard arrows/Enter. Start Mission. In the district: the HUD and the briefing terminal; the autopilot restores one station; Escape, P and the gamepad Menu button pause; the pause menu's Settings, Controls, Resume, Restart Mission (fresh run checked) and Main Menu; finally QUIT closes the game |
| `replay` | 18 | Two full missions. The end screen: Play Again (mouse) gives a fresh run with the gateway locked again; after the second mission, Main Menu (D-pad + A). Then Start Mission again; Quit to Desktop from the pause menu closes the game |

A run passes only if the final Quit click closes the game with exit code 0, `result=PASS` is in the result file, and the game wrote its clean-shutdown line. "Fresh run" means:
- stations 0/3 and all 3 nodes inactive;
- the gateway is locked;
- the briefing is unread;
- no units, reboots or logs are counted, and mission time has restarted;
- the hero is at the player start;
- the HUD shows POWER 0/3;
- the game has input focus again.

## Results on the final build
| Run | Result | Files |
|---|---|---|
| Shipping, `menus`, 1280×720 window | **PASS 62/62**, 88 s, no real desktop input during the run | `UIFlowResult_Shipping_menus.txt`, `BootTrace_Shipping_menus.txt` |
| Shipping, `replay`, 1280×720 window | **PASS 18/18**, 214 s; the second mission's time (84 s) was its own | `UIFlowResult_Shipping_replay.txt` |
| Shipping, `menus`, fullscreen as a player launches it (1536×864, UI scale 0.8) | **PASS 62/62**, 76 s | `UIFlowResult_Shipping_menus_fullscreen.txt` |
| Shipping, original end-to-end autopilot (regression) | **PASS**, 22.89 FPS (autopilot's own count) | `AutopilotResult_Shipping.txt` |
| Editor, `menus` and `replay` | **PASS 62/62** and **18/18** | `UIFlowResult_Editor_*.txt` |

## Bugs found and fixed
| # | Found | Fix |
|---|---|---|
| 1 | The Graphics quality button read **LOW** while every quality group ran at Epic. A fresh settings file stores "default screen percentage" (0), and the engine's overall level then reports −1 | The label reads the live quality groups |
| 2 | Changing Graphics quality also re-applied the saved window mode, so a windowed game jumped to fullscreen | Quality changes apply quality only |
| 3 | The Display mode label showed the saved mode, not the actual window, and switching back did not restore the window size | The label follows the live window; switching to fullscreen remembers the window size first |
| 4 | After pausing, **RESUME had no keyboard/gamepad focus**: the input mode focused the menu after the code that focused the button. Pad players could not press A to resume. The end screen used the same code | The input mode now names the button itself (`EnterMenuInput`) |
| 5 | The focused button looked like every other button, so keyboard and gamepad players could not see their selection | Focus shows the hover look; sliders and the checkbox brighten |
| 6 | 7 texts measured **10.7–11.5 px** at 720p: the HUD's POWER, VITALS and INTEGRITY, the controls hint, the settings note, the controls tip and the menu footer. From their sizes in code, the terminal header (11 pt, 9.8 px) and footer (12 pt) were smaller still | Minimum text size 14 pt: 12.4 px at 720p, 14.9 px at 1536×864, 18.7 px at 1080p |
| 7 | Controls header: "KEYBOARD / MOUSE" ran into "GAMEPAD", **4 px** apart, which is closer than the 5 px between words | Keyboard column 190 → 220: now 28 px apart |
| 8 | The briefing terminal opened one frame too short: its text spilled below the panel and under "Move away to close" | Explicit wrap widths for the terminal and objective texts. Auto-wrap measures with the previous frame's width |
| 9 | The main menu's "readability gradient" was a flat band, so a hard vertical edge cut through the gateway | A real gradient (`UNexusGradient`) |

`BeforeAfter_UIFixes.png` shows fixes 7, 8 and 9. The other fixes are visible in the screenshots below; the result files show their checks passing.

## Screenshots (Shipping)
| File | Shows |
|---|---|
| `UIFlow_MainMenu.png` | Main menu with the gradient shade; START MISSION shows the focus highlight |
| `UIFlow_Settings.png` | Settings panel opened by a mouse click |
| `UIFlow_Controls.png` | Controls list with the wider keyboard column |
| `UIFlow_GamepadFocus.png` | After D-pad down: SETTINGS is visibly selected |
| `UIFlow_Terminal.png` | The briefing terminal at the moment it opens: the panel fits its text |
| `UIFlow_Pause.png` | Pause menu, RESUME focused, over a station that just came online (1/3) |
| `UIFlow_AfterRestart.png` | The district after Restart Mission: back at the arrival platform, POWER 0/3 |
| `UIFlow_EndScreen.png` | End screen of the first mission, PLAY AGAIN focused |
| `UIFlow_Fullscreen_MainMenu.png`, `UIFlow_Fullscreen_Controls.png` | The same screens in fullscreen at 1536×864 |

## Limits of this evidence
- **Synthetic input:** the input enters Slate where Windows input enters, but no physical mouse or gamepad was used. No gamepad is connected to this PC. Gamepad buttons were sent as the primary user's default input device.
- **Fullscreen renders at 1536×864 on this 125 % display:** the game is not DPI-aware (the engine default), so Windows scales the picture up to 1920×1080. Making it DPI-aware would render 1.6× as many pixels on this GPU. That decision is left to the user (see IMPLEMENTATION_STATUS).
- **1920×1080 window:** it cannot be opened on this PC, because it does not fit the scaled desktop. For 16:9 the UI scale grows with screen height, so the 1080p layout is the 720p layout ×1.5 and the smallest text is 18.7 px.
- **Movement and camera feel:** these still need a person at the PC (T04).
- **Desktop interference:** the test window sits on the live desktop. A real key press or click during a run is recorded in the result (`real_inputs_from_desktop`), and so is the number of frames in a failed step. One development run stalled: 56 frames in 120 s, with an audio underrun and no driver event, so the cause was the session, not the game.
