#pragma once

#include <stdint.h>
#include <string>

#ifdef _XBOX
#include <d3d9.h>
#endif

namespace FenixFont {

enum class XboxButton {
    A,     // Verde (#22C55E)
    B,     // Vermelho (#EF4444)
    X,     // Azul (#3B82F6)
    Y,     // Amarelo (#EAB308)
    Start  // Cinza escuro
};

class FontRenderer {
public:
#ifdef _XBOX
    bool Init(IDirect3DDevice9* device, const std::string& fontAssetPath = "Hdd1:\\Fenix\\Assets\\fenix_font.xpr");
    void Shutdown();
    void DrawText(float x, float y, const std::string& text, uint32_t color, float scale = 1.0f);
    void DrawXboxButtonGlyph(float cx, float cy, float radius, XboxButton btn);
#else
    bool Init() { return true; }
    void Shutdown() {}
#endif

private:
#ifdef _XBOX
    IDirect3DDevice9* m_device = nullptr;
    bool m_loaded = false;
#endif
};

} // namespace FenixFont
