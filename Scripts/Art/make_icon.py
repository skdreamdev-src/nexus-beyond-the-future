"""Draws the NEXUS application icon, Build/Windows/Application.ico (ADR-022). UnrealBuildTool embeds it in the packaged
Nexus.exe; without it the game ships with Unreal's default icon.

The icon is the gateway seen from the front, drawn from the game's own geometry: the 20 stone blocks use the same
seeded layout as SM_Gate_Frame in Scripts/Editor/build_content.py (random.Random(1138), +/-8 degree jitter), with the
azure gap lights, the inner rim light and the portal vortex (azure spiral filaments, deep centre, hot core) in the
style guide's colours. Sizes 48-256 come from a 1024 px master. Sizes 16-32 are drawn separately as a thick ring
around a bright disc, because 20 blocks turn to noise at that size.

  python -I Scripts/Art/make_icon.py <project dir> [preview.png]

Needs Pillow and numpy. Deterministic: the same input always gives the same file.
"""
import math
import os
import random
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

# Style guide colours (sRGB)
NAVY_TOP = (16, 26, 51)        # background, top
NAVY_BOTTOM = (6, 10, 20)      # background, bottom
STONE = (74, 85, 112)          # block face (MI_Env_Stone, lifted for contrast at icon size)
STONE_LIGHT = (127, 139, 168)  # lit block edge
STONE_DARK = (34, 40, 56)      # shadowed block edge
AZURE = (63, 139, 228)         # energy azure #3F8BE4
HOT = (198, 227, 238)          # energy hot core #C6E3EE
DEEP = (8, 20, 52)             # portal depth

FRAME_OUTER = 730.0            # gate frame outer radius (cm): blocks reach about 547 + 168 + 6


def gate_blocks():
    """Replays the SM_Gate_Frame random sequence: (angle deg, centre radius, radial size, tangential size, roll jitter)"""
    rng = random.Random(1138)
    count = 20
    angles = [(i + rng.uniform(-0.15, 0.15)) * 360.0 / count for i in range(count)]
    blocks = []
    for a in angles:
        radial, tang, _depth = rng.uniform(140, 168), rng.uniform(125, 178), rng.uniform(200, 240)
        rc = 547.0 + radial * 0.5 + rng.uniform(0, 6)
        _pitch, _yaw, jitter = rng.uniform(-3, 3), rng.uniform(-3, 3), rng.uniform(-8, 8)
        rng.uniform(-8, 8)   # depth offset (not visible from the front)
        blocks.append((a, rc, radial, tang, jitter))
    return angles, blocks


def rounded_background(size, radius_frac=0.18):
    """Vertical navy gradient in a rounded square (transparent corners)"""
    y = np.linspace(0.0, 1.0, size)[:, None, None]
    top, bottom = np.array(NAVY_TOP, float), np.array(NAVY_BOTTOM, float)
    rgb = np.broadcast_to(top + (bottom - top) * y, (size, size, 3))
    img = Image.fromarray(rgb.astype(np.uint8), "RGB").convert("RGBA")
    mask = Image.new("L", (size, size), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, size - 1, size - 1), radius=int(size * radius_frac), fill=255)
    img.putalpha(mask)
    return img


def portal_layer(size, radius_px, detailed=True):
    """RGBA vortex disc centred in a size x size layer"""
    c = (size - 1) * 0.5
    yy, xx = np.mgrid[0:size, 0:size].astype(float)
    dx, dy = (xx - c) / radius_px, (c - yy) / radius_px
    r = np.sqrt(dx * dx + dy * dy)
    a = np.arctan2(dy, dx)
    lr = np.log(np.maximum(r, 0.015))
    depth = np.clip((r - 0.08) / 0.62, 0.0, 1.0)
    depth = depth * depth * (3 - 2 * depth)
    if detailed:
        f1 = (0.5 + 0.5 * np.sin(a * 3.0 + lr * 4.5)) ** 6
        f2 = (0.5 + 0.5 * np.sin(a * 5.0 + lr * 7.0 + 1.7)) ** 10
        fil = (f1 * 0.9 + f2 * 0.6) * (0.7 + 0.3 * np.sin(lr * 11.0 + a)) + 0.08
    else:
        fil = np.full_like(r, 0.35)
    core = np.clip(1.0 - r / 0.16, 0.0, 1.0) ** 2
    rim = np.clip((r - 0.80) / 0.165, 0.0, 1.0) * np.clip((1.0 - r) / 0.035, 0.0, 1.0)
    glow = np.clip(fil * depth * 1.1 + rim * 1.2, 0.0, 1.6)
    deep, azure, hot = (np.array(v, float) / 255.0 for v in (DEEP, AZURE, HOT))
    col = deep[None, None, :] + azure[None, None, :] * glow[..., None]
    col = col + hot[None, None, :] * (core[..., None] * 1.1 + np.clip(fil * depth - 0.75, 0, 1)[..., None] * 0.5)
    col = 1.0 - np.exp(-col * 1.25)                    # soft shoulder: bright parts stay azure instead of clipping
    alpha = np.clip((1.0 - r) / 0.02, 0.0, 1.0)
    rgba = np.dstack([np.clip(col, 0, 1), alpha])
    return Image.fromarray((rgba * 255.0 + 0.5).astype(np.uint8), "RGBA")


def to_px(size, scale, y, z):
    """Gate local (Y, Z) in cm to pixels, seen from the front (the player's side, +X): screen right is -Y"""
    c = (size - 1) * 0.5
    return (c - y * scale, c - z * scale)


def master_icon(size=1024):
    ss = 2                                              # supersampling for clean polygon edges
    s = size * ss
    scale = (0.42 * s) / FRAME_OUTER
    img = rounded_background(s)

    # Soft azure glow behind the gate
    glow = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    gr = 0.40 * s
    gd.ellipse(((s - 1) * 0.5 - gr, (s - 1) * 0.5 - gr, (s - 1) * 0.5 + gr, (s - 1) * 0.5 + gr), fill=AZURE + (70,))
    img = Image.alpha_composite(img, glow.filter(ImageFilter.GaussianBlur(s * 0.06)))

    # Portal disc (r 535) and the inner rim light (r 538)
    img = Image.alpha_composite(img, portal_layer(s, 535.0 * scale, True))
    draw = ImageDraw.Draw(img)
    cx = cy = (s - 1) * 0.5
    rr = 538.0 * scale
    draw.ellipse((cx - rr, cy - rr, cx + rr, cy + rr), outline=AZURE + (255,), width=max(2, int(18 * scale)))

    angles, blocks = gate_blocks()
    # Gap lights between neighbouring blocks: thin azure radial bars at r 615
    for k in range(len(angles)):
        a0, a1 = angles[k], angles[(k + 1) % len(angles)] + (360.0 if k == len(angles) - 1 else 0.0)
        am = math.radians((a0 + a1) * 0.5)
        u = (math.cos(am), math.sin(am))
        p0 = to_px(s, scale, u[0] * 560, u[1] * 560)
        p1 = to_px(s, scale, u[0] * 690, u[1] * 690)
        draw.line((p0, p1), fill=AZURE + (255,), width=max(2, int(22 * scale)))
    # Blocks: face, then a lit edge (upper left) and a shadow edge (lower right) for depth
    for a, rc, radial, tang, jitter in blocks:
        # In SM_Gate_Frame the block's roll is roll_to(a) + jitter with ROLL_SIGN = -1 (a positive roll turns +Y
        # toward -Z), so its radial axis ends up at a - jitter in the gate's YZ plane
        th = math.radians(a - jitter)
        u = (math.cos(th), math.sin(th))      # radial axis of the block
        v = (-math.sin(th), math.cos(th))     # tangential axis
        ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a))
        cy_, cz_ = ca * rc, sa * rc
        corners = []
        for su, sv in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            y = cy_ + u[0] * radial * 0.5 * su + v[0] * tang * 0.5 * sv
            z = cz_ + u[1] * radial * 0.5 * su + v[1] * tang * 0.5 * sv
            corners.append(to_px(s, scale, y, z))
        draw.polygon(corners, fill=STONE + (255,))
        edge = max(2, int(14 * scale))
        for i in range(4):
            p, q = corners[i], corners[(i + 1) % 4]
            mid_x, mid_y = (p[0] + q[0]) * 0.5 - cx, (p[1] + q[1]) * 0.5 - cy
            lit = (-mid_x - mid_y) > 0                 # edges facing the upper left catch the light
            draw.line((p, q), fill=(STONE_LIGHT if lit else STONE_DARK) + (255,), width=edge)
    return img.resize((size, size), Image.Resampling.LANCZOS)


def small_icon(size):
    """16-32 px: thick stone ring with a few notches around a bright disc"""
    ss = 8
    s = size * ss
    img = rounded_background(s, 0.2)
    cx = cy = (s - 1) * 0.5
    img = Image.alpha_composite(img, portal_layer(s, 0.30 * s, False))
    draw = ImageDraw.Draw(img)
    r0, r1 = 0.30 * s, 0.47 * s
    draw.ellipse((cx - r1, cy - r1, cx + r1, cy + r1), outline=STONE_LIGHT + (255,), width=int(r1 - r0))
    notches = 8 if size <= 16 else 10
    for k in range(notches):
        am = math.radians(k * 360.0 / notches + 9.0)
        p0 = (cx + math.cos(am) * (r0 - 1), cy - math.sin(am) * (r0 - 1))
        p1 = (cx + math.cos(am) * (r1 + 1), cy - math.sin(am) * (r1 + 1))
        draw.line((p0, p1), fill=AZURE + (255,), width=max(ss, int(s * 0.035)))
    hr = 0.07 * s
    draw.ellipse((cx - hr, cy - hr, cx + hr, cy + hr), fill=HOT + (255,))
    return img.resize((size, size), Image.Resampling.LANCZOS)


def main():
    project = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "..")
    out = os.path.join(project, "Build", "Windows", "Application.ico")
    master = master_icon(1024)
    frames = {n: master.resize((n, n), Image.Resampling.LANCZOS) for n in (256, 128, 64, 48)}
    frames.update({n: small_icon(n) for n in (32, 24, 16)})
    sizes = sorted(frames)
    # BMP frames: accepted by every resource compiler and icon loader
    frames[256].save(out, format="ICO", sizes=[(n, n) for n in sizes],
                     append_images=[frames[n] for n in sizes if n != 256], bitmap_format="bmp")
    print("wrote {} ({} bytes, sizes {})".format(out, os.path.getsize(out), sizes))

    if len(sys.argv) > 2:   # preview sheet: master plus every size at 1:1 and 4x
        sheet = Image.new("RGBA", (1024 + 40 + 4 * 32 + 40 + 256 + 20, 1024 + 40), (40, 44, 52, 255))
        sheet.alpha_composite(master, (20, 20))
        x, y = 1084, 20
        for n in (256, 128, 64, 48, 32, 24, 16):
            sheet.alpha_composite(frames[n], (x, y))
            y += n + 12
        x, y = 1084 + 256 + 24, 20
        for n in (32, 24, 16):
            sheet.alpha_composite(frames[n].resize((n * 4, n * 4), Image.Resampling.NEAREST), (x, y))
            y += n * 4 + 12
        sheet.convert("RGB").save(sys.argv[2])
        print("preview " + sys.argv[2])


if __name__ == "__main__":
    main()
