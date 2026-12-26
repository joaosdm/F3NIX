#!/usr/bin/env python3
"""
Gera um preview visual 1280x720 da tela de integração F3NIX x Orbita (xCloud)
com o wordmark oficial F3NIX e capas reais dos jogos (quando disponíveis em --covers-dir).
"""

import argparse
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageOps

W, H = 1280, 720
ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "preview_f3nix_orbita.png"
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


def draw_glass_card(base: Image.Image, box, radius: int, tint_rgb, focused=False, is_pill=False, cover_path: Path | None = None):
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

    if cover_path and cover_path.is_file():
        cov = Image.open(cover_path).convert("RGBA")
        cov = ImageOps.fit(cov, (cw, ch), method=Image.Resampling.LANCZOS, centering=(0.5, 0.35))
        # Vinheta sutil apenas no topo e base da capa
        y_v = np.linspace(0.0, 1.0, ch, dtype=np.float32)[:, None]
        dark = np.zeros((ch, cw, 4), dtype=np.uint8)
        dark[:, :, 3] = np.clip((np.maximum(0.0, (y_v - 0.68) / 0.32) ** 1.3) * 185, 0, 255).astype(np.uint8)
        cov.alpha_composite(Image.fromarray(dark, "RGBA"))
        layer.paste(cov, (x0, y0), mask)
    else:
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
        layer.paste(grad_img, (x0, y0), mask)

    ImageDraw.Draw(layer).rounded_rectangle([x0, y0, x1 - 1, y1 - 1], radius=radius, outline=(255, 255, 255, 75 if is_pill else 42), width=1)
    base.alpha_composite(layer)

    if focused:
        ring = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        gap = 4
        ImageDraw.Draw(ring).rounded_rectangle([x0 - gap, y0 - gap, x1 + gap - 1, y1 + gap - 1], radius=radius + gap, outline=(255, 255, 255, 245), width=2)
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
    ImageDraw.Draw(sh).text((pos[0], pos[1] + 2), text, font=font, fill=(0, 0, 0, 155))
    sh = sh.filter(ImageFilter.GaussianBlur(3))
    base.alpha_composite(sh)
    ImageDraw.Draw(base).text(pos, text, font=font, fill=fill)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--covers-dir", type=str, default="", help="Optional folder with real game cover images")
    args = parser.parse_args()
    covers_dir = Path(args.covers_dir) if args.covers_dir else None

    img = Image.new("RGBA", (W, H), (7, 10, 18, 255))
    bg = ImageDraw.Draw(img)
    for y in range(H):
        t = y / H
        bg.line([(0, y), (W, y)], fill=(int(10 + 18 * (1 - t)), int(14 + 22 * (1 - t)), int(28 + 44 * (1 - t)), 255))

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
    f_btn_b = load_font(17, bold=True)
    f_btn = load_font(17, bold=False)
    f_badge = load_font(13, bold=True)
    f_disc = load_font(12, bold=False)

    # Topo com wordmark oficial F3NIX
    wm_w = paste_wordmark(img, 56, 28, 26)
    draw_text(img, (56 + wm_w + 14, 28), "×  Orbita", f_brand)
    draw_text(img, (56 + wm_w + 142, 34), "Xbox Cloud Gaming  •  720p 60 FPS  •  Third-Party App", f_sub, fill=(195, 212, 238, 195))

    draw_glass_card(img, [1000, 26, 1224, 62], radius=18, tint_rgb=(28, 95, 145), is_pill=True)
    draw_text(img, (1034, 36), "x360.pistatrack.com", f_badge, fill=(225, 242, 255, 235))

    # Hero
    draw_text(img, (56, 106), "Next-Gen Cloud Gaming on Xbox 360", f_hero)
    draw_text(img, (56, 166), "Stream modern Xbox Series X|S & Xbox One titles at 60 FPS directly from F3NIX via Orbita.", f_sub, fill=(210, 224, 245, 220))

    # Botões pílula Liquid Glass com botões sólidos Xbox 360
    draw_glass_card(img, [56, 214, 276, 262], radius=24, tint_rgb=(255, 255, 255), focused=True, is_pill=True)
    draw_glass_card(img, [294, 214, 442, 262], radius=24, tint_rgb=(180, 200, 230), focused=False, is_pill=True)
    draw_xbox_button(img, 88, 238, 13, "A", (34, 197, 94))
    draw_text(img, (112, 228), "Launch Orbita", f_btn_b)
    draw_xbox_button(img, 326, 238, 13, "B", (239, 68, 68))
    draw_text(img, (350, 228), "Back", f_btn, fill=(230, 238, 250, 220))

    draw_text(img, (56, 308), "Popular Next-Gen Titles on Orbita (60 FPS Cloud Stream)", f_sec, fill=(230, 238, 250, 195))

    titles = [
        ("FORTNITE",       "fortnite.jpeg",                    (56, 152, 235), False),
        ("AC ODYSSEY",     "Assassins creed odissey.jpeg",     (195, 135, 58), False),
        ("FORZA HORIZON 5","Forza horizon 5.jpeg",             (215, 62, 72),  False),
        ("FORZA HORIZON 6","Forza horizon 6.jpeg",             (190, 52, 95),  False),
        ("EA FC 26",       "FC 26.jpeg",                       (42, 162, 95),  False),
        ("BLACK OPS 6",    "Call of dutty black ops 6.jpeg",   (235, 125, 42), True),
    ]
    start_x = 56
    cw, ch, gap = 178, 252, 20
    for i, (name, filename, col, focused) in enumerate(titles):
        cx = start_x + i * (cw + gap)
        cy = 342 if not focused else 332
        h_cur = ch if not focused else ch + 18
        cov = (covers_dir / filename) if covers_dir else None
        draw_glass_card(img, [cx, cy, cx + cw, cy + h_cur], radius=14, tint_rgb=col, focused=focused, cover_path=cov)
        if not (cov and cov.is_file()):
            draw_text(img, (cx + 14, cy + h_cur - 38), name, f_badge)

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
