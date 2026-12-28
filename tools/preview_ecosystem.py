#!/usr/bin/env python3
"""
Generates English 1280x720 Liquid Glass UI previews for:
  - preview_f3nix_store.png    (F3NIX Homebrew Store — 1-Click Install)
  - preview_f3nix_settings.png (Settings, Dashlaunch, System Link & Cloud Saves)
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


def make_bg(accent_rgb=(56, 189, 248)) -> Image.Image:
    y = np.linspace(0.0, 1.0, H, dtype=np.float32)[:, None]
    x = np.linspace(0.0, 1.0, W, dtype=np.float32)[None, :]
    r = np.clip(7 + 14 * (1 - y) + accent_rgb[0] * 0.14 * np.exp(-((x - 0.82) ** 2 + (y - 0.18) ** 2) * 5.0), 0, 255)
    g = np.clip(10 + 18 * (1 - y) + accent_rgb[1] * 0.14 * np.exp(-((x - 0.82) ** 2 + (y - 0.18) ** 2) * 5.0), 0, 255)
    b = np.clip(18 + 30 * (1 - y) + accent_rgb[2] * 0.18 * np.exp(-((x - 0.82) ** 2 + (y - 0.18) ** 2) * 5.0), 0, 255)
    a = np.full((H, W), 255, dtype=np.float32)
    arr = np.stack([r, g, b, a], axis=-1).astype(np.uint8)
    return Image.fromarray(arr, "RGBA")


def draw_glass_panel(base: Image.Image, box, radius: int, tint_rgb=(28, 42, 68), alpha_top=185, alpha_bot=225, focused=False):
    x0, y0, x1, y1 = box
    cw, ch = x1 - x0, y1 - y0
    shadow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    ImageDraw.Draw(shadow).rounded_rectangle([x0 + 2, y0 + 10, x1 - 2, y1 + 10], radius=radius, fill=(0, 0, 0, 130))
    shadow = shadow.filter(ImageFilter.GaussianBlur(10))
    base.alpha_composite(shadow)

    y_grad = np.linspace(0.0, 1.0, ch, dtype=np.float32)[:, None, None]
    r, g, b = tint_rgb
    top = np.array([r + 12, g + 16, b + 24, alpha_top], dtype=np.float32)
    bot = np.array([max(6, r - 14), max(8, g - 16), max(14, b - 22), alpha_bot], dtype=np.float32)
    grad = np.clip(top * (1.0 - y_grad) + bot * y_grad, 0, 255).astype(np.uint8)
    grad_img = Image.fromarray(np.broadcast_to(grad, (ch, cw, 4)).copy(), "RGBA")

    mask = Image.new("L", (cw, ch), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, cw - 1, ch - 1], radius=radius, fill=255)
    layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    layer.paste(grad_img, (x0, y0), mask)
    ImageDraw.Draw(layer).rounded_rectangle(
        [x0, y0, x1 - 1, y1 - 1],
        radius=radius,
        outline=(255, 255, 255, 210 if focused else 40),
        width=2 if focused else 1,
    )
    base.alpha_composite(layer)


def draw_xbox_button(base: Image.Image, cx: int, cy: int, r: int, letter: str, fill_rgb):
    layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    d.ellipse([cx - r, cy - r + 2, cx + r, cy + r + 2], fill=(0, 0, 0, 145))
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=(fill_rgb[0], fill_rgb[1], fill_rgb[2], 255), outline=(255, 255, 255, 95), width=1)
    f_b = load_font(int(r * 1.25), bold=True)
    bbox = d.textbbox((0, 0), letter, font=f_b)
    tw, th = bbox[2] - bbox[0], bbox[3] - bbox[1]
    d.text((cx - tw / 2 - bbox[0], cy - th / 2 - bbox[1]), letter, font=f_b, fill=(255, 255, 255, 255))
    base.alpha_composite(layer)


def draw_text(base: Image.Image, pos, text: str, font, fill=(248, 250, 252, 255)):
    sh = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    ImageDraw.Draw(sh).text((pos[0], pos[1] + 2), text, font=font, fill=(0, 0, 0, 130))
    sh = sh.filter(ImageFilter.GaussianBlur(2))
    base.alpha_composite(sh)
    ImageDraw.Draw(base).text(pos, text, font=font, fill=fill)


def build_store_preview():
    img = make_bg((255, 107, 43))
    f_title = load_font(28, bold=True)
    f_sub = load_font(15, bold=False)
    f_row = load_font(18, bold=True)
    f_meta = load_font(14, bold=False)
    f_pill = load_font(13, bold=True)

    paste_wordmark(img, 56, 26, 30)
    draw_text(img, (186, 25), "Homebrew Store", f_title)
    draw_text(img, (56, 66), "1-Click Install Emulators & Utilities via F3NIX Cloud Bridge  |  OTA Auto-Updates Enabled", f_sub, (186, 204, 226, 255))

    draw_glass_panel(img, (56, 104, 1224, 622), radius=18)

    items = [
        ("Emulator", "PCSXR-360 (PlayStation 1)", "Hdd1:\\Emuladores\\PCSXR-360\\default.xex", "Installed", True),
        ("Emulator", "SNES360 Enhanced (Super Nintendo)", "Hdd1:\\Emuladores\\SNES360\\default.xex", "1-Click Install", False),
        ("Emulator", "RetroArch 360 (Multi-System Core)", "Hdd1:\\Emuladores\\RetroArch\\default.xex", "1-Click Install", False),
        ("Emulator", "FBA Next 360 (Arcade / Neo Geo / CPS2)", "Hdd1:\\Emuladores\\FBANext\\default.xex", "1-Click Install", False),
        ("Emulator", "Mupen64-360 (Nintendo 64)", "Hdd1:\\Emuladores\\Mupen64-360\\default.xex", "1-Click Install", False),
        ("Emulator", "Genesis Plus GX (Mega Drive / Master)", "Hdd1:\\Emuladores\\GenesisPlusGX\\default.xex", "1-Click Install", False),
        ("Utility", "XeXMenu 1.2 (File Browser)", "Hdd1:\\Apps\\XeXMenu\\default.xex", "Installed", False),
        ("Utility", "Dashlaunch 3.21 Installer", "Hdd1:\\Apps\\Dashlaunch\\default.xex", "1-Click Install", False),
    ]

    for i, (cat, name, dest, status, focused) in enumerate(items):
        ry = 122 + i * 60
        if focused:
            draw_glass_panel(img, (76, ry, 1204, ry + 52), radius=12, tint_rgb=(42, 92, 138), alpha_top=210, alpha_bot=230, focused=True)
        else:
            draw_glass_panel(img, (76, ry, 1204, ry + 52), radius=12, tint_rgb=(20, 30, 50), alpha_top=120, alpha_bot=150, focused=False)

        badge_col = (56, 189, 248, 220) if cat == "Emulator" else (255, 107, 43, 220)
        ImageDraw.Draw(img).rounded_rectangle([94, ry + 13, 186, ry + 39], radius=8, fill=badge_col)
        draw_text(img, (106, ry + 18), cat.upper(), f_pill, (255, 255, 255, 255))
        draw_text(img, (206, ry + 15), name, f_row, (248, 250, 252, 255) if focused else (203, 213, 225, 255))
        draw_text(img, (620, ry + 18), dest, f_meta, (148, 163, 184, 255))
        st_col = (74, 222, 128, 255) if status == "Installed" else (56, 189, 248, 255)
        draw_text(img, (1058, ry + 17), status, f_pill, st_col)

    draw_xbox_button(img, 74, 668, 13, "A", (34, 197, 94))
    draw_text(img, (98, 658), "Install Package", f_sub)
    draw_xbox_button(img, 264, 668, 13, "Y", (234, 179, 8))
    draw_text(img, (288, 658), "Refresh Catalog", f_sub, (203, 213, 225, 255))
    draw_xbox_button(img, 456, 668, 13, "B", (239, 68, 68))
    draw_text(img, (480, 658), "Back", f_sub, (203, 213, 225, 255))

    out = ROOT / "preview_f3nix_store.png"
    img.convert("RGB").save(out, "PNG", optimize=True)
    print(f"Saved {out}")


def build_settings_preview():
    img = make_bg((56, 189, 248))
    f_title = load_font(28, bold=True)
    f_sub = load_font(15, bold=False)
    f_row = load_font(17, bold=True)
    f_val = load_font(16, bold=True)

    paste_wordmark(img, 56, 26, 30)
    draw_text(img, (186, 25), "System Settings & Ecosystem", f_title)
    draw_text(img, (56, 66), "launch.ini: Hdd1:\\launch.ini  |  OTA Auto-Updater: v0.1.0-alpha (Up to Date)", f_sub, (186, 204, 226, 255))

    draw_glass_panel(img, (56, 104, 1224, 622), radius=18)

    rows = [
        ("Language (i18n)", "English (EN / PT-BR / ES / FR)", (248, 250, 252, 255), False),
        ("SMC Fan Speed Control", "Auto (CPU 54C  |  GPU 51C  |  eDRAM 53C)", (74, 222, 128, 255), False),
        ("Built-in FTP & Web Control API", "FTP :21 ON  |  Web UI :9999 ON", (74, 222, 128, 255), False),
        ("Dashlaunch Protection (launch.ini)", "liveblock = ON  |  noupdater = ON", (74, 222, 128, 255), False),
        ("System Link / XLink Kai Multiplayer", "READY (IP: 192.168.1.100, pingpatch = ON)", (56, 189, 248, 255), True),
        ("F3NIX Cloud Saves Sync", "Backup Profile Saves to Google Drive (/Saves/)", (203, 213, 225, 255), False),
        ("Automatic Cover Art Scraper", "Fetch Missing 1:1 Boxart & 720p Backgrounds", (203, 213, 225, 255), False),
        ("F3NIX Homebrew Store", "Open 1-Click Emulator & App Catalog", (255, 107, 43, 255), False),
    ]

    for i, (label, val, vcol, focused) in enumerate(rows):
        ry = 122 + i * 60
        if focused:
            draw_glass_panel(img, (76, ry, 1204, ry + 52), radius=12, tint_rgb=(42, 92, 138), alpha_top=210, alpha_bot=230, focused=True)
        else:
            draw_glass_panel(img, (76, ry, 1204, ry + 52), radius=12, tint_rgb=(20, 30, 50), alpha_top=120, alpha_bot=150, focused=False)

        draw_text(img, (104, ry + 15), label, f_row, (248, 250, 252, 255) if focused else (203, 213, 225, 255))
        draw_text(img, (580, ry + 16), val, f_val, vcol)

    draw_xbox_button(img, 74, 668, 13, "A", (34, 197, 94))
    draw_text(img, (98, 658), "Toggle / Run Action", f_sub)
    draw_xbox_button(img, 294, 668, 13, "B", (239, 68, 68))
    draw_text(img, (318, 658), "Back to Home", f_sub, (203, 213, 225, 255))

    out = ROOT / "preview_f3nix_settings.png"
    img.convert("RGB").save(out, "PNG", optimize=True)
    print(f"Saved {out}")


if __name__ == "__main__":
    build_store_preview()
    build_settings_preview()
