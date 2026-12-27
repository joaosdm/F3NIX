#include "font_renderer.h"

#include <cmath>

namespace FenixFont {

#ifdef _XBOX
struct GlyphVertex {
    float x, y;
    D3DCOLOR color;
};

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

bool FontRenderer::Init(IDirect3DDevice9* device, const std::string& fontAssetPath) {
    m_device = device;
    (void)fontAssetPath;
    m_loaded = (m_device != NULL);
    return m_loaded;
}

void FontRenderer::Shutdown() {
    m_device = NULL;
    m_loaded = false;
}

void FontRenderer::DrawText(float x, float y, const std::string& text, uint32_t color, float scale) {
    if (!m_loaded || text.empty()) return;
    (void)x; (void)y; (void)color; (void)scale;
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
}
#endif

} // namespace FenixFont
