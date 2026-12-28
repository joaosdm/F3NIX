#pragma once

#include "f3nix_compat.h"
#include <string>

#ifdef _XBOX
#include <d3d9.h>
#endif

namespace FenixFont {

struct XboxButton {
    enum Value {
        A = 0,
        B,
        X,
        Y,
        Start
    };
};

class FontRenderer {
public:
    FontRenderer()
#ifdef _XBOX
        : m_device(NULL), m_atlasTex(NULL), m_loaded(false)
#endif
    {}

#ifdef _XBOX
    bool Init(IDirect3DDevice9* device, const std::string& fontAssetPath = "Hdd1:\\F3NIX\\Assets\\font_atlas.png");
    void Shutdown();
    void DrawText(float x, float y, const std::string& text, uint32_t color, float scale = 1.0f);
    void DrawXboxButtonGlyph(float cx, float cy, float radius, XboxButton::Value btn);
    bool HasFontAtlas() const { return m_atlasTex != NULL; }
#else
    bool Init() { return true; }
    void Shutdown() {}
#endif

private:
#ifdef _XBOX
    IDirect3DDevice9* m_device;
    IDirect3DTexture9* m_atlasTex;
    bool m_loaded;
#endif
};

} // namespace FenixFont
