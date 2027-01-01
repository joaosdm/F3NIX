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
        static const char* kBtnFiles[5] = {
            "game:\\Assets\\icons\\btn_a.png",
            "game:\\Assets\\icons\\btn_b.png",
            "game:\\Assets\\icons\\btn_x.png",
            "game:\\Assets\\icons\\btn_y.png",
            "game:\\Assets\\icons\\btn_start.png"
        };
        for (int i = 0; i < 5; ++i) {
            m_btnTex[i] = NULL;
            D3DXCreateTextureFromFileExA(
                m_device, kBtnFiles[i], D3DX_DEFAULT_NONPOW2, D3DX_DEFAULT_NONPOW2,
                1, 0, D3DFMT_UNKNOWN, D3DPOOL_DEFAULT,
                D3DX_FILTER_LINEAR, D3DX_FILTER_NONE, 0, NULL, NULL, &m_btnTex[i]
            );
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
    for (int i = 0; i < 5; ++i) {
        if (m_btnTex[i]) {
            m_btnTex[i]->Release();
            m_btnTex[i] = NULL;
        }
    }
    m_device = NULL;
    m_loaded = false;
}

static std::string SanitizeUtf8ToAscii(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    for (std::size_t i = 0; i < input.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(input[i]);
        if (c >= 0x20 && c <= 0x7E) {
            out.push_back(static_cast<char>(c));
        } else if (c == 0xC2 && i + 1 < input.size()) {
            // Strip ® (C2 AE), © (C2 A9), NBSP (C2 A0) -> space
            unsigned char n = static_cast<unsigned char>(input[++i]);
            if (n == 0xA0) out.push_back(' ');
        } else if (c == 0xC3 && i + 1 < input.size()) {
            unsigned char n = static_cast<unsigned char>(input[++i]);
            switch (n) {
                case 0x80: case 0x81: case 0x82: case 0x83: case 0x84: out.push_back('A'); break;
                case 0x87: out.push_back('C'); break;
                case 0x88: case 0x89: case 0x8A: case 0x8B: out.push_back('E'); break;
                case 0x8C: case 0x8D: case 0x8E: case 0x8F: out.push_back('I'); break;
                case 0x91: out.push_back('N'); break;
                case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: out.push_back('O'); break;
                case 0x99: case 0x9A: case 0x9B: case 0x9C: out.push_back('U'); break;
                case 0xA0: case 0xA1: case 0xA2: case 0xA3: case 0xA4: out.push_back('a'); break;
                case 0xA7: out.push_back('c'); break;
                case 0xA8: case 0xA9: case 0xAA: case 0xAB: out.push_back('e'); break;
                case 0xAC: case 0xAD: case 0xAE: case 0xAF: out.push_back('i'); break;
                case 0xB1: out.push_back('n'); break;
                case 0xB2: case 0xB3: case 0xB4: case 0xB5: case 0xB6: out.push_back('o'); break;
                case 0xB9: case 0xBA: case 0xBB: case 0xBC: out.push_back('u'); break;
                default: break;
            }
        } else if (c == 0xE2 && i + 2 < input.size()) {
            // Strip ™ (E2 84 A2), convert smart dashes/quotes to ASCII
            unsigned char n1 = static_cast<unsigned char>(input[i + 1]);
            unsigned char n2 = static_cast<unsigned char>(input[i + 2]);
            i += 2;
            if (n1 == 0x80 && (n2 == 0x93 || n2 == 0x94)) out.push_back('-');
            else if (n1 == 0x80 && (n2 == 0x98 || n2 == 0x99)) out.push_back('\'');
            else if (n1 == 0x80 && (n2 == 0x9C || n2 == 0x9D)) out.push_back('"');
        }
    }
    return out;
}

void FontRenderer::DrawText(float x, float y, const std::string& rawText, uint32_t color, float scale) {
    if (!m_loaded || !m_device || rawText.empty()) return;
    std::string text = SanitizeUtf8ToAscii(rawText);
    if (text.empty()) return;

    // Smooth anti-aliased 16x6 proportional PNG font atlas path (Ubuntu Regular — PS5 SST style)
    if (m_atlasTex && m_vdeclTex && m_vsTex && m_psTex) {
        static const float kGlyphAdv[95] = {
            0.229f, 0.275f, 0.400f, 0.658f, 0.564f, 0.841f, 0.654f, 0.241f,
            0.315f, 0.315f, 0.475f, 0.564f, 0.246f, 0.289f, 0.246f, 0.368f,
            0.564f, 0.564f, 0.564f, 0.564f, 0.564f, 0.564f, 0.564f, 0.564f,
            0.564f, 0.564f, 0.246f, 0.246f, 0.564f, 0.564f, 0.564f, 0.389f,
            0.944f, 0.650f, 0.635f, 0.613f, 0.706f, 0.561f, 0.526f, 0.663f,
            0.697f, 0.256f, 0.492f, 0.609f, 0.509f, 0.869f, 0.714f, 0.776f,
            0.598f, 0.776f, 0.624f, 0.524f, 0.556f, 0.683f, 0.635f, 0.924f,
            0.616f, 0.579f, 0.566f, 0.317f, 0.368f, 0.317f, 0.564f, 0.491f,
            0.366f, 0.514f, 0.585f, 0.465f, 0.585f, 0.552f, 0.381f, 0.575f,
            0.571f, 0.243f, 0.243f, 0.505f, 0.262f, 0.863f, 0.571f, 0.585f,
            0.585f, 0.585f, 0.379f, 0.434f, 0.393f, 0.571f, 0.488f, 0.776f,
            0.505f, 0.482f, 0.460f, 0.325f, 0.269f, 0.325f, 0.564f
        };

        const float emPx = 22.0f * scale;
        const float cellPx = emPx * (64.0f / 40.0f);
        const float invCols = 1.0f / 16.0f;
        const float invRows = 1.0f / 6.0f;
        float curX = x;

        std::vector<AtlasGlyphVertex> qv;
        qv.reserve(text.size() * 6);

        for (std::size_t i = 0; i < text.size(); ++i) {
            unsigned char c = static_cast<unsigned char>(text[i]);
            if (c < 0x20 || c > 0x7E) c = '?';
            int idx = static_cast<int>(c - 0x20);
            float advPx = kGlyphAdv[idx] * emPx;
            if (c != ' ') {
                int col = idx % 16;
                int row = idx / 16;
                float u0 = col * invCols;
                float v0 = row * invRows;
                float u1 = (col + 1) * invCols;
                float v1 = (row + 1) * invRows;

                float gx = curX - (cellPx - advPx) * 0.5f;
                float gy = y - emPx * 0.22f;
                D3DCOLOR dcol = static_cast<D3DCOLOR>(color);

                AtlasGlyphVertex vtx0 = { gx,          gy,          dcol, u0, v0 };
                AtlasGlyphVertex vtx1 = { gx + cellPx, gy,          dcol, u1, v0 };
                AtlasGlyphVertex vtx2 = { gx,          gy + cellPx, dcol, u0, v1 };
                AtlasGlyphVertex vtx3 = { gx + cellPx, gy + cellPx, dcol, u1, v1 };
                qv.push_back(vtx0); qv.push_back(vtx1); qv.push_back(vtx2);
                qv.push_back(vtx1); qv.push_back(vtx3); qv.push_back(vtx2);
            }
            curX += advPx + 0.6f * scale;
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

static void DrawDiscFan(IDirect3DDevice9* dev, float cx, float cy, float rx, float ry, D3DCOLOR centerCol, D3DCOLOR edgeCol) {
    static const int SEGS = 24;
    GlyphVertex fan[SEGS + 2];
    fan[0].x = cx; fan[0].y = cy; fan[0].color = centerCol;
    for (int i = 0; i <= SEGS; ++i) {
        float angle = (static_cast<float>(i) / SEGS) * 6.2831853f;
        fan[i + 1].x = cx + std::cos(angle) * rx;
        fan[i + 1].y = cy + std::sin(angle) * ry;
        fan[i + 1].color = edgeCol;
    }
    dev->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, SEGS, fan, sizeof(GlyphVertex));
}

static uint32_t ButtonRimColor(XboxButton::Value btn) {
    switch (btn) {
        case XboxButton::A:     return 0xFF14532D;
        case XboxButton::B:     return 0xFF7F1D1D;
        case XboxButton::X:     return 0xFF1E3A8A;
        case XboxButton::Y:     return 0xFF854D0E;
        case XboxButton::Start: return 0xFF1E293B;
        default:                return 0xFF334155;
    }
}

static uint32_t ButtonBrightColor(XboxButton::Value btn) {
    switch (btn) {
        case XboxButton::A:     return 0xFF4ADE80;
        case XboxButton::B:     return 0xFFF87171;
        case XboxButton::X:     return 0xFF60A5FA;
        case XboxButton::Y:     return 0xFFFDE047;
        case XboxButton::Start: return 0xFF64748B;
        default:                return 0xFFFFFFFF;
    }
}

void FontRenderer::DrawXboxButtonGlyph(float cx, float cy, float radius, XboxButton::Value btn) {
    if (!m_device) return;

    // Prefer studio-grade 4x-supersampled 3D glossy Xbox jewel PNGs when available
    int bIdx = static_cast<int>(btn);
    if (bIdx >= 0 && bIdx < 5 && m_btnTex[bIdx] && m_vdeclTex && m_vsTex && m_psTex) {
        float r = radius * 1.18f;
        AtlasGlyphVertex q[4] = {
            { cx - r, cy - r, 0xFFFFFFFF, 0.0f, 0.0f },
            { cx + r, cy - r, 0xFFFFFFFF, 1.0f, 0.0f },
            { cx - r, cy + r, 0xFFFFFFFF, 0.0f, 1.0f },
            { cx + r, cy + r, 0xFFFFFFFF, 1.0f, 1.0f }
        };
        m_device->SetTexture(0, m_btnTex[bIdx]);
        m_device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        m_device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        m_device->SetVertexDeclaration(m_vdeclTex);
        m_device->SetVertexShader(m_vsTex);
        m_device->SetPixelShader(m_psTex);
        m_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, q, sizeof(AtlasGlyphVertex));
        if (m_vdeclColor && m_vsColor && m_psColor) {
            m_device->SetTexture(0, NULL);
            m_device->SetVertexDeclaration(m_vdeclColor);
            m_device->SetVertexShader(m_vsColor);
            m_device->SetPixelShader(m_psColor);
        }
        return;
    }

    // 1. Soft drop shadow underneath jewel
    DrawDiscFan(m_device, cx, cy + 1.8f, radius + 1.6f, radius + 1.6f, 0x88000000, 0x00000000);
    // 2. Dark metallic outer bezel
    DrawDiscFan(m_device, cx, cy, radius + 1.3f, radius + 1.3f, 0xFF0F172A, 0xFF020617);
    // 3. 3D shaded jewel body (bright core -> deep rim)
    DrawDiscFan(m_device, cx, cy, radius, radius, ButtonBrightColor(btn), ButtonRimColor(btn));
    // 4. Glossy top specular dome highlight (authentic Xbox 360 jewel sheen)
    DrawDiscFan(m_device, cx, cy - radius * 0.34f, radius * 0.68f, radius * 0.38f, 0x99FFFFFF, 0x00FFFFFF);

    // 5. Crisp centered letter with subtle dark shadow
    float glyphScale = (radius / 12.0f) * 0.78f;
    float ox = radius * 0.42f;
    float oy = radius * 0.56f;
    DrawText(cx - ox + 1.0f, cy - oy + 1.0f, ButtonLabel(btn), 0xAA000000, glyphScale);
    DrawText(cx - ox, cy - oy, ButtonLabel(btn), 0xFFFFFFFF, glyphScale);
}
#endif

} // namespace FenixFont
