# Final trailer, with each sector's ambience (2026-12-01)

The capture behind the current portfolio trailer, [docs/portfolio/NEXUS_Trailer.mp4](../../../portfolio/NEXUS_Trailer.mp4): 101.8 s, 1920×1080, 30 fps, 68 MB. It is the five-sector campaign trailer, recorded again from the final build (ADR-031) so that each sector is heard with its own ambience (ADR-030). The cut is the one from 2026-11-29 ([2026-11-29_blender_trailer](../2026-11-29_blender_trailer/README.md)), moved onto this playthrough.

| File | Shows |
|---|---|
| `Record_Summary.txt` | The capture: 27,026 of 27,026 frames at 1920×1080, none skipped, at a fixed 30 fps step. It holds 900.9 s of game time, recorded in 2,213 s (other projects were building on the PC at the same time; the fixed step makes the frames independent of that) |
| `Trailer_Plan.txt` | The 21 beats of the cut (`Scripts/Video/trailer_cut_final.json`) and where each sits in the trailer |
| `Trailer_ContactSheet.jpg` | One frame per second of the finished trailer |
| `Retime_SideBySide.jpg` | Each beat's middle frame in the 2026-11-29 capture (left) and in this one (right) |

- **How it was made:**
  - **Recording:** `Nexus.ps1 record RawCaptures/2026-12-01_final_campaign "NexusAutopilotCampaign NexusRecordPngEvery=100000"` in editor game mode.
  - **Re-timing:** `python -I Scripts/Video/retime_cut.py RawCaptures/2026-11-29_blender_campaign RawCaptures/2026-12-01_final_campaign Scripts/Video/trailer_cut_blender.json Scripts/Video/trailer_cut_final.json --sheet <sheet>`. Each beat keeps its offset from the nearest game event both playthroughs share. The beats moved by −1.8 to +3.0 s, the same within each sector, and the side-by-side sheet shows the same moment in all 21, the two robot fights and the drone fights included.
  - **Cut:** `python -I Scripts/Video/make_trailer.py RawCaptures/2026-12-01_final_campaign <out> --beats Scripts/Video/trailer_cut_final.json`, then the audio alone re-encoded 0.7 dB lower (`-c:v copy -af volume=-0.7dB`), because the AAC encoder's overshoot had put the decoded peak at 0.0 dB.
- **Who played:** the project's autopilot played the whole campaign, from the main menu through NEXT SECTOR to the final screen. Result: PASS, 5/5 sectors, 16/16 stations, 832.5 s of mission time. The closing card credits the creator, Sude Karatas, and makes no claim about who played.
- **The soundtrack:** rebuilt from the game's own sounds at the frames where they played. `make_trailer.py` now takes each beat's ambience from the loop the game logged (foundry machinery, skybridge wind, the archive's coolant hiss, the core's pulse; the district keeps its loop; none at the end screen, where the game stops it); until now it had laid the district loop under every sector. Mean −16.8 dB, peak −1.0 dB (previous trailer −16.1 / −0.3 dB).
- **Not checked by ear:** nobody listened to the trailer. Each beat's ambience was checked against the sounds the game logged, and the levels by measurement.
- **Poster:** `docs/portfolio/trailer_poster.jpg` is frame 26,520 of this capture, the hero at the open last gateway: the same moment as the previous poster, 1.8 s later in this run.
- **Raw frames:** 7.9 GB in `RawCaptures/2026-12-01_final_campaign/`, kept on the development PC only (git-ignored). The older captures are kept too.
