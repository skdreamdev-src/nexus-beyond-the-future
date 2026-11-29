# Campaign trailer (2026-11-29)

The capture behind the second portfolio trailer (101.8 s, 1920×1080, 30 fps, 68 MB), with the character pass 2 armour. The same afternoon it was replaced by a re-record with the Blender-built characters ([2026-11-29_blender_trailer](../2026-11-29_blender_trailer/README.md)); this folder keeps its record. It had replaced the first trailer (73 s, the district only, before the campaign and the character and planet passes; see [2026-11-27_gameplay](../2026-11-27_gameplay/README.md)).

| File | Shows |
|---|---|
| `Record_Summary.txt` | the capture: 27,247 of 27,247 frames at 1920×1080, none skipped, a fixed 30 fps step, 908.2 s of game time recorded in 1,751 s |
| `Trailer_Plan.txt` | the 21 beats of the cut (`Scripts/Video/trailer_cut_campaign.json`) and where each sits in the trailer |
| `Trailer_ContactSheet.jpg` | one frame per second of the finished trailer |

- **How it was made:** `Nexus.ps1 record RawCaptures/2026-11-29_campaign "NexusAutopilotCampaign NexusRecordPngEvery=100000"` (editor game mode, DPI awareness for this process only), then `python -I Scripts/Video/make_trailer.py RawCaptures/2026-11-29_campaign <out> --beats Scripts/Video/trailer_cut_campaign.json`.
- **Who played:** the project's autopilot played the whole campaign from the main menu through NEXT SECTOR to the final screen: PASS, 5/5 sectors, 16/16 stations, 839.7 s of mission time. The closing card credits the creator, Sude Karatas, and makes no claim about who played (ADR-023, ADR-024).
- **The soundtrack:** rebuilt from the game's own sounds at the frames where they played, with the menu music as the bed and the district ambience under every gameplay beat (every sector's game mode plays the same ambient loop).
- **Raw frames:** 7.9 GB in `RawCaptures/2026-11-29_campaign/`, kept on the development PC only (git-ignored).
