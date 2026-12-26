#!/usr/bin/env python3
"""
Gera um preview visual 1280x720 da tela F3NIX Cloud (Liquid Glass)
para documentação no README.md.
"""

from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

W, H = 1280, 720
ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "preview_f3nix_cloud.png"
WORDMARK_PATH = ROOT / "assets" / "f3nix_wordmark.png"


def paste_wordmark(base: Image.Image, x: int, y: int, height: int):
    if not WORDMARK_PATH.exists():
        return 0
    wm = Image.open(WORDMARK_PATH).convert("RGBA")
    w = int(wm.width * (height / wm.height))
    wm = wm.resize((w, height), Image.Resampling.LANCZOS)
    base.alpha_composite(wm, (x, y))
    return w


def load_font(size: int, bold: bool = False) -> ImageFont.FreeTypeFont:
    candidates = [
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" if bold else "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf" if bold else "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
    ]
    for p in candidates:
        if Path(p).exists():
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()


def draw_glass_panel(base: Image.Image, box, radius: int, tint_rgb=(28, 42, 68), alpha_top=185, alpha_bot=220, focused=False):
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
        outline=(255, 255, 255, 195 if focused else 36),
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


def main():
    img = Image.new("RGBA", (W, H), (7, 10, 18, 255))
    bg = ImageDraw.Draw(img)
    for y in range(H):
        t = y / H
        bg.line([(0, y), (W, y)], fill=(int(10 + 18 * (1 - t)), int(16 + 24 * (1 - t)), int(30 + 46 * (1 - t)), 255))

    glow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    gd.ellipse([740, 30, 1280, 520], fill=(56, 189, 248, 95))
    gd.ellipse([120, 280, 620, 720], fill=(255, 107, 43, 60))
    glow = glow.filter(ImageFilter.GaussianBlur(85))
    img.alpha_composite(glow)

    f_title = load_font(28, bold=True)
    f_sub = load_font(15, bold=False)
    f_hdr = load_font(17, bold=True)
    f_row = load_font(16, bold=False)
    f_row_b = load_font(16, bold=True)
    f_badge = load_font(13, bold=True)

    # Topo com wordmark oficial F3NIX
    wm_w = paste_wordmark(img, 56, 30, 28)
    draw_text(img, (56 + wm_w + 14, 28), "Cloud", f_title)
    draw_text(img, (56 + wm_w + 114, 38), "Google Drive / rclone Bridge  •  Bearer Auth", f_sub, fill=(185, 205, 232, 195))

    # Pill de status online
    draw_glass_panel(img, [970, 28, 1224, 64], radius=18, tint_rgb=(22, 68, 52), alpha_top=175, alpha_bot=205)
    d = ImageDraw.Draw(img)
    d.ellipse([988, 40, 1000, 52], fill=(74, 222, 128, 255))
    draw_text(img, (1010, 37), "Cloud Connected", f_badge, fill=(220, 252, 231, 245))

    # Painel Esquerdo: Navegador de Pastas Remotas
    draw_glass_panel(img, [56, 92, 790, 540], radius=16, tint_rgb=(18, 26, 42))
    draw_text(img, (80, 112), "Remote Library  /  Xbox360", f_hdr, fill=(225, 235, 250, 230))

    rows = [
        ("FOLDER", "Games (GOD / XEX)", "18 items", False),
        ("FOLDER", "Emulators & ROMs", "11 systems", False),
        ("FILE",   "Halo_Reach_GOD.zip", "6.4 GB", True),
        ("FILE",   "SNES_Homebrew_Pack.zip", "48 MB", False),
        ("FILE",   "PS1_Classics_Set.zip", "1.8 GB", False),
        ("FOLDER", "Save_Backups", "Synced today", False),
    ]
    ry = 158
    for kind, name, meta, active in rows:
        if active:
            draw_glass_panel(img, [74, ry - 8, 772, ry + 42], radius=10, tint_rgb=(36, 78, 120), alpha_top=170, alpha_bot=200, focused=True)
        tag_col = (56, 189, 248, 235) if kind == "FOLDER" else (255, 145, 77, 235)
        draw_text(img, (92, ry + 6), kind, f_badge, fill=tag_col)
        draw_text(img, (168, ry + 5), name, f_row_b if active else f_row, fill=(255, 255, 255, 245 if active else 200))
        draw_text(img, (650, ry + 6), meta, f_sub, fill=(195, 210, 232, 195))
        ry += 60

    # Painel Direito: Streaming & Backup de Saves
    draw_glass_panel(img, [814, 92, 1224, 332], radius=16, tint_rgb=(20, 30, 48))
    draw_text(img, (838, 114), "Active Stream Download", f_hdr)
    draw_text(img, (838, 150), "Halo_Reach_GOD.zip", f_row_b, fill=(248, 250, 252, 240))
    draw_text(img, (838, 178), "Target: Hdd1:\\Games\\  •  64 KB chunks", f_sub, fill=(185, 202, 226, 190))

    # Barra de progresso Liquid Glass
    pbar = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    pd = ImageDraw.Draw(pbar)
    pd.rounded_rectangle([838, 218, 1200, 236], radius=9, fill=(255, 255, 255, 28))
    pd.rounded_rectangle([838, 218, 1086, 236], radius=9, fill=(56, 189, 248, 235))
    img.alpha_composite(pbar)
    draw_text(img, (838, 248), "68%  •  4.35 / 6.40 GB  •  11.2 MB/s", f_sub, fill=(215, 232, 250, 225))
    draw_text(img, (838, 282), "RAM safe: streaming directly to HDD", f_sub, fill=(74, 222, 128, 215))

    # Card inferior direito: Cloud Save Backup
    draw_glass_panel(img, [814, 356, 1224, 540], radius=16, tint_rgb=(24, 34, 54))
    draw_text(img, (838, 378), "Cloud Save Sync", f_hdr)
    draw_text(img, (838, 414), "Profile: PLAYER 1", f_row, fill=(235, 242, 252, 225))
    draw_text(img, (838, 444), "Last backup: Today, 19:40", f_sub, fill=(185, 202, 226, 190))
    draw_text(img, (838, 474), "14 saves backed up to /Save_Backups", f_sub, fill=(74, 222, 128, 215))

    # Rodapé com botões coloridos Xbox 360
    draw_glass_panel(img, [56, 588, 1224, 656], radius=16, tint_rgb=(16, 24, 38), alpha_top=165, alpha_bot=205)
    draw_xbox_button(img, 96, 622, 13, "A", (34, 197, 94))
    draw_text(img, (120, 612), "Download to Hdd1", f_row_b)

    draw_xbox_button(img, 326, 622, 13, "Y", (234, 179, 8))
    draw_text(img, (350, 612), "Backup Saves", f_row)

    draw_xbox_button(img, 520, 622, 13, "X", (59, 130, 246))
    draw_text(img, (544, 612), "Refresh Cloud", f_row)

    draw_xbox_button(img, 1084, 622, 13, "B", (239, 68, 68))
    draw_text(img, (1108, 612), "Back", f_row)

    img.save(OUT)
    print(f"F3NIX Cloud preview saved to: {OUT}")


if __name__ == "__main__":
    main()
