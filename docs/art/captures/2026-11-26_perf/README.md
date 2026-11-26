# Performance pass: before/after captures (2026-11-26)

Real in-engine renders from UE 5.8.3 on the development PC (Intel UHD 630, SM5, over Remote Desktop). Each image puts the Phase C capture (left) next to the same camera after the performance pass (right). The changes are recorded in ADR-018.

| File | Camera | What to check |
|---|---|---|
| `Compare_Shot_10_Vista.png` | Arrival vista, district | The skyline facades are unchanged. The distant facades now skip screen-space reflections. The city floor keeps its tower reflections. |
| `Compare_Shot_17_SpireHalo.png` | Plaza toward the spire | Spire, halo and towers are unchanged. |
| `Compare_Shot_13_HubReactor.png` | Hub reactor, dormant | The reactor looks the same. Its core light is now switched off while dormant. |
| `Compare_Reactor_ThreeQuarter.png` | Showcase stage, reactor at full power | The dais and nearby props are lit as before with the smaller core light (850 instead of 2000). |

The mean per-pixel difference between the two sides is 1–3 on a 0–255 scale, which includes film grain and TAA noise. The only visible difference in the whole set was the city floor in an intermediate matte version. That change was reverted (see ADR-018).

Measured result: rendered autopilot at 21.31 FPS against 18.01 after Phase C (GPU 42.5 ms against 50.6 ms). The 7-view perf probe average went from 43.4 to 36.1 ms.
