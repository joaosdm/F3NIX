#include "font_renderer.h"

#include <cmath>
#include <vector>

#ifdef _XBOX
#include <d3dx9.h>
#endif

namespace FenixFont {

#ifdef _XBOX
struct GlyphVertex {
    float x, y;
    D3DCOLOR color;
};

struct AtlasGlyphVertex {
    float x, y;
    D3DCOLOR color;
    float u, v;
};

// Compact 5x7 bitmap font (5 columns x 7 rows, LSB = top row) for ASCII 0x20..0x7E.
// Zero external .xpr dependencies: renders natively via the active 2D Xenos shader.
static const uint8_t kFont5x7[95][5] = {
    {0x00,0x00,0x00,0x00,0x00}, // ' '
    {0x00,0x00,0x5F,0x00,0x00}, // '!'
    {0x00,0x07,0x00,0x07,0x00}, // '"'
    {0x14,0x7F,0x14,0x7F,0x14}, // '#'
    {0x24,0x2A,0x7F,0x2A,0x12}, // '$'
    {0x23,0x13,0x08,0x64,0x62}, // '%'
    {0x36,0x49,0x55,0x22,0x50}, // '&'
    {0x00,0x05,0x03,0x00,0x00}, // '''
    {0x00,0x1C,0x22,0x41,0x00}, // '('
    {0x00,0x41,0x22,0x1C,0x00}, // ')'
    {0x14,0x08,0x3E,0x08,0x14}, // '*'
    {0x08,0x08,0x3E,0x08,0x08}, // '+'
    {0x00,0x50,0x30,0x00,0x00}, // ','
    {0x08,0x08,0x08,0x08,0x08}, // '-'
    {0x00,0x60,0x60,0x00,0x00}, // '.'
    {0x20,0x10,0x08,0x04,0x02}, // '/'
    {0x3E,0x51,0x49,0x45,0x3E}, // '0'
    {0x00,0x42,0x7F,0x40,0x00}, // '1'
    {0x42,0x61,0x51,0x49,0x46}, // '2'
    {0x21,0x41,0x45,0x4B,0x31}, // '3'
    {0x18,0x14,0x12,0x7F,0x10}, // '4'
    {0x27,0x45,0x45,0x45,0x39}, // '5'
    {0x3C,0x4A,0x49,0x49,0x30}, // '6'
    {0x01,0x71,0x09,0x05,0x03}, // '7'
    {0x36,0x49,0x49,0x49,0x36}, // '8'
    {0x06,0x49,0x49,0x29,0x1E}, // '9'
    {0x00,0x36,0x36,0x00,0x00}, // ':'
    {0x00,0x56,0x36,0x00,0x00}, // ';'
    {0x08,0x14,0x22,0x41,0x00}, // '<'
    {0x14,0x14,0x14,0x14,0x14}, // '='
    {0x00,0x41,0x22,0x14,0x08}, // '>'
    {0x02,0x01,0x51,0x09,0x06}, // '?'
    {0x32,0x49,0x79,0x41,0x3E}, // '@'
    {0x7E,0x11,0x11,0x11,0x7E}, // 'A'
    {0x7F,0x49,0x49,0x49,0x36}, // 'B'
    {0x3E,0x41,0x41,0x41,0x22}, // 'C'
    {0x7F,0x41,0x41,0x22,0x1C}, // 'D'
    {0x7F,0x49,0x49,0x49,0x41}, // 'E'
    {0x7F,0x09,0x09,0x09,0x01}, // 'F'
    {0x3E,0x41,0x49,0x49,0x7A}, // 'G'
    {0x7F,0x08,0x08,0x08,0x7F}, // 'H'
    {0x00,0x41,0x7F,0x41,0x00}, // 'I'
    {0x20,0x40,0x41,0x3F,0x01}, // 'J'
    {0x7F,0x08,0x14,0x22,0x41}, // 'K'
    {0x7F,0x40,0x40,0x40,0x40}, // 'L'
    {0x7F,0x02,0x0C,0x02,0x7F}, // 'M'
    {0x7F,0x04,0x08,0x10,0x7F}, // 'N'
    {0x3E,0x41,0x41,0x41,0x3E}, // 'O'
    {0x7F,0x09,0x09,0x09,0x06}, // 'P'
    {0x3E,0x41,0x51,0x21,0x5E}, // 'Q'
    {0x7F,0x09,0x19,0x29,0x46}, // 'R'
    {0x46,0x49,0x49,0x49,0x31}, // 'S'
    {0x01,0x01,0x7F,0x01,0x01}, // 'T'
    {0x3F,0x40,0x40,0x40,0x3F}, // 'U'
    {0x1F,0x20,0x40,0x20,0x1F}, // 'V'
    {0x3F,0x40,0x38,0x40,0x3F}, // 'W'
    {0x63,0x14,0x08,0x14,0x63}, // 'X'
    {0x07,0x08,0x70,0x08,0x07}, // 'Y'
    {0x61,0x51,0x49,0x45,0x43}, // 'Z'
    {0x00,0x7F,0x41,0x41,0x00}, // '['
    {0x02,0x04,0x08,0x10,0x20}, // '\'
    {0x00,0x41,0x41,0x7F,0x00}, // ']'
    {0x04,0x02,0x01,0x02,0x04}, // '^'
    {0x40,0x40,0x40,0x40,0x40}, // '_'
    {0x00,0x01,0x02,0x04,0x00}, // '`'
    {0x20,0x54,0x54,0x54,0x78}, // 'a'
    {0x7F,0x48,0x44,0x44,0x38}, // 'b'
    {0x38,0x44,0x44,0x44,0x20}, // 'c'
    {0x38,0x44,0x44,0x48,0x7F}, // 'd'
    {0x38,0x54,0x54,0x54,0x18}, // 'e'
    {0x08,0x7E,0x09,0x01,0x02}, // 'f'
    {0x0C,0x52,0x52,0x52,0x3E}, // 'g'
    {0x7F,0x08,0x04,0x04,0x78}, // 'h'
    {0x00,0x44,0x7D,0x40,0x00}, // 'i'
    {0x20,0x40,0x44,0x3D,0x00}, // 'j'
    {0x7F,0x10,0x28,0x44,0x00}, // 'k'
    {0x00,0x41,0x7F,0x40,0x00}, // 'l'
    {0x7C,0x04,0x18,0x04,0x78}, // 'm'
    {0x7C,0x08,0x04,0x04,0x78}, // 'n'
    {0x38,0x44,0x44,0x44,0x38}, // 'o'
    {0x7C,0x14,0x14,0x14,0x08}, // 'p'
    {0x08,0x14,0x14,0x18,0x7C}, // 'q'
    {0x7C,0x08,0x04,0x04,0x08}, // 'r'
    {0x48,0x54,0x54,0x54,0x20}, // 's'
    {0x04,0x3F,0x44,0x40,0x20}, // 't'
    {0x3C,0x40,0x40,0x20,0x7C}, // 'u'
    {0x1C,0x20,0x40,0x20,0x1C}, // 'v'
    {0x3C,0x40,0x30,0x40,0x3C}, // 'w'
    {0x44,0x28,0x10,0x28,0x44}, // 'x'
    {0x0C,0x50,0x50,0x50,0x3C}, // 'y'
    {0x44,0x64,0x54,0x4C,0x44}, // 'z'
    {0x00,0x08,0x36,0x41,0x00}, // '{'
    {0x00,0x00,0x7F,0x00,0x00}, // '|'
    {0x00,0x41,0x36,0x08,0x00}, // '}'
    {0x08,0x04,0x08,0x10,0x08}  // '~'
};

static void AppendQuad(std::vector<GlyphVertex>& verts, float x, float y, float w, float h, D3DCOLOR col) {
    GlyphVertex v0 = { x,     y,     col };
    GlyphVertex v1 = { x + w, y,     col };
    GlyphVertex v2 = { x,     y + h, col };
    GlyphVertex v3 = { x + w, y + h, col };
    verts.push_back(v0); verts.push_back(v1); verts.push_back(v2);
    verts.push_back(v1); verts.push_back(v3); verts.push_back(v2);
}

static uint32_t ButtonColor(XboxButton::Value btn) {
    switch (btn) {
        case XboxButton::A:     return 0xFF22C55E;
        case XboxButton::B:     return 0xFFEF4444;
        case XboxButton::X:     return 0xFF3B82F6;
        case XboxButton::Y:     return 0xFFEAB308;
        case XboxButton::Start: return 0xFF475569;
        default:                return 0xFFFFFFFF;
    }
}

static const char* ButtonLabel(XboxButton::Value btn) {
    switch (btn) {
        case XboxButton::A:     return "A";
        case XboxButton::B:     return "B";
        case XboxButton::X:     return "X";
        case XboxButton::Y:     return "Y";
        case XboxButton::Start: return ">";
        default:                return "?";
    }
}

bool FontRenderer::Init(
    IDirect3DDevice9* device,
    const std::string& fontAssetPath,
    IDirect3DVertexDeclaration9* vdeclColor,
    IDirect3DVertexShader9* vsColor,
    IDirect3DPixelShader9* psColor,
    IDirect3DVertexDeclaration9* vdeclTex,
    IDirect3DVertexShader9* vsTex,
    IDirect3DPixelShader9* psTex
) {
    m_device = device;
    m_atlasTex = NULL;
    m_vdeclColor = vdeclColor;
    m_vsColor = vsColor;
    m_psColor = psColor;
    m_vdeclTex = vdeclTex;
    m_vsTex = vsTex;
    m_psTex = psTex;
    if (m_device && !fontAssetPath.empty()) {
        // Smooth 16x6 ASCII PNG font atlas; tries game:\ first, then Usb0:\ and Hdd1:\.
        if (FAILED(D3DXCreateTextureFromFileA(m_device, fontAssetPath.c_str(), &m_atlasTex))) {
            m_atlasTex = NULL;
            if (FAILED(D3DXCreateTextureFromFileA(m_device, "Usb0:\\F3NIX\\Assets\\font_atlas.png", &m_atlasTex))) {
                m_atlasTex = NULL;
                if (FAILED(D3DXCreateTextureFromFileA(m_device, "Hdd1:\\F3NIX\\Assets\\font_atlas.png", &m_atlasTex))) {
                    m_atlasTex = NULL;
                }
            }
        }
    }
    m_loaded = (m_device != NULL);
    return m_loaded;
}

void FontRenderer::Shutdown() {
    if (m_atlasTex) {
        m_atlasTex->Release();
        m_atlasTex = NULL;
    }
    m_device = NULL;
    m_loaded = false;
}

void FontRenderer::DrawText(float x, float y, const std::string& text, uint32_t color, float scale) {
    if (!m_loaded || !m_device || text.empty()) return;

    // Smooth anti-aliased 16x6 PNG font atlas path
    if (m_atlasTex && m_vdeclTex && m_vsTex && m_psTex) {
        const float cellH = 26.0f * scale;
        const float cellW = 26.0f * scale;
        const float stepX = 14.5f * scale;
        const float invCols = 1.0f / 16.0f;
        const float invRows = 1.0f / 6.0f;
        float curX = x;

        std::vector<AtlasGlyphVertex> qv;
        qv.reserve(text.size() * 6);

        for (std::size_t i = 0; i < text.size(); ++i) {
            unsigned char c = static_cast<unsigned char>(text[i]);
            if (c < 0x20 || c > 0x7E) c = '?';
            if (c != ' ') {
                int idx = static_cast<int>(c - 0x20);
                int col = idx % 16;
                int row = idx / 16;
                float u0 = col * invCols;
                float v0 = row * invRows;
                float u1 = (col + 1) * invCols;
                float v1 = (row + 1) * invRows;

                float gx = curX - (cellW - stepX) * 0.5f;
                float gy = y - 2.0f * scale;
                D3DCOLOR dcol = static_cast<D3DCOLOR>(color);

                AtlasGlyphVertex vtx0 = { gx,         gy,         dcol, u0, v0 };
                AtlasGlyphVertex vtx1 = { gx + cellW, gy,         dcol, u1, v0 };
                AtlasGlyphVertex vtx2 = { gx,         gy + cellH, dcol, u0, v1 };
                AtlasGlyphVertex vtx3 = { gx + cellW, gy + cellH, dcol, u1, v1 };
                qv.push_back(vtx0); qv.push_back(vtx1); qv.push_back(vtx2);
                qv.push_back(vtx1); qv.push_back(vtx3); qv.push_back(vtx2);
            }
            curX += (c == ' ') ? (stepX * 0.65f) : stepX;
        }

        if (!qv.empty()) {
            m_device->SetTexture(0, m_atlasTex);
            m_device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            m_device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            m_device->SetVertexDeclaration(m_vdeclTex);
            m_device->SetVertexShader(m_vsTex);
            m_device->SetPixelShader(m_psTex);
            UINT primCount = static_cast<UINT>(qv.size() / 3);
            m_device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, primCount, &qv[0], sizeof(AtlasGlyphVertex));

            if (m_vdeclColor && m_vsColor && m_psColor) {
                m_device->SetTexture(0, NULL);
                m_device->SetVertexDeclaration(m_vdeclColor);
                m_device->SetVertexShader(m_vsColor);
                m_device->SetPixelShader(m_psColor);
            }
        }
        return;
    }

    const float px = 2.4f * scale;
    const float advance = 6.0f * px;
    float curX = x;

    std::vector<GlyphVertex> verts;
    verts.reserve(text.size() * 96);

    for (std::size_t i = 0; i < text.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(text[i]);
        if (c < 0x20 || c > 0x7E) c = '?';
        const uint8_t* cols = kFont5x7[c - 0x20];

        for (int col = 0; col < 5; ++col) {
            uint8_t bits = cols[col];
            for (int row = 0; row < 7; ++row) {
                if (bits & (1 << row)) {
                    AppendQuad(verts, curX + col * px, y + row * px, px, px, static_cast<D3DCOLOR>(color));
                }
            }
        }
        curX += advance;
    }

    if (!verts.empty()) {
        UINT primCount = static_cast<UINT>(verts.size() / 3);
        m_device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, primCount, &verts[0], sizeof(GlyphVertex));
    }
}

void FontRenderer::DrawXboxButtonGlyph(float cx, float cy, float radius, XboxButton::Value btn) {
    if (!m_device) return;

    static const int SEGS = 20;
    GlyphVertex fan[SEGS + 2];
    D3DCOLOR col = ButtonColor(btn);

    fan[0].x = cx; fan[0].y = cy; fan[0].color = col;
    for (int i = 0; i <= SEGS; ++i) {
        float angle = (static_cast<float>(i) / SEGS) * 6.2831853f;
        fan[i + 1].x = cx + std::cos(angle) * radius;
        fan[i + 1].y = cy + std::sin(angle) * radius;
        fan[i + 1].color = col;
    }

    // Usa o Vertex Declaration + Shader 2D ativo configurado em ui_renderer.cpp
    m_device->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, SEGS, fan, sizeof(GlyphVertex));

    // Desenha a letra centralizada (A/B/X/Y/>) dentro do botão
    float glyphScale = (radius / 13.0f) * 0.75f;
    float glyphW = 5.0f * 2.4f * glyphScale;
    float glyphH = 7.0f * 2.4f * glyphScale;
    DrawText(cx - glyphW * 0.5f, cy - glyphH * 0.5f, ButtonLabel(btn), 0xFFFFFFFF, glyphScale);
}
#endif

} // namespace FenixFont
