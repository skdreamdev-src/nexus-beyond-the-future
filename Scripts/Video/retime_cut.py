#!/usr/bin/env python3
"""Move a trailer cut onto a new capture of the same playthrough (ADR-031).

A cut (Scripts/Video/trailer_cut_*.json: [name, start, end, caption]) is timed in seconds of one capture. After a
re-record the same moments happen a little earlier or later. Each beat is re-timed by the nearest game event at or
before its start that both captures share: a sector load, or the n-th time a sound played in that sector (station
activation, gateway unlock, ending sting, terminal, checkpoint; drone and robot alerts only for fight beats, since the AI
can differ between runs). The beat keeps its offset from that event and its length.

    python -I Scripts/Video/retime_cut.py <old capture> <new capture> <old cut.json> <new cut.json> [--sheet side_by_side.jpg]

The sheet shows each beat's middle frame in the old capture (left) and the new one (right), to check by eye that the
same moment was found. Fights depend on the AI and can differ between runs: check those beats in particular.
"""
import argparse
import csv
import json
import os

from PIL import Image, ImageDraw

FPS = 30
ANCHOR_SOUNDS = ("SW_Node_Activate", "SW_Gateway_Unlock", "SW_Ending_Sting", "SW_Drone_Alert", "SW_Robot_Alert",
                 "SW_Terminal_Beep", "SW_Checkpoint")
AI_SOUNDS = ("SW_Drone_Alert", "SW_Robot_Alert")


def read(capture):
    """Segments (one per map visit: map name, first frame, last frame) and anchor events per segment."""
    segments = []
    with open(os.path.join(capture, "frames.csv"), newline="") as f:
        for row in csv.DictReader(f):
            i, m = int(row["frame"]), row["map"]
            if not segments or segments[-1][0] != m:
                segments.append([m, i, i])
            segments[-1][2] = i
    anchors = [{} for _ in segments]   # per segment: sound -> [frames]

    def segment_of(frame):
        for k, (_, a, b) in enumerate(segments):
            if a <= frame <= b:
                return k
        return None

    with open(os.path.join(capture, "sounds.csv"), newline="") as f:
        for row in csv.DictReader(f):
            if row["kind"] not in ("2d", "3d") or row["sound"] not in ANCHOR_SOUNDS:
                continue
            frame = int(row["frame"])
            k = segment_of(frame)
            if k is not None:
                anchors[k].setdefault(row["sound"], []).append(frame)
    return segments, anchors, segment_of


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("old_capture")
    ap.add_argument("new_capture")
    ap.add_argument("old_cut")
    ap.add_argument("new_cut")
    ap.add_argument("--sheet", default=None)
    args = ap.parse_args()

    old_segments, old_anchors, old_segment_of = read(args.old_capture)
    new_segments, new_anchors, _ = read(args.new_capture)
    if [s[0] for s in old_segments] != [s[0] for s in new_segments]:
        raise SystemExit("the captures visit different maps: {} vs {}".format([s[0] for s in old_segments], [s[0] for s in new_segments]))

    beats = json.load(open(args.old_cut, encoding="utf-8"))
    out = []
    pairs = []
    for name, start, end, caption in beats:
        f0 = int(round(start * FPS))
        k = old_segment_of(f0)
        # Candidates: the sector load, then every shared sound event at or before the beat's start
        best = ("load", 0, old_segments[k][1], new_segments[k][1])
        # AI alerts can differ between runs: only fight beats (named after the drone or robot) may use them
        fight = "drone" in name or "robot" in name
        for sound, frames in old_anchors[k].items():
            if sound in AI_SOUNDS and not fight:
                continue
            for n, fa in enumerate(frames):
                new_frames = new_anchors[k].get(sound, [])
                if fa <= f0 and n < len(new_frames) and fa > best[2]:
                    best = (sound, n, fa, new_frames[n])
        sound, n, fa, fb = best
        shift = (fb - fa) / FPS
        new_start, new_end = round(start + shift, 1), round(end + shift, 1)
        out.append([name, new_start, new_end, caption])
        pairs.append((name, start, end, new_start, new_end))
        print("{:18s} {:7.1f}-{:7.1f} -> {:7.1f}-{:7.1f}  shift {:+6.1f} s  by {} #{} in {}".format(
            name, start, end, new_start, new_end, shift, sound, n + 1, old_segments[k][0]))
    with open(args.new_cut, "w", encoding="utf-8") as f:
        f.write("[\n" + ",\n".join("  " + json.dumps(b) for b in out) + "\n]\n")

    if args.sheet:
        tw, th = 384, 216
        sheet = Image.new("RGB", (tw * 2 + 20, (th + 24) * len(pairs)), (12, 14, 20))
        d = ImageDraw.Draw(sheet)
        for row, (name, a, b, na, nb) in enumerate(pairs):
            y = row * (th + 24)
            for col, (cap, t) in enumerate(((args.old_capture, (a + b) / 2), (args.new_capture, (na + nb) / 2))):
                path = os.path.join(cap, "frame_{:06d}.jpg".format(int(round(t * FPS))))
                if os.path.isfile(path):
                    with Image.open(path) as im:
                        sheet.paste(im.convert("RGB").resize((tw, th)), (col * (tw + 20), y + 20))
            d.text((4, y + 4), "{}  old {:.1f} s | new {:.1f} s".format(name, (a + b) / 2, (na + nb) / 2), fill=(230, 230, 230))
        sheet.save(args.sheet, quality=85)


if __name__ == "__main__":
    main()
