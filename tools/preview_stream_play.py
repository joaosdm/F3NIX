#!/usr/bin/env python3
"""
Gera um preview visual 1280x720 da tela F3NIX Stream Play (GeForce NOW + PC Gaming Relay)
com o wordmark oficial F3NIX e emblemas gráficos nítidos para cada plataforma de streaming.
"""

import math
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

W, H = 1280, 720
ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "preview_f3nix_stream_play.png"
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


def paste_wordmark(base: Image.Image, x: int, y: int, height: int) -> int:
    if not WORDMARK_PATH.exists():
        return 0
    wm = Image.open(WORDMARK_PATH).convert("RGBA")
    w = int(wm.width * (height / wm.height))
    wm = wm.resize((w, height), Image.Resampling.LANCZOS)
    base.alpha_composite(wm, (x, y))
    return w


def draw_glass_card(base: Image.Image, box, radius: int, tint_rgb, focused=False, is_pill=False):
    x0, y0, x1, y1 = box
    cw, ch = x1 - x0, y1 - y0
    elev = 14 if focused else 7

    shadow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    ImageDraw.Draw(shadow).rounded_rectangle([x0 + 2, y0 + elev, x1 - 2, y1 + elev], radius=radius, fill=(0, 0, 0, 155 if focused else 105))
    shadow = shadow.filter(ImageFilter.GaussianBlur(14 if focused else 8))
    base.alpha_composite(shadow)

    y_grad = np.linspace(0.0, 1.0, ch, dtype=np.float32)[:, None, None]
    r, g, b = tint_rgb
    if is_pill:
        top = np.array([255, 255, 255, 56 if focused else 26], dtype=np.float32)
        bot = np.array([180, 225, 195, 30 if focused else 14], dtype=np.float32)
    else:
        top = np.array([min(255, 20 + r * 0.48), min(255, 24 + g * 0.48), min(255, 32 + b * 0.48), 225], dtype=np.float32)
        bot = np.array([8 + r * 0.14, 10 + g * 0.14, 16 + b * 0.14, 240], dtype=np.float32)
    grad = np.clip(top * (1.0 - y_grad) + bot * y_grad, 0, 255).astype(np.uint8)
    grad_img = Image.fromarray(np.broadcast_to(grad, (ch, cw, 4)).copy(), "RGBA")

    mask = Image.new("L", (cw, ch), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, cw - 1, ch - 1], radius=radius, fill=255)
    layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    layer.paste(grad_img, (x0, y0), mask)
    ImageDraw.Draw(layer).rounded_rectangle([x0, y0, x1 - 1, y1 - 1], radius=radius, outline=(255, 255, 255, 65 if is_pill else 32), width=1)
    base.alpha_composite(layer)

    if focused:
        ring = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        gap = 4
        ImageDraw.Draw(ring).rounded_rectangle([x0 - gap, y0 - gap, x1 + gap - 1, y1 + gap - 1], radius=radius + gap, outline=(118, 185, 0, 245), width=2)
        base.alpha_composite(ring)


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
    ImageDraw.Draw(sh).text((pos[0], pos[1] + 2), text, font=font, fill=(0, 0, 0, 145))
    sh = sh.filter(ImageFilter.GaussianBlur(3))
    base.alpha_composite(sh)
    ImageDraw.Draw(base).text(pos, text, font=font, fill=fill)


def draw_platform_logo(base: Image.Image, kind: str, cx: int, cy: int):
    """Desenha emblemas vetoriais em 2x supersampling (anti-aliasing nítido) para cada plataforma."""
    S = 160
    ico = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(ico)

    if kind == "gfn":
        # Emblema NVIDIA GeForce NOW (quadrado arredondado verde #76B900 + olho/espiral estilizado)
        d.rounded_rectangle([14, 22, 146, 138], radius=26, fill=(118, 185, 0, 240))
        d.arc([28, 38, 132, 124], start=195, end=350, fill=(255, 255, 255, 245), width=10)
        d.arc([44, 52, 118, 114], start=185, end=360, fill=(255, 255, 255, 235), width=9)
        d.arc([58, 66, 102, 102], start=180, end=25, fill=(16, 26, 12, 235), width=8)
        d.ellipse([70, 74, 92, 96], fill=(255, 255, 255, 255))
        f = load_font(20, bold=True)
        d.text((52, 108), "GFN", font=f, fill=(14, 24, 10, 240))

    elif kind == "steam":
        # Emblema Steam Big Picture (círculo azul profundo + braço mecânico com 2 nós)
        d.ellipse([16, 16, 144, 144], fill=(24, 68, 128, 245), outline=(120, 195, 255, 190), width=4)
        # Braço ligando os círculos do Steam
        d.line([(24, 96), (62, 110), (104, 62)], fill=(245, 250, 255, 255), width=16)
        d.ellipse([82, 40, 126, 84], fill=(245, 250, 255, 255))
        d.ellipse([93, 51, 115, 73], fill=(24, 68, 128, 255))
        d.ellipse([44, 92, 80, 128], fill=(245, 250, 255, 255))
        d.ellipse([53, 101, 71, 119], fill=(24, 68, 128, 255))

    elif kind == "epic_gp":
        # Escudo Epic Games (esquerda) + Esfera Xbox Game Pass (direita)
        # Escudo Epic
        shield = [(18, 26), (76, 26), (76, 104), (47, 132), (18, 104)]
        d.polygon(shield, fill=(28, 32, 44, 245), outline=(235, 242, 255, 220))
        f_ep = load_font(22, bold=True)
        d.text((25, 48), "EPIC", font=f_ep, fill=(255, 255, 255, 255))
        d.line([(30, 82), (64, 82)], fill=(180, 195, 220, 210), width=3)
        # Esfera Game Pass
        d.ellipse([86, 42, 146, 102], fill=(16, 124, 16, 245), outline=(140, 245, 155, 210), width=3)
        d.arc([94, 52, 138, 96], start=210, end=330, fill=(255, 255, 255, 245), width=6)
        d.line([(98, 56), (134, 88)], fill=(255, 255, 255, 235), width=6)
        d.line([(134, 56), (98, 88)], fill=(255, 255, 255, 235), width=6)

    elif kind == "emu":
        # Controle Next-Gen estilizado (PS2 / Dolphin / Switch em âmbar/laranja F3NIX)
        d.rounded_rectangle([18, 42, 142, 118], radius=34, fill=(235, 115, 48, 240), outline=(255, 220, 190, 210), width=3)
        # D-Pad esquerda
        d.rectangle([42, 74, 68, 86], fill=(255, 255, 255, 245))
        d.rectangle([49, 67, 61, 93], fill=(255, 255, 255, 245))
        # Botões direita
        d.ellipse([104, 64, 116, 76], fill=(255, 255, 255, 245))
        d.ellipse([104, 86, 116, 98], fill=(255, 255, 255, 245))
        d.ellipse([93, 75, 105, 87], fill=(255, 255, 255, 245))
        d.ellipse([115, 75, 127, 87], fill=(255, 255, 255, 245))

    ico = ico.resize((80, 80), Image.Resampling.LANCZOS)
    base.alpha_composite(ico, (cx - 40, cy - 40))


def main():
    img = Image.new("RGBA", (W, H), (7, 10, 18, 255))
    bg = ImageDraw.Draw(img)
    for y in range(H):
        t = y / H
        bg.line([(0, y), (W, y)], fill=(int(9 + 14 * (1 - t)), int(14 + 22 * (1 - t)), int(24 + 36 * (1 - t)), 255))

    glow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    gd.ellipse([540, -60, 1280, 480], fill=(118, 185, 0, 95))
    gd.ellipse([800, 140, 1240, 500], fill=(56, 189, 248, 85))
    glow = glow.filter(ImageFilter.GaussianBlur(85))
    img.alpha_composite(glow)

    f_brand = load_font(22, bold=True)
    f_hero = load_font(44, bold=True)
    f_sub = load_font(17, bold=False)
    f_sec = load_font(17, bold=False)
    f_card_b = load_font(18, bold=True)
    f_card_s = load_font(13, bold=False)
    f_btn_b = load_font(17, bold=True)
    f_btn = load_font(17, bold=False)
    f_badge = load_font(13, bold=True)

    # Topo com wordmark oficial F3NIX
    wm_w = paste_wordmark(img, 56, 28, 26)
    draw_text(img, (56 + wm_w + 12, 28), "Stream Play", f_brand)
    draw_text(img, (56 + wm_w + 178, 34), "PC & Cloud Gaming Relay  •  Windows / Linux / Browser", f_sub, fill=(195, 215, 232, 195))

    draw_glass_card(img, [975, 26, 1224, 62], radius=18, tint_rgb=(28, 72, 34), is_pill=True)
    d = ImageDraw.Draw(img)
    d.ellipse([993, 38, 1005, 50], fill=(118, 185, 0, 255))
    draw_text(img, (1016, 35), "LAN Relay  •  4 ms  •  60 FPS", f_badge, fill=(225, 252, 215, 245))

    # Hero
    draw_text(img, (56, 106), "GeForce NOW & PC Games on Xbox 360", f_hero)
    draw_text(img, (56, 166), "Ultra-low-latency UDP XInput relay (port 47990) + 720p 60 FPS video stream from your PC host.", f_sub, fill=(210, 224, 240, 220))

    # Botões pílula Liquid Glass com botões sólidos Xbox 360
    draw_glass_card(img, [56, 214, 282, 262], radius=24, tint_rgb=(255, 255, 255), focused=True, is_pill=True)
    draw_glass_card(img, [300, 214, 496, 262], radius=24, tint_rgb=(180, 200, 230), focused=False, is_pill=True)
    draw_glass_card(img, [514, 214, 660, 262], radius=24, tint_rgb=(180, 200, 230), focused=False, is_pill=True)
    draw_xbox_button(img, 88, 238, 13, "A", (34, 197, 94))
    draw_text(img, (112, 228), "Connect & Play", f_btn_b)
    draw_xbox_button(img, 332, 238, 13, "Y", (234, 179, 8))
    draw_text(img, (356, 228), "720p 60 FPS", f_btn, fill=(230, 238, 250, 220))
    draw_xbox_button(img, 546, 238, 13, "B", (239, 68, 68))
    draw_text(img, (570, 228), "Back", f_btn, fill=(230, 238, 250, 220))

    # Cards com emblemas/logos gráficos nítidos
    draw_text(img, (56, 308), "Available Stream Sources on Connected Host", f_sec, fill=(230, 238, 250, 195))

    sources = [
        ("gfn",     "NVIDIA GeForce NOW", "Browser / Linux / Windows App\nRTX Cloud Streaming via Host", (118, 185, 0), True),
        ("steam",   "Steam Big Picture",  "Full PC Game Library\nNative Xbox 360 Controller", (42, 115, 185), False),
        ("epic_gp", "Epic & Game Pass PC","Modern AAA PC Titles\n720p 60 FPS LAN Relay", (125, 78, 175), False),
        ("emu",     "Next-Gen Emulators", "PCSX2 / Dolphin / Switch\nPowered by Your PC GPU", (225, 110, 48), False),
    ]
    cw, ch, gap = 276, 244, 22
    for i, (kind, title, desc, col, focused) in enumerate(sources):
        cx = 56 + i * (cw + gap)
        cy = 346 if not focused else 338
        h_cur = ch if not focused else ch + 14
        draw_glass_card(img, [cx, cy, cx + cw, cy + h_cur], radius=16, tint_rgb=col, focused=focused)
        draw_text(img, (cx + 18, cy + 16), "READY  •  UDP 47990", f_card_s, fill=(255, 255, 255, 175))
        draw_platform_logo(img, kind, cx + cw // 2, cy + 90)
        draw_text(img, (cx + 18, cy + h_cur - 90), title, f_card_b)
        draw_text(img, (cx + 18, cy + h_cur - 56), desc, f_card_s, fill=(220, 230, 244, 200))

    draw_text(
        img,
        (56, 672),
        "Run `python3 tools/f3nix_stream_host.py` on Windows or Linux to pair your Xbox 360 controller over LAN.",
        f_card_s,
        fill=(185, 202, 226, 185),
    )

    img.save(OUT)
    print(f"F3NIX Stream Play preview saved to: {OUT}")


if __name__ == "__main__":
    main()
