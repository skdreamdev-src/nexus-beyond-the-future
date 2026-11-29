# Trailer with the Blender characters (2026-11-29)

The capture behind the current portfolio trailer, [docs/portfolio/NEXUS_Trailer.mp4](../../../portfolio/NEXUS_Trailer.mp4): 101.8 s, 1920×1080, 30 fps, 67 MB. It is the five-sector campaign trailer, recorded again after the hero and the combat robot were rebuilt in Blender (ADR-028). The trailer it replaces, recorded the same morning with the character pass 2 armour, is documented in [2026-11-29_campaign_trailer](../2026-11-29_campaign_trailer/README.md).

| File | Shows |
|---|---|
| `Record_Summary.txt` | The capture: 26,972 of 26,972 frames at 1920×1080, none skipped, at a fixed 30 fps step. It holds 899.1 s of game time, recorded in 1,701 s |
| `Trailer_Plan.txt` | The 21 beats of the cut (`Scripts/Video/trailer_cut_blender.json`) and where each sits in the trailer |
| `Trailer_ContactSheet.jpg` | One frame per second of the finished trailer |
| `Trailer_BeforeAfter.jpg` | The same four moments in the morning's trailer and in this one: the arrival, a robot fight, a power station, the last gateway |

- **How it was made:**
  - **Recording:** `Nexus.ps1 record RawCaptures/2026-11-29_blender_campaign "NexusAutopilotCampaign NexusRecordPngEvery=100000"` in editor game mode, with DPI awareness switched on for this process only.
  - **Cut:** `python -I Scripts/Video/make_trailer.py RawCaptures/2026-11-29_blender_campaign <out> --beats Scripts/Video/trailer_cut_blender.json`.
- **Who played:** the project's autopilot played the whole campaign, from the main menu through NEXT SECTOR to the final screen. Result: PASS, 5/5 sectors, 16/16 stations, 830.4 s of mission time. The closing card credits the creator, Sude Karatas, and makes no claim about who played.
- **The cut:**
  - **Re-timing:** the morning's cut was moved onto this playthrough by the game events each beat shows: sector loads, the first drone alert, station activations and the ending sting. The beats moved by 0 to 9.2 s and were checked side by side against the old frames.
  - **One beat changed:** in this run the last robot in the Nexus Core never spotted the hero, so that fight is missing. A Cryo Archive fight (`cryo_robot`, 551.3–555.3 s of the capture) takes its place. The trailer still has two close robot fights.
  - **Closing card:** it now says "scripted Blender and Geometry Script art", because the characters are Blender meshes.
- **Poster:** `docs/portfolio/trailer_poster.jpg` is frame 26,466 of this capture, the hero at the open last gateway. It is the same moment as the previous poster.
- **The soundtrack:** rebuilt from the game's own sounds at the frames where they played (mean −16.1 dB, peak −0.3 dB).
- **Raw frames:** 7.9 GB in `RawCaptures/2026-11-29_blender_campaign/`. They are kept on the development PC only (git-ignored).
