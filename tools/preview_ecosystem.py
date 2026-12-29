#!/usr/bin/env python3
"""
Generates modern PS5 Home UI x Liquid Glass 1280x720 previews matching the F3NIX homepage:
  - preview_f3nix_store.png    (PlayStation Store-inspired Hero + Visual Card Grid, zero raw paths)
  - preview_f3nix_settings.png (PS5 Split-Pane Settings with Glass Switches & Thermal Gauges)
"""

from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

W, H = 1280, 720
ROOT = Path(__file__).resolve().parent.parent
WORDMARK_PATH = ROOT / "assets" / "f3nix_wordmark.png"


def load_font(size: int, bold: bool = False) -> ImageFont.FreeTypeFont:
    candidates = [
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" if bold else "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf" if bold else "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
    ]
    for p in candidates:
        if Path(p).exists():
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()


def paste_wordmark(base: Image.Image, x: int, y: int, height: int):
    if not WORDMARK_PATH.exists():
        return 0
    wm = Image.open(WORDMARK_PATH).convert("RGBA")
    w = int(wm.width * (height / wm.height))
    wm = wm.resize((w, height), Image.Resampling.LANCZOS)
    base.alpha_composite(wm, (x, y))
    return w


def make_ambient_bg(glow1_rgb, glow2_rgb) -> Image.Image:
    y = np.linspace(0.0, 1.0, H, dtype=np.float32)[:, None]
    x = np.linspace(0.0, 1.0, W, dtype=np.float32)[None, :]
    g1 = np.exp(-((x - 0.78) ** 2 * 3.8 + (y - 0.22) ** 2 * 5.2))
    g2 = np.exp(-((x - 0.18) ** 2 * 4.5 + (y - 0.85) ** 2 * 5.5))
    r = np.clip(6 + 10 * (1 - y) + glow1_rgb[0] * 0.28 * g1 + glow2_rgb[0] * 0.16 * g2, 0, 255)
    g = np.clip(9 + 14 * (1 - y) + glow1_rgb[1] * 0.28 * g1 + glow2_rgb[1] * 0.16 * g2, 0, 255)
    b = np.clip(17 + 26 * (1 - y) + glow1_rgb[2] * 0.30 * g1 + glow2_rgb[2] * 0.20 * g2, 0, 255)
    a = np.full((H, W), 255, dtype=np.float32)
    return Image.fromarray(np.stack([r, g, b, a], axis=-1).astype(np.uint8), "RGBA")


def draw_glass(base: Image.Image, box, radius=18, tint=(30, 44, 70), a_top=165, a_bot=215, focused=False):
    x0, y0, x1, y1 = box
    cw, ch = x1 - x0, y1 - y0

    shadow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    ImageDraw.Draw(shadow).rounded_rectangle([x0 + 2, y0 + 12, x1 - 2, y1 + 12], radius=radius, fill=(0, 0, 0, 140))
    shadow = shadow.filter(ImageFilter.GaussianBlur(12))
    base.alpha_composite(shadow)

    if focused:
        ring = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        ImageDraw.Draw(ring).rounded_rectangle([x0 - 4, y0 - 4, x1 + 4, y1 + 4], radius=radius + 4, outline=(255, 255, 255, 235), width=2)
        base.alpha_composite(ring)

    yg = np.linspace(0.0, 1.0, ch, dtype=np.float32)[:, None, None]
    r, g, b = tint
    top = np.array([min(255, r + 18), min(255, g + 22), min(255, b + 30), a_top], dtype=np.float32)
    bot = np.array([max(6, r - 14), max(8, g - 16), max(14, b - 20), a_bot], dtype=np.float32)
    grad = np.clip(top * (1.0 - yg) + bot * yg, 0, 255).astype(np.uint8)
    grad_img = Image.fromarray(np.broadcast_to(grad, (ch, cw, 4)).copy(), "RGBA")

    mask = Image.new("L", (cw, ch), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, cw - 1, ch - 1], radius=radius, fill=255)
    layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    layer.paste(grad_img, (x0, y0), mask)
    ImageDraw.Draw(layer).rounded_rectangle([x0, y0, x1 - 1, y1 - 1], radius=radius, outline=(255, 255, 255, 58), width=1)
    base.alpha_composite(layer)


def draw_xbox_btn(base: Image.Image, cx: int, cy: int, r: int, letter: str, rgb):
    layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    d.ellipse([cx - r, cy - r + 2, cx + r, cy + r + 2], fill=(0, 0, 0, 150))
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=(rgb[0], rgb[1], rgb[2], 255), outline=(255, 255, 255, 110), width=1)
    fb = load_font(int(r * 1.25), bold=True)
    bb = d.textbbox((0, 0), letter, font=fb)
    d.text((cx - (bb[2] - bb[0]) / 2 - bb[0], cy - (bb[3] - bb[1]) / 2 - bb[1]), letter, font=fb, fill=(255, 255, 255, 255))
    base.alpha_composite(layer)


def draw_text(base: Image.Image, pos, text: str, font, fill=(248, 250, 252, 255)):
    sh = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    ImageDraw.Draw(sh).text((pos[0], pos[1] + 2), text, font=font, fill=(0, 0, 0, 130))
    sh = sh.filter(ImageFilter.GaussianBlur(2))
    base.alpha_composite(sh)
    ImageDraw.Draw(base).text(pos, text, font=font, fill=fill)


def draw_toggle(base: Image.Image, x: int, y: int, on: bool):
    d = ImageDraw.Draw(base)
    bg = (34, 197, 94, 240) if on else (71, 85, 105, 220)
    d.rounded_rectangle([x, y, x + 52, y + 28], radius=14, fill=bg)
    kx = x + 28 if on else x + 4
    d.ellipse([kx, y + 4, kx + 20, y + 24], fill=(255, 255, 255, 255))


def build_store_preview():
    img = make_ambient_bg((255, 107, 43), (56, 189, 248))
    f_tab = load_font(16, bold=True)
    f_hero_t = load_font(36, bold=True)
    f_hero_s = load_font(16, bold=False)
    f_card_t = load_font(17, bold=True)
    f_card_s = load_font(13, bold=False)
    f_badge = load_font(12, bold=True)
    f_btn = load_font(15, bold=True)

    # Top Navigation Bar (PS5 rhythm — matches src/store.cpp LB/RB categories)
    paste_wordmark(img, 56, 26, 28)
    tabs = [("All", False), ("Emulators", False), ("Utilities", False), ("Mods", True), ("Translations", False)]
    tx = 216
    for label, active in tabs:
        tw = max(72, len(label) * 11 + 26)
        if active:
            draw_glass(img, (tx - 12, 22, tx + tw - 12, 56), radius=17, tint=(255, 107, 43), a_top=205, a_bot=230)
            draw_text(img, (tx, 29), label, f_tab, (255, 255, 255, 255))
        else:
            draw_text(img, (tx, 29), label, f_tab, (160, 178, 204, 255))
        tx += tw + 18

    draw_text(img, (985, 30), "api.f3nix.cloud  •  Online", f_card_s, (74, 222, 128, 255))

    # Featured Hero Banner (Mods & Translations 1-Click Auto-Installer)
    draw_glass(img, (56, 84, 1224, 344), radius=24, tint=(38, 54, 88), a_top=175, a_bot=230, focused=True)
    orb = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    od = ImageDraw.Draw(orb)
    od.ellipse([780, 96, 1180, 336], fill=(255, 107, 43, 75))
    od.ellipse([900, 130, 1190, 330], fill=(56, 189, 248, 80))
    orb = orb.filter(ImageFilter.GaussianBlur(32))
    img.alpha_composite(orb)

    # Hero Badge
    ImageDraw.Draw(img).rounded_rectangle([96, 118, 308, 144], radius=12, fill=(255, 107, 43, 235))
    draw_text(img, (112, 124), "MOD & TRADUÇÃO PT-BR", f_badge)
    draw_text(img, (96, 158), "Fallout: New Vegas  •  PT-BR + HD Pack", f_hero_t)
    draw_text(img, (96, 208), "Auto-detects your installed game by TitleID and creates an automatic .f3nix.bak backup.", f_hero_s, (203, 213, 225, 255))

    # Hero CTA Pill
    draw_glass(img, (96, 258, 304, 308), radius=25, tint=(240, 246, 255), a_top=245, a_bot=235)
    draw_xbox_btn(img, 126, 283, 13, "A", (34, 197, 94))
    draw_text(img, (150, 273), "Apply to Game", f_btn, (15, 23, 42, 255))
    draw_text(img, (326, 275), "1-Click  •  Auto Backup (.bak)  •  No PC Needed", f_card_s, (186, 204, 226, 255))

    # Emblem icon on right of Hero
    draw_glass(img, (960, 128, 1170, 300), radius=22, tint=(20, 32, 56), a_top=190, a_bot=235)
    draw_text(img, (1002, 174), "MOD", load_font(44, bold=True), (255, 154, 68, 255))
    draw_text(img, (996, 236), "PT-BR  •  1-Click", f_card_s, (56, 189, 248, 255))

    # Section title
    draw_text(img, (56, 372), "Mods, Translations & Emulators", load_font(20, bold=True))

    # 4-Column Visual Card Grid
    cards = [
        ("PT-BR", "Red Dead Redemption", "Tradução PT-BR • Auto .bak", "1-Click Apply", (255, 107, 43)),
        ("MOD", "GTA V Visuals Pack", "Mod Gráfico • TitleID Auto", "1-Click Apply", (139, 92, 246)),
        ("RA", "RetroArch 360", "SNES • PS1 • N64 • Arcade", "1-Click Install", (56, 189, 248)),
        ("PS1", "PCSXR-360", "PlayStation 1 Emulator", "Installed", (34, 197, 94)),
    ]
    cw, ch, gap = 274, 202, 24
    for i, (abbr, title, sub, status, accent) in enumerate(cards):
        cx = 56 + i * (cw + gap)
        cy = 414
        draw_glass(img, (cx, cy, cx + cw, cy + ch), radius=20, tint=(26, 38, 62), a_top=165, a_bot=220)
        ImageDraw.Draw(img).rounded_rectangle([cx + 22, cy + 22, cx + 98, cy + 82], radius=16, fill=(accent[0], accent[1], accent[2], 220))
        draw_text(img, (cx + 32, cy + 40), abbr, load_font(19, bold=True), (255, 255, 255, 255))
        draw_text(img, (cx + 22, cy + 104), title, f_card_t)
        draw_text(img, (cx + 22, cy + 130), sub, f_card_s, (160, 178, 204, 255))
        st_col = (74, 222, 128, 255) if status == "Installed" else (56, 189, 248, 255)
        draw_text(img, (cx + 22, cy + 164), status, f_badge, st_col)

    # Clean Footer
    draw_xbox_btn(img, 74, 668, 12, "A", (34, 197, 94))
    draw_text(img, (96, 659), "Install / Apply", f_card_s)
    draw_xbox_btn(img, 236, 668, 12, "Y", (234, 179, 8))
    draw_text(img, (258, 659), "Refresh", f_card_s, (186, 204, 226, 255))
    draw_xbox_btn(img, 366, 668, 12, "B", (239, 68, 68))
    draw_text(img, (388, 659), "Back", f_card_s, (186, 204, 226, 255))
    draw_text(img, (960, 659), "LB / RB  Switch Category", f_card_s, (160, 178, 204, 255))

    out = ROOT / "preview_f3nix_store.png"
    img.convert("RGB").save(out, "PNG", optimize=True)
    print(f"Saved {out}")


def build_settings_preview():
    img = make_ambient_bg((56, 189, 248), (139, 92, 246))
    f_title = load_font(26, bold=True)
    f_cat = load_font(16, bold=True)
    f_sec = load_font(18, bold=True)
    f_sub = load_font(13, bold=False)
    f_num = load_font(22, bold=True)

    paste_wordmark(img, 56, 26, 28)
    draw_text(img, (184, 25), "Settings", f_title)
    draw_text(img, (985, 32), "F3NIX v0.1.0-alpha  •  LiveBlock ON", f_sub, (74, 222, 128, 255))

    # Left Sidebar (PS5 Settings navigation)
    draw_glass(img, (56, 86, 356, 624), radius=22, tint=(22, 34, 56), a_top=160, a_bot=215)
    cats = [
        ("General & Language", False),
        ("Network & System Link", True),
        ("Cloud Saves & Covers", False),
        ("Thermal & Fan Control", False),
        ("Dashlaunch Protection", False),
        ("OTA System Updates", False),
    ]
    for i, (label, active) in enumerate(cats):
        cy = 108 + i * 74
        if active:
            draw_glass(img, (74, cy, 338, cy + 56), radius=14, tint=(46, 94, 146), a_top=210, a_bot=235, focused=True)
            draw_text(img, (96, cy + 18), label, f_cat, (255, 255, 255, 255))
        else:
            draw_text(img, (96, cy + 18), label, f_cat, (168, 186, 212, 255))

    # Right Pane — Top Card: System Link / XLink Kai Hero Status
    draw_glass(img, (384, 86, 1224, 230), radius=22, tint=(30, 52, 86), a_top=185, a_bot=225)
    ImageDraw.Draw(img).rounded_rectangle([414, 114, 566, 138], radius=12, fill=(34, 197, 94, 220))
    draw_text(img, (428, 119), "SYSTEM LINK READY", load_font(12, bold=True))
    draw_text(img, (414, 148), "Free Online Multiplayer (XLink Kai / LiNK)", load_font(22, bold=True))
    draw_text(img, (414, 184), "LAN IP: 192.168.1.100   •   Dashlaunch pingpatch: Enabled   •   No Xbox Live required", f_sub, (186, 204, 226, 255))

    # Right Pane — Interactive Toggle Cards (2x2 Grid)
    toggles = [
        ("Dashlaunch LiveBlock", "Blocks Xbox Live DNS while unlocked", True),
        ("Dashlaunch PingPatch", "Removes 30ms System Link limit", True),
        ("FTP & Web Control API", "Port 21 FTP  •  Port 9999 Web UI", True),
        ("Auto Cloud Saves Sync", "Backup profile saves to Google Drive", True),
    ]
    tw, th = 408, 108
    for idx, (t, desc, on) in enumerate(toggles):
        col, row = idx % 2, idx // 2
        tx = 384 + col * (tw + 24)
        ty = 252 + row * (th + 20)
        draw_glass(img, (tx, ty, tx + tw, ty + th), radius=18, tint=(26, 38, 62), a_top=165, a_bot=220)
        draw_text(img, (tx + 22, ty + 24), t, f_sec)
        draw_text(img, (tx + 22, ty + 56), desc, f_sub, (160, 178, 204, 255))
        draw_toggle(img, tx + tw - 74, ty + 38, on)

    # Right Pane — Bottom Thermal Telemetry Strip (PS5 / Modern Hardware Bar)
    draw_glass(img, (384, 506, 1224, 624), radius=20, tint=(22, 34, 56), a_top=170, a_bot=225)
    draw_text(img, (412, 524), "SMC Hardware Telemetry", load_font(15, bold=True), (186, 204, 226, 255))
    metrics = [("CPU", "54°C", 0.54, (74, 222, 128)), ("GPU", "51°C", 0.51, (74, 222, 128)), ("eDRAM", "53°C", 0.53, (56, 189, 248)), ("FAN", "Auto", 0.60, (255, 107, 43))]
    for i, (m, val, pct, col) in enumerate(metrics):
        mx = 412 + i * 200
        draw_text(img, (mx, 554), m, f_sub, (148, 163, 184, 255))
        draw_text(img, (mx + 62, 548), val, f_num, (248, 250, 252, 255))
        ImageDraw.Draw(img).rounded_rectangle([mx, 588, mx + 168, 598], radius=5, fill=(30, 41, 59, 220))
        ImageDraw.Draw(img).rounded_rectangle([mx, 588, mx + int(168 * pct), 598], radius=5, fill=(col[0], col[1], col[2], 240))

    draw_xbox_btn(img, 74, 668, 12, "A", (34, 197, 94))
    draw_text(img, (96, 659), "Toggle / Select", f_sub)
    draw_xbox_btn(img, 246, 668, 12, "B", (239, 68, 68))
    draw_text(img, (268, 659), "Back to Home", f_sub, (186, 204, 226, 255))

    out = ROOT / "preview_f3nix_settings.png"
    img.convert("RGB").save(out, "PNG", optimize=True)
    print(f"Saved {out}")


if __name__ == "__main__":
    build_store_preview()
    build_settings_preview()
