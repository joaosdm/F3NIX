#!/usr/bin/env python3
"""
Generate broadcast-grade channel logos for all 43 F3NIX TV channels (assets/tv/<id>.jpg)
and ensure 100% of F3NIX Store items have crisp 16:9 covers (assets/store/<id>.jpg).
"""
import math
import os
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import f3nix_tv

FONT_BOLD = str(ROOT / ".font_cache" / "Inter-bold.ttf")
FONT_MED  = str(ROOT / ".font_cache" / "Inter-medium.ttf")
if not os.path.isfile(FONT_BOLD):
    FONT_BOLD = "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf"
if not os.path.isfile(FONT_MED):
    FONT_MED = "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf"

# Brand color palettes (top_rgb, bot_rgb, accent_rgb, short_title, sub_tag)
CHANNEL_STYLES = {
    "cazetv":           ((24, 24, 30),   (10, 10, 14),   (250, 204, 21),  "CAZÉ",      "TV LIVE"),
    "getv":             ((6, 95, 70),    (4, 47, 46),    (52, 211, 153),  "ge",        "ESPORTE"),
    "tntsportsbr":      ((29, 78, 216),  (15, 23, 42),   (96, 165, 250),  "TNT",       "SPORTS"),
    "desimpedidos":     ((180, 83, 9),   (69, 26, 3),    (251, 191, 36),  "DESIMP",    "FUTEBOL"),
    "pluto_sucessos":   ((185, 28, 28),  (30, 10, 20),   (250, 204, 21),  "CINE",      "SUCESSOS"),
    "pluto_adrenalina": ((234, 88, 12),  (30, 12, 8),    (251, 146, 60),  "AÇÃO",      "ADRENALINA"),
    "pluto_terror":     ((127, 29, 29),  (12, 6, 10),    (248, 113, 113), "TERROR",    "PLUTO CINE"),
    "pluto_suspense":   ((49, 46, 129),  (12, 12, 28),   (129, 140, 248), "SUSPENSE",  "PLUTO CINE"),
    "pluto_comedia":    ((202, 138, 4),  (45, 25, 6),    (253, 224, 71),  "COMÉDIA",   "PLUTO CINE"),
    "pluto_drama":      ((131, 24, 67),  (28, 10, 24),   (244, 114, 182), "DRAMA",     "PLUTO CINE"),
    "pluto_crime":      ((51, 65, 85),   (15, 23, 42),   (239, 68, 68),   "CRIME",     "PLUTO CINE"),
    "pluto_familia":    ((2, 132, 199),  (12, 34, 66),   (56, 189, 248),  "FAMÍLIA",   "PLUTO CINE"),
    "pluto_classicos":  ((120, 53, 15),  (28, 18, 12),   (251, 191, 36),  "CLÁSSICO",  "CINEMA"),
    "pluto_bangbang":   ((154, 52, 18),  (36, 16, 8),    (245, 158, 11),  "BANG",      "WESTERN"),
    "netmovies_br":     ((220, 38, 38),  (20, 10, 14),   (255, 255, 255), "NET",       "MOVIES"),
    "pluto_naruto":     ((234, 88, 12),  (40, 16, 6),    (250, 204, 21),  "NARUTO",    "24H BR"),
    "pluto_onepiece":   ((37, 99, 235),  (12, 24, 58),   (250, 204, 21),  "ONE",       "PIECE 24H"),
    "pluto_anime":      ((124, 58, 237), (24, 14, 52),   (196, 181, 253), "ANIME",     "PLUTO BR"),
    "pluto_anime_acao": ((225, 29, 72),  (36, 10, 22),   (251, 113, 133), "ANIME",     "AÇÃO 24H"),
    "pluto_southpark":  ((217, 119, 6),  (30, 41, 59),   (253, 224, 71),  "SOUTH",     "PARK BR"),
    "pluto_csi":        ((14, 116, 144), (10, 22, 34),   (34, 211, 238),  "CSI",       "MIAMI"),
    "pluto_ncis":       ((30, 58, 138),  (12, 18, 38),   (96, 165, 250),  "NCIS",      "BRASIL"),
    "pluto_startrek":   ((15, 118, 110), (10, 24, 34),   (94, 234, 212),  "STAR",      "TREK"),
    "pluto_kenankel":   ((219, 39, 119), (42, 14, 34),   (249, 168, 212), "KENAN",     "& KEL"),
    "pluto_masterchef": ((185, 28, 28),  (30, 14, 14),   (255, 255, 255), "MASTER",    "CHEF BR"),
    "pluto_macgyver":   ((71, 85, 105),  (15, 23, 42),   (251, 146, 60),  "MAC",       "GYVER"),
    "pluto_comedy":     ((161, 98, 7),   (28, 25, 23),   (250, 204, 21),  "COMEDY",    "CENTRAL"),
    "pluto_avatar":     ((3, 105, 161),  (12, 34, 58),   (125, 211, 252), "AVATAR",    "24H BR"),
    "pluto_bob":        ((202, 138, 4),  (14, 116, 144), (254, 240, 138), "BOB",       "ESPONJA"),
    "pluto_nick":       ((234, 88, 12),  (67, 20, 7),    (255, 255, 255), "NICK",      "CLÁSSICO"),
    "pluto_nicktoons":  ((101, 163, 13), (20, 44, 14),   (190, 242, 100), "NICK",      "TOONS"),
    "cnnbrasil":        ((204, 0, 0),    (40, 4, 4),     (255, 255, 255), "CNN",       "BRASIL"),
    "jovempan":         ((220, 38, 38),  (24, 10, 16),   (250, 204, 21),  "JP",        "NEWS"),
    "sbtnews":          ((29, 78, 216),  (15, 23, 60),   (56, 189, 248),  "SBT",       "NEWS"),
    "recordnews":       ((3, 105, 161),  (10, 24, 48),   (250, 204, 21),  "RECORD",    "NEWS"),
    "bandnews":         ((21, 128, 61),  (10, 36, 22),   (250, 204, 21),  "BAND",      "JORNAL"),
    "bmcnews":          ((30, 64, 175),  (12, 18, 42),   (52, 211, 153),  "BM&C",      "NEWS"),
    "canaluol":         ((234, 88, 12),  (24, 20, 16),   (250, 204, 21),  "UOL",       "AO VIVO"),
    "pluto_mtvpop":     ((192, 38, 211), (36, 10, 54),   (240, 171, 252), "MTV",       "BIG POP"),
    "pluto_mtvclassic": ((217, 119, 6),  (42, 18, 10),   (253, 224, 71),  "MTV",       "CLASSIC"),
    "pluto_mtvrocks":   ((153, 27, 27),  (18, 10, 14),   (248, 113, 113), "MTV",       "ROCKS"),
    "pluto_nature":     ((21, 128, 61),  (8, 36, 24),    (134, 239, 172), "NATURE",    "TIME"),
    "pluto_animais":    ((101, 163, 13), (18, 42, 16),   (217, 249, 157), "ANIMAIS",   "PLUTO TV"),
    "pluto_aliens":     ((79, 70, 229),  (12, 14, 40),   (129, 140, 248), "ALIENS",    "MISTÉRIO"),
    "nasalive":         ((30, 58, 138),  (8, 12, 28),    (239, 68, 68),   "NASA",      "LIVE HD"),
}

CAT_FALLBACK = {
    "Filmes Gratis": ((185, 28, 28),  (24, 12, 20), (251, 146, 60)),
    "Esportes":      ((21, 128, 61),  (10, 32, 24), (74, 222, 128)),
    "Animes":        ((124, 58, 237), (24, 14, 48), (196, 181, 253)),
    "Series":        ((2, 132, 199),  (12, 26, 48), (56, 189, 248)),
    "Infantil":      ((219, 39, 119), (40, 14, 34), (251, 191, 36)),
    "Noticias":      ((220, 38, 38),  (24, 12, 18), (255, 255, 255)),
    "Musica":        ((192, 38, 211), (32, 12, 48), (240, 171, 252)),
    "Documentarios": ((15, 118, 110), (10, 28, 32), (94, 234, 212)),
}

def make_channel_logo(cid: str, name: str, cat: str, out_path: Path):
    W, H = 160, 160
    if cid in CHANNEL_STYLES:
        c1, c2, acc, big, sub = CHANNEL_STYLES[cid]
    else:
        c1, c2, acc = CAT_FALLBACK.get(cat, ((255, 106, 26), (18, 20, 30), (76, 201, 240)))
        words = [w for w in name.replace("(", " ").split() if len(w) > 1]
        big = (words[0][:7] if words else "TV").upper()
        sub = (words[1][:9] if len(words) > 1 else cat[:9]).upper()

    img = Image.new("RGB", (W, H), c2)
    px = img.load()
    for y in range(H):
        t = y / float(H - 1)
        for x in range(W):
            s = x / float(W - 1)
            k = min(1.0, max(0.0, t * 0.72 + s * 0.28))
            r = int(c1[0] * (1 - k) + c2[0] * k)
            g = int(c1[1] * (1 - k) + c2[1] * k)
            b = int(c1[2] * (1 - k) + c2[2] * k)
            # Subtle radial top-left studio glow
            dx, dy = (x - 36) / 110.0, (y - 32) / 110.0
            glow = max(0.0, 1.0 - math.hypot(dx, dy)) * 0.24
            r = min(255, int(r + acc[0] * glow))
            g = min(255, int(g + acc[1] * glow))
            b = min(255, int(b + acc[2] * glow))
            px[x, y] = (r, g, b)

    draw = ImageDraw.Draw(img)
    # Crisp broadcast accent bar at bottom
    draw.rectangle([20, H - 16, W - 20, H - 10], fill=acc)
    # Subtle top-right live dot
    draw.ellipse([W - 26, 14, W - 14, 26], fill=acc)

    # Fit big title cleanly
    fsize = 38 if len(big) <= 4 else (31 if len(big) <= 6 else 25)
    f_big = ImageFont.truetype(FONT_BOLD, fsize)
    f_sub = ImageFont.truetype(FONT_MED, 16)

    bw = draw.textlength(big, font=f_big)
    sw = draw.textlength(sub, font=f_sub)
    draw.text(((W - bw) / 2 + 2, 48 + 2), big, font=f_big, fill=(0, 0, 0))
    draw.text(((W - bw) / 2, 48), big, font=f_big, fill=(255, 255, 255))
    draw.text(((W - sw) / 2, 98), sub, font=f_sub, fill=acc)

    out_path.parent.mkdir(parents=True, exist_ok=True)
    img.save(out_path, "JPEG", quality=92)

def ensure_store_art():
    store_dir = ROOT / "assets" / "store"
    emu_dir = ROOT / "assets" / "emulators"
    # Ensure orbita.jpg and snes360.jpg exist in assets/store/ at clean 480x270 (16:9)
    pairs = [
        ("orbita.jpg", emu_dir / "emu_orbita.jpg"),
        ("snes360.jpg", emu_dir / "emu_snes360.jpg"),
    ]
    for dst_name, src in pairs:
        dst = store_dir / dst_name
        if src.is_file():
            im = Image.open(src).convert("RGB")
            im = im.resize((480, 270), Image.Resampling.LANCZOS)
            im.save(dst, "JPEG", quality=92)
            print(f"Created store art: {dst} from {src.name}")

def main():
    tv_dir = ROOT / "assets" / "tv"
    tv_dir.mkdir(parents=True, exist_ok=True)
    for ch in f3nix_tv.TV_CHANNELS:
        make_channel_logo(ch["id"], ch["name"], ch["category"], tv_dir / f"{ch['id']}.jpg")
    print(f"Generated {len(f3nix_tv.TV_CHANNELS)} F3NIX TV channel logos in {tv_dir}")
    ensure_store_art()

if __name__ == "__main__":
    main()
