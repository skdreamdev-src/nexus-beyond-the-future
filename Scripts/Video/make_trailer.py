#!/usr/bin/env python3
"""Cut the NEXUS gameplay trailer from a recorder capture (ADR-023).

The capture comes from the running game: -NexusRecord=<dir> (Dev/NexusCaptureSubsystem) saves every frame at a fixed
30 fps game step, with frames.csv (the camera in every frame) and sounds.csv (every sound the game started, with its
frame and position). This script:
  1. finds the story beats in those logs (the menu, the arrival, the briefing terminal, the three stations, the first
     drone and robot encounters, the gateway unlocking, the ending, the end screen),
  2. cuts them together with short dissolves, a few captions, and a closing card,
  3. rebuilds the soundtrack from the game's own sound files (SourceArt/Audio) at the frames where they played: one-shots
     with the game's distance falloff (SA_World: 4 m inner radius, 32 m linear falloff) and stereo position relative to
     the camera, the looping emitters (drone hover, laser charge, station hum, portal) from their logged positions, each
     sector's ambience as logged (ADR-030), and the game's menu music as the music bed.
Nothing is staged: every picture is a frame the game rendered during an autopilot playthrough.

    python Scripts/Video/make_trailer.py <capture_dir> <out.mp4> [--audio-dir SourceArt/Audio] [--font-dir <dir>]
                                         [--beats cut.json] [--sheet contact.png] [--plan-only]

--beats takes a hand-picked cut instead of the automatic one: a JSON list of [name, start, end, caption or null], with
start and end in seconds of the capture's game time (frame = seconds x 30), e.g. Scripts/Video/trailer_cut.json.

Needs Python 3 with numpy and Pillow, and ffmpeg on PATH.
"""
import argparse
import csv
import json
import math
import os
import subprocess
import sys
import wave

import numpy as np
from PIL import Image, ImageDraw, ImageFont

FPS = 30
W, H = 1920, 1080
SR = 44100
DISSOLVE = 6                 # frames of cross-dissolve between beats
MENU_MAP = "L_MainMenu"
DISTRICT_MAP = "L_ResearchDistrict"
ENGINE_FONTS = r"C:\Program Files\Epic Games\UE_5.8\Engine\Content\Slate\Fonts"


# ---------------------------------------------------------------------------------------------------------------------
# Capture logs
# ---------------------------------------------------------------------------------------------------------------------

def read_capture(capture):
    frames = {}
    with open(os.path.join(capture, "frames.csv"), newline="") as f:
        for row in csv.DictReader(f):
            i = int(row["frame"])
            frames[i] = {
                "t": float(row["game_seconds"]),
                "map": row["map"],
                "cam": (float(row["cam_x"]), float(row["cam_y"]), float(row["cam_z"])),
                "yaw": float(row["cam_yaw"]),
            }
    sounds = []
    loops = {}
    stops = {}
    with open(os.path.join(capture, "sounds.csv"), newline="") as f:
        for row in csv.DictReader(f):
            frame, kind = int(row["frame"]), row["kind"]
            if kind == "stop":
                stops[int(row["loop_id"])] = frame
                continue
            if kind in ("loop_pos", "loop_stop"):
                loop = loops.setdefault(int(row["loop_id"]), {"positions": {}, "stop": None})
                if kind == "loop_pos":
                    loop["positions"][frame] = (float(row["x"]), float(row["y"]), float(row["z"]))
                    if row.get("volume"):
                        loop.setdefault("volumes", {})[frame] = float(row["volume"])
                    if row.get("pitch"):
                        loop.setdefault("pitches", {})[frame] = float(row["pitch"])
                else:
                    loop["stop"] = frame
                continue
            event = {"frame": frame, "kind": kind, "loop": int(row["loop_id"]), "sound": row["sound"],
                     "pos": (float(row["x"]), float(row["y"]), float(row["z"])),
                     "volume": float(row["volume"]), "pitch": float(row["pitch"])}
            sounds.append(event)
            if kind.startswith("loop"):
                loop = loops.setdefault(event["loop"], {"positions": {}, "stop": None})
                loop.update(sound=event["sound"], start=frame, volume=event["volume"], kind=kind, first=event["pos"])
    # A sound the game stopped explicitly ends there (a loop also ends at its own logged stop, whichever is first)
    for event in sounds:
        if event["loop"] in stops:
            event["stop"] = stops[event["loop"]]
    for loop_id, loop in loops.items():
        if loop_id in stops:
            loop["stop"] = min(stops[loop_id], loop["stop"]) if loop["stop"] is not None else stops[loop_id]
    images = {}
    for name in os.listdir(capture):
        if name.startswith("frame_") and name.endswith(".jpg"):
            images[int(name[6:12])] = os.path.join(capture, name)
    return frames, sounds, loops, images


def luminance(path):
    with Image.open(path) as im:
        return float(np.asarray(im.convert("L").resize((64, 36))).mean())


# ---------------------------------------------------------------------------------------------------------------------
# The cut
# ---------------------------------------------------------------------------------------------------------------------

def plan(frames, sounds, images):
    district = sorted(i for i, f in frames.items() if f["map"].endswith(DISTRICT_MAP))
    menu = sorted(i for i, f in frames.items() if f["map"].endswith(MENU_MAP))
    if not district:
        sys.exit("no district frames in the capture")

    # The district is held black while its pipelines compile, then fades in: the arrival starts once it is lit
    d0 = next((i for i in district[::5] if i in images and luminance(images[i]) > 22.0), district[0])
    d_last = district[-1]

    def at(name, after=d0, nth=0):
        hits = [s["frame"] for s in sounds if s["sound"] == name and s["frame"] >= after and s["frame"] <= d_last]
        return hits[nth] if len(hits) > nth else None

    s = lambda seconds: int(round(seconds * FPS))
    beats = []
    if menu:
        beats.append(("menu", menu[-1] - s(6.0), menu[-1], None))
    beats.append(("arrival", d0 + s(0.4), d0 + s(4.6), "An abandoned research district"))
    terminal = at("SW_Terminal_Beep")
    if terminal:
        beats.append(("briefing", terminal - s(1.6), terminal + s(2.4), None))
    stations = [f for f in (at("SW_Node_Activate", nth=n) for n in range(3)) if f]
    for n, f in enumerate(stations):
        beats.append((f"station{n + 1}", f - s(2.2 if n == 0 else 1.6), f + s(3.0 if n != 1 else 2.4),
                      "Restore three power stations" if n == 0 else None))
    if terminal and stations:
        mid = (terminal + stations[0]) // 2
        beats.append(("travel", mid - s(1.6), mid + s(1.6), None))
    drone = at("SW_Drone_Alert")
    if drone:
        beats.append(("drone", drone - s(0.6), drone + s(4.2), "The security system is still awake"))
    robot = at("SW_Robot_Alert")
    if robot:
        beats.append(("robot", robot - s(0.5), robot + s(4.0), None))
    gateway = at("SW_Gateway_Unlock")
    if gateway:
        beats.append(("gateway", gateway - s(0.6), gateway + s(4.2), "Open the gateway"))
    ending = at("SW_Ending_Sting")
    if ending:
        beats.append(("ending", ending - s(3.6), ending + s(4.6), None))
    beats.append(("endscreen", d_last - s(4.6), d_last - s(0.2), None))

    # Clamp, sort, merge overlaps (a merged beat keeps the first caption)
    beats = sorted(((name, max(a, district[0] if name != "menu" else 0), min(b, d_last), cap)
                    for name, a, b, cap in beats if b > a), key=lambda x: x[1])
    merged = []
    for beat in beats:
        if merged and beat[1] <= merged[-1][2] + DISSOLVE and beat[0] != "endscreen":
            name, a, b, cap = merged[-1]
            merged[-1] = (name + "+" + beat[0], a, max(b, beat[2]), cap or beat[3])
        else:
            merged.append(beat)
    return merged, d0


# ---------------------------------------------------------------------------------------------------------------------
# Pictures
# ---------------------------------------------------------------------------------------------------------------------

class Frames:
    def __init__(self, images):
        self.images = images
        self.keys = sorted(images)
        self.cache = {}

    def get(self, index):
        # A frame the viewport did not draw (a map load) repeats the last one that was saved
        if index not in self.images:
            earlier = [k for k in self.keys if k <= index]
            index = earlier[-1] if earlier else self.keys[0]
        if index not in self.cache:
            if len(self.cache) > 24:
                self.cache.clear()
            with Image.open(self.images[index]) as im:
                im = im.convert("RGB")
                if im.size != (W, H):
                    # Keep the aspect ratio: scale to cover 1920x1080, then crop the middle (no stretching)
                    scale = max(W / im.width, H / im.height)
                    im = im.resize((max(W, round(im.width * scale)), max(H, round(im.height * scale))), Image.LANCZOS)
                    left, top = (im.width - W) // 2, (im.height - H) // 2
                    im = im.crop((left, top, left + W, top + H))
                self.cache[index] = np.asarray(im, dtype=np.float32)
        return self.cache[index]


def load_fonts(font_dir):
    def font(name, size):
        for d in (font_dir, ENGINE_FONTS):
            if d and os.path.exists(os.path.join(d, name)):
                return ImageFont.truetype(os.path.join(d, name), size)
        return ImageFont.load_default()
    return {"caption": font("Roboto-Bold.ttf", 46), "small": font("Roboto-Regular.ttf", 30),
            "title": font("Roboto-Bold.ttf", 104), "sub": font("Roboto-Light.ttf", 40)}


def text_layer(lines):
    """RGBA overlay: [(text, font, (x, y), anchor, rgb)] with a soft shadow"""
    layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    draw = ImageDraw.Draw(layer)
    for text, font, xy, anchor, rgb in lines:
        for dx, dy, a in ((3, 3, 140), (0, 0, 255)):
            draw.text((xy[0] + dx, xy[1] + dy), text, font=font, anchor=anchor, fill=(0, 0, 0, a) if a != 255 else rgb + (255,))
    arr = np.asarray(layer, dtype=np.float32)
    return arr[..., :3], arr[..., 3:] / 255.0


def caption_layer(fonts, text):
    accent = (90, 170, 255)
    rgb, alpha = text_layer([(text, fonts["caption"], (96, H - 196), "ls", (240, 246, 255))])
    # A short azure rule above the caption, in the game's accent colour (clear of the HUD's controls hint below)
    alpha[H - 251:H - 245, 96:196] = 1.0
    rgb[H - 251:H - 245, 96:196] = accent
    return rgb, alpha


def end_card(fonts):
    rgb, alpha = text_layer([
        ("NEXUS", fonts["title"], (W // 2, 430), "ms", (235, 243, 255)),
        ("BEYOND THE FUTURE", fonts["sub"], (W // 2, 495), "ms", (150, 200, 255)),
        # The owner's credit (2026-11-28). The footage itself was played by the project's autopilot, so the card makes no
        # claim about who played; the capture notes in the docs say how it was made.
        ("A game by Sude Karatas", fonts["small"], (W // 2, 600), "ms", (225, 234, 248)),
        # Since ADR-028 the hero and the robot are Blender meshes (built by scripts); the rest is Geometry Script
        ("A third-person sci-fi action game  ·  Unreal Engine 5.8  ·  C++  ·  NavMesh AI  ·  scripted Blender and Geometry Script art", fonts["small"], (W // 2, 650), "ms", (170, 180, 195)),
        ("Gameplay captured in engine from the running game.", fonts["small"], (W // 2, 760), "ms", (130, 140, 155)),
    ])
    background = np.zeros((H, W, 3), dtype=np.float32)
    background[:] = (6, 10, 18)
    return background * (1 - alpha) + rgb * alpha


# ---------------------------------------------------------------------------------------------------------------------
# Sound
# ---------------------------------------------------------------------------------------------------------------------

def load_wav(path):
    with wave.open(path) as w:
        data = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).astype(np.float32) / 32768.0
        if w.getnchannels() == 2:
            data = data.reshape(-1, 2).mean(axis=1)
        if w.getframerate() != SR:
            data = np.interp(np.arange(0, len(data), w.getframerate() / SR), np.arange(len(data)), data)
    return data


def attenuation(distance):
    return 1.0 if distance <= 400.0 else max(0.0, 1.0 - (distance - 400.0) / 3200.0)


def pan_gains(cam, yaw, pos):
    dx, dy = pos[0] - cam[0], pos[1] - cam[1]
    length = math.hypot(dx, dy)
    if length < 1.0:
        return 0.707, 0.707
    r = math.radians(yaw)
    right = (-math.sin(r), math.cos(r))     # UE: X forward, Y right
    p = max(-1.0, min(1.0, (dx * right[0] + dy * right[1]) / length)) * 0.8
    a = (p + 1.0) * math.pi / 4.0
    return math.cos(a), math.sin(a)


def mix_audio(timeline, total_frames, frames, sounds, loops, audio_dir):
    out = np.zeros((int(total_frames / FPS * SR) + SR, 2), dtype=np.float32)
    bank = {}

    def wav(name):
        if name not in bank:
            path = os.path.join(audio_dir, name + ".wav")
            bank[name] = load_wav(path) if os.path.exists(path) else None
        return bank[name]

    def add(samples, start_sample, left, right):
        start_sample = int(start_sample)
        if samples is None or start_sample >= len(out):
            return
        if start_sample < 0:
            samples = samples[-start_sample:]
            start_sample = 0
        n = min(len(samples), len(out) - start_sample)
        if n > 0:
            out[start_sample:start_sample + n, 0] += samples[:n] * left
            out[start_sample:start_sample + n, 1] += samples[:n] * right

    def to_out(frame):
        """Timeline sample for a source frame, or None if the frame is not in the cut"""
        for src_a, src_b, out_a in timeline:
            if src_a <= frame <= src_b:
                return (out_a + frame - src_a) / FPS * SR
        return None

    # Music bed (the game's menu music) under the whole trailer, and the sector's ambience under every gameplay beat
    music = wav("SW_Music_Menu_Loop")
    length = int(total_frames / FPS * SR)
    if music is not None:
        reps = np.tile(music, int(len(out) / len(music)) + 1)[:len(out)]
        env = np.zeros(len(out), dtype=np.float32)
        env[:length] = 0.42
        fade = int(1.5 * SR)
        env[:fade] *= np.linspace(0.0, 1.0, fade)
        tail = int(3.0 * SR)
        env[length - tail:length] *= np.linspace(1.0, 0.0, tail)
        out[:, 0] += reps * env
        out[:, 1] += reps * env
    # Each sector's own ambience since ADR-030: the 2D ambience loop the game logged as playing at the beat's first frame,
    # at its logged volume. Older captures (every sector on the district loop) give the same result as before.
    ambiences = [loop for loop in loops.values()
                 if loop.get("kind") == "loop_2d" and str(loop.get("sound", "")).startswith("SW_Amb_")]

    def ambience_at(frame):
        if not ambiences:
            return "SW_Amb_District_Loop", 0.55   # a capture that logged no ambience: the district loop, as before
        playing = [loop for loop in ambiences
                   if loop["start"] <= frame and (loop.get("stop") is None or frame <= loop["stop"])]
        if playing:
            latest = max(playing, key=lambda loop: loop["start"])
            return latest["sound"], latest["volume"]
        return None, 0.0   # the game had stopped its ambience (the ending): none in the trailer either

    for src_a, src_b, out_a in timeline:
        source_map = frames.get(src_a, {}).get("map", "")
        if not source_map or source_map.endswith(MENU_MAP):
            continue
        sound_name, volume = ambience_at(src_a)
        ambience = wav(sound_name) if sound_name else None
        if ambience is None:
            continue
        n = int((src_b - src_a + 1) / FPS * SR)
        offset = int(src_a / FPS * SR) % len(ambience)
        piece = np.tile(ambience, int((offset + n) / len(ambience)) + 2)[offset:offset + n] * volume * 0.55
        ramp = min(int(0.15 * SR), n // 2)
        piece[:ramp] *= np.linspace(0, 1, ramp)
        piece[-ramp:] *= np.linspace(1, 0, ramp)
        add(piece, out_a / FPS * SR, 1.0, 1.0)

    # One-shots, positioned against the camera of the frame they started in
    for event in sounds:
        if event["kind"] not in ("2d", "3d"):
            continue
        t = to_out(event["frame"])
        samples = wav(event["sound"])
        if t is None or samples is None:
            continue
        if abs(event["pitch"] - 1.0) > 0.01:
            samples = np.interp(np.arange(0, len(samples), event["pitch"]), np.arange(len(samples)), samples)
        if "stop" in event:
            # Cut where the game stopped it, with a 10 ms fade (e.g. a laser charge the drone abandons)
            keep = max(0, int((event["stop"] - event["frame"]) / FPS * SR))
            if keep < len(samples):
                samples = samples[:keep].copy()
                ramp = min(int(0.01 * SR), len(samples))
                if ramp > 0:
                    samples[-ramp:] *= np.linspace(1.0, 0.0, ramp)
        gain = event["volume"]
        left = right = 0.707
        if event["kind"] == "3d":
            f = frames.get(event["frame"]) or frames.get(event["frame"] - 1)
            if f:
                gain *= attenuation(math.dist(f["cam"], event["pos"]))
                left, right = pan_gains(f["cam"], f["yaw"], event["pos"])
        add(samples * gain, t, left * 1.41, right * 1.41)

    # Looping 3D emitters, following their logged positions frame by frame
    for loop_id, loop in loops.items():
        if loop.get("kind") != "loop_3d" or loop.get("sound") is None:
            continue
        samples = wav(loop["sound"])
        if samples is None:
            continue
        positions = sorted(loop["positions"].items())
        volumes = sorted(loop.get("volumes", {}).items())
        pitches = sorted(loop.get("pitches", {}).items())

        def sampled(series, frame, default):
            value = default
            for f, v in series:
                if f > frame:
                    break
                value = v
            return value
        stop = loop["stop"] if loop["stop"] is not None else max(frames)
        for src_a, src_b, out_a in timeline:
            a, b = max(src_a, loop["start"]), min(src_b, stop)
            if b <= a:
                continue
            n_frames = b - a + 1
            n = int(n_frames / FPS * SR)
            # Playback rate per frame from the logged pitch (a station's hum steps up when it powers on), integrated
            # into a read position that continues from the loop's start, so the loop stays continuous across beats
            rates = np.array([max(0.25, sampled(pitches, a + k, 1.0)) for k in range(n_frames)])
            rate = np.interp(np.linspace(0, n_frames - 1, n), np.arange(n_frames), rates)
            offset = sum(max(0.25, sampled(pitches, f, 1.0)) for f in range(loop["start"], a)) / FPS * SR
            position = (offset + np.cumsum(rate)) % len(samples)
            piece = np.interp(position, np.arange(len(samples)), samples)
            gl, gr = np.zeros(n_frames), np.zeros(n_frames)
            for k in range(n_frames):
                fr = a + k
                pos = loop["first"]
                for pf, pp in positions:
                    if pf > fr:
                        break
                    pos = pp
                f = frames.get(fr)
                if not f:
                    continue
                g = sampled(volumes, fr, loop["volume"]) * attenuation(math.dist(f["cam"], pos))
                l, r = pan_gains(f["cam"], f["yaw"], pos)
                gl[k], gr[k] = g * l * 1.41, g * r * 1.41
            x = np.linspace(0, n_frames - 1, n)
            ramp = min(int(0.05 * SR), n // 2)
            fade = np.ones(n)
            fade[:ramp] = np.linspace(0, 1, ramp)
            fade[-ramp:] = np.linspace(1, 0, ramp)
            s0 = int((out_a + a - src_a) / FPS * SR)
            m = min(n, len(out) - s0)
            out[s0:s0 + m, 0] += (piece * np.interp(x, np.arange(n_frames), gl) * fade)[:m]
            out[s0:s0 + m, 1] += (piece * np.interp(x, np.arange(n_frames), gr) * fade)[:m]

    out = out[:int(total_frames / FPS * SR)]
    peak = float(np.abs(out).max()) or 1.0
    out = np.tanh(out / peak * 1.6) / math.tanh(1.6) * 0.89     # gentle limiter, peak about -1 dBFS
    return out


def write_wav(path, stereo):
    data = (np.clip(stereo, -1.0, 1.0) * 32767.0).astype(np.int16)
    with wave.open(path, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(data.tobytes())


# ---------------------------------------------------------------------------------------------------------------------
# Assembly
# ---------------------------------------------------------------------------------------------------------------------

def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("capture")
    parser.add_argument("out")
    parser.add_argument("--audio-dir", default=os.path.join(os.path.dirname(__file__), "..", "..", "SourceArt", "Audio"))
    parser.add_argument("--font-dir", default=None)
    parser.add_argument("--sheet", default=None, help="also write a contact sheet (one frame per second)")
    parser.add_argument("--beats", default=None, help="JSON cut: [[name, start_s, end_s, caption or null], ...]")
    parser.add_argument("--crf", type=int, default=21, help="x264 quality (lower = better, larger)")
    parser.add_argument("--maxrate", default="6M", help="bitrate cap, keeps the file small enough for Git LFS")
    parser.add_argument("--plan-only", action="store_true")
    args = parser.parse_args()

    frames, sounds, loops, images = read_capture(args.capture)
    if args.beats:
        with open(args.beats, encoding="utf-8") as f:
            cut = json.load(f)
        last = max(frames)
        beats = []
        for b in cut:
            if len(b) < 3 or not isinstance(b[1], (int, float)) or not isinstance(b[2], (int, float)):
                sys.exit(f"--beats: each beat needs [name, start_s, end_s, caption]: {b}")
            start, end = int(round(b[1] * FPS)), int(round(b[2] * FPS))
            if start < 0 or end > last or end - start < 2 * DISSOLVE:
                sys.exit(f"--beats: '{b[0]}' ({b[1]}-{b[2]} s) is outside the capture (0-{last / FPS:.1f} s) or shorter than {2 * DISSOLVE / FPS:.1f} s")
            beats.append((b[0], start, end, b[3] if len(b) > 3 else None))
        d0 = None
    else:
        beats, d0 = plan(frames, sounds, images)
    lead_in = 12                       # frames of black before the menu fades in
    card = 5 * FPS                     # closing card
    timeline = []                      # (source start, source end, output start frame)
    cursor = lead_in
    for n, (name, a, b, cap) in enumerate(beats):
        if n > 0:
            cursor -= DISSOLVE
        timeline.append((a, b, cursor))
        cursor += b - a + 1
    card_start = cursor - DISSOLVE
    total = card_start + card
    print(f"{'hand-picked cut' if d0 is None else f'district lit from frame {d0}'}; {len(beats)} beats, {total / FPS:.1f} s in all")
    for (name, a, b, cap), (_, _, o) in zip(beats, timeline):
        print(f"  {o / FPS:6.2f} s  {name:28s} frames {a}-{b} ({(b - a + 1) / FPS:.1f} s)  {cap or ''}")
    if args.plan_only:
        return

    fonts = load_fonts(args.font_dir)
    captions = {n: caption_layer(fonts, cap) for n, (_, _, _, cap) in enumerate(beats) if cap}
    closing = end_card(fonts)
    source = Frames(images)

    wav_path = os.path.splitext(args.out)[0] + "_mix.wav"
    write_wav(wav_path, mix_audio(timeline, total, frames, sounds, loops, args.audio_dir))

    cmd = ["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}", "-r", str(FPS),
           "-i", "-", "-i", wav_path, "-c:v", "libx264", "-preset", "slow", "-crf", str(args.crf), "-maxrate", args.maxrate,
           "-bufsize", "12M", "-pix_fmt", "yuv420p",
           "-c:a", "aac", "-b:a", "192k", "-shortest", "-movflags", "+faststart", args.out]
    encoder = subprocess.Popen(cmd, stdin=subprocess.PIPE)
    sheet = []
    for k in range(total):
        picture = np.zeros((H, W, 3), dtype=np.float32)
        weight = 0.0
        for n, (a, b, o) in enumerate(timeline):
            if o <= k <= o + (b - a):
                local = k - o
                w = 1.0
                if n > 0 and local < DISSOLVE:
                    w = (local + 0.5) / DISSOLVE
                if n < len(timeline) - 1 and (b - a) - local < DISSOLVE:
                    w = min(w, ((b - a) - local + 0.5) / DISSOLVE)
                img = source.get(a + local)
                if n in captions and 12 <= local <= 12 + 2.6 * FPS:
                    rgb, alpha = captions[n]
                    fade = min(1.0, (local - 12) / 9.0, (12 + 2.6 * FPS - local) / 9.0)
                    img = img * (1 - alpha * fade) + rgb * alpha * fade
                picture += img * w
                weight += w
        if weight > 0:
            picture /= weight
        if k >= card_start:
            w = min(1.0, (k - card_start + 0.5) / DISSOLVE) if weight > 0 else 1.0
            picture = picture * (1 - w) + closing * w
        # Fade in from black at the start, out to black at the very end
        picture *= min(1.0, max(0.0, (k - lead_in) / 18.0)) * min(1.0, (total - k) / 24.0)
        frame = np.clip(picture, 0, 255).astype(np.uint8)
        encoder.stdin.write(frame.tobytes())
        if args.sheet and k % FPS == 0:
            sheet.append(Image.fromarray(frame).resize((320, 180), Image.BILINEAR))
    encoder.stdin.close()
    if encoder.wait() != 0:
        sys.exit("ffmpeg failed")
    print(f"wrote {args.out} ({total} frames) and {wav_path}")
    if args.sheet and sheet:
        cols = 8
        rows = (len(sheet) + cols - 1) // cols
        board = Image.new("RGB", (cols * 320, rows * 180), (0, 0, 0))
        for n, im in enumerate(sheet):
            board.paste(im, ((n % cols) * 320, (n // cols) * 180))
        board.save(args.sheet)
        print(f"wrote {args.sheet}")


if __name__ == "__main__":
    main()
