#!/usr/bin/env python3
"""
Fetch official Libretro boxart & snaps for every PlayStation 1 & SNES ROM on the Xbox 360
(computing the exact FNV-1a HashTitleToId used by F3NIX) and generate crisp retro SNES
boxart fallback for indie homebrews not in No-Intro.
"""
import io
import math
import os
import urllib.parse
import urllib.request
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT_COV = ROOT / ".rom_art_cache" / "Covers"
OUT_BG  = ROOT / ".rom_art_cache" / "Backdrops"
OUT_COV.mkdir(parents=True, exist_ok=True)
OUT_BG.mkdir(parents=True, exist_ok=True)

FONT_BOLD = str(ROOT / ".font_cache" / "Inter-bold.ttf")
FONT_MED  = str(ROOT / ".font_cache" / "Inter-medium.ttf")
if not os.path.isfile(FONT_BOLD):
    FONT_BOLD = "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf"
if not os.path.isfile(FONT_MED):
    FONT_MED = "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf"

def fnv1a_hash(title: str) -> str:
    h = 2166136261
    for b in title.encode("utf-8", errors="ignore"):
        h ^= b
        h = (h * 16777619) & 0xFFFFFFFF
    return f"{h:08X}"

# Exact titles as F3NIX CleanRomTitle produces them -> exact Libretro PlayStation 1 filename
PS1_OFFICIAL = [
    ("Disney's A Bug's Life",            ["Disney's A Bug's Life (USA).png", "A Bug's Life (USA).png"]),
    ("Disneys A Bugs Life",              ["Disney's A Bug's Life (USA).png"]),
    ("Dragon Ball Z - Idainaru Dra 2",   ["Dragon Ball Z - Idainaru Dragon Ball Densetsu (Japan).png"]),
    ("Dragon Ball Z - Idainaru Dra",     ["Dragon Ball Z - Idainaru Dragon Ball Densetsu (Japan).png"]),
    ("Rayman 2 - The Great Escape 3",    ["Rayman 2 - The Great Escape (USA) (En,Fr,Es).png", "Rayman 2 - The Great Escape (USA).png"]),
    ("Rayman 2 - The Great Escape",      ["Rayman 2 - The Great Escape (USA) (En,Fr,Es).png", "Rayman 2 - The Great Escape (USA).png"]),
    ("Simpsons Wrestling",               ["Simpsons Wrestling, The (USA).png"]),
    ("Spider-Man",                       ["Spider-Man (USA).png"]),
    ("Street Fighter Collection",        ["Street Fighter Collection (USA) (Disc 1).png", "Street Fighter Collection (USA).png"]),
    ("Street Fighter Collection D 1",    ["Street Fighter Collection (USA) (Disc 1).png"]),
    ("Street Fighter Collection D 2",    ["Street Fighter Collection (USA) (Disc 2).png", "Street Fighter Collection (USA) (Disc 1).png"]),
    ("Metal Slug X",                     ["Metal Slug X (USA).png"]),
    ("Bomberman World",                  ["Bomberman World (USA).png"]),
]

SNES_HOMEBREWS = [
    ("astrohawk",          "Astrohawk",           ((30, 58, 138),  (12, 16, 36), (56, 189, 248))),
    ("blt",                "BLT",                 ((180, 83, 9),   (36, 18, 12), (251, 191, 36))),
    ("bucket",             "Bucket",              ((14, 116, 144), (10, 26, 36), (34, 211, 238))),
    ("furryrpg",           "Furry RPG",           ((124, 58, 237), (24, 14, 48), (196, 181, 253))),
    ("hilda",              "Hilda",               ((21, 128, 61),  (10, 32, 22), (134, 239, 172))),
    ("horizontal-shooter", "Horizontal Shooter",  ((185, 28, 28),  (28, 10, 16), (251, 146, 60))),
    ("jetpilotrising",     "Jet Pilot Rising",    ((2, 132, 199),  (12, 24, 48), (125, 211, 252))),
    ("megafamilybros",     "Mega Family Bros",    ((220, 38, 38),  (32, 12, 20), (250, 204, 21))),
    ("nwarpdaisakusen",    "N-Warp Daisakusen",   ((192, 38, 211), (32, 10, 48), (240, 171, 252))),
    ("questformoney",      "Quest for Money",     ((202, 138, 4),  (36, 22, 10), (253, 224, 71))),
    ("rockfall",           "Rockfall",            ((71, 85, 105),  (15, 23, 42), (148, 163, 184))),
    ("saf",                "SAF",                 ((15, 118, 110), (10, 28, 30), (94, 234, 212))),
    ("superbossgaiden",    "Super Boss Gaiden",   ((225, 29, 72),  (36, 10, 20), (251, 113, 133))),
    ("tchouv2",            "Tchou v2",            ((234, 88, 12),  (38, 16, 10), (253, 186, 116))),
]

def fetch_libretro(system: str, kind: str, filename: str) -> bytes | None:
    url = f"https://thumbnails.libretro.com/{urllib.parse.quote(system)}/{kind}/{urllib.parse.quote(filename)}"
    try:
        req = urllib.request.Request(url, headers={"User-Agent": "F3NIX-ArtFetcher/1.0"})
        with urllib.request.urlopen(req, timeout=12) as r:
            data = r.read()
        if len(data) > 2048:
            return data
    except Exception:
        return None
    return None

def save_jpg(raw: bytes, dest: Path, max_w: int, max_h: int):
    im = Image.open(io.BytesIO(raw)).convert("RGB")
    im.thumbnail((max_w, max_h), Image.Resampling.LANCZOS)
    im.save(dest, "JPEG", quality=90)

def make_snes_cover(title: str, colors, out_cov: Path, out_bg: Path):
    c1, c2, acc = colors
    # 400x400 square cartridge boxart
    for (W, H, out_p) in [(400, 400, out_cov), (1280, 720, out_bg)]:
        img = Image.new("RGB", (W, H), c2)
        px = img.load()
        for y in range(H):
            t = y / float(H - 1)
            for x in range(W):
                s = x / float(W - 1)
                k = min(1.0, t * 0.7 + s * 0.3)
                r = int(c1[0] * (1 - k) + c2[0] * k)
                g = int(c1[1] * (1 - k) + c2[1] * k)
                b = int(c1[2] * (1 - k) + c2[2] * k)
                px[x, y] = (r, g, b)
        draw = ImageDraw.Draw(img)
        if W == 400:
            draw.rectangle([0, 0, W, 44], fill=(15, 20, 32))
            draw.rectangle([0, 44, W, 48], fill=acc)
            f_tag = ImageFont.truetype(FONT_BOLD, 18)
            f_tit = ImageFont.truetype(FONT_BOLD, 34 if len(title) <= 12 else 26)
            draw.text((20, 12), "SUPER NINTENDO  •  HOMEBREW", font=f_tag, fill=acc)
            tw = draw.textlength(title, font=f_tit)
            draw.text(((W - tw) / 2 + 2, 185 + 2), title, font=f_tit, fill=(0, 0, 0))
            draw.text(((W - tw) / 2, 185), title, font=f_tit, fill=(255, 255, 255))
            draw.rectangle([24, H - 30, W - 24, H - 24], fill=acc)
        else:
            # Clean atmospheric backdrop for SNES homebrew
            for r_rad in range(380, 40, -40):
                alpha = int(20 + (380 - r_rad) * 0.1)
                draw.ellipse([W - 420 - r_rad, H // 2 - r_rad, W - 420 + r_rad, H // 2 + r_rad], outline=acc, width=2)
        img.save(out_p, "JPEG", quality=88)

def main():
    ok_cov = 0
    ok_bg = 0
    for title, candidates in PS1_OFFICIAL:
        hid = fnv1a_hash(title)
        got_c = False
        got_b = False
        for cand in candidates:
            if not got_c:
                raw = fetch_libretro("Sony - PlayStation", "Named_Boxarts", cand)
                if raw:
                    save_jpg(raw, OUT_COV / f"{hid}.jpg", 512, 512)
                    got_c = True
                    ok_cov += 1
            if not got_b:
                raw = fetch_libretro("Sony - PlayStation", "Named_Snaps", cand)
                if raw:
                    save_jpg(raw, OUT_BG / f"{hid}.jpg", 1280, 720)
                    got_b = True
                    ok_bg += 1
            if got_c and got_b:
                break
        print(f"PS1 [{hid}] {title:34s} -> cover={got_c} bg={got_b}")

    for raw_stem, pretty, cols in SNES_HOMEBREWS:
        for variant in {raw_stem, pretty, raw_stem.replace("-", " ")}:
            hid = fnv1a_hash(variant)
            make_snes_cover(pretty, cols, OUT_COV / f"{hid}.jpg", OUT_BG / f"{hid}.jpg")
    print(f"Done! PS1 official covers={ok_cov}, snaps={ok_bg}, + SNES homebrew covers generated.")

if __name__ == "__main__":
    main()
