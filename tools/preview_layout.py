#!/usr/bin/env python3
"""
Preview visual 1280x720 do layout Fenix (PS5 Home UI + Liquid Glass refinado).
Aplica todas as correções da auditoria visual:
- Sem blocos internos artificiais ("fake gloss"): gradiente vertical contínuo + sombra 3D suave
- Anel de foco fino com gap de 4px apenas no card ativo (inativos sem borda pesada)
- Vidro escuro translúcido com tint sutil em vez de cores chapadas
- Cards inferiores 16:9 com border-radius discreto (8px) e hierarquia tipográfica leve
"""

from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

W, H = 1280, 720
ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "preview_fenix_layout.png"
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


def draw_liquid_glass_card(base: Image.Image, box, radius: int, tint_rgb, focused: bool = False, is_pill: bool = False):
    x0, y0, x1, y1 = box
    cw, ch = x1 - x0, y1 - y0
    elev = 14 if focused else 6

    # 1. Sombra projetada suave (profundidade 3D real, sem borda dura)
    shadow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    sd = ImageDraw.Draw(shadow)
    sd.rounded_rectangle(
        [x0 + 1, y0 + elev, x1 - 1, y1 + elev],
        radius=radius,
        fill=(0, 0, 0, 150 if focused else 95),
    )
    shadow = shadow.filter(ImageFilter.GaussianBlur(14 if focused else 7))
    base.alpha_composite(shadow)

    # 2. Corpo do card com gradiente vertical contínuo (vidro escuro + tint sutil)
    y_grad = np.linspace(0.0, 1.0, ch, dtype=np.float32)[:, None, None]
    r, g, b = tint_rgb
    if is_pill:
        top = np.array([255, 255, 255, 52 if focused else 26], dtype=np.float32)
        bot = np.array([180, 200, 235, 28 if focused else 14], dtype=np.float32)
    else:
        # Base escura #10131C misturada com tint sutil do jogo + escurecimento na base para texto
        top = np.array([16 + r * 0.42, 20 + g * 0.42, 30 + b * 0.42, 215], dtype=np.float32)
        bot = np.array([8 + r * 0.14, 10 + g * 0.14, 16 + b * 0.14, 235], dtype=np.float32)

    grad_arr = np.clip(top * (1.0 - y_grad) + bot * y_grad, 0, 255).astype(np.uint8)
    grad_img = Image.fromarray(np.broadcast_to(grad_arr, (ch, cw, 4)).copy(), "RGBA")

    # Máscara arredondada limpa (sem sub-retângulos colados dentro!)
    mask = Image.new("L", (cw, ch), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, cw - 1, ch - 1], radius=radius, fill=255)
    card_layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    card_layer.paste(grad_img, (x0, y0), mask)

    # Borda hairline ultra-sutil (1px vidro) + linha de luz fina no topo
    cd = ImageDraw.Draw(card_layer)
    cd.rounded_rectangle(
        [x0, y0, x1 - 1, y1 - 1],
        radius=radius,
        outline=(255, 255, 255, 65 if is_pill else 26),
        width=1,
    )
    base.alpha_composite(card_layer)

    # 3. Anel de foco PS5 (separado por um gap de 4px apenas no item selecionado)
    if focused:
        ring = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        rd = ImageDraw.Draw(ring)
        gap = 4
        rd.rounded_rectangle(
            [x0 - gap, y0 - gap, x1 + gap - 1, y1 + gap - 1],
            radius=radius + gap,
            outline=(255, 255, 255, 235),
            width=2,
        )
        base.alpha_composite(ring)


def draw_text_soft(base: Image.Image, pos, text: str, font, fill=(255, 255, 255, 255), shadow_alpha=130):
    sh = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    ImageDraw.Draw(sh).text((pos[0], pos[1] + 2), text, font=font, fill=(0, 0, 0, shadow_alpha))
    sh = sh.filter(ImageFilter.GaussianBlur(3))
    base.alpha_composite(sh)
    ImageDraw.Draw(base).text(pos, text, font=font, fill=fill)


def draw_xbox_button(base: Image.Image, cx: int, cy: int, r: int, letter: str, fill_rgb):
    layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    # Sombra suave projetada
    d.ellipse([cx - r, cy - r + 2, cx + r, cy + r + 2], fill=(0, 0, 0, 145))
    # Círculo sólido 100% preenchido com a cor oficial do botão Xbox 360
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=(fill_rgb[0], fill_rgb[1], fill_rgb[2], 255), outline=(255, 255, 255, 95), width=1)
    f_b = load_font(int(r * 1.25), bold=True)
    bbox = d.textbbox((0, 0), letter, font=f_b)
    tw, th = bbox[2] - bbox[0], bbox[3] - bbox[1]
    d.text((cx - tw / 2 - bbox[0], cy - th / 2 - bbox[1]), letter, font=f_b, fill=(255, 255, 255, 255))
    base.alpha_composite(layer)


def draw_cover_card(base: Image.Image, box, radius: int, cover_path: Path, focused: bool = False):
    x0, y0, x1, y1 = box
    cw, ch = x1 - x0, y1 - y0
    elev = 14 if focused else 6

    shadow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    ImageDraw.Draw(shadow).rounded_rectangle(
        [x0 + 1, y0 + elev, x1 - 1, y1 + elev],
        radius=radius,
        fill=(0, 0, 0, 165 if focused else 105),
    )
    shadow = shadow.filter(ImageFilter.GaussianBlur(14 if focused else 7))
    base.alpha_composite(shadow)

    # Full XboxUnity covers are back+spine+front wraps (~2.1:1); front box art is on the right ~47%
    raw = Image.open(cover_path).convert("RGBA")
    rw, rh = raw.size
    if rw > rh * 1.4:
        raw = raw.crop((int(rw * 0.53), 0, rw, rh))
    # Center-crop to square/target aspect
    rw, rh = raw.size
    target_ratio = cw / ch
    if rw / rh > target_ratio:
        nw = int(rh * target_ratio)
        left = (rw - nw) // 2
        raw = raw.crop((left, 0, left + nw, rh))
    else:
        nh = int(rw / target_ratio)
        raw = raw.crop((0, 0, rw, nh))
    art = raw.resize((cw, ch), Image.Resampling.LANCZOS)

    mask = Image.new("L", (cw, ch), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, cw - 1, ch - 1], radius=radius, fill=255)
    card_layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    card_layer.paste(art, (x0, y0), mask)

    ImageDraw.Draw(card_layer).rounded_rectangle(
        [x0, y0, x1 - 1, y1 - 1],
        radius=radius,
        outline=(255, 255, 255, 45),
        width=1,
    )
    base.alpha_composite(card_layer)

    if focused:
        ring = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        gap = 4
        ImageDraw.Draw(ring).rounded_rectangle(
            [x0 - gap, y0 - gap, x1 + gap - 1, y1 + gap - 1],
            radius=radius + gap,
            outline=(255, 255, 255, 240),
            width=2,
        )
        base.alpha_composite(ring)


def main():
    cover_dir = ROOT / "tools" / ".cover_cache"
    cover_files = sorted(cover_dir.glob("*.jpg")) if cover_dir.exists() else []
    halo_cover = cover_dir / "4D53085B.jpg"
    if halo_cover.exists() and halo_cover in cover_files:
        cover_files.remove(halo_cover)
        cover_files.insert(0, halo_cover)

    # Fundo atmosférico com a arte real do jogo em destaque (estilo PS5 / Xbox Series X)
    img = Image.new("RGBA", (W, H), (7, 10, 18, 255))
    if cover_files:
        hero_art = Image.open(cover_files[0]).convert("RGBA")
        rw, rh = hero_art.size
        if rw > rh * 1.4:
            hero_art = hero_art.crop((int(rw * 0.53), 0, rw, rh))
        scale_h = int(W * (hero_art.height / hero_art.width))
        hero_bg = hero_art.resize((W, max(H, scale_h)), Image.Resampling.LANCZOS)
        hero_bg = hero_bg.crop((0, 0, W, H)).filter(ImageFilter.GaussianBlur(2))
        img.alpha_composite(hero_bg)
    else:
        bg = ImageDraw.Draw(img)
        for y in range(H):
            t = y / H
            bg.line([(0, y), (W, y)], fill=(int(14 + 22 * (1 - t)), int(18 + 20 * (1 - t)), int(34 + 44 * (1 - t)), 255))

    # Vinheta direcional esquerda -> direita + inferior (ancora o Hero com leitura perfeita)
    x_vig = np.linspace(1.0, 0.0, W, dtype=np.float32)[None, :, None]
    y_vig = np.linspace(0.0, 1.0, H, dtype=np.float32)[:, None, None]
    vig = np.zeros((H, W, 4), dtype=np.uint8)
    vig[:, :, 0:3] = [6, 9, 17]
    alpha = np.clip((x_vig[:, :, 0] ** 1.35) * 235 + (y_vig[:, :, 0] ** 2.2) * 190, 55, 245)
    vig[:, :, 3] = alpha.astype(np.uint8)
    img.alpha_composite(Image.fromarray(vig, "RGBA"))

    # 1. Minimalist PS5-inspired top bar: F3NIX wordmark + Games & Emulators + live thermals & clock
    f_tab_b = load_font(22, bold=True)
    f_tab = load_font(22, bold=False)
    f_clock = load_font(20, bold=False)
    f_temp = load_font(15, bold=False)
    wm_w = paste_wordmark(img, 56, 26, 26)
    draw_text_soft(img, (56 + wm_w + 34, 26), "Games", f_tab_b)
    draw_text_soft(img, (56 + wm_w + 134, 26), "Emulators", f_tab, fill=(220, 228, 240, 165))

    draw_text_soft(img, (935, 32), "CPU 68°C  •  GPU 61°C", f_temp, fill=(215, 225, 240, 185))
    draw_text_soft(img, (1152, 27), "18:42", f_clock, fill=(245, 248, 255, 240))

    # 2. Fileira Superior de Ícones 1:1 com CAPAS REAIS dos jogos
    top_games = [
        ("HALO", (55, 130, 220)),
        ("FORZA", (200, 65, 80)),
        ("GTA V", (55, 165, 105)),
        ("RDR", (195, 72, 52)),
        ("FABLE", (72, 150, 120)),
        ("GEARS", (145, 62, 68)),
        ("COD", (95, 110, 135)),
        ("SKYRIM", (88, 120, 150)),
        ("BIOSHOCK", (52, 132, 142)),
    ]
    cur_x = 56
    f_tile = load_font(14, bold=True)
    f_sub = load_font(17, bold=False)

    for i, (label, col) in enumerate(top_games):
        focused = (i == 0)
        size = 120 if focused else 84
        y = 84
        rad = 20 if focused else 15
        if i < len(cover_files):
            draw_cover_card(img, [cur_x, y, cur_x + size, y + size], radius=rad, cover_path=cover_files[i], focused=focused)
        else:
            draw_liquid_glass_card(img, [cur_x, y, cur_x + size, y + size], radius=rad, tint_rgb=col, focused=focused)
            draw_text_soft(img, (cur_x + 12, y + size - 26), label, f_tile, fill=(245, 248, 255, 235))
        if focused:
            draw_text_soft(img, (cur_x + size + 18, y + size - 24), "Halo: Reach", f_sub, fill=(235, 242, 255, 210))
        cur_x += size + 16

    # 3. Hero limpo à esquerda (sem Title ID ou caminho)
    f_title = load_font(62, bold=True)
    f_btn_b = load_font(17, bold=True)
    f_btn = load_font(17, bold=False)
    draw_text_soft(img, (56, 316), "HALO REACH", f_title, shadow_alpha=165)

    # Botões pílula Liquid Glass limpos com ícones reais coloridos do controle Xbox 360
    draw_liquid_glass_card(img, [56, 408, 224, 456], radius=24, tint_rgb=(255, 255, 255), focused=True, is_pill=True)
    draw_liquid_glass_card(img, [242, 408, 412, 456], radius=24, tint_rgb=(180, 200, 230), focused=False, is_pill=True)
    draw_liquid_glass_card(img, [430, 408, 594, 456], radius=24, tint_rgb=(180, 200, 230), focused=False, is_pill=True)
    draw_xbox_button(img, 88, 432, 13, "A", (34, 197, 94))    # Xbox Green
    draw_text_soft(img, (112, 422), "Play", f_btn_b)
    draw_xbox_button(img, 274, 432, 13, "Y", (234, 179, 8))   # Xbox Yellow
    draw_text_soft(img, (298, 422), "Fan", f_btn, fill=(230, 238, 250, 220))
    draw_xbox_button(img, 462, 432, 13, "X", (59, 130, 246))  # Xbox Blue
    draw_text_soft(img, (486, 422), "Options", f_btn, fill=(230, 238, 250, 220))

    # 4. Bottom 16:9 Strip (Quick Access)
    f_sec = load_font(16, bold=False)
    draw_text_soft(img, (56, 514), "Quick Access", f_sec, fill=(230, 238, 250, 175))

    quick_items = [
        ("SNES360", (115, 85, 205)),
        ("PCSXR-360", (55, 135, 175)),
        ("RETROARCH", (72, 155, 125)),
        ("FBA NEXT", (215, 105, 55)),
        ("FILES", (85, 105, 145)),
        ("FTP / NET", (52, 165, 135)),
    ]
    for i, (qname, qcol) in enumerate(quick_items):
        qx = 56 + i * (180 + 18)
        qy = 544
        draw_liquid_glass_card(img, [qx, qy, qx + 180, qy + 96], radius=8, tint_rgb=qcol, focused=False)
        draw_text_soft(img, (qx + 14, qy + 66), qname, f_tile, fill=(242, 246, 255, 230))

    # 5. Rodapé inferior direito (inspiração i1114093.jpeg): Configurações + Avatar/Perfil Xbox
    f_foot = load_font(15, bold=False)
    f_user = load_font(15, bold=True)
    # Ícone de Configurações (círculo vidro + 3 linhas estilo botão Menu/Start do Xbox)
    cfg_layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    cd = ImageDraw.Draw(cfg_layer)
    cd.ellipse([900, 662, 926, 688], fill=(255, 255, 255, 34), outline=(255, 255, 255, 160), width=1)
    for ly in (670, 675, 680):
        cd.line([(907, ly), (919, ly)], fill=(255, 255, 255, 230), width=2)
    # Avatar circular do perfil Xbox com anel verde sutil
    cd.ellipse([1078, 658, 1112, 692], fill=(38, 132, 92, 240), outline=(74, 222, 128, 220), width=2)
    cd.ellipse([1088, 664, 1102, 678], fill=(240, 248, 255, 235))
    cd.pieslice([1083, 678, 1107, 698], 180, 360, fill=(240, 248, 255, 235))
    img.alpha_composite(cfg_layer)

    draw_text_soft(img, (934, 666), "Settings", f_foot, fill=(225, 234, 248, 215))
    draw_text_soft(img, (1122, 666), "PLAYER 1", f_user, fill=(248, 250, 252, 240))

    img.save(OUT)
    print(f"Preview refinado salvo em: {OUT}")


if __name__ == "__main__":
    main()
