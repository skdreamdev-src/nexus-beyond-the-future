# Phase C captures (2026-11-26)

Real in-engine renders from UE 5.8.3 on the development PC: Intel UHD 630, SM5, over Remote Desktop. None of these are concept images.

## Showcase stage
Map `L_Showcase`, captured with `Nexus.ps1 showcase`. It uses movable lighting.

| File | Shows | Spec |
|---|---|---|
| `Street_Row.png` | The full street set, right to left: bench, green and pink planter trees, vending kiosk, info pillar, portrait holo board, lamp post v2 | ST-01 to ST-05 |
| `Street_BenchTrees.png` | Bench with warm wood slats; planter trees with two-tone canopies, white rim and azure base strip | ST-02, ST-03 |
| `Street_KioskPillar.png` | Vending kiosk (holo screen, product window, slot, keypad) and info pillar (vertical holo screen) | ST-04 |
| `Street_BoardLamp.png` | Portrait holo board and lamp post v2 (curved neck, azure underside light) | ST-05, ST-01 |
| `Reactor_ThreeQuarter.png`, `Reactor_Base.png` | Hub reactor v2 at full power (display override 1.0): stepped dais, rib frame, glass column, energy core, halo rings, crown | ENV-06 |

## District
Map `L_ResearchDistrict`, captured with `Nexus.ps1 showcase L_ResearchDistrict` using baked lighting. The stations are not active in these shots, so the reactor shows its dormant level.

| File | Shows | Spec |
|---|---|---|
| `Shot_10_Vista.png` | From the arrival platform: white towers, the research facility, and the NEXUS spire with its halo behind the gateway | ARC-01/02/03 |
| `Shot_17_SpireHalo.png` | From the plaza: the spire stands on the gateway axis, with the halo ring behind the locked (amber) gateway | ARC-02 |
| `Shot_13_HubReactor.png` | Hub reactor in the district (dormant) with the mezzanine and the skyline | ENV-06 |
| `Shot_14_ArrivalStreet.png` | Player view at the start: trees framing the exit to the bridge, a bench, lamps | ST-01 to ST-03 |
| `Shot_15_PlazaStreet.png` | Plaza dressing: tree, benches, lamps, modular block B behind the rail | ST, ARC-05 |
| `Shot_16_BackdropNorth.png` | North backdrop: research facility and modular block, seen from the hub | ARC-03/05 |
| `Shot_00_MainMenu.png` | Main menu with the new skyline behind the decorative gateway | — |

## In game
Frames from the rendered autopilot (`Nexus.ps1 autopilot-visual`, 1280×720, Epic scalability, baked lighting), after 3/3 stations.

| File | Shows |
|---|---|
| `InGame_LaneSkyline.png` | Security lane with powered lamps; white towers with azure strips and saucer decks |
| `InGame_HubTree.png` | Hub outer ring: planter tree, pillar strips, modular block |
| `InGame_PlazaStreet.png` | Plaza: kiosk, holo board, bench, lamp v2, backdrop block |

## Known limits (honest)
- **Halo glow:** the spire's halo reads as a white ring with struts. Its azure inner edge tonemaps toward white at that brightness, so it does not read as a strong blue energy ring yet.
  - **Correction (2026-11-27):** the cause was misdiagnosed. The inner edge is a torus, and every torus was built in material slot 0 (a Geometry Script material-ID bug), so it rendered in the white facade material. Fixed, with halo version 2, in ADR-022: [captures/2026-11-27_polish](../2026-11-27_polish/README.md).
- **Skyline style:** towers are hard-surface blockouts with procedural window grids. A faint emissive "city uplight" (`FacadeGlow`) keeps the shadowed faces white at night.
- **Performance:** the rendered run measured 18.01 FPS against 19.53 before Phase C. See `docs/TEST_PLAN.md`.
- **GPU hang:** one district capture run stopped with the intermittent GPU hang (`DXGI_ERROR_DEVICE_HUNG`) right after a screenshot. The rerun passed.
