#!/usr/bin/env python3
"""
Generate 3-weight (Regular 400, Medium 500, Bold 700) anti-aliased UTF-8/Latin-1
font atlases for F3NIX Dashboard (1280x720 Xbox 360) + src/font_metrics.h.

Grid: 16 cols x 13 rows (208 cells), 64x64 px per cell -> 1024x832 RGBA PNG.
  0..94   : ASCII 0x20..0x7E
  95..190 : Latin-1 0xA0..0xFF (all PT-BR accents: á é í ó ú â ê ô ã õ ç etc.)
  191     : • (U+2022)
  192     : ★ (U+2605)
  193     : ☆ (U+2606)
  194     : — (U+2014)
  195     : · (U+00B7 middle dot alias)
"""
import os
import urllib.request
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
FONT_CACHE = ROOT / ".font_cache"
FONT_CACHE.mkdir(exist_ok=True)

# Inter (SIL OFL) static TTFs from Google Fonts GitHub mirror
INTER_URLS = {
    "regular": "https://raw.githubusercontent.com/google/fonts/main/ofl/inter/Inter%5Bopsz%2Cwght%5D.ttf",
}
FALLBACK_FONTS = {
    "regular": [
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    ],
    "medium": [
        "/usr/share/fonts/truetype/noto/NotoSans-Medium.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-SemiBold.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
    ],
    "bold": [
        "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
    ],
}

# Try downloading Inter static weights (Regular, Medium, Bold) from rsms/inter or fontsource
INTER_STATIC = {
    "regular": "https://cdn.jsdelivr.net/fontsource/fonts/inter@latest/latin-400-normal.ttf",
    "medium":  "https://cdn.jsdelivr.net/fontsource/fonts/inter@latest/latin-500-normal.ttf",
    "bold":    "https://cdn.jsdelivr.net/fontsource/fonts/inter@latest/latin-700-normal.ttf",
}

def get_font_path(weight: str) -> str:
    dst = FONT_CACHE / f"Inter-{weight}.ttf"
    if not dst.is_file() or dst.stat().st_size < 10000:
        try:
            req = urllib.request.Request(INTER_STATIC[weight], headers={"User-Agent": "F3NIX-FontGen/1.0"})
            with urllib.request.urlopen(req, timeout=15) as r:
                data = r.read()
            if len(data) > 10000:
                dst.write_bytes(data)
                print(f"Downloaded Inter {weight}: {len(data)} bytes")
        except Exception as e:
            print(f"Inter {weight} download skipped ({e}), using system fallback")
    if dst.is_file() and dst.stat().st_size > 10000:
        return str(dst)
    for p in FALLBACK_FONTS[weight]:
        if os.path.isfile(p):
            return p
    raise RuntimeError(f"No font found for weight {weight}")

def build_glyph_table():
    glyphs = []
    for cp in range(0x20, 0x7F):
        glyphs.append(chr(cp))
    for cp in range(0xA0, 0x100):
        glyphs.append(chr(cp))
    glyphs.extend(["\u2022", "\u2605", "\u2606", "\u2014", "\u00B7"])
    return glyphs

def render_atlas(weight: str, font_path: str, out_png: Path):
    COLS = 16
    ROWS = 13
    CELL = 64
    FONT_PX = 40
    img = Image.new("RGBA", (COLS * CELL, ROWS * CELL), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)
    font = ImageFont.truetype(font_path, FONT_PX)

    # Fallback font for star glyphs if Inter lacks ★/☆
    star_font = None
    for sf in ["/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/truetype/noto/NotoSansSymbols2-Regular.ttf"]:
        if os.path.isfile(sf):
            star_font = ImageFont.truetype(sf, 36)
            break

    glyphs = build_glyph_table()
    advances = []
    ascent, descent = font.getmetrics()
    baseline_y = int((CELL - (ascent + descent)) * 0.5) + ascent

    for idx, ch in enumerate(glyphs):
        col = idx % COLS
        row = idx // COLS
        cx = col * CELL
        cy = row * CELL

        use_font = star_font if (ch in ("\u2605", "\u2606") and star_font is not None) else font
        adv = float(use_font.getlength(ch))
        if adv < 2.0:
            adv = FONT_PX * 0.28
        advances.append(adv / float(FONT_PX))

        if ch.strip():
            # Draw centered horizontally inside 64x64 cell with >= 5px safe padding on all edges
            # to completely eliminate texture bleeding under bilinear filtering on Xbox 360 D3D9!
            bbox = use_font.getbbox(ch, anchor="ls")
            gx = cx + (CELL - adv) * 0.5
            if gx + bbox[0] < cx + 5:
                gx = cx + 5 - bbox[0]
            if gx + bbox[2] > cx + CELL - 5:
                gx = cx + CELL - 5 - bbox[2]
            gy = cy + baseline_y
            draw.text((gx, gy), ch, font=use_font, fill=(255, 255, 255, 255), anchor="ls")

    out_png.parent.mkdir(parents=True, exist_ok=True)
    img.save(out_png, "PNG", optimize=True)
    print(f"Saved {out_png} ({img.size[0]}x{img.size[1]}, {out_png.stat().st_size} bytes)")
    return advances

def main():
    all_adv = {}
    for w in ("regular", "medium", "bold"):
        fp = get_font_path(w)
        print(f"[{w}] using {fp}")
        all_adv[w] = render_atlas(w, fp, ROOT / "assets" / f"font_{w}.png")

    # Also update legacy font_atlas.png with Medium (clean crisp default)
    (ROOT / "assets" / "font_atlas.png").write_bytes((ROOT / "assets" / "font_medium.png").read_bytes())

    # Emit src/font_metrics.h
    lines = [
        "#pragma once",
        "// Auto-generated by tools/generate_font_atlases.py — DO NOT EDIT MANUALLY",
        "// Grid: 16 cols x 13 rows, 196 glyphs (ASCII 0x20..0x7E + Latin-1 0xA0..0xFF + • ★ ☆ — ·)",
        "",
        "namespace FenixFont {",
        "static const int kAtlasCols = 16;",
        "static const int kAtlasRows = 13;",
        "static const int kAtlasGlyphCount = 196;",
        "",
    ]
    for w, cname in [("regular", "kGlyphAdvRegular"), ("medium", "kGlyphAdvMedium"), ("bold", "kGlyphAdvBold")]:
        lines.append(f"static const float {cname}[196] = {{")
        arr = all_adv[w]
        for i in range(0, len(arr), 8):
            chunk = ", ".join(f"{v:.3f}f" for v in arr[i:i+8])
            comma = "," if (i + 8) < len(arr) else ""
            lines.append(f"    {chunk}{comma}")
        lines.append("};")
        lines.append("")
    lines.append("} // namespace FenixFont")
    (ROOT / "src" / "font_metrics.h").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("Generated src/font_metrics.h")

if __name__ == "__main__":
    main()
