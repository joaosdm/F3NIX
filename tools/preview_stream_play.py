#!/usr/bin/env python3
"""
Gera um preview visual 1280x720 da tela F3NIX Stream Play (GeForce NOW + PC Gaming Relay)
usando o wordmark oficial F3NIX e as artes reais em assets/stream/.
"""

from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageOps

W, H = 1280, 720
ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "preview_f3nix_stream_play.png"
WORDMARK_PATH = ROOT / "assets" / "f3nix_wordmark.png"
STREAM_ASSETS = ROOT / "assets" / "stream"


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


def draw_glass_card(base: Image.Image, box, radius: int, tint_rgb, focused=False, is_pill=False, art_path: Path | None = None):
    x0, y0, x1, y1 = box
    cw, ch = x1 - x0, y1 - y0
    elev = 14 if focused else 7

    shadow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    ImageDraw.Draw(shadow).rounded_rectangle([x0 + 2, y0 + elev, x1 - 2, y1 + elev], radius=radius, fill=(0, 0, 0, 165 if focused else 115))
    shadow = shadow.filter(ImageFilter.GaussianBlur(14 if focused else 8))
    base.alpha_composite(shadow)

    mask = Image.new("L", (cw, ch), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, cw - 1, ch - 1], radius=radius, fill=255)
    layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))

    if art_path and art_path.is_file():
        art = Image.open(art_path).convert("RGBA")
        # Coloca a arte na parte superior (62% do card) sobre fundo vidro escuro elegante
        y_grad = np.linspace(0.0, 1.0, ch, dtype=np.float32)[:, None, None]
        r, g, b = tint_rgb
        top = np.array([16 + r * 0.25, 18 + g * 0.25, 26 + b * 0.25, 235], dtype=np.float32)
        bot = np.array([8, 11, 18, 245], dtype=np.float32)
        bg_card = Image.fromarray(np.broadcast_to(np.clip(top * (1 - y_grad) + bot * y_grad, 0, 255).astype(np.uint8), (ch, cw, 4)).copy(), "RGBA")

        art_h = int(ch * 0.58)
        fitted = ImageOps.fit(art, (cw, art_h), method=Image.Resampling.LANCZOS, centering=(0.5, 0.5))
        bg_card.alpha_composite(fitted, (0, 0))

        # Transição suave da arte para o rodapé escuro do card
        fade = np.zeros((ch, cw, 4), dtype=np.uint8)
        fade[:, :, 0:3] = [8, 11, 18]
        y_px = np.linspace(0.0, 1.0, ch, dtype=np.float32)[:, None]
        fade[:, :, 3] = np.clip((np.maximum(0.0, (y_px - 0.36) / 0.26)) * 235, 0, 235).astype(np.uint8)
        bg_card.alpha_composite(Image.fromarray(fade, "RGBA"))

        layer.paste(bg_card, (x0, y0), mask)
    else:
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
        layer.paste(grad_img, (x0, y0), mask)

    ImageDraw.Draw(layer).rounded_rectangle([x0, y0, x1 - 1, y1 - 1], radius=radius, outline=(255, 255, 255, 70 if is_pill else 40), width=1)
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
    ImageDraw.Draw(sh).text((pos[0], pos[1] + 2), text, font=font, fill=(0, 0, 0, 165))
    sh = sh.filter(ImageFilter.GaussianBlur(3))
    base.alpha_composite(sh)
    ImageDraw.Draw(base).text(pos, text, font=font, fill=fill)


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

    # Botões pílula Liquid Glass
    draw_glass_card(img, [56, 214, 282, 262], radius=24, tint_rgb=(255, 255, 255), focused=True, is_pill=True)
    draw_glass_card(img, [300, 214, 496, 262], radius=24, tint_rgb=(180, 200, 230), focused=False, is_pill=True)
    draw_glass_card(img, [514, 214, 660, 262], radius=24, tint_rgb=(180, 200, 230), focused=False, is_pill=True)
    draw_xbox_button(img, 88, 238, 13, "A", (34, 197, 94))
    draw_text(img, (112, 228), "Connect & Play", f_btn_b)
    draw_xbox_button(img, 332, 238, 13, "Y", (234, 179, 8))
    draw_text(img, (356, 228), "720p 60 FPS", f_btn, fill=(230, 238, 250, 220))
    draw_xbox_button(img, 546, 238, 13, "B", (239, 68, 68))
    draw_text(img, (570, 228), "Back", f_btn, fill=(230, 238, 250, 220))

    draw_text(img, (56, 308), "Available Stream Sources on Connected Host", f_sec, fill=(230, 238, 250, 195))

    sources = [
        ("geforce_now.png",       "NVIDIA GeForce NOW",  "Browser / Linux / Windows App\nRTX Cloud Streaming via Host", (118, 185, 0), True),
        ("steam.jpg",             "Steam Big Picture",   "Full PC Game Library\nNative Xbox 360 Controller",          (42, 115, 185), False),
        ("epic_gamepass.jpg",     "Epic & Game Pass PC", "Modern AAA PC Titles\n720p 60 FPS LAN Relay",               (125, 78, 175), False),
        ("nextgen_emulators.png", "Next-Gen Emulators",  "PCSX2 / Dolphin / Switch\nPowered by Your PC GPU",          (225, 110, 48), False),
    ]
    cw, ch, gap = 276, 248, 22
    for i, (fname, title, desc, col, focused) in enumerate(sources):
        cx = 56 + i * (cw + gap)
        cy = 344 if not focused else 336
        h_cur = ch if not focused else ch + 14
        draw_glass_card(img, [cx, cy, cx + cw, cy + h_cur], radius=16, tint_rgb=col, focused=focused, art_path=STREAM_ASSETS / fname)
        draw_text(img, (cx + 18, cy + h_cur - 90), title, f_card_b)
        draw_text(img, (cx + 18, cy + h_cur - 56), desc, f_card_s, fill=(220, 230, 244, 215))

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
