#include "font_renderer.h"
#include "font_metrics.h"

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

// Decode UTF-8 string into our 196-glyph atlas index table:
//   0..94   : ASCII 0x20..0x7E
//   95..190 : Latin-1 0xA0..0xFF (full PT-BR accents: á é í ó ú â ê ô ã õ ç etc.)
//   191     : • (U+2022)
//   192     : ★ (U+2605)
//   193     : ☆ (U+2606)
//   194     : — (U+2014)
//   195     : · (U+00B7)
static void DecodeUtf8ToGlyphIndices(const std::string& input, std::vector<int>& out) {
    out.clear();
    out.reserve(input.size());
    for (std::size_t i = 0; i < input.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(input[i]);
        uint32_t cp = 0;
        if (c < 0x80) {
            cp = c;
        } else if ((c & 0xE0) == 0xC0 && i + 1 < input.size()) {
            cp = ((c & 0x1F) << 6) | (static_cast<unsigned char>(input[i + 1]) & 0x3F);
            i += 1;
        } else if ((c & 0xF0) == 0xE0 && i + 2 < input.size()) {
            cp = ((c & 0x0F) << 12) |
                 ((static_cast<unsigned char>(input[i + 1]) & 0x3F) << 6) |
                  (static_cast<unsigned char>(input[i + 2]) & 0x3F);
            i += 2;
        } else if ((c & 0xF8) == 0xF0 && i + 3 < input.size()) {
            i += 3;
            continue;
        } else {
            continue;
        }

        if (cp >= 0x20 && cp <= 0x7E) {
            out.push_back(static_cast<int>(cp - 0x20));
        } else if (cp == 0x00B7) {
            out.push_back(195);
        } else if (cp >= 0xA0 && cp <= 0xFF) {
            out.push_back(95 + static_cast<int>(cp - 0xA0));
        } else if (cp == 0x2022) {
            out.push_back(191);
        } else if (cp == 0x2605) {
            out.push_back(192);
        } else if (cp == 0x2606) {
            out.push_back(193);
        } else if (cp == 0x2013 || cp == 0x2014) {
            out.push_back(194);
        } else if (cp == 0x2018 || cp == 0x2019) {
            out.push_back('\'' - 0x20);
        } else if (cp == 0x201C || cp == 0x201D) {
            out.push_back('"' - 0x20);
        }
    }
}

static const float* GetAdvTable(FontWeight::Value w) {
    if (w == FontWeight::Regular) return kGlyphAdvRegular;
    if (w == FontWeight::Bold)    return kGlyphAdvBold;
    return kGlyphAdvMedium;
}

static IDirect3DTexture9* LoadAtlasWithFallback(IDirect3DDevice9* dev, const char* fileName) {
    IDirect3DTexture9* tex = NULL;
    std::string p1 = std::string("game:\\Assets\\") + fileName;
    if (SUCCEEDED(D3DXCreateTextureFromFileExA(
            dev, p1.c_str(), D3DX_DEFAULT_NONPOW2, D3DX_DEFAULT_NONPOW2,
            1, 0, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT,
            D3DX_FILTER_LINEAR, D3DX_FILTER_NONE, 0, NULL, NULL, &tex)) && tex) {
        return tex;
    }
    std::string p2 = std::string("Usb0:\\F3NIX\\Assets\\") + fileName;
    if (SUCCEEDED(D3DXCreateTextureFromFileExA(
            dev, p2.c_str(), D3DX_DEFAULT_NONPOW2, D3DX_DEFAULT_NONPOW2,
            1, 0, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT,
            D3DX_FILTER_LINEAR, D3DX_FILTER_NONE, 0, NULL, NULL, &tex)) && tex) {
        return tex;
    }
    return NULL;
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
    (void)fontAssetPath;
    m_device = device;
    m_atlasTex = NULL;
    for (int i = 0; i < 3; ++i) m_weightTex[i] = NULL;
    m_vdeclColor = vdeclColor;
    m_vsColor = vsColor;
    m_psColor = psColor;
    m_vdeclTex = vdeclTex;
    m_vsTex = vsTex;
    m_psTex = psTex;

    if (m_device) {
        m_weightTex[0] = LoadAtlasWithFallback(m_device, "font_regular.png");
        m_weightTex[1] = LoadAtlasWithFallback(m_device, "font_medium.png");
        m_weightTex[2] = LoadAtlasWithFallback(m_device, "font_bold.png");
        if (!m_weightTex[1]) m_weightTex[1] = LoadAtlasWithFallback(m_device, "font_atlas.png");
        if (!m_weightTex[0]) m_weightTex[0] = m_weightTex[1];
        if (!m_weightTex[2]) m_weightTex[2] = m_weightTex[1];
        m_atlasTex = m_weightTex[1];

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
    // Release unique atlas textures safely
    for (int i = 0; i < 3; ++i) {
        if (!m_weightTex[i]) continue;
        IDirect3DTexture9* t = m_weightTex[i];
        t->Release();
        for (int j = i; j < 3; ++j) {
            if (m_weightTex[j] == t) m_weightTex[j] = NULL;
        }
    }
    m_atlasTex = NULL;
    for (int i = 0; i < 5; ++i) {
        if (m_btnTex[i]) {
            m_btnTex[i]->Release();
            m_btnTex[i] = NULL;
        }
    }
    m_device = NULL;
    m_loaded = false;
}

float FontRenderer::MeasureTextWidth(const std::string& rawText, float scale, FontWeight::Value weight) const {
    if (rawText.empty()) return 0.0f;
    std::vector<int> glyphs;
    DecodeUtf8ToGlyphIndices(rawText, glyphs);
    const float* advTab = GetAdvTable(weight);
    const float emPx = 22.0f * scale;
    float w = 0.0f;
    for (std::size_t i = 0; i < glyphs.size(); ++i) {
        int idx = glyphs[i];
        if (idx < 0 || idx >= kAtlasGlyphCount) idx = '?' - 0x20;
        w += advTab[idx] * emPx + 0.4f * scale;
    }
    return w;
}

void FontRenderer::DrawText(float x, float y, const std::string& rawText, uint32_t color,
                            float scale, FontWeight::Value weight) {
    if (!m_loaded || !m_device || rawText.empty()) return;
    IDirect3DTexture9* tex = m_weightTex[static_cast<int>(weight) % 3];
    if (!tex) tex = m_atlasTex;
    if (!tex || !m_vdeclTex || !m_vsTex || !m_psTex) return;

    std::vector<int> glyphs;
    DecodeUtf8ToGlyphIndices(rawText, glyphs);
    if (glyphs.empty()) return;

    const float* advTab = GetAdvTable(weight);
    const float emPx = 22.0f * scale;
    const float cellPx = emPx * (64.0f / 40.0f);
    const float invCols = 1.0f / static_cast<float>(kAtlasCols);
    const float invRows = 1.0f / static_cast<float>(kAtlasRows);
    float curX = x;

    std::vector<AtlasGlyphVertex> qv;
    qv.reserve(glyphs.size() * 6);

    for (std::size_t i = 0; i < glyphs.size(); ++i) {
        int idx = glyphs[i];
        if (idx < 0 || idx >= kAtlasGlyphCount) idx = '?' - 0x20;
        float advPx = advTab[idx] * emPx;
        if (idx != 0) {
            int col = idx % kAtlasCols;
            int row = idx / kAtlasCols;
            // Generous 2-texel UV inset + D3D9 -0.5f half-texel screen offset eliminates 1px bleeding!
            float u0 = col * invCols + 0.0020f;
            float v0 = row * invRows + 0.0024f;
            float u1 = (col + 1) * invCols - 0.0020f;
            float v1 = (row + 1) * invRows - 0.0024f;

            float gx = std::floor(curX - (cellPx - advPx) * 0.5f) - 0.5f;
            float gy = std::floor(y - emPx * 0.24f) - 0.5f;
            D3DCOLOR dcol = static_cast<D3DCOLOR>(color);

            AtlasGlyphVertex vtx0 = { gx,          gy,          dcol, u0, v0 };
            AtlasGlyphVertex vtx1 = { gx + cellPx, gy,          dcol, u1, v0 };
            AtlasGlyphVertex vtx2 = { gx,          gy + cellPx, dcol, u0, v1 };
            AtlasGlyphVertex vtx3 = { gx + cellPx, gy + cellPx, dcol, u1, v1 };
            qv.push_back(vtx0); qv.push_back(vtx1); qv.push_back(vtx2);
            qv.push_back(vtx1); qv.push_back(vtx3); qv.push_back(vtx2);
        }
        curX += advPx + 0.4f * scale;
    }

    if (!qv.empty()) {
        m_device->SetTexture(0, tex);
        m_device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        m_device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        m_device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        m_device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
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
}

static void DrawDiscFan(IDirect3DDevice9* dev, float cx, float cy, float rx, float ry, D3DCOLOR centerCol, D3DCOLOR edgeCol) {
    static const int SEGS = 20;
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

static void DrawQuadSimple(IDirect3DDevice9* dev, float x, float y, float w, float h, D3DCOLOR col) {
    GlyphVertex q[4] = {
        { x,     y,     col },
        { x + w, y,     col },
        { x,     y + h, col },
        { x + w, y + h, col }
    };
    dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, q, sizeof(GlyphVertex));
}

void FontRenderer::DrawXboxButtonGlyph(float cx, float cy, float radius, XboxButton::Value btn) {
    if (!m_device) return;

    int bIdx = static_cast<int>(btn);
    if (bIdx >= 0 && bIdx < 5 && m_btnTex[bIdx] && m_vdeclTex && m_vsTex && m_psTex) {
        float r = radius * 1.16f;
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

    // Clean pill badge for LB / RB / LT / RT / LB/RB / LT/RT / D-Pad
    if (btn == XboxButton::LB || btn == XboxButton::RB || btn == XboxButton::LT ||
        btn == XboxButton::RT || btn == XboxButton::DPad ||
        btn == XboxButton::LBRB || btn == XboxButton::LTRT) {
        const char* lbl = (btn == XboxButton::LB)   ? "LB" :
                          (btn == XboxButton::RB)   ? "RB" :
                          (btn == XboxButton::LT)   ? "LT" :
                          (btn == XboxButton::RT)   ? "RT" :
                          (btn == XboxButton::LBRB) ? "LB / RB" :
                          (btn == XboxButton::LTRT) ? "LT / RT" : "+";
        float pw = (btn == XboxButton::DPad) ? (radius * 2.2f) :
                   (btn == XboxButton::LBRB || btn == XboxButton::LTRT) ? (radius * 5.8f) :
                   (radius * 2.9f);
        float ph = radius * 1.85f;
        DrawQuadSimple(m_device, cx - pw * 0.5f - 1.0f, cy - ph * 0.5f - 1.0f, pw + 2.0f, ph + 2.0f, 0x44C8D6E5);
        DrawQuadSimple(m_device, cx - pw * 0.5f, cy - ph * 0.5f, pw, ph, 0xE01E293B);
        float sc = 0.62f;
        float tw = MeasureTextWidth(lbl, sc, FontWeight::Bold);
        DrawText(cx - tw * 0.5f, cy - 7.0f, lbl, 0xFFF4F7FA, sc, FontWeight::Bold);
        return;
    }

    // Fallback circular jewel
    D3DCOLOR fill = (btn == XboxButton::A) ? 0xFF22C55E :
                    (btn == XboxButton::B) ? 0xFFEF4444 :
                    (btn == XboxButton::X) ? 0xFF3B82F6 :
                    (btn == XboxButton::Y) ? 0xFFEAB308 : 0xFF475569;
    const char* lbl = (btn == XboxButton::A) ? "A" :
                      (btn == XboxButton::B) ? "B" :
                      (btn == XboxButton::X) ? "X" :
                      (btn == XboxButton::Y) ? "Y" : ">";
    DrawDiscFan(m_device, cx, cy, radius + 1.0f, radius + 1.0f, 0xFF0F172A, 0xFF020617);
    DrawDiscFan(m_device, cx, cy, radius, radius, fill, fill);
    float sc = 0.68f;
    float tw = MeasureTextWidth(lbl, sc, FontWeight::Bold);
    DrawText(cx - tw * 0.5f, cy - 8.0f, lbl, 0xFFFFFFFF, sc, FontWeight::Bold);
}
#endif

} // namespace FenixFont
