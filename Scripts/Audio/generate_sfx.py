"""Synthesizes every NEXUS sound effect and ambience as 16-bit mono WAV (ADR-012).

Pure standard library (no numpy) so it runs on any Python 3.8+:
    python -I Scripts/Audio/generate_sfx.py SourceArt/Audio

All output is original, procedurally generated audio owned by the project.
"""
import math
import os
import random
import struct
import sys
import wave

RATE = 44100
TAU = 2.0 * math.pi


# ---------------------------------------------------------------- primitives

def silence(seconds):
    return [0.0] * int(seconds * RATE)


def tone(freq_fn, seconds, shape="sine", phase=0.0):
    """freq_fn(t) -> Hz. Shapes: sine, saw (6 harmonics), square (odd harmonics), tri."""
    n = int(seconds * RATE)
    out = []
    ph = phase
    for i in range(n):
        t = i / RATE
        f = freq_fn(t)
        ph += TAU * f / RATE
        if shape == "sine":
            v = math.sin(ph)
        elif shape == "saw":
            v = sum(math.sin(ph * k) / k for k in range(1, 7)) * 0.55
        elif shape == "square":
            v = sum(math.sin(ph * k) / k for k in (1, 3, 5, 7)) * 0.9
        else:  # tri
            v = sum(((-1) ** ((k - 1) // 2)) * math.sin(ph * k) / (k * k) for k in (1, 3, 5)) * 0.8
        out.append(v)
    return out


def noise(seconds, seed=1):
    rng = random.Random(seed)
    return [rng.uniform(-1.0, 1.0) for _ in range(int(seconds * RATE))]


def lowpass(samples, cutoff_fn):
    """One-pole low-pass; cutoff_fn(t) -> Hz."""
    out = []
    y = 0.0
    for i, x in enumerate(samples):
        fc = max(20.0, cutoff_fn(i / RATE))
        a = 1.0 - math.exp(-TAU * fc / RATE)
        y += a * (x - y)
        out.append(y)
    return out


def highpass(samples, cutoff):
    lp = lowpass(samples, lambda t: cutoff)
    return [x - l for x, l in zip(samples, lp)]


def env(samples, attack, release, hold=None, curve=2.0):
    n = len(samples)
    total = n / RATE
    hold = total - attack - release if hold is None else hold
    out = []
    for i, x in enumerate(samples):
        t = i / RATE
        if t < attack:
            g = t / max(attack, 1e-6)
        elif t < attack + hold:
            g = 1.0
        else:
            r = (t - attack - hold) / max(release, 1e-6)
            g = max(0.0, 1.0 - r) ** curve
        out.append(x * g)
    return out


def mix(*tracks):
    n = max(len(t) for t, _ in tracks)
    out = [0.0] * n
    for t, gain in tracks:
        for i, v in enumerate(t):
            out[i] += v * gain
    return out


def offset(samples, seconds):
    return silence(seconds) + samples


def normalize(samples, peak=0.89):
    m = max(1e-9, max(abs(v) for v in samples))
    return [v * peak / m for v in samples]


def make_loop(samples, crossfade):
    """Crossfades the tail into the head so the sample loops seamlessly."""
    cf = int(crossfade * RATE)
    body = samples[:-cf]
    tail = samples[-cf:]
    for i in range(cf):
        a = i / cf
        body[i] = body[i] * a + tail[i] * (1.0 - a)
    return body


def write(path, samples):
    samples = normalize(samples)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, v)) * 32767)) for v in samples))


# ---------------------------------------------------------------- sounds

def sfx_ui_click():
    s = env(tone(lambda t: 1800 - 900 * t / 0.06, 0.06, "sine"), 0.002, 0.05)
    return mix((s, 1.0), (env(highpass(noise(0.03, 3), 3000), 0.001, 0.025), 0.2))


def sfx_ui_hover():
    return env(tone(lambda t: 2400, 0.05, "sine"), 0.003, 0.045)


def sfx_node_activate():
    sweep = env(tone(lambda t: 90 + 520 * (t / 1.6) ** 2, 1.6, "saw"), 0.05, 0.25)
    sweep = lowpass(sweep, lambda t: 300 + 4000 * t / 1.6)
    chime = mix((tone(lambda t: 880, 1.4), 0.6), (tone(lambda t: 1320, 1.4), 0.4), (tone(lambda t: 1760, 1.4), 0.25))
    chime = env(chime, 0.005, 1.3)
    thump = env(lowpass(noise(0.4, 9), lambda t: 200), 0.002, 0.35)
    return mix((sweep, 0.7), (offset(chime, 1.45), 0.8), (offset(thump, 1.45), 0.9))


def sfx_node_hum():
    s = mix((tone(lambda t: 55, 4.0, "saw"), 0.6), (tone(lambda t: 110.5, 4.0), 0.3), (tone(lambda t: 220 + 2 * math.sin(TAU * 0.5 * t), 4.0), 0.15))
    s = lowpass(s, lambda t: 700)
    return make_loop(s, 0.5)


def sfx_terminal_beep():
    a = env(tone(lambda t: 1250, 0.08, "square"), 0.002, 0.06)
    b = env(tone(lambda t: 1660, 0.1, "square"), 0.002, 0.08)
    return lowpass(mix((a, 1.0), (offset(b, 0.11), 1.0)), lambda t: 5000)


def sfx_checkpoint():
    notes = [(660, 0.0), (990, 0.09), (1320, 0.18)]
    return mix(*[(offset(env(tone(lambda t, f=f: f, 0.5), 0.004, 0.45), d), 0.6) for f, d in notes])


def sfx_pickup_health():
    """Soft rising two-note shimmer with a short airy tail (health pack)."""
    notes = [(784, 0.0), (1175, 0.07)]
    tones = mix(*[(offset(env(mix((tone(lambda t, f=f: f, 0.45), 0.7), (tone(lambda t, f=f: f * 2.0, 0.45), 0.2)), 0.004, 0.4), d), 0.55) for f, d in notes])
    air = env(highpass(noise(0.35, 31), 4000), 0.01, 0.3)
    return mix((tones, 1.0), (air, 0.12))


def sfx_gateway_unlock():
    rise = env(lowpass(tone(lambda t: 40 + 160 * (t / 3.5) ** 1.5, 3.5, "saw"), lambda t: 200 + 3000 * (t / 3.5)), 0.4, 0.6)
    roar = env(lowpass(noise(3.5, 21), lambda t: 150 + 2500 * (t / 3.5) ** 2), 1.0, 0.8)
    chord = mix(*[(tone(lambda t, f=f: f, 3.0), g) for f, g in ((220, 0.5), (277.2, 0.4), (329.6, 0.4), (440, 0.3), (659.3, 0.2))])
    chord = env(chord, 0.05, 2.5)
    boom = env(lowpass(noise(1.5, 4), lambda t: 120), 0.003, 1.4)
    return mix((rise, 0.6), (roar, 0.35), (offset(chord, 3.3), 0.8), (offset(boom, 3.3), 0.9))


def sfx_portal_loop():
    s = mix(
        (tone(lambda t: 73.4 + 3 * math.sin(TAU * 0.25 * t), 6.0, "saw"), 0.5),
        (tone(lambda t: 146.8 + 5 * math.sin(TAU * 0.33 * t), 6.0), 0.3),
        (lowpass(noise(6.0, 33), lambda t: 500 + 300 * math.sin(TAU * 0.5 * t)), 0.4),
    )
    s = lowpass(s, lambda t: 1200)
    return make_loop(s, 1.0)


def sfx_ending_sting():
    chord = mix(*[(tone(lambda t, f=f: f, 6.0, "tri"), g) for f, g in ((130.8, 0.5), (196, 0.4), (261.6, 0.4), (329.6, 0.35), (392, 0.3), (523.3, 0.2))])
    chord = lowpass(env(chord, 1.2, 3.5), lambda t: 900 + 2500 * min(1.0, t / 2.0))
    shimmer = env(highpass(noise(6.0, 55), 4000), 2.0, 3.0)
    return mix((chord, 1.0), (shimmer, 0.08))


def sfx_drone_alert():
    a = env(tone(lambda t: 880, 0.18, "square"), 0.003, 0.05, hold=0.12)
    b = env(tone(lambda t: 1175, 0.18, "square"), 0.003, 0.05, hold=0.12)
    return lowpass(mix((a, 1.0), (offset(b, 0.2), 1.0), (offset(a, 0.4), 1.0)), lambda t: 4500)


def sfx_drone_hover():
    buzz = mix((tone(lambda t: 118, 3.0, "saw"), 0.5), (tone(lambda t: 236.5, 3.0, "square"), 0.2))
    buzz = lowpass(buzz, lambda t: 900)
    air = lowpass(noise(3.0, 77), lambda t: 1800)
    am = [math.sin(TAU * 22 * i / RATE) * 0.15 + 0.85 for i in range(int(3.0 * RATE))]
    s = [(b * 0.8 + a * 0.3) * m for b, a, m in zip(buzz, air, am)]
    return make_loop(s, 0.4)


def sfx_laser_charge():
    s = tone(lambda t: 300 + 1700 * (t / 1.1) ** 1.6, 1.1, "saw")
    s = lowpass(s, lambda t: 800 + 5000 * t / 1.1)
    return env(s, 0.05, 0.08)


def sfx_laser_fire():
    zap = env(tone(lambda t: 2200 * math.exp(-t * 9) + 180, 0.45, "saw"), 0.001, 0.4)
    crack = env(highpass(noise(0.15, 13), 1500), 0.0005, 0.13)
    return mix((lowpass(zap, lambda t: 6000), 0.8), (crack, 0.6))


def sfx_robot_alert():
    horn = mix((tone(lambda t: 98, 0.55, "saw"), 0.7), (tone(lambda t: 146.8, 0.55, "saw"), 0.5))
    return env(lowpass(horn, lambda t: 1200), 0.02, 0.2, hold=0.3)


def sfx_enemy_hit():
    ring = mix((tone(lambda t: 523, 0.4), 0.5), (tone(lambda t: 1307, 0.4), 0.35), (tone(lambda t: 2213, 0.4), 0.2))
    ring = env(ring, 0.001, 0.38, curve=3.0)
    clank = env(lowpass(noise(0.12, 5), lambda t: 3500), 0.0005, 0.1)
    zap = env(tone(lambda t: 1600 * math.exp(-t * 20) + 200, 0.15, "square"), 0.001, 0.14)
    return mix((ring, 0.6), (clank, 0.8), (zap, 0.3))


def sfx_enemy_destroyed():
    boom = env(lowpass(noise(1.4, 8), lambda t: 900 * math.exp(-t * 2.5) + 80), 0.003, 1.3)
    down = env(tone(lambda t: 600 * math.exp(-t * 2) + 60, 1.2, "saw"), 0.01, 1.1)
    sparks = env(highpass(noise(0.6, 17), 3000), 0.001, 0.55, curve=3.0)
    return mix((boom, 1.0), (lowpass(down, lambda t: 1500), 0.4), (sparks, 0.25))


def sfx_player_hit():
    thud = env(lowpass(noise(0.3, 2), lambda t: 400), 0.001, 0.28)
    body = env(tone(lambda t: 120 * math.exp(-t * 6) + 50, 0.3), 0.001, 0.28)
    buzz = env(tone(lambda t: 300, 0.12, "square"), 0.001, 0.11)
    return mix((thud, 0.8), (body, 0.9), (lowpass(buzz, lambda t: 2000), 0.3))


def sfx_dodge():
    s = noise(0.4, 41)
    s = lowpass(s, lambda t: 400 + 3500 * math.sin(math.pi * t / 0.4))
    return env(s, 0.04, 0.3)


def sfx_punch_swing():
    s = lowpass(noise(0.22, 61), lambda t: 900 + 3000 * math.sin(math.pi * t / 0.22))
    hum = env(tone(lambda t: 420 + 300 * t / 0.22, 0.22, "saw"), 0.01, 0.2)
    return mix((env(s, 0.02, 0.18), 0.8), (lowpass(hum, lambda t: 2500), 0.25))


def amb_district_loop():
    seconds = 24.0
    wind = lowpass(noise(seconds, 101), lambda t: 350 + 250 * math.sin(TAU * t / 9.0) + 120 * math.sin(TAU * t / 3.7))
    drone = mix((tone(lambda t: 41.2, seconds, "saw"), 0.4), (tone(lambda t: 61.7 + 0.5 * math.sin(TAU * t / 12.0), seconds), 0.3))
    drone = lowpass(drone, lambda t: 260)
    # sparse distant metallic pings
    pings = silence(seconds)
    rng = random.Random(7)
    for _ in range(6):
        start = rng.uniform(1.0, seconds - 3.0)
        f = rng.choice([523.3, 659.3, 783.9, 987.8])
        p = env(tone(lambda t, f=f: f, 2.5), 0.01, 2.4, curve=3.0)
        i0 = int(start * RATE)
        for j, v in enumerate(p):
            if i0 + j < len(pings):
                pings[i0 + j] += v * 0.08
    s = mix((wind, 0.7), (drone, 0.6), (pings, 1.0))
    return make_loop(s, 2.0)


# Sector ambiences (ADR-030). Each is built 2 s longer than its loop and crossfaded by make_loop, and every periodic
# part repeats a whole number of times in the loop, so rhythms and swells continue across the seam.
LOOP = 24.0
XF = 2.0


def _scatter(out, seconds, count, seed, make, gain, margin=1.0):
    """Adds `count` one-shots from make(rng) at random times."""
    rng = random.Random(seed)
    for _ in range(count):
        start = rng.uniform(margin, seconds - margin - XF)
        shot = make(rng)
        i0 = int(start * RATE)
        for j, v in enumerate(shot):
            if i0 + j < len(out):
                out[i0 + j] += v * gain


def _at(out, start, shot, gain):
    i0 = int(start * RATE)
    for j, v in enumerate(shot):
        if 0 <= i0 + j < len(out):
            out[i0 + j] += v * gain


def amb_foundry_loop():
    """Foundry Yards: furnace roar, mains hum, a drop hammer every 3 s far off, and metal clanks."""
    seconds = LOOP + XF
    roar = lowpass(noise(seconds, 211), lambda t: 140 + 60 * math.sin(TAU * t / 12.0))
    roar = [v * (0.75 + 0.25 * math.sin(TAU * t / 8.0)) for v, t in zip(roar, (i / RATE for i in range(len(roar))))]
    hum = mix((tone(lambda t: 50.0, seconds), 0.5), (tone(lambda t: 100.0, seconds), 0.35), (tone(lambda t: 150.0, seconds), 0.18),
              (tone(lambda t: 200.3, seconds), 0.08))
    hum = lowpass(hum, lambda t: 420)
    hammer = silence(seconds)
    for k in range(int(seconds / 3.0) + 1):
        body = env(tone(lambda t: 46.0 * (1.0 + 0.6 * math.exp(-t * 18.0)), 0.9), 0.004, 0.85, curve=2.5)
        thud = env(lowpass(noise(0.25, 300 + k % 4), lambda t: 900), 0.002, 0.24, curve=3.0)
        _at(hammer, k * 3.0, mix((body, 1.0), (thud, 0.5)), 1.0)
        # the yard's echo off the container walls, 0.42 s later
        _at(hammer, k * 3.0 + 0.42, lowpass(mix((body, 1.0), (thud, 0.5)), lambda t: 300), 0.28)

    def clank(rng):
        f = rng.uniform(310.0, 620.0)
        return env(mix(*[(tone(lambda t, f=f, r=r: f * r, 1.8), a) for r, a in ((1.0, 0.6), (2.76, 0.35), (5.40, 0.2), (8.93, 0.1))]),
                   0.002, 1.75, curve=4.0)

    clanks = silence(seconds)
    _scatter(clanks, seconds, 6, 17, clank, 0.30)
    clanks = lowpass(clanks, lambda t: 4500)
    # gas burners: a mid-band breath that swells with the roar, so the yard is heard on small speakers too
    burners = highpass(lowpass(noise(seconds, 212), lambda t: 1500), 380)
    burners = [v * (0.7 + 0.3 * math.sin(TAU * i / RATE / 8.0)) for i, v in enumerate(burners)]
    return make_loop(mix((roar, 0.7), (hum, 0.22), (hammer, 0.55), (clanks, 1.0), (burners, 0.55)), XF)


def amb_skybridge_loop():
    """Skybridge Transit: high-altitude wind in gusts, a cable whistle that rises with them, the city's rumble far below."""
    seconds = LOOP + XF
    gust = lambda t: 0.55 + 0.25 * math.sin(TAU * t / 8.0) + 0.15 * math.sin(TAU * t / 3.0 + 1.3) + 0.05 * math.sin(TAU * t / 1.2)  # noqa: E731
    wind = lowpass(noise(seconds, 401), lambda t: 380 + 900 * gust(t))
    wind = highpass(wind, 90)
    wind = [v * gust(i / RATE) for i, v in enumerate(wind)]
    whistle = mix((tone(lambda t: 880.0 + 140.0 * gust(t), seconds), 0.6), (tone(lambda t: 1318.0 + 190.0 * gust(t), seconds), 0.3))
    whistle = [v * max(0.0, gust(i / RATE) - 0.55) ** 2 * 2.5 for i, v in enumerate(whistle)]
    rumble = lowpass(noise(seconds, 402), lambda t: 70)
    return make_loop(mix((wind, 1.0), (whistle, 0.05), (rumble, 1.4)), XF)


def amb_cryo_loop():
    """Cryo Archive: a cold coolant hiss, the compressor's beat, a vent sigh every 6 s and ice ticks."""
    seconds = LOOP + XF
    hiss = highpass(noise(seconds, 501), 2600)
    hiss = [v * (0.6 + 0.4 * math.sin(TAU * i / RATE / 6.0) ** 2) for i, v in enumerate(hiss)]
    comp = mix((tone(lambda t: 60.0, seconds), 0.6), (tone(lambda t: 120.5, seconds), 0.4), (tone(lambda t: 180.0, seconds), 0.12))
    comp = lowpass(comp, lambda t: 300)
    vents = silence(seconds)
    for k in range(int(seconds / 6.0) + 1):
        sigh = env(highpass(lowpass(noise(2.2, 520 + k % 3), lambda t: 1400 - 400 * t), 300), 0.5, 1.6, curve=2.0)
        _at(vents, k * 6.0 + 2.0, sigh, 1.0)

    def tick(rng):
        f = rng.uniform(2600.0, 4200.0)
        return env(mix((tone(lambda t, f=f: f, 0.35), 0.7), (tone(lambda t, f=f: f * 1.5, 0.35), 0.3)), 0.001, 0.34, curve=5.0)

    ticks = silence(seconds)
    _scatter(ticks, seconds, 9, 23, tick, 0.05)
    return make_loop(mix((hiss, 0.15), (comp, 0.35), (vents, 0.45), (ticks, 1.0)), XF)


def amb_core_loop():
    """Nexus Core: the network's slow pulse (a sub-bass throb every 2 s), a shimmering chord and faint arcing."""
    seconds = LOOP + XF
    pulse = lambda t: math.exp(-((t % 2.0) / 0.35)) + 0.5 * math.exp(-(((t - 0.45) % 2.0) / 0.3))  # noqa: E731
    # the pulse's fundamental plus harmonics up to 220 Hz, so it is felt on headphones and laptop speakers alike
    throb = mix((tone(lambda t: 36.7, seconds), 1.0), (tone(lambda t: 73.4, seconds), 0.6), (tone(lambda t: 110.1, seconds), 0.35),
                (tone(lambda t: 220.2, seconds), 0.12))
    throb = [v * (0.25 + pulse(i / RATE)) for i, v in enumerate(throb)]
    throb = lowpass(throb, lambda t: 320)
    shimmer = mix(*[(tone(lambda t, f=f, k=k: f * (1.0 + 0.003 * math.sin(TAU * t / (4.0 + 2.0 * k))), seconds, "tri"), 0.3)
                    for k, f in enumerate((220.0, 329.6, 440.0, 554.4))])
    shimmer = lowpass(shimmer, lambda t: 900 + 300 * math.sin(TAU * t / 12.0))
    bed = lowpass(noise(seconds, 601), lambda t: 900)

    def arc(rng):
        n = noise(rng.uniform(0.06, 0.16), rng.randint(1, 9999))
        return env(highpass(n, 1800), 0.001, 0.05, curve=2.0)

    arcs = silence(seconds)
    _scatter(arcs, seconds, 7, 31, arc, 0.25)
    return make_loop(mix((throb, 1.0), (shimmer, 0.35), (bed, 0.45), (arcs, 1.0)), XF)


def music_menu_loop():
    seconds = 32.0
    # slow evolving pad: Am - F - C - G, each 8 s, with soft attack
    chords = [(110.0, 130.8, 164.8, 220.0), (87.3, 110.0, 130.8, 174.6), (130.8, 164.8, 196.0, 261.6), (98.0, 123.5, 146.8, 196.0)]
    out = silence(seconds)
    for ci, chord in enumerate(chords):
        seg = mix(*[(tone(lambda t, f=f: f * (1 + 0.002 * math.sin(TAU * 0.3 * t)), 9.0, "tri"), 0.3) for f in chord])
        seg = env(seg, 2.5, 3.0, hold=3.5)
        seg = lowpass(seg, lambda t: 600 + 500 * math.sin(math.pi * t / 9.0))
        i0 = int(ci * 8.0 * RATE)
        for j, v in enumerate(seg):
            out[(i0 + j) % len(out)] += v
    arp_notes = [440.0, 523.3, 659.3, 880.0, 659.3, 523.3]
    for k in range(int(seconds / 0.5)):
        f = arp_notes[k % len(arp_notes)] * (0.5 if (k // 16) % 2 else 1.0)
        p = env(tone(lambda t, f=f: f, 0.45), 0.005, 0.44, curve=3.0)
        i0 = int(k * 0.5 * RATE)
        for j, v in enumerate(p):
            if i0 + j < len(out):
                out[i0 + j] += v * 0.06
    return out


SOUNDS = {
    "SW_UI_Click": sfx_ui_click,
    "SW_UI_Hover": sfx_ui_hover,
    "SW_Node_Activate": sfx_node_activate,
    "SW_Node_Hum_Loop": sfx_node_hum,
    "SW_Terminal_Beep": sfx_terminal_beep,
    "SW_Checkpoint": sfx_checkpoint,
    "SW_Pickup_Health": sfx_pickup_health,
    "SW_Gateway_Unlock": sfx_gateway_unlock,
    "SW_Portal_Loop": sfx_portal_loop,
    "SW_Ending_Sting": sfx_ending_sting,
    "SW_Drone_Alert": sfx_drone_alert,
    "SW_Drone_Hover_Loop": sfx_drone_hover,
    "SW_Laser_Charge": sfx_laser_charge,
    "SW_Laser_Fire": sfx_laser_fire,
    "SW_Robot_Alert": sfx_robot_alert,
    "SW_Enemy_Hit": sfx_enemy_hit,
    "SW_Enemy_Destroyed": sfx_enemy_destroyed,
    "SW_Player_Hit": sfx_player_hit,
    "SW_Dodge": sfx_dodge,
    "SW_Punch_Swing": sfx_punch_swing,
    "SW_Amb_District_Loop": amb_district_loop,
    "SW_Amb_Foundry_Loop": amb_foundry_loop,
    "SW_Amb_Skybridge_Loop": amb_skybridge_loop,
    "SW_Amb_Cryo_Loop": amb_cryo_loop,
    "SW_Amb_Core_Loop": amb_core_loop,
    "SW_Music_Menu_Loop": music_menu_loop,
}


def main():
    """generate_sfx.py <out dir> [name ...]: all sounds, or only the named ones"""
    out_dir = sys.argv[1] if len(sys.argv) > 1 else "SourceArt/Audio"
    only = set(sys.argv[2:])
    os.makedirs(out_dir, exist_ok=True)
    for name, fn in SOUNDS.items():
        if only and name not in only:
            continue
        path = os.path.join(out_dir, name + ".wav")
        samples = fn()
        write(path, samples)
        print("wrote {} ({:.2f}s)".format(path, len(samples) / RATE))


if __name__ == "__main__":
    main()
