#include "font_renderer.h"

#include <cmath>

#ifdef _XBOX
#include <xtl.h>
#include <d3d9.h>
#endif

namespace FenixFont {

#ifdef _XBOX
struct GlyphVertex {
    float x, y, z, rhw;
    D3DCOLOR color;
};

static uint32_t ButtonColor(XboxButton btn) {
    switch (btn) {
        case XboxButton::A:     return 0xFF22C55E; // Verde Xbox
        case XboxButton::B:     return 0xFFEF4444; // Vermelho Xbox
        case XboxButton::X:     return 0xFF3B82F6; // Azul Xbox
        case XboxButton::Y:     return 0xFFEAB308; // Amarelo Xbox
        case XboxButton::Start: return 0xFF475569; // Cinza metálico
        default:                return 0xFFFFFFFF;
    }
}

bool FontRenderer::Init(IDirect3DDevice9* device, const std::string& fontAssetPath) {
    m_device = device;
    (void)fontAssetPath;
    // TODO (Build XEDK): carregar Atg::Font com fontAssetPath (.xpr gerado pelo MakeFont do XEDK)
    m_loaded = (m_device != nullptr);
    return m_loaded;
}

void FontRenderer::Shutdown() {
    m_device = nullptr;
    m_loaded = false;
}

void FontRenderer::DrawText(float x, float y, const std::string& text, uint32_t color, float scale) {
    if (!m_loaded || text.empty()) return;
    (void)x; (void)y; (void)color; (void)scale;
    // Chamada direta para m_atgFont.DrawText(x, y, color, wideText) quando compilado com XEDK
}

void FontRenderer::DrawXboxButtonGlyph(float cx, float cy, float radius, XboxButton btn) {
    if (!m_device) return;

    constexpr int SEGS = 20;
    GlyphVertex fan[SEGS + 2];
    D3DCOLOR col = ButtonColor(btn);
    D3DCOLOR centerCol = 0xFFFFFFFF; // Brilho 3D sutil no centro/topo do botão

    fan[0] = { cx, cy - radius * 0.25f, 0.0f, 1.0f, col };
    (void)centerCol;
    for (int i = 0; i <= SEGS; ++i) {
        float angle = (static_cast<float>(i) / SEGS) * 6.2831853f;
        fan[i + 1] = {
            cx + std::cos(angle) * radius,
            cy + std::sin(angle) * radius,
            0.0f, 1.0f, col
        };
    }

    m_device->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
    m_device->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, SEGS, fan, sizeof(GlyphVertex));
}
#endif

} // namespace FenixFont
