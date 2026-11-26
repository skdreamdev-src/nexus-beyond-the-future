"""Cuts the NEXUS concept boards into per-asset reference crops, contact sheets and measured palettes.

    python -I Scripts/Art/extract_references.py <image_library_dir> docs/art/reference

Outputs per asset id:
    <out>/<asset>/<board>__<panel>.png    individual crops
    <out>/<asset>/_sheet.png              contact sheet of all crops
    <out>/<asset>/_palette.png            measured palette swatches
    <out>/palettes.json                   all palettes (hex + share), emissive accents

Crop boxes are (left, top, right, bottom) in board pixels and were read from the 1536x1024 boards
(storyboard: 1672x941). Boards are AI concept collages: crops are references, never textures.
"""
import json
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

BOARDS = {
    "T": "02_character_and_enemy_turnarounds/01_character_enemy_vehicle_turnarounds.png",
    "E": "03_environment_and_architecture/01_environment_design_asset_library.png",
    "U": "04_full_asset_boards/01_ultimate_design_asset_overview.png",
    "P": "04_full_asset_boards/02_professional_game_asset_reference.png",
    "S3": "04_full_asset_boards/03_full_asset_reference_sheet.png",
    "S4": "04_full_asset_boards/04_expanded_game_asset_sheet.png",
    "G": "05_original_gameplay_concept/01_gameplay_storyboard_and_ui.png",
}

# asset id -> [(board, panel name, box)]
CROPS = {
    "hero": [
        ("T", "front", (15, 40, 180, 395)), ("T", "left", (180, 40, 285, 395)), ("T", "back", (285, 40, 430, 395)),
        ("T", "right", (430, 40, 525, 395)), ("T", "head_closeup", (532, 12, 690, 178)), ("T", "upper_body", (532, 180, 690, 312)),
        ("T", "cape", (532, 315, 690, 420)),
        ("P", "turnaround", (5, 30, 435, 330)), ("P", "head_views", (435, 15, 545, 300)), ("P", "color_swatches", (435, 300, 545, 335)),
        ("U", "turnaround", (10, 185, 440, 410)), ("U", "detail_views", (440, 185, 545, 410)),
        ("S3", "turnaround", (5, 25, 620, 285)), ("S3", "head_closeup", (625, 25, 815, 285)),
        ("S4", "turnaround", (5, 40, 430, 305)), ("S4", "head_closeup", (430, 60, 585, 305)),
        ("P", "animation_poses", (460, 850, 1030, 1020)), ("S3", "animation_poses", (1125, 800, 1530, 1020)),
        ("G", "title_key_art", (0, 0, 830, 365)), ("G", "gameplay_city", (832, 0, 1672, 365)),
    ],
    "security_drone": [
        ("T", "drone_front_side", (1030, 50, 1300, 260)), ("P", "drone_pair", (870, 30, 1145, 120)),
        ("U", "drone_pair", (870, 180, 1085, 290)), ("S4", "robots_drones_spheres", (760, 360, 950, 555)),
        ("S4", "flying_drone_quad", (1340, 340, 1530, 555)), ("S4", "winged_drones", (840, 60, 1060, 300)),
        ("S3", "security_drone_legged", (820, 30, 1000, 285)), ("S3", "flying_drone_winged", (1170, 30, 1325, 285)),
    ],
    "combat_robot": [
        ("T", "three_views", (725, 40, 1030, 262)), ("P", "front", (560, 30, 700, 235)), ("U", "front", (560, 185, 680, 410)),
        ("S3", "front", (1000, 30, 1170, 285)), ("S4", "three_views", (585, 60, 840, 305)),
        ("G", "combat_scene", (0, 368, 555, 630)),
    ],
    "heavy_mech": [
        ("T", "front", (1300, 40, 1525, 262)), ("P", "front", (690, 30, 870, 235)), ("U", "front", (675, 185, 860, 410)),
        ("S3", "big_mech", (1325, 30, 1530, 285)), ("S4", "boss_two_views", (1060, 40, 1530, 305)),
        ("G", "guardian_mech_fight", (0, 632, 622, 941)),
    ],
    "power_station": [
        ("S3", "power_core", (5, 560, 110, 780)), ("S4", "energy_tube", (915, 590, 1000, 735)), ("U", "power_cores", (790, 430, 1015, 645)),
        ("T", "energy_station_building", (845, 735, 985, 1010)), ("E", "power_station_chamber", (1090, 55, 1530, 310)),
        ("G", "node_activation_scene", (557, 368, 1115, 630)), ("S3", "control_panel", (110, 560, 215, 780)),
    ],
    "gateway": [
        ("T", "gate", (985, 735, 1205, 1010)), ("S4", "portal", (1300, 810, 1530, 1020)), ("P", "portal_and_fx", (5, 835, 455, 1020)),
        ("E", "portal_plaza", (452, 685, 810, 845)), ("G", "portal_scene", (1090, 632, 1672, 941)),
    ],
    "terminal": [
        ("T", "terminal", (415, 715, 540, 860)), ("S3", "scifi_terminal", (570, 560, 665, 780)), ("S4", "kiosk", (1000, 590, 1080, 735)),
        ("U", "kiosk", (815, 520, 880, 645)),
    ],
    "props_containers": [
        ("T", "crate_core_supply", (10, 735, 410, 865)), ("T", "health_ammo_door_lift", (10, 865, 540, 1010)),
        ("S3", "storage_crate_healthpack_barrier", (215, 560, 560, 780)), ("U", "containers", (530, 430, 790, 645)),
        ("P", "props", (1230, 360, 1530, 600)), ("S4", "props", (665, 590, 915, 805)),
    ],
    "modular_kit": [
        ("E", "building_modules", (490, 320, 1045, 505)), ("E", "corridor_interior_modules", (1047, 320, 1530, 505)),
        ("E", "doors_windows", (492, 515, 775, 680)), ("E", "stairs_bridges_platforms", (778, 515, 1185, 680)),
        ("P", "environment_assets", (5, 605, 480, 830)), ("U", "environment_assets", (1020, 430, 1530, 650)),
        ("E", "maintenance_tunnel", (1187, 685, 1530, 845)), ("E", "laboratory_interior", (812, 685, 1185, 845)),
    ],
    "street_props": [
        ("E", "street_kits", (10, 515, 490, 680)), ("E", "street_props_details", (597, 850, 1230, 1010)),
        ("S4", "lamp_bench", (830, 590, 1165, 805)), ("E", "vegetation", (1232, 850, 1530, 1010)), ("S4", "trees_nature", (1170, 570, 1530, 805)),
    ],
    "architecture_skyline": [
        ("E", "city_overview", (10, 55, 600, 310)), ("E", "research_district", (605, 55, 1088, 310)), ("E", "modular_buildings", (10, 320, 490, 505)),
        ("E", "towers_structures", (1188, 515, 1530, 680)), ("T", "tower_facility", (545, 735, 845, 1010)), ("P", "buildings", (485, 605, 890, 830)),
        ("S4", "environment_models", (5, 560, 660, 805)), ("E", "landing_platform", (10, 685, 450, 845)), ("E", "environment_variations", (10, 850, 595, 1010)),
    ],
    "ui": [
        ("T", "ui_elements", (1210, 710, 1530, 1010)), ("P", "ui_hud", (795, 350, 1225, 600)), ("U", "ui_hud", (460, 655, 885, 895)),
        ("S3", "hud_sample", (5, 785, 490, 1020)), ("G", "inventory_screen", (625, 632, 1088, 941)),
    ],
    "materials": [("P", "material_spheres", (1035, 840, 1240, 1020)), ("U", "material_spheres", (890, 655, 1095, 895))],
    "npcs": [("T", "npcs", (10, 450, 800, 695)), ("P", "npcs", (430, 350, 790, 600)), ("U", "npcs", (10, 655, 455, 895)), ("S4", "scientists", (5, 310, 490, 555))],
    "vehicles": [("T", "vehicles", (810, 430, 1530, 700)), ("P", "vehicles", (1150, 5, 1530, 345)), ("U", "vehicles", (1090, 165, 1530, 410)), ("S3", "vehicles", (515, 290, 1055, 535))],
    "weapons": [("P", "weapons_equipment", (5, 350, 425, 600)), ("U", "weapons", (10, 420, 520, 650)), ("S3", "weapons", (1060, 290, 1530, 535)), ("S4", "weapons", (5, 810, 385, 1020))],
    "creatures_out_of_scope": [("T", "alien_beast_spider_robot", (720, 270, 1530, 415)), ("P", "alien_beast_spider", (555, 230, 1145, 345)), ("S3", "boss_monster", (1075, 540, 1530, 780))],
}

# Central regions used for palette measurement (less background than the full crops)
PALETTE_SAMPLES = {
    "hero": [("T", (40, 70, 160, 360)), ("T", (300, 70, 420, 360)), ("P", (20, 50, 420, 320))],
    "security_drone": [("T", (1045, 60, 1290, 240))],
    "combat_robot": [("T", (740, 50, 1020, 250))],
    "heavy_mech": [("T", (1310, 45, 1520, 250))],
    "power_station": [("E", (1180, 90, 1440, 300))],
    "gateway": [("T", (995, 750, 1200, 990)), ("G", (1120, 640, 1660, 900))],
    "modular_kit": [("E", (495, 340, 1040, 500)), ("E", (1050, 340, 1525, 500))],
    "architecture_skyline": [("E", (610, 60, 1085, 300))],
    "ui": [("T", (1215, 715, 1525, 1005))],
}


def kmeans(pixels, k, iters=25, seed=3):
    rng = np.random.default_rng(seed)
    centers = pixels[rng.choice(len(pixels), k, replace=False)].astype(np.float64)
    for _ in range(iters):
        d = ((pixels[:, None, :] - centers[None, :, :]) ** 2).sum(axis=2)
        labels = d.argmin(axis=1)
        for c in range(k):
            members = pixels[labels == c]
            if len(members):
                centers[c] = members.mean(axis=0)
    counts = np.bincount(labels, minlength=k)
    return centers, counts


def to_hex(rgb):
    return "#{:02X}{:02X}{:02X}".format(*[int(max(0, min(255, round(v)))) for v in rgb])


def emissive_accents(pixels):
    """Average of the brightest saturated pixels per hue family (cyan/blue, red/orange, yellow, purple)."""
    rgb = pixels.astype(np.float64) / 255.0
    mx, mn = rgb.max(axis=1), rgb.min(axis=1)
    sat = np.where(mx > 0, (mx - mn) / np.maximum(mx, 1e-6), 0)
    bright = (mx > 0.75) & (sat > 0.45)
    out = {}
    if not bright.any():
        return out
    r, g, b = rgb[:, 0], rgb[:, 1], rgb[:, 2]
    families = {
        "cyan_blue": bright & (b >= r) & (b >= g * 0.8),
        "red_orange": bright & (r > g * 1.3) & (r > b * 1.3),
        "yellow_amber": bright & (r > b * 1.6) & (g > b * 1.3) & (g > r * 0.55),
        "purple_magenta": bright & (r > g * 1.3) & (b > g * 1.3),
    }
    for name, mask in families.items():
        n = int(mask.sum())
        if n > 30:
            out[name] = {"hex": to_hex(pixels[mask].mean(axis=0)), "pixels": n}
    return out


def swatch_image(entries, path):
    w, h = 120, 70
    img = Image.new("RGB", (w * len(entries), h + 22), (24, 26, 32))
    draw = ImageDraw.Draw(img)
    for i, (hexcol, label) in enumerate(entries):
        col = tuple(int(hexcol[j:j + 2], 16) for j in (1, 3, 5))
        draw.rectangle([i * w, 0, (i + 1) * w - 2, h], fill=col)
        draw.text((i * w + 4, h + 4), "{} {}".format(hexcol, label), fill=(220, 225, 235))
    img.save(path)


def contact_sheet(paths, out_path, max_h=360):
    thumbs = []
    for p in paths:
        im = Image.open(p).convert("RGB")
        scale = min(1.0, max_h / im.height)
        thumbs.append(im.resize((max(1, int(im.width * scale)), max(1, int(im.height * scale)))))
    width = min(2400, sum(t.width for t in thumbs) + 8 * len(thumbs))
    rows, row, x = [], [], 0
    for t in thumbs:
        if x + t.width > width and row:
            rows.append(row)
            row, x = [], 0
        row.append(t)
        x += t.width + 8
    rows.append(row)
    height = sum(max(t.height for t in r) + 8 for r in rows)
    sheet = Image.new("RGB", (width, height), (18, 20, 26))
    y = 0
    for r in rows:
        x = 0
        for t in r:
            sheet.paste(t, (x, y))
            x += t.width + 8
        y += max(t.height for t in r) + 8
    sheet.save(out_path)


def main():
    lib, out = sys.argv[1], sys.argv[2]
    os.makedirs(out, exist_ok=True)
    boards = {k: Image.open(os.path.join(lib, v)).convert("RGB") for k, v in BOARDS.items()}
    palettes = {}

    for asset, crops in CROPS.items():
        folder = os.path.join(out, asset)
        os.makedirs(folder, exist_ok=True)
        paths = []
        for board, panel, box in crops:
            path = os.path.join(folder, "{}__{}.png".format(board, panel))
            boards[board].crop(box).save(path)
            paths.append(path)
        contact_sheet(paths, os.path.join(folder, "_sheet.png"))

        if asset in PALETTE_SAMPLES:
            pix = np.concatenate([np.asarray(boards[b].crop(box)).reshape(-1, 3)[::3] for b, box in PALETTE_SAMPLES[asset]])
            centers, counts = kmeans(pix.astype(np.float64), 8)
            order = np.argsort(-counts)
            clusters = [{"hex": to_hex(centers[i]), "share": round(float(counts[i]) / counts.sum(), 3)} for i in order]
            accents = emissive_accents(pix)
            palettes[asset] = {"clusters": clusters, "emissive": accents}
            entries = [(c["hex"], "{:.0f}%".format(c["share"] * 100)) for c in clusters] + [(v["hex"], k.split("_")[0]) for k, v in accents.items()]
            swatch_image(entries, os.path.join(folder, "_palette.png"))
        print("{:<26} {} crops".format(asset, len(paths)))

    with open(os.path.join(out, "palettes.json"), "w") as f:
        json.dump(palettes, f, indent=2)
    print("palettes:", ", ".join(palettes))


if __name__ == "__main__":
    main()
