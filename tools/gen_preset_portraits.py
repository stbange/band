#!/usr/bin/env python3
"""Generate 6 CC BY 4.0 retro-painterly 27-emotion starter portrait atlases for Band."""

from __future__ import annotations

import json
import os
from pathlib import Path
from PIL import Image, ImageDraw

CELL = 96
COLS = 6
ROWS = 5

EMOTIONS = [
    "admiration", "adoration", "aesthetic_appreciation", "amusement", "anger", "anxiety",
    "awe", "awkwardness", "boredom", "calmness", "confusion", "craving",
    "disgust", "empathic_pain", "entrancement", "excitement", "fear", "horror",
    "interest", "joy", "nostalgia", "relief", "romance", "sadness",
    "satisfaction", "sexual_desire", "surprise",
    "poisoned", "unconscious", "dead",
]

# Expression tuples: (brow_tilt, brow_raise, eye_open, pupil_scale, mouth_curve, mouth_open, blush, bg_tint)
EXPR = {
    "admiration":             (-0.15, -2, 1.05, 1.15,  0.45, 0.1, (240, 150, 150, 40), (20, 28, 38)),
    "adoration":              (-0.20, -2, 0.90, 1.25,  0.65, 0.0, (245, 130, 150, 80), (38, 22, 34)),
    "aesthetic_appreciation": (-0.10, -1, 0.85, 1.10,  0.35, 0.0, (220, 140, 140, 25), (24, 34, 38)),
    "amusement":              (-0.10, -2, 0.78, 1.00,  0.80, 0.3, (235, 145, 145, 45), (30, 32, 18)),
    "anger":                  ( 0.85,  2, 0.82, 0.78, -0.70, 0.2, (210,  60,  60, 75), (48, 14, 14)),
    "anxiety":                (-0.65, -3, 1.15, 0.75, -0.45, 0.1, (180, 180, 210, 20), (22, 24, 34)),
    "awe":                    (-0.20, -5, 1.35, 1.20,  0.10, 0.6, (210, 170, 220, 30), (18, 28, 52)),
    "awkwardness":            (-0.40, -1, 0.75, 0.85, -0.25, 0.0, (235, 120, 120, 85), (32, 28, 24)),
    "boredom":                ( 0.05,  2, 0.42, 0.90, -0.15, 0.0, (0, 0, 0, 0),        (22, 22, 24)),
    "calmness":               ( 0.00,  0, 0.95, 1.00,  0.12, 0.0, (0, 0, 0, 0),        (18, 26, 32)),
    "confusion":              ( 0.55, -2, 1.02, 0.92, -0.22, 0.1, (0, 0, 0, 0),        (26, 26, 34)),
    "craving":                ( 0.20, -1, 1.10, 1.20,  0.20, 0.3, (220, 130, 110, 35), (34, 24, 16)),
    "disgust":                ( 0.65,  1, 0.65, 0.80, -0.80, 0.1, (150, 190, 110, 50), (20, 32, 18)),
    "empathic_pain":          (-0.75, -2, 0.72, 1.05, -0.60, 0.1, (190, 140, 150, 30), (24, 20, 28)),
    "entrancement":           ( 0.00, -1, 1.05, 1.35,  0.18, 0.1, (180, 140, 240, 45), (26, 16, 48)),
    "excitement":             (-0.15, -4, 1.22, 1.18,  0.85, 0.4, (245, 150, 120, 55), (42, 28, 12)),
    "fear":                   (-0.80, -5, 1.40, 0.65, -0.55, 0.5, (160, 180, 220, 25), (16, 20, 34)),
    "horror":                 (-0.90, -6, 1.50, 0.55, -0.85, 0.8, (150, 180, 210, 35), (12, 12, 24)),
    "interest":               ( 0.22, -2, 1.08, 1.08,  0.15, 0.0, (0, 0, 0, 0),        (18, 30, 38)),
    "joy":                    (-0.15, -3, 0.88, 1.12,  0.95, 0.3, (245, 150, 140, 65), (36, 32, 16)),
    "nostalgia":              (-0.35, -1, 0.76, 1.05,  0.30, 0.0, (220, 165, 140, 35), (34, 26, 18)),
    "relief":                 (-0.30, -1, 0.62, 1.00,  0.42, 0.1, (210, 160, 150, 25), (18, 34, 28)),
    "romance":                (-0.15, -1, 0.82, 1.25,  0.55, 0.0, (248, 120, 155, 95), (44, 18, 32)),
    "sadness":                (-0.75, -2, 0.68, 1.00, -0.75, 0.0, (170, 175, 210, 20), (16, 20, 32)),
    "satisfaction":           ( 0.10, -1, 0.75, 1.05,  0.65, 0.0, (225, 155, 130, 35), (28, 30, 20)),
    "sexual_desire":          ( 0.25,  0, 0.64, 1.32,  0.42, 0.2, (245, 105, 130, 90), (46, 14, 26)),
    "surprise":               (-0.10, -6, 1.45, 0.90,  0.00, 0.7, (230, 160, 160, 25), (30, 26, 40)),
    "poisoned":               ( 0.45,  1, 0.55, 0.72, -0.65, 0.2, (120, 200,  90, 90), (16, 36, 14)),
    "unconscious":            (-0.10,  2, 0.00, 1.00, -0.15, 0.0, (0, 0, 0, 0),        (10, 12, 16)),
    "dead":                   ( 0.00,  2, -1.0, 1.00, -0.30, 0.0, (0, 0, 0, 0),        (8, 8, 10)),
}

PRESETS = [
    {
        "id": "knight",
        "name": "Aldric of Ironwall",
        "archetype": "Knight",
        "skin": (214, 168, 136),
        "hair": (76, 52, 38),
        "eye": (64, 118, 178),
        "armor": (118, 128, 144),
        "accent": (196, 148, 56),
        "gear": "helm_open",
        "beard": True,
    },
    {
        "id": "ranger",
        "name": "Sylva Thornbow",
        "archetype": "Archer",
        "skin": (198, 148, 112),
        "hair": (146, 62, 34),
        "eye": (64, 152, 86),
        "armor": (54, 96, 58),
        "accent": (166, 118, 64),
        "gear": "hood",
        "beard": False,
    },
    {
        "id": "cleric",
        "name": "Brother Rowan",
        "archetype": "Cleric",
        "skin": (142, 96, 70),
        "hair": (38, 30, 28),
        "eye": (98, 72, 48),
        "armor": (212, 206, 188),
        "accent": (218, 176, 64),
        "gear": "circlet",
        "beard": True,
    },
    {
        "id": "sorceress",
        "name": "Vespera Vane",
        "archetype": "Sorcerer",
        "skin": (222, 192, 182),
        "hair": (46, 34, 78),
        "eye": (152, 86, 224),
        "armor": (68, 42, 112),
        "accent": (96, 212, 228),
        "gear": "tiara",
        "beard": False,
    },
    {
        "id": "rogue",
        "name": "Corvus Dusk",
        "archetype": "Rogue",
        "skin": (184, 138, 108),
        "hair": (34, 34, 42),
        "eye": (186, 148, 64),
        "armor": (54, 52, 62),
        "accent": (168, 54, 62),
        "gear": "bandana",
        "beard": False,
    },
    {
        "id": "brawler",
        "name": "Bram Oakfist",
        "archetype": "Paladin",
        "skin": (208, 154, 122),
        "hair": (184, 136, 62),
        "eye": (78, 132, 154),
        "armor": (148, 112, 66),
        "accent": (214, 192, 124),
        "gear": "pauldrons",
        "beard": True,
    },
]


def clamp_rgb(c):
    return tuple(max(0, min(255, int(v))) for v in c)


def mix(a, b, t):
    return tuple(int(a[i] * (1.0 - t) + b[i] * t) for i in range(3))


def draw_cell(preset, emo_name):
    tilt, brow_y, eye_open, pupil_s, m_curve, m_open, blush, bg = EXPR[emo_name]
    im = Image.new("RGBA", (CELL, CELL), bg + (255,))
    d = ImageDraw.Draw(im, "RGBA")

    # Smooth atmospheric rim backdrop without alpha compounding
    for r in range(44, 6, -4):
        t = 0.22 * (46 - r) / 40.0
        col = mix(bg, preset["accent"], t)
        d.ellipse((48 - r, 44 - r, 48 + r, 44 + r), fill=col + (255,))

    skin = preset["skin"]
    if emo_name == "poisoned":
        skin = mix(skin, (118, 178, 92), 0.35)
    elif emo_name == "unconscious":
        skin = mix(skin, (105, 112, 124), 0.25)
    elif emo_name == "dead":
        gray = sum(skin) // 3
        skin = (gray - 24, gray - 22, gray - 20)

    skin_dark = clamp_rgb((skin[0] * 0.72, skin[1] * 0.70, skin[2] * 0.72))
    skin_hi = clamp_rgb((skin[0] * 1.12, skin[1] * 1.10, skin[2] * 1.08))
    armor = preset["armor"]
    armor_hi = clamp_rgb((armor[0] * 1.25, armor[1] * 1.25, armor[2] * 1.25))
    hair = preset["hair"]

    # Shoulders / Armor
    d.polygon([(8, 95), (20, 68), (76, 68), (88, 95)], fill=armor + (255,))
    d.polygon([(20, 68), (38, 68), (42, 82), (16, 86)], fill=armor_hi + (255,))
    d.polygon([(40, 68), (56, 68), (48, 84)], fill=preset["accent"] + (255,))

    # Neck & Head
    d.rectangle((40, 58, 56, 73), fill=skin_dark + (255,))
    if preset["gear"] == "hood":
        d.ellipse((20, 10, 76, 70), fill=armor + (255,))
    d.ellipse((26, 18, 70, 66), fill=skin_dark + (255,))
    d.ellipse((27, 19, 68, 64), fill=skin + (255,))
    d.ellipse((31, 21, 56, 38), fill=skin_hi + (110,))

    # Hair / Beard
    if preset["gear"] not in ("hood", "helm_open"):
        d.chord((25, 13, 71, 46), 180, 360, fill=hair + (255,))
        d.rectangle((25, 26, 30, 52), fill=hair + (255,))
        d.rectangle((66, 26, 71, 52), fill=hair + (255,))
    if preset["beard"]:
        d.chord((28, 42, 68, 68), 0, 180, fill=hair + (235,))

    # Headgear accents
    if preset["gear"] == "helm_open":
        d.chord((23, 12, 73, 44), 170, 370, fill=armor_hi + (255,))
        d.line((48, 12, 48, 30), fill=preset["accent"] + (255,), width=3)
    elif preset["gear"] == "circlet":
        d.line((28, 26, 68, 26), fill=preset["accent"] + (255,), width=3)
    elif preset["gear"] == "tiara":
        d.polygon([(48, 14), (42, 24), (54, 24)], fill=preset["accent"] + (255,))
    elif preset["gear"] == "bandana":
        d.rectangle((27, 20, 69, 28), fill=preset["accent"] + (255,))

    # Blush / Flush
    if blush[3] > 0:
        d.ellipse((29, 44, 41, 51), fill=blush)
        d.ellipse((55, 44, 67, 51), fill=blush)

    # Eyes
    lx, rx, ey = 38, 58, 40
    if eye_open < 0:  # Dead X eyes
        for ex in (lx, rx):
            d.line((ex - 4, ey - 3, ex + 4, ey + 3), fill=(30, 24, 24, 255), width=2)
            d.line((ex - 4, ey + 3, ex + 4, ey - 3), fill=(30, 24, 24, 255), width=2)
    elif eye_open <= 0.05:  # Unconscious closed lids
        for ex in (lx, rx):
            d.arc((ex - 5, ey - 2, ex + 5, ey + 4), 10, 170, fill=(32, 24, 22, 255), width=2)
    else:
        eh = max(2, int(4.5 * eye_open))
        for ex in (lx, rx):
            d.ellipse((ex - 5, ey - eh, ex + 5, ey + eh), fill=(242, 240, 236, 255))
            pr = max(1, int(2.6 * pupil_s))
            d.ellipse((ex - pr, ey - pr, ex + pr, ey + pr), fill=preset["eye"] + (255,))
            d.ellipse((ex - 1, ey - 1, ex + 1, ey + 1), fill=(16, 18, 22, 255))
            d.point((ex - 1, ey - 1), fill=(255, 255, 255, 255))

    # Eyebrows
    by = 33 + brow_y
    dt = int(tilt * 3.5)
    d.line((lx - 5, by - dt, lx + 5, by + dt), fill=hair + (255,), width=2)
    d.line((rx - 5, by + dt, rx + 5, by - dt), fill=hair + (255,), width=2)

    # Nose
    d.line((48, 41, 47, 49), fill=skin_dark + (255,), width=2)
    d.line((47, 49, 50, 49), fill=skin_dark + (255,), width=1)

    # Mouth
    my = 55
    mw = 7
    if m_open > 0.25:
        mh = int(4 * m_open) + 1
        d.ellipse((48 - mw + 1, my - mh // 2, 48 + mw - 1, my + mh), fill=(52, 22, 24, 255))
    if m_curve >= 0.05:
        dy = int(m_curve * 4)
        d.line((48 - mw, my - dy // 2, 48, my + dy), fill=(92, 42, 38, 255), width=2)
        d.line((48, my + dy, 48 + mw, my - dy // 2), fill=(92, 42, 38, 255), width=2)
    elif m_curve <= -0.05:
        dy = int(-m_curve * 4)
        d.line((48 - mw, my + dy, 48, my - dy // 2), fill=(92, 42, 38, 255), width=2)
        d.line((48, my - dy // 2, 48 + mw, my + dy), fill=(92, 42, 38, 255), width=2)
    else:
        d.line((48 - mw, my, 48 + mw, my), fill=(92, 42, 38, 255), width=2)

    # Frame border
    d.rectangle((0, 0, CELL - 1, CELL - 1), outline=(42, 48, 58, 255), width=1)
    return im


def main():
    root = Path(__file__).resolve().parent.parent / "game" / "assets" / "portraits" / "presets"
    for p in PRESETS:
        out_dir = root / p["id"]
        out_dir.mkdir(parents=True, exist_ok=True)
        atlas = Image.new("RGBA", (COLS * CELL, ROWS * CELL))
        for idx, emo in enumerate(EMOTIONS):
            cell = draw_cell(p, emo)
            cx = (idx % COLS) * CELL
            cy = (idx // COLS) * CELL
            atlas.paste(cell, (cx, cy))
            if emo == "calmness":
                cell.save(out_dir / "portrait.png")
        atlas.save(out_dir / "emotions_atlas.png")
        meta = {
            "id": p["id"],
            "name": p["name"],
            "archetype": p["archetype"],
            "license": "CC BY 4.0",
            "cols": COLS,
            "rows": ROWS,
            "cell_size": CELL,
            "slots": EMOTIONS,
        }
        (out_dir / "meta.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    print(f"Generated {len(PRESETS)} 27-emotion starter portrait presets in {root}")


if __name__ == "__main__":
    main()
