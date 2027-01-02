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
        Start,
        LB,
        RB,
        LT,
        RT,
        DPad,
        LBRB,
        LTRT
    };
};

struct FontWeight {
    enum Value {
        Regular = 0,
        Medium = 1,
        Bold = 2
    };
};

class FontRenderer {
public:
    FontRenderer()
#ifdef _XBOX
        : m_device(NULL), m_atlasTex(NULL),
          m_vdeclColor(NULL), m_vsColor(NULL), m_psColor(NULL),
          m_vdeclTex(NULL), m_vsTex(NULL), m_psTex(NULL),
          m_loaded(false)
#endif
    {
#ifdef _XBOX
        for (int i = 0; i < 3; ++i) m_weightTex[i] = NULL;
        for (int i = 0; i < 5; ++i) m_btnTex[i] = NULL;
#endif
    }

#ifdef _XBOX
    bool Init(
        IDirect3DDevice9* device,
        const std::string& fontAssetPath = "game:\\Assets\\font_medium.png",
        IDirect3DVertexDeclaration9* vdeclColor = NULL,
        IDirect3DVertexShader9* vsColor = NULL,
        IDirect3DPixelShader9* psColor = NULL,
        IDirect3DVertexDeclaration9* vdeclTex = NULL,
        IDirect3DVertexShader9* vsTex = NULL,
        IDirect3DPixelShader9* psTex = NULL
    );
    void Shutdown();
    float MeasureTextWidth(const std::string& text, float scale = 1.0f,
                           FontWeight::Value weight = FontWeight::Medium) const;
    void DrawText(float x, float y, const std::string& text, uint32_t color,
                  float scale = 1.0f, FontWeight::Value weight = FontWeight::Medium);
    void DrawXboxButtonGlyph(float cx, float cy, float radius, XboxButton::Value btn);
    bool HasFontAtlas() const { return m_atlasTex != NULL; }
#else
    bool Init() { return true; }
    void Shutdown() {}
    float MeasureTextWidth(const std::string& text, float scale = 1.0f,
                           FontWeight::Value weight = FontWeight::Medium) const {
        (void)weight;
        return static_cast<float>(text.size()) * 11.0f * scale;
    }
#endif

private:
#ifdef _XBOX
    IDirect3DDevice9* m_device;
    IDirect3DTexture9* m_atlasTex;
    IDirect3DTexture9* m_weightTex[3];
    IDirect3DTexture9* m_btnTex[5];
    IDirect3DVertexDeclaration9* m_vdeclColor;
    IDirect3DVertexShader9* m_vsColor;
    IDirect3DPixelShader9* m_psColor;
    IDirect3DVertexDeclaration9* m_vdeclTex;
    IDirect3DVertexShader9* m_vsTex;
    IDirect3DPixelShader9* m_psTex;
    bool m_loaded;
#endif
};

} // namespace FenixFont
