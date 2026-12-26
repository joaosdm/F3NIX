#!/usr/bin/env python3
"""
Gera um preview visual 1280x720 da tela de integração F3NIX x Orbita (xCloud)
para documentação no README.md, destacando jogos next-gen em 60 FPS no Xbox 360
com a ressalva oficial de software de terceiros.
"""

from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

W, H = 1280, 720
OUT = Path(__file__).resolve().parent.parent / "preview_f3nix_orbita.png"


def load_font(size: int, bold: bool = False) -> ImageFont.FreeTypeFont:
    candidates = [
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" if bold else "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf" if bold else "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
    ]
    for p in candidates:
        if Path(p).exists():
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()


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
        bot = np.array([180, 210, 245, 30 if focused else 14], dtype=np.float32)
    else:
        top = np.array([min(255, 22 + r * 0.52), min(255, 24 + g * 0.52), min(255, 36 + b * 0.52), 225], dtype=np.float32)
        bot = np.array([8 + r * 0.16, 10 + g * 0.16, 16 + b * 0.16, 240], dtype=np.float32)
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
        ImageDraw.Draw(ring).rounded_rectangle([x0 - gap, y0 - gap, x1 + gap - 1, y1 + gap - 1], radius=radius + gap, outline=(255, 255, 255, 240), width=2)
        base.alpha_composite(ring)


def draw_xbox_button(base: Image.Image, cx: int, cy: int, r: int, letter: str, fill_rgb):
    layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    d.ellipse([cx - r, cy - r + 2, cx + r, cy + r + 2], fill=(0, 0, 0, 140))
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=(fill_rgb[0], fill_rgb[1], fill_rgb[2], 255), outline=(255, 255, 255, 110), width=1)
    d.ellipse([cx - int(r * 0.65), cy - int(r * 0.85), cx + int(r * 0.65), cy - int(r * 0.1)], fill=(255, 255, 255, 75))
    f_b = load_font(int(r * 1.25), bold=True)
    bbox = d.textbbox((0, 0), letter, font=f_b)
    tw, th = bbox[2] - bbox[0], bbox[3] - bbox[1]
    d.text((cx - tw / 2, cy - th / 2 - 2), letter, font=f_b, fill=(255, 255, 255, 255))
    base.alpha_composite(layer)


def draw_text(base: Image.Image, pos, text: str, font, fill=(248, 250, 252, 255)):
    sh = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    ImageDraw.Draw(sh).text((pos[0], pos[1] + 2), text, font=font, fill=(0, 0, 0, 145))
    sh = sh.filter(ImageFilter.GaussianBlur(3))
    base.alpha_composite(sh)
    ImageDraw.Draw(base).text(pos, text, font=font, fill=fill)


def main():
    img = Image.new("RGBA", (W, H), (7, 10, 18, 255))
    bg = ImageDraw.Draw(img)
    for y in range(H):
        t = y / H
        bg.line([(0, y), (W, y)], fill=(int(10 + 18 * (1 - t)), int(14 + 22 * (1 - t)), int(28 + 44 * (1 - t)), 255))

    # Iluminação ambiente next-gen (ciano xCloud + âmbar F3NIX)
    glow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    gd.ellipse([540, -40, 1280, 480], fill=(56, 189, 248, 110))
    gd.ellipse([780, 120, 1220, 440], fill=(255, 107, 43, 85))
    glow = glow.filter(ImageFilter.GaussianBlur(85))
    img.alpha_composite(glow)

    f_brand = load_font(22, bold=True)
    f_hero = load_font(44, bold=True)
    f_sub = load_font(17, bold=False)
    f_sec = load_font(17, bold=False)
    f_card_b = load_font(15, bold=True)
    f_card_s = load_font(12, bold=False)
    f_btn_b = load_font(17, bold=True)
    f_btn = load_font(17, bold=False)
    f_badge = load_font(13, bold=True)
    f_disc = load_font(12, bold=False)

    # Topo
    draw_text(img, (56, 28), "F3NIX  ×  Orbita", f_brand)
    draw_text(img, (268, 34), "Xbox Cloud Gaming  •  720p 60 FPS  •  Third-Party App", f_sub, fill=(195, 212, 238, 195))

    draw_glass_card(img, [1000, 26, 1224, 62], radius=18, tint_rgb=(28, 95, 145), is_pill=True)
    draw_text(img, (1034, 36), "x360.pistatrack.com", f_badge, fill=(225, 242, 255, 235))

    # Hero Next-Gen on Xbox 360
    draw_text(img, (56, 106), "Next-Gen Cloud Gaming on Xbox 360", f_hero)
    draw_text(img, (56, 166), "Stream modern Xbox Series X|S & Xbox One titles at 60 FPS directly from F3NIX via Orbita.", f_sub, fill=(210, 224, 245, 220))

    # Botões pílula Liquid Glass com botões reais Xbox 360
    draw_glass_card(img, [56, 214, 276, 262], radius=24, tint_rgb=(255, 255, 255), focused=True, is_pill=True)
    draw_glass_card(img, [294, 214, 442, 262], radius=24, tint_rgb=(180, 200, 230), focused=False, is_pill=True)
    draw_xbox_button(img, 88, 238, 13, "A", (34, 197, 94))
    draw_text(img, (112, 228), "Launch Orbita", f_btn_b)
    draw_xbox_button(img, 326, 238, 13, "B", (239, 68, 68))
    draw_text(img, (350, 228), "Back", f_btn, fill=(230, 238, 250, 220))

    # Showcase de jogos Next-Gen suportados pelo Orbita (inspirado no print real do site)
    draw_text(img, (56, 308), "Popular Next-Gen Titles on Orbita (60 FPS Cloud Stream)", f_sec, fill=(230, 238, 250, 195))

    titles = [
        ("FORTNITE", "Battle Royale", (56, 152, 235), False),
        ("AC ODYSSEY", "Action RPG", (195, 135, 58), False),
        ("FORZA HORIZON", "Next-Gen Racing", (215, 62, 72), False),
        ("EA FC 26", "Sports", (42, 162, 95), False),
        ("BLACK OPS 6", "60 FPS Cloud", (235, 125, 42), True),
        ("GENSHIN", "Open World", (125, 92, 220), False),
    ]
    start_x = 56
    cw, ch, gap = 178, 246, 20
    for i, (name, genre, col, focused) in enumerate(titles):
        cx = start_x + i * (cw + gap)
        cy = 344 if not focused else 334
        h_cur = ch if not focused else ch + 16
        draw_glass_card(img, [cx, cy, cx + cw, cy + h_cur], radius=14, tint_rgb=col, focused=focused)
        # Badge "CLOUD" sutil no topo do card
        draw_text(img, (cx + 14, cy + 16), "xCLOUD  60FPS", f_card_s, fill=(255, 255, 255, 175))
        draw_text(img, (cx + 14, cy + h_cur - 52), name, f_card_b)
        draw_text(img, (cx + 14, cy + h_cur - 28), genre, f_card_s, fill=(215, 226, 242, 190))

    # Faixa de ressalva oficial de software de terceiros no rodapé
    draw_text(
        img,
        (56, 672),
        "Disclaimer: Orbita is independent third-party software (x360.pistatrack.com). F3NIX supports the project but is not affiliated with it and assumes no responsibility for failures or outages.",
        f_disc,
        fill=(180, 196, 220, 175),
    )

    img.save(OUT)
    print(f"F3NIX Orbita preview saved to: {OUT}")


if __name__ == "__main__":
    main()
