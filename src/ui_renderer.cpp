#include "ui_renderer.h"
#include "asset_loader.h"
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#ifdef F3NIX_DEV_CAPTURE
#include "dev_capture.h"
#endif
#include "font_renderer.h"
#include "i18n.h"
#include "theme_nextgen.h"

#ifdef _XBOX
#include <d3dx9.h>
#endif

namespace FenixUI {

#ifdef _XBOX
static IDirect3D9* g_d3d = NULL;
static IDirect3DDevice9* g_device = NULL;
static IDirect3DVertexDeclaration9* g_vdeclColor = NULL;
static IDirect3DVertexDeclaration9* g_vdeclTex = NULL;
static IDirect3DVertexShader9* g_vsColor = NULL;
static IDirect3DPixelShader9* g_psColor = NULL;
static IDirect3DVertexShader9* g_vsTex = NULL;
static IDirect3DPixelShader9* g_psTex = NULL;
static IDirect3DPixelShader9* g_psRoundedColor = NULL;
static IDirect3DPixelShader9* g_psRoundedTex = NULL;
static IDirect3DPixelShader9* g_psRoundedRing = NULL;
static FenixAssets::TextureCache g_textures;
static FenixFont::FontRenderer g_fonts;
static std::set<std::string> g_knownPresentFiles;
static std::map<std::string, DWORD> g_missingFileNextCheck;
static int g_lastSelectedIdx = -1;
static DWORD g_selectionChangedTick = 0;
static IDirect3DTexture9* g_activeBackdropTex = NULL;
static bool g_activeBackdropIsWrap = false;
static int g_frameTexLoads = 0;
static Screen::Value g_lastScreen = Screen::Home;
static int g_screenFadeFrames = 0;

static IDirect3DTexture9* TryLoadCachedFile(const std::string& path) {
    if (path.empty()) return NULL;
    if (g_knownPresentFiles.find(path) != g_knownPresentFiles.end()) {
        return g_textures.GetOrLoadFromFile(path);
    }
    if (g_frameTexLoads >= 1) {
        return NULL;
    }
    DWORD now = GetTickCount();
    std::map<std::string, DWORD>::iterator it = g_missingFileNextCheck.find(path);
    if (it != g_missingFileNextCheck.end() && (now - it->second) < 6000) {
        return NULL;
    }
    DWORD attr = GetFileAttributesA(path.c_str());
    if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        g_frameTexLoads++;
        g_knownPresentFiles.insert(path);
        g_missingFileNextCheck.erase(path);
        return g_textures.GetOrLoadFromFile(path);
    }
    g_missingFileNextCheck[path] = now;
    return NULL;
}

struct Vertex2D {
    float x, y;
    D3DCOLOR color;
};

struct TexturedVertex2D {
    float x, y;
    D3DCOLOR color;
    float u, v;
};

static const char* kShaderColorHLSL =
    "struct VS_IN  { float2 pos : POSITION; float4 col : COLOR0; };\n"
    "struct VS_OUT { float4 pos : POSITION; float4 col : COLOR0; };\n"
    "VS_OUT vs_main(VS_IN v) {\n"
    "  VS_OUT o;\n"
    "  o.pos = float4((v.pos.x / 640.0f) - 1.0f, 1.0f - (v.pos.y / 360.0f), 0.0f, 1.0f);\n"
    "  o.col = v.col;\n"
    "  return o;\n"
    "}\n"
    "float4 ps_main(VS_OUT i) : COLOR0 { return i.col; }\n";

static const char* kShaderTexHLSL =
    "sampler2D sTex : register(s0);\n"
    "struct VS_IN  { float2 pos : POSITION; float4 col : COLOR0; float2 uv : TEXCOORD0; };\n"
    "struct VS_OUT { float4 pos : POSITION; float4 col : COLOR0; float2 uv : TEXCOORD0; };\n"
    "VS_OUT vs_main(VS_IN v) {\n"
    "  VS_OUT o;\n"
    "  o.pos = float4((v.pos.x / 640.0f) - 1.0f, 1.0f - (v.pos.y / 360.0f), 0.0f, 1.0f);\n"
    "  o.col = v.col;\n"
    "  o.uv  = v.uv;\n"
    "  return o;\n"
    "}\n"
    "float4 ps_main(VS_OUT i) : COLOR0 { return tex2D(sTex, i.uv) * i.col; }\n";

static const char* kShaderRoundedHLSL =
    "sampler2D sTex : register(s0);\n"
    "float4 rectParams : register(c0);\n"
    "float4 uvRemap    : register(c1);\n"
    "struct VS_OUT { float4 pos : POSITION; float4 col : COLOR0; float2 uv : TEXCOORD0; };\n"
    "float sdRoundBox(float2 uv, float2 halfSz, float rad) {\n"
    "  float2 p = (uv - 0.5f) * 2.0f * halfSz;\n"
    "  float2 q = abs(p) - (halfSz - rad);\n"
    "  return length(max(q, 0.0f)) + min(max(q.x, q.y), 0.0f) - rad;\n"
    "}\n"
    "float4 ps_rounded_color(VS_OUT i) : COLOR0 {\n"
    "  float d = sdRoundBox(i.uv, rectParams.xy, rectParams.z);\n"
    "  float a = saturate(0.5f - d);\n"
    "  return float4(i.col.rgb, i.col.a * a);\n"
    "}\n"
    "float4 ps_rounded_tex(VS_OUT i) : COLOR0 {\n"
    "  float d = sdRoundBox(i.uv, rectParams.xy, rectParams.z);\n"
    "  float a = saturate(0.5f - d);\n"
    "  float2 tuv = i.uv * uvRemap.zw + uvRemap.xy;\n"
    "  float4 t = tex2D(sTex, tuv) * i.col;\n"
    "  return float4(t.rgb, t.a * a);\n"
    "}\n"
    "float4 ps_rounded_ring(VS_OUT i) : COLOR0 {\n"
    "  float d = sdRoundBox(i.uv, rectParams.xy, rectParams.z);\n"
    "  float outerA = saturate(0.5f - d);\n"
    "  float innerA = saturate(0.5f - (d + rectParams.w));\n"
    "  float a = saturate(outerA - innerA);\n"
    "  return float4(i.col.rgb, i.col.a * a);\n"
    "}\n";

static bool InitShaders() {
    ID3DXBuffer* vsBuf = NULL;
    ID3DXBuffer* psBuf = NULL;

    if (FAILED(D3DXCompileShader(kShaderColorHLSL, static_cast<UINT>(std::strlen(kShaderColorHLSL)), NULL, NULL, "vs_main", "vs_2_0", 0, &vsBuf, NULL, NULL))) return false;
    g_device->CreateVertexShader(static_cast<DWORD*>(vsBuf->GetBufferPointer()), &g_vsColor);
    vsBuf->Release();

    if (FAILED(D3DXCompileShader(kShaderColorHLSL, static_cast<UINT>(std::strlen(kShaderColorHLSL)), NULL, NULL, "ps_main", "ps_2_0", 0, &psBuf, NULL, NULL))) return false;
    g_device->CreatePixelShader(static_cast<DWORD*>(psBuf->GetBufferPointer()), &g_psColor);
    psBuf->Release();

    if (FAILED(D3DXCompileShader(kShaderTexHLSL, static_cast<UINT>(std::strlen(kShaderTexHLSL)), NULL, NULL, "vs_main", "vs_2_0", 0, &vsBuf, NULL, NULL))) return false;
    g_device->CreateVertexShader(static_cast<DWORD*>(vsBuf->GetBufferPointer()), &g_vsTex);
    vsBuf->Release();

    if (FAILED(D3DXCompileShader(kShaderTexHLSL, static_cast<UINT>(std::strlen(kShaderTexHLSL)), NULL, NULL, "ps_main", "ps_2_0", 0, &psBuf, NULL, NULL))) return false;
    g_device->CreatePixelShader(static_cast<DWORD*>(psBuf->GetBufferPointer()), &g_psTex);
    psBuf->Release();

    UINT rLen = static_cast<UINT>(std::strlen(kShaderRoundedHLSL));
    if (SUCCEEDED(D3DXCompileShader(kShaderRoundedHLSL, rLen, NULL, NULL, "ps_rounded_color", "ps_2_0", 0, &psBuf, NULL, NULL))) {
        g_device->CreatePixelShader(static_cast<DWORD*>(psBuf->GetBufferPointer()), &g_psRoundedColor);
        psBuf->Release();
    }
    if (SUCCEEDED(D3DXCompileShader(kShaderRoundedHLSL, rLen, NULL, NULL, "ps_rounded_tex", "ps_2_0", 0, &psBuf, NULL, NULL))) {
        g_device->CreatePixelShader(static_cast<DWORD*>(psBuf->GetBufferPointer()), &g_psRoundedTex);
        psBuf->Release();
    }
    if (SUCCEEDED(D3DXCompileShader(kShaderRoundedHLSL, rLen, NULL, NULL, "ps_rounded_ring", "ps_2_0", 0, &psBuf, NULL, NULL))) {
        g_device->CreatePixelShader(static_cast<DWORD*>(psBuf->GetBufferPointer()), &g_psRoundedRing);
        psBuf->Release();
    }

    static const D3DVERTEXELEMENT9 declColor[] = {
        { 0, 0, D3DDECLTYPE_FLOAT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
        { 0, 8, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR,    0 },
        D3DDECL_END()
    };
    g_device->CreateVertexDeclaration(declColor, &g_vdeclColor);

    static const D3DVERTEXELEMENT9 declTex[] = {
        { 0, 0,  D3DDECLTYPE_FLOAT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
        { 0, 8,  D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR,    0 },
        { 0, 12, D3DDECLTYPE_FLOAT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
        D3DDECL_END()
    };
    g_device->CreateVertexDeclaration(declTex, &g_vdeclTex);
    return true;
}

// ============================================================================
// Low-Level Primitives
// ============================================================================

static void SetColorPipeline() {
    g_device->SetTexture(0, NULL);
    g_device->SetVertexDeclaration(g_vdeclColor);
    g_device->SetVertexShader(g_vsColor);
    g_device->SetPixelShader(g_psColor);
}

static void DrawRectGradient(float x, float y, float w, float h, D3DCOLOR topColor, D3DCOLOR botColor) {
    Vertex2D verts[4] = {
        { x,     y,     topColor },
        { x + w, y,     topColor },
        { x,     y + h, botColor },
        { x + w, y + h, botColor },
    };
    SetColorPipeline();
    g_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, verts, sizeof(Vertex2D));
}

static void DrawRectHGradient(float x, float y, float w, float h, D3DCOLOR leftColor, D3DCOLOR rightColor) {
    Vertex2D verts[4] = {
        { x,     y,     leftColor },
        { x + w, y,     rightColor },
        { x,     y + h, leftColor },
        { x + w, y + h, rightColor },
    };
    SetColorPipeline();
    g_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, verts, sizeof(Vertex2D));
}

static void DrawRect(float x, float y, float w, float h, D3DCOLOR color) {
    DrawRectGradient(x, y, w, h, color, color);
}

static void DrawTexturedRectUV(float x, float y, float w, float h, IDirect3DTexture9* tex,
                               float u0, float v0, float u1, float v1, D3DCOLOR tint = 0xFFFFFFFF) {
    if (!tex) return;
    TexturedVertex2D verts[4] = {
        { x,     y,     tint, u0, v0 },
        { x + w, y,     tint, u1, v0 },
        { x,     y + h, tint, u0, v1 },
        { x + w, y + h, tint, u1, v1 },
    };
    g_device->SetTexture(0, tex);
    g_device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    g_device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    g_device->SetVertexDeclaration(g_vdeclTex);
    g_device->SetVertexShader(g_vsTex);
    g_device->SetPixelShader(g_psTex);
    g_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, verts, sizeof(TexturedVertex2D));
    SetColorPipeline();
}

static void DrawTexturedRect(float x, float y, float w, float h, IDirect3DTexture9* tex) {
    DrawTexturedRectUV(x, y, w, h, tex, 0.0f, 0.0f, 1.0f, 1.0f, 0xFFFFFFFF);
}

static void DrawRoundedRectGradient(float x, float y, float w, float h, float radius, D3DCOLOR topColor, D3DCOLOR botColor) {
    if (!g_psRoundedColor) {
        DrawRectGradient(x, y, w, h, topColor, botColor);
        return;
    }
    TexturedVertex2D verts[4] = {
        { x,     y,     topColor, 0.0f, 0.0f },
        { x + w, y,     topColor, 1.0f, 0.0f },
        { x,     y + h, botColor, 0.0f, 1.0f },
        { x + w, y + h, botColor, 1.0f, 1.0f },
    };
    float params[4] = { w * 0.5f, h * 0.5f, radius, 0.0f };
    g_device->SetTexture(0, NULL);
    g_device->SetVertexDeclaration(g_vdeclTex);
    g_device->SetVertexShader(g_vsTex);
    g_device->SetPixelShader(g_psRoundedColor);
    g_device->SetPixelShaderConstantF(0, params, 1);
    g_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, verts, sizeof(TexturedVertex2D));
    SetColorPipeline();
}

static void DrawRoundedRect(float x, float y, float w, float h, float radius, D3DCOLOR color) {
    DrawRoundedRectGradient(x, y, w, h, radius, color, color);
}

static void DrawRoundedTexturedRect(float x, float y, float w, float h, float radius, IDirect3DTexture9* tex,
                                    float u0 = 0.0f, float v0 = 0.0f, float u1 = 1.0f, float v1 = 1.0f,
                                    D3DCOLOR tint = 0xFFFFFFFF) {
    if (!tex) return;
    if (!g_psRoundedTex) {
        DrawTexturedRectUV(x, y, w, h, tex, u0, v0, u1, v1, tint);
        return;
    }
    TexturedVertex2D verts[4] = {
        { x,     y,     tint, 0.0f, 0.0f },
        { x + w, y,     tint, 1.0f, 0.0f },
        { x,     y + h, tint, 0.0f, 1.0f },
        { x + w, y + h, tint, 1.0f, 1.0f },
    };
    float params[4] = { w * 0.5f, h * 0.5f, radius, 0.0f };
    float remap[4]  = { u0, v0, u1 - u0, v1 - v0 };
    g_device->SetTexture(0, tex);
    g_device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    g_device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    g_device->SetVertexDeclaration(g_vdeclTex);
    g_device->SetVertexShader(g_vsTex);
    g_device->SetPixelShader(g_psRoundedTex);
    g_device->SetPixelShaderConstantF(0, params, 1);
    g_device->SetPixelShaderConstantF(1, remap, 1);
    g_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, verts, sizeof(TexturedVertex2D));
    SetColorPipeline();
}

static void DrawRoundedRing(float x, float y, float w, float h, float radius, float thickness, D3DCOLOR color) {
    if (!g_psRoundedRing) return;
    TexturedVertex2D verts[4] = {
        { x,     y,     color, 0.0f, 0.0f },
        { x + w, y,     color, 1.0f, 0.0f },
        { x,     y + h, color, 0.0f, 1.0f },
        { x + w, y + h, color, 1.0f, 1.0f },
    };
    float params[4] = { w * 0.5f, h * 0.5f, radius, thickness };
    g_device->SetTexture(0, NULL);
    g_device->SetVertexDeclaration(g_vdeclTex);
    g_device->SetVertexShader(g_vsTex);
    g_device->SetPixelShader(g_psRoundedRing);
    g_device->SetPixelShaderConstantF(0, params, 1);
    g_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, verts, sizeof(TexturedVertex2D));
    SetColorPipeline();
}

// ============================================================================
// Reusable Native UI Components (Modern Xbox 360 Design System)
// ============================================================================

static void DrawPanel(float x, float y, float w, float h, bool highlighted = false, float radius = FenixTheme::RADIUS_MD) {
    D3DCOLOR bg = highlighted ? FenixTheme::COLOR_SURFACE_FOCUS : FenixTheme::COLOR_SURFACE;
    DrawRoundedRect(x, y, w, h, radius, bg);
    DrawRoundedRing(x, y, w, h, radius, 1.0f, highlighted ? 0x5538BDF8 : FenixTheme::COLOR_BORDER_SUBTLE);
}

static void DrawFocusBarLeft(float x, float y, float h) {
    DrawRoundedRect(x, y, 4.0f, h, 2.0f, FenixTheme::COLOR_FOCUS);
}

static void DrawFocusBarBottom(float x, float y, float w) {
    DrawRoundedRect(x, y, w, 3.0f, 1.5f, FenixTheme::COLOR_FOCUS);
}

static void DrawBadge(float x, float y, float w, float h, const std::string& label, D3DCOLOR bg, D3DCOLOR fg = 0xFFFFFFFF) {
    DrawRoundedRect(x, y, w, h, h * 0.5f, bg);
    g_fonts.DrawText(x + 12.0f, y + (h - 18.0f) * 0.5f, label, fg, 0.76f);
}

static void DrawProgressBar(float x, float y, float w, float h, float pct, D3DCOLOR fillCol) {
    if (pct < 0.0f) pct = 0.0f;
    if (pct > 1.0f) pct = 1.0f;
    DrawRoundedRect(x, y, w, h, h * 0.5f, 0xFF1E2636);
    if (pct > 0.01f) {
        float fw = w * pct;
        if (fw < h) fw = h;
        DrawRoundedRect(x, y, fw, h, h * 0.5f, fillCol);
    }
}

static void DrawToggleSwitch(float x, float y, bool on) {
    DrawRoundedRect(x, y, 48.0f, 24.0f, 12.0f, on ? FenixTheme::COLOR_SUCCESS : 0xFF2B3548);
    float kx = on ? (x + 27.0f) : (x + 3.0f);
    DrawRoundedRect(kx, y + 3.0f, 18.0f, 18.0f, 9.0f, 0xFFFFFFFF);
}

static void DrawActionPill(float x, float y, float w, float h, FenixFont::XboxButton::Value btn,
                           const std::string& label, bool primary, bool focused) {
    float r = h * 0.5f;
    if (primary) {
        DrawRoundedRect(x, y, w, h, r, focused ? FenixTheme::COLOR_ACCENT_FENIX : 0xCCBF5220);
    } else {
        DrawRoundedRect(x, y, w, h, r, focused ? FenixTheme::COLOR_SURFACE_FOCUS : FenixTheme::COLOR_SURFACE_ALT);
        DrawRoundedRing(x, y, w, h, r, 1.0f, focused ? FenixTheme::COLOR_FOCUS : FenixTheme::COLOR_BORDER_SUBTLE);
    }
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(x + 24.0f, y + h * 0.5f, 12.0f, btn);
    g_fonts.DrawText(x + 48.0f, y + (h - 22.0f) * 0.5f, label, FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_BODY);
}

static void DrawGameTile(float x, float y, float w, float h, bool focused, IDirect3DTexture9* coverTex, bool allowWrapDetect) {
    float rad = FenixTheme::RADIUS_MD;
    if (focused) {
        // Soft drop shadow + subtle ambient blue glow
        DrawRoundedRect(x + 2.0f, y + 10.0f, w, h, rad, 0x77000000);
        DrawRoundedRect(x - 4.0f, y - 4.0f, w + 8.0f, h + 8.0f, rad + 4.0f, 0x3838BDF8);
    } else {
        DrawRoundedRect(x + 1.0f, y + 4.0f, w, h, rad, 0x44000000);
    }
    D3DCOLOR tint = focused ? 0xFFFFFFFF : 0xB8FFFFFF;
    if (coverTex) {
        float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
        D3DSURFACE_DESC desc;
        if (SUCCEEDED(coverTex->GetLevelDesc(0, &desc)) && desc.Width > 0 && desc.Height > 0) {
            float texW = static_cast<float>(desc.Width);
            float texH = static_cast<float>(desc.Height);
            float texAspect = texW / texH;
            float dstAspect = w / h;

            // Only apply XboxUnity full-DVD-wrap front-cover crop when the texture is ACTUALLY
            // a DVD wrap (aspect ~1.36..1.62 and width >= 500, e.g. 850x570 or 1800x1200)!
            // Never apply DVD-wrap crop to Steam capsules (2.14), 16:9 (1.78), portraits (0.67), or squares (1.0)!
            if (allowWrapDetect && dstAspect < 1.2f && texAspect >= 1.36f && texAspect <= 1.62f && desc.Width >= 500) {
                u0 = 0.545f; u1 = 0.985f;
                v0 = 0.145f; v1 = 0.970f;
                texW *= (u1 - u0);
                texH *= (v1 - v0);
                texAspect = texW / texH;
            }

            // Aspect-preserving center-crop ("object-fit: cover") so covers NEVER stretch or distort!
            if (texAspect > dstAspect * 1.02f) {
                float keepFrac = dstAspect / texAspect;
                float uSpan = (u1 - u0);
                float trim = uSpan * (1.0f - keepFrac) * 0.5f;
                u0 += trim;
                u1 -= trim;
            } else if (texAspect < dstAspect * 0.98f) {
                float keepFrac = texAspect / dstAspect;
                float vSpan = (v1 - v0);
                // Slight upper bias (0.35 top / 0.65 bottom) so faces & game titles stay framed!
                float totalTrim = vSpan * (1.0f - keepFrac);
                v0 += totalTrim * 0.35f;
                v1 -= totalTrim * 0.65f;
            }
        }
        DrawRoundedTexturedRect(x, y, w, h, rad, coverTex, u0, v0, u1, v1, tint);
    } else {
        DrawRoundedRect(x, y, w, h, rad, focused ? FenixTheme::COLOR_SURFACE_FOCUS : FenixTheme::COLOR_SURFACE);
        DrawRoundedRing(x, y, w, h, rad, 1.0f, FenixTheme::COLOR_BORDER_SUBTLE);
    }
    if (focused) {
        DrawRoundedRing(x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, rad + 1.0f, 2.0f, FenixTheme::COLOR_FOCUS);
        DrawFocusBarBottom(x + 16.0f, y + h + 8.0f, w - 32.0f);
    }
}

static void DrawCategoryFallbackBackdrop(bool isEmulatorsTab) {
    if (isEmulatorsTab) {
        // Rich retro-modern purple/blue atmospheric fallback for Emulators (zero empty black screen!)
        DrawRectGradient(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xFF15102B, 0xFF0A0C12);
        DrawRectHGradient(FenixTheme::SCREEN_W * 0.35f, 0.0f, FenixTheme::SCREEN_W * 0.65f, FenixTheme::SCREEN_H, 0x0015102B, 0x4438BDF8);
        DrawRectGradient(FenixTheme::SCREEN_W * 0.45f, 0.0f, FenixTheme::SCREEN_W * 0.55f, 360.0f, 0x387C3AED, 0x0015102B);

        // Subtle geometric retro pixel-grid motif on the right half
        const float startX = 760.0f;
        const float startY = 86.0f;
        const float cell = 38.0f;
        const float gap  = 12.0f;
        for (int r = 0; r < 6; ++r) {
            for (int c = 0; c < 9; ++c) {
                int pattern = (r * 7 + c * 5) % 11;
                if (pattern == 0 || pattern == 3 || pattern == 6) {
                    D3DCOLOR col = (pattern == 0) ? 0x1E7C3AED : ((pattern == 3) ? 0x1C38BDF8 : 0x14FFFFFF);
                    DrawRoundedRect(startX + c * (cell + gap), startY + r * (cell + gap), cell, cell, 6.0f, col);
                }
            }
        }
    } else {
        // Subtle warm obsidian fallback when a game has no backdrop yet
        DrawRectGradient(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xFF121622, FenixTheme::COLOR_BG_BASE);
        DrawRectHGradient(FenixTheme::SCREEN_W * 0.40f, 0.0f, FenixTheme::SCREEN_W * 0.60f, FenixTheme::SCREEN_H, 0x00121622, 0x26FF6B2B);
    }
}

static void DrawEmptyState(float x, float y, float w, float h, const std::string& title, const std::string& hint) {
    float cy = y + h * 0.42f;
    g_fonts.DrawText(x + 28.0f, cy, title, FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_SUBTITLE);
    if (!hint.empty()) {
        g_fonts.DrawText(x + 28.0f, cy + 34.0f, hint, FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_SM);
    }
}

static D3DCOLOR TempColor(float tempC) {
    if (tempC >= 76.0f) return FenixTheme::COLOR_DANGER;
    if (tempC >= 70.0f) return FenixTheme::COLOR_WARNING;
    return FenixTheme::COLOR_SUCCESS;
}

static void DrawScreenHeader(const char* title, const std::string& subtitle,
                             const char* statusPill = NULL, D3DCOLOR statusCol = 0) {
    // Clean matte obsidian background with a very subtle top ambient lift
    DrawRectGradient(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xFF0E121A, FenixTheme::COLOR_BG_BASE);
    DrawRect(FenixTheme::MARGIN_X, FenixTheme::HEADER_H, FenixTheme::SCREEN_W - FenixTheme::MARGIN_X * 2.0f, 1.0f, FenixTheme::COLOR_DIVIDER);

    g_fonts.DrawText(FenixTheme::MARGIN_X, 20.0f, title, FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_TITLE);
    if (!subtitle.empty()) {
        g_fonts.DrawText(FenixTheme::MARGIN_X, 54.0f, subtitle, FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_SM);
    }

    float rightEdge = FenixTheme::SCREEN_W - FenixTheme::MARGIN_X;
    IDirect3DTexture9* wm = TryLoadCachedFile("game:\\Assets\\f3nix_wordmark.png");
    if (wm) {
        DrawTexturedRect(rightEdge - 112.0f, 24.0f, 112.0f, 30.0f, wm);
        rightEdge -= 130.0f;
    }
    if (statusPill && statusPill[0] != '\0') {
        DrawBadge(rightEdge - 110.0f, 26.0f, 110.0f, 26.0f, statusPill, statusCol, 0xFFFFFFFF);
    }
}

static std::string TruncateText(const std::string& s, std::size_t maxLen) {
    if (s.size() <= maxLen) return s;
    if (maxLen <= 3) return s.substr(0, maxLen);
    return s.substr(0, maxLen - 3) + "...";
}

// ============================================================================
// Artwork & Friendly Path Helpers
// ============================================================================

static std::string ResolveArtId(const FenixScanner::GameEntry& g) {
    if (!g.titleId.empty()) return g.titleId;
    uint32_t h = 2166136261u;
    for (std::size_t i = 0; i < g.title.size(); ++i) {
        h ^= static_cast<unsigned char>(g.title[i]);
        h *= 16777619u;
    }
    char buf[16];
    std::sprintf(buf, "%08X", h);
    return std::string(buf);
}

static std::string ResolveEmulatorArtPath(const std::string& idOrName, bool isBg = false) {
    std::string low = idOrName;
    for (std::size_t i = 0; i < low.size(); ++i) {
        if (low[i] >= 'A' && low[i] <= 'Z') low[i] = static_cast<char>(low[i] - 'A' + 'a');
    }
    const char* pfx = isBg ? "game:\\Assets\\emulators\\bg_" : "game:\\Assets\\emulators\\emu_";
    if (low.find("orbita") != std::string::npos) return std::string(pfx) + "orbita.jpg";
    if (low.find("snes") != std::string::npos) return std::string(pfx) + "snes360.jpg";
    if (low.find("pcsx") != std::string::npos || low.find("ps1") != std::string::npos || low.find("psx") != std::string::npos) return std::string(pfx) + "pcsxr.jpg";
    if (low.find("retroarch") != std::string::npos) return std::string(pfx) + "retroarch.jpg";
    if (low.find("fba") != std::string::npos || low.find("arcade") != std::string::npos) return std::string(pfx) + "fbanext.jpg";
    if (low.find("genesis") != std::string::npos || low.find("mega") != std::string::npos) return std::string(pfx) + "genesis.jpg";
    if (low.find("fce") != std::string::npos || low.find("nes") != std::string::npos) return std::string(pfx) + "fce360.jpg";
    if (low.find("vba") != std::string::npos || low.find("gba") != std::string::npos) return std::string(pfx) + "vba360.jpg";
    if (low.find("mupen") != std::string::npos || low.find("n64") != std::string::npos) return std::string(pfx) + "mupen64.jpg";
    if (low.find("ppsspp") != std::string::npos || low.find("psp") != std::string::npos) return std::string(pfx) + "ppsspp.jpg";
    if (low.find("scumm") != std::string::npos) return std::string(pfx) + "scummvm.jpg";
    if (low.find("dosbox") != std::string::npos || low.find("dos") != std::string::npos) return std::string(pfx) + "dosbox.jpg";
    return "";
}

static IDirect3DTexture9* ResolveGameArtwork(const FenixScanner::GameEntry& g, bool preferBg, bool* outIsWrapCover = NULL) {
    if (outIsWrapCover) *outIsWrapCover = false;
    std::string artId = ResolveArtId(g);
    bool isEmuOrApp = (g.type == FenixScanner::GameType::Emulator || g.type == FenixScanner::GameType::Homebrew);
    if (preferBg) {
        // For emulator ROMs, check the ROM's own HD wallpaper FIRST before falling back to emulator art!
        if (!g.bgPath.empty() && g.bgPath.find("Covers\\") == std::string::npos) {
            IDirect3DTexture9* t = TryLoadCachedFile(g.bgPath);
            if (t) return t;
        }
        if (!artId.empty()) {
            IDirect3DTexture9* t = TryLoadCachedFile("game:\\Assets\\Backdrops\\" + artId + ".jpg");
            if (t) return t;
        }
        if (isEmuOrApp) {
            std::string emuBg = ResolveEmulatorArtPath(g.isRomEntry ? g.subtitle : g.title, true);
            if (!emuBg.empty()) {
                IDirect3DTexture9* t = TryLoadCachedFile(emuBg);
                if (t) return t;
            }
        }
        return NULL;
    }
    if (!g.coverPath.empty()) {
        IDirect3DTexture9* t = TryLoadCachedFile(g.coverPath);
        if (t) {
            if (outIsWrapCover && g.coverPath.find("Covers\\") != std::string::npos) *outIsWrapCover = true;
            return t;
        }
    }
    if (!artId.empty()) {
        IDirect3DTexture9* t = TryLoadCachedFile("game:\\Assets\\Covers\\" + artId + ".jpg");
        if (t) {
            if (outIsWrapCover && !g.titleId.empty()) *outIsWrapCover = true;
            return t;
        }
    }
    if (isEmuOrApp) {
        std::string emuArt = ResolveEmulatorArtPath(g.isRomEntry ? g.subtitle : g.title, false);
        if (!emuArt.empty()) {
            IDirect3DTexture9* t = TryLoadCachedFile(emuArt);
            if (t) return t;
        }
    }
    if (!preferBg && !g.embeddedIconPng.empty()) {
        return g_textures.GetOrLoadFromMemory(artId.empty() ? g.title : artId, g.embeddedIconPng);
    }
    return NULL;
}

static std::string FriendlyDriveLabel(int idx) {
    if (idx == 0) return FenixI18n::Tr(FenixI18n::Key::DriveInternal);
    if (idx == 1) return FenixI18n::Tr(FenixI18n::Key::DriveUsb0);
    return FenixI18n::Tr(FenixI18n::Key::DriveCompat);
}

static std::string BuildFriendlyBreadcrumb(const std::string& rawPath, int activeDriveIdx) {
    std::string rootName = FriendlyDriveLabel(activeDriveIdx);
    if (rawPath.empty()) return rootName;

    std::string rest = rawPath;
    if (rest.size() >= 6 && (rest.substr(0, 6) == "Hdd1:\\" || rest.substr(0, 6) == "Usb0:\\" || rest.substr(0, 6) == "HddX:\\")) {
        if (rest.substr(0, 5) == "Hdd1:") rootName = FenixI18n::Tr(FenixI18n::Key::DriveInternal);
        else if (rest.substr(0, 5) == "Usb0:") rootName = FenixI18n::Tr(FenixI18n::Key::DriveUsb0);
        else if (rest.substr(0, 5) == "HddX:") rootName = FenixI18n::Tr(FenixI18n::Key::DriveCompat);
        rest = rest.substr(6);
    }
    if (rest.empty()) return rootName;

    std::string out = rootName;
    std::size_t pos = 0;
    while (pos < rest.size()) {
        std::size_t next = rest.find('\\', pos);
        std::string part = (next == std::string::npos) ? rest.substr(pos) : rest.substr(pos, next - pos);
        if (!part.empty()) {
            out += "  >  " + part;
        }
        if (next == std::string::npos) break;
        pos = next + 1;
    }
    return TruncateText(out, 68);
}

static bool EndsWithIgnoreCase(const std::string& s, const char* suffix) {
    std::size_t slen = std::strlen(suffix);
    if (s.size() < slen) return false;
    std::size_t off = s.size() - slen;
    for (std::size_t i = 0; i < slen; ++i) {
        char a = s[off + i];
        char b = suffix[i];
        if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
        if (a != b) return false;
    }
    return true;
}

static void ClassifyFileItem(const FenixFileManager::FileItem& item, const char*& outTag, D3DCOLOR& outCol, const char*& outTypeName) {
    if (item.isDirectory) {
        outTag = "DIR";
        outCol = 0xFF0284C7;
        outTypeName = FenixI18n::Tr(FenixI18n::Key::FmTypeFolder);
    } else if (EndsWithIgnoreCase(item.name, ".xex")) {
        outTag = "XEX";
        outCol = FenixTheme::COLOR_ACCENT_DARK;
        outTypeName = FenixI18n::Tr(FenixI18n::Key::FmTypeGame);
    } else if (EndsWithIgnoreCase(item.name, ".png") || EndsWithIgnoreCase(item.name, ".jpg") || EndsWithIgnoreCase(item.name, ".dds")) {
        outTag = "IMG";
        outCol = 0xFF15803D;
        outTypeName = FenixI18n::Tr(FenixI18n::Key::FmTypeFile);
    } else if (EndsWithIgnoreCase(item.name, ".ini") || EndsWithIgnoreCase(item.name, ".txt") || EndsWithIgnoreCase(item.name, ".xml")) {
        outTag = "CFG";
        outCol = 0xFF6D28D9;
        outTypeName = FenixI18n::Tr(FenixI18n::Key::FmTypeFile);
    } else {
        outTag = "ARQ";
        outCol = 0xFF334155;
        outTypeName = FenixI18n::Tr(FenixI18n::Key::FmTypeFile);
    }
}

// ============================================================================
// Screen 1: File Manager (3-Column TV Redesign)
// ============================================================================

static void RenderFileManagerScreen(const AppState& state) {
    const FileManagerState& fm = state.fileManager;
    std::string breadcrumb = BuildFriendlyBreadcrumb(fm.currentPath, fm.activeDriveIndex);
    DrawScreenHeader(FenixI18n::Tr(FenixI18n::Key::ScreenFileManager), breadcrumb);

    const float px = FenixTheme::MARGIN_X;
    const float py = 102.0f;
    const float panelH = 516.0f;
    const float col1W = 224.0f;
    const float col2X = px + col1W + 16.0f;
    const float col2W = 602.0f;
    const float col3X = col2X + col2W + 16.0f;
    const float col3W = FenixTheme::SCREEN_W - col3X - px;

    // --- Column 1: Drives & Storage Health ---
    DrawPanel(px, py, col1W, panelH, false, FenixTheme::RADIUS_MD);
    g_fonts.DrawText(px + 18.0f, py + 16.0f, "Unidades", FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_SM);
    for (int d = 0; d < 3; ++d) {
        float dy = py + 50.0f + d * 52.0f;
        bool active = (d == fm.activeDriveIndex);
        if (active) {
            DrawRoundedRect(px + 10.0f, dy, col1W - 20.0f, 44.0f, FenixTheme::RADIUS_SM, FenixTheme::COLOR_SURFACE_FOCUS);
            DrawFocusBarLeft(px + 10.0f, dy + 8.0f, 28.0f);
        }
        g_fonts.DrawText(px + 24.0f, dy + 11.0f, FriendlyDriveLabel(d),
                         active ? FenixTheme::COLOR_TEXT_PRIMARY : FenixTheme::COLOR_TEXT_SECONDARY,
                         FenixTheme::FONT_BODY);
    }

    // Free space indicator at bottom of left column
    DrawRect(px + 16.0f, py + panelH - 118.0f, col1W - 32.0f, 1.0f, FenixTheme::COLOR_DIVIDER);
    g_fonts.DrawText(px + 18.0f, py + panelH - 102.0f, FenixI18n::Tr(FenixI18n::Key::FmFreeSpace),
                     FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_SM);
    if (fm.driveTotalBytes > 0) {
        float usedPct = 1.0f - (static_cast<float>(fm.driveFreeBytes) / static_cast<float>(fm.driveTotalBytes));
        D3DCOLOR barCol = (usedPct > 0.88f) ? FenixTheme::COLOR_WARNING : FenixTheme::COLOR_FOCUS;
        DrawProgressBar(px + 18.0f, py + panelH - 68.0f, col1W - 36.0f, 10.0f, usedPct, barCol);
        std::string spaceStr = FenixFileManager::FormatByteSize(fm.driveFreeBytes) + " / " +
                               FenixFileManager::FormatByteSize(fm.driveTotalBytes);
        g_fonts.DrawText(px + 18.0f, py + panelH - 46.0f, spaceStr, FenixTheme::COLOR_TEXT_PRIMARY, 0.78f);
    } else {
        g_fonts.DrawText(px + 18.0f, py + panelH - 64.0f, "--", FenixTheme::COLOR_TEXT_MUTED, FenixTheme::FONT_BODY);
    }

    // --- Column 2: Files & Folders List ---
    DrawPanel(col2X, py, col2W, panelH, false, FenixTheme::RADIUS_MD);
    g_fonts.DrawText(col2X + 20.0f, py + 16.0f, "Nome", FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_SM);
    g_fonts.DrawText(col2X + col2W - 112.0f, py + 16.0f, "Tamanho", FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_SM);
    DrawRect(col2X + 14.0f, py + 44.0f, col2W - 28.0f, 1.0f, FenixTheme::COLOR_DIVIDER);

    int total = static_cast<int>(fm.items.size());
    if (total == 0) {
        DrawEmptyState(col2X, py + 44.0f, col2W, panelH - 44.0f,
                       FenixI18n::Tr(FenixI18n::Key::FmEmptyFolder), "");
    } else {
        const float rowH = 46.0f;
        for (int row = 0; row < 10; ++row) {
            int idx = fm.scrollOffset + row;
            if (idx >= total) break;
            const FenixFileManager::FileItem& item = fm.items[idx];
            float ry = py + 52.0f + row * rowH;
            bool focused = (idx == fm.selectedIndex);

            if (focused) {
                DrawRoundedRect(col2X + 10.0f, ry, col2W - 20.0f, rowH - 4.0f, FenixTheme::RADIUS_SM, FenixTheme::COLOR_SURFACE_FOCUS);
                DrawFocusBarLeft(col2X + 10.0f, ry + 7.0f, rowH - 18.0f);
            }

            const char* tag = "ARQ";
            D3DCOLOR tagCol = 0xFF334155;
            const char* typeName = "";
            ClassifyFileItem(item, tag, tagCol, typeName);
            DrawBadge(col2X + 22.0f, ry + 9.0f, 52.0f, 24.0f, tag, tagCol, 0xFFFFFFFF);

            std::string displayName = TruncateText(item.name, 30);
            g_fonts.DrawText(col2X + 86.0f, ry + 10.0f, displayName,
                             focused ? FenixTheme::COLOR_TEXT_PRIMARY : FenixTheme::COLOR_TEXT_SECONDARY,
                             FenixTheme::FONT_BODY);

            std::string sizeStr = item.isDirectory ? FenixI18n::Tr(FenixI18n::Key::FmTypeFolder)
                                                   : FenixFileManager::FormatByteSize(item.sizeBytes);
            g_fonts.DrawText(col2X + col2W - 112.0f, ry + 11.0f, sizeStr,
                             focused ? FenixTheme::COLOR_TEXT_PRIMARY : FenixTheme::COLOR_TEXT_MUTED,
                             FenixTheme::FONT_SM);
        }
    }

    // --- Column 3: Contextual Selected Item Inspector ---
    DrawPanel(col3X, py, col3W, panelH, false, FenixTheme::RADIUS_MD);
    g_fonts.DrawText(col3X + 20.0f, py + 16.0f, FenixI18n::Tr(FenixI18n::Key::FmSelected),
                     FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_SM);
    DrawRect(col3X + 16.0f, py + 44.0f, col3W - 32.0f, 1.0f, FenixTheme::COLOR_DIVIDER);

    if (total > 0 && fm.selectedIndex < total) {
        const FenixFileManager::FileItem& sel = fm.items[fm.selectedIndex];
        const char* tag = "ARQ";
        D3DCOLOR tagCol = 0xFF334155;
        const char* typeName = "";
        ClassifyFileItem(sel, tag, tagCol, typeName);

        DrawBadge(col3X + 20.0f, py + 62.0f, 88.0f, 26.0f, typeName, tagCol, 0xFFFFFFFF);
        g_fonts.DrawText(col3X + 20.0f, py + 102.0f, TruncateText(sel.name, 22),
                         FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_SUBTITLE);

        if (!sel.isDirectory) {
            g_fonts.DrawText(col3X + 20.0f, py + 146.0f,
                             "Tamanho: " + FenixFileManager::FormatByteSize(sel.sizeBytes),
                             FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_SM);
        }

        if (state.settings.advancedMode) {
            g_fonts.DrawText(col3X + 20.0f, py + 182.0f, TruncateText(sel.fullPath, 30),
                             FenixTheme::COLOR_TEXT_MUTED, 0.74f);
        }

        if (!fm.clipboardName.empty()) {
            DrawRoundedRect(col3X + 18.0f, py + 230.0f, col3W - 36.0f, 54.0f, FenixTheme::RADIUS_SM, FenixTheme::COLOR_SURFACE_ALT);
            g_fonts.DrawText(col3X + 30.0f, py + 238.0f, "Area de transferencia:", FenixTheme::COLOR_FOCUS, 0.74f);
            g_fonts.DrawText(col3X + 30.0f, py + 258.0f, TruncateText(fm.clipboardName, 24), FenixTheme::COLOR_TEXT_PRIMARY, 0.80f);
        }

        bool isXex = !sel.isDirectory && EndsWithIgnoreCase(sel.name, ".xex");
        const char* primaryLbl = isXex ? FenixI18n::Tr(FenixI18n::Key::FmLaunchXex)
                                       : FenixI18n::Tr(FenixI18n::Key::FmOpen);
        DrawActionPill(col3X + 20.0f, py + panelH - 134.0f, col3W - 40.0f, 44.0f,
                       FenixFont::XboxButton::A, primaryLbl, true, true);
        DrawActionPill(col3X + 20.0f, py + panelH - 76.0f, col3W - 40.0f, 44.0f,
                       FenixFont::XboxButton::X, FenixI18n::Tr(FenixI18n::Key::FmCopy), false, false);
    }

    if (!fm.statusMessage.empty()) {
        g_fonts.DrawText(px, 630.0f, TruncateText(fm.statusMessage, 80), FenixTheme::COLOR_SUCCESS, FenixTheme::FONT_SM);
    }

    // Footer Command Hints
    float fy = FenixTheme::FOOTER_BAR_Y;
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 14.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::A);
    g_fonts.DrawText(px + 34.0f, fy, FenixI18n::Tr(FenixI18n::Key::FmOpen), FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_BODY);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 146.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::X);
    g_fonts.DrawText(px + 166.0f, fy, FenixI18n::Tr(FenixI18n::Key::FmCopy), FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 286.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::Y);
    g_fonts.DrawText(px + 306.0f, fy, FenixI18n::Tr(FenixI18n::Key::FmPaste), FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 416.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::B);
    g_fonts.DrawText(px + 436.0f, fy, FenixI18n::Tr(FenixI18n::Key::BtnBack), FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);
    g_fonts.DrawText(px + 560.0f, fy, std::string("[LB/RB] ") + FenixI18n::Tr(FenixI18n::Key::FmSwitchDrive),
                     FenixTheme::COLOR_TEXT_MUTED, FenixTheme::FONT_SM);
    g_fonts.DrawText(px + 840.0f, fy, std::string("[BACK x2] ") + FenixI18n::Tr(FenixI18n::Key::FmDelete),
                     FenixTheme::COLOR_DANGER, FenixTheme::FONT_SM);
}

// ============================================================================
// Screen 2: Cloud Browser (Header Status + Contextual Inspector)
// ============================================================================

static void RenderCloudBrowserScreen(const AppState& state) {
    const CloudBrowserState& cb = state.cloudBrowser;
    std::string sub = cb.welcomeMode
        ? "Conecte sua propria nuvem pessoal ao Xbox 360"
        : (cb.setupMode
            ? "Configure endereco, porta e chave da sua nuvem"
            : (state.settings.advancedMode
                ? (state.settings.cloudHost + "  >  " + cb.currentPath)
                : (std::string(FenixI18n::Tr(FenixI18n::Key::CloudPersonalDrive)) + "  >  " + cb.currentPath)));
    DrawScreenHeader(FenixI18n::Tr(FenixI18n::Key::ScreenCloudBrowser), sub,
                     (!cb.welcomeMode && cb.online) ? FenixI18n::Tr(FenixI18n::Key::SetOnline) : NULL,
                     FenixTheme::COLOR_SUCCESS);

    float px = FenixTheme::MARGIN_X;
    float pw = FenixTheme::SCREEN_W - px * 2.0f;
    float py = 102.0f;
    float leftW = 716.0f;
    float rightX = px + leftW + 20.0f;
    float rightW = FenixTheme::SCREEN_W - rightX - px;
    float panelH = 516.0f;

    if (cb.pairingMode) {
        DrawPanel(px, py, pw, panelH, true, FenixTheme::RADIUS_LG);
        DrawBadge(px + 32.0f, py + 28.0f, 190.0f, 26.0f, "CONECTAR SUA NUVEM", 0xFF1E293B, FenixTheme::COLOR_FOCUS);
        g_fonts.DrawText(px + 32.0f, py + 72.0f, "Pareamento Google Drive & OneDrive",
                         FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_TITLE);
        g_fonts.DrawText(px + 32.0f, py + 118.0f, "1. Abra no celular ou PC:  " + (cb.pairUrl.empty() ? std::string("https://api.f3nix.cloud/pair") : cb.pairUrl),
                         FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);
        g_fonts.DrawText(px + 32.0f, py + 150.0f, "2. Digite o codigo abaixo e faca login na SUA conta Google Drive ou OneDrive:",
                         FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);

        float codeW = 360.0f, codeH = 96.0f;
        float codeX = px + (pw - codeW) * 0.5f;
        float codeY = py + 206.0f;
        DrawRoundedRect(codeX, codeY, codeW, codeH, FenixTheme::RADIUS_LG, 0xFF0F172A);
        DrawRoundedRing(codeX, codeY, codeW, codeH, FenixTheme::RADIUS_LG, 2.0f, FenixTheme::COLOR_ACCENT_FENIX);
        g_fonts.DrawText(codeX + 86.0f, codeY + 26.0f, cb.pairCode.empty() ? "FNX-...." : cb.pairCode,
                         FenixTheme::COLOR_TEXT_PRIMARY, 1.85f);

        g_fonts.DrawText(px + 32.0f, py + 332.0f,
                         cb.statusMessage.empty() ? "Aguardando autenticacao no celular/PC..." : TruncateText(cb.statusMessage, 82),
                         FenixTheme::COLOR_FOCUS, FenixTheme::FONT_BODY);
        g_fonts.DrawText(px + 32.0f, py + 366.0f,
                         "Seus arquivos sao 100% privados e suportam extracao automatica de .zip, .7z e .rar.",
                         FenixTheme::COLOR_TEXT_MUTED, FenixTheme::FONT_SM);

        DrawActionPill(px + 32.0f, py + panelH - 76.0f, 224.0f, 44.0f,
                       FenixFont::XboxButton::A, "Verificar Agora", true, true);
        DrawActionPill(px + 274.0f, py + panelH - 76.0f, 220.0f, 44.0f,
                       FenixFont::XboxButton::X, "Configurar Manual", false, false);
        DrawActionPill(px + 512.0f, py + panelH - 76.0f, 160.0f, 44.0f,
                       FenixFont::XboxButton::B, "Cancelar", false, false);
        return;
    }

    if (cb.welcomeMode) {
        // Welcome & QR Code Onboarding (clean first-time experience, never exposes internal server)
        DrawPanel(px, py, leftW, panelH, false, FenixTheme::RADIUS_LG);
        DrawBadge(px + 28.0f, py + 26.0f, 146.0f, 26.0f, "NUVEM PESSOAL", 0xFF1E293B, FenixTheme::COLOR_FOCUS);
        g_fonts.DrawText(px + 28.0f, py + 68.0f, "Bem-vindo ao F3NIX Cloud",
                         FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_TITLE);
        g_fonts.DrawText(px + 28.0f, py + 114.0f, "Conecte seu proprio PC, NAS ou servidor privado para baixar",
                         FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);
        g_fonts.DrawText(px + 28.0f, py + 142.0f, "jogos, sincronizar saves e enviar arquivos direto para o console.",
                         FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);

        DrawRect(px + 28.0f, py + 188.0f, leftW - 56.0f, 1.0f, FenixTheme::COLOR_DIVIDER);

        DrawBadge(px + 28.0f, py + 210.0f, 32.0f, 26.0f, "1", FenixTheme::COLOR_ACCENT_FENIX);
        g_fonts.DrawText(px + 74.0f, py + 213.0f, "Aponte a camera do celular para o QR Code ao lado",
                         FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_BODY);

        DrawBadge(px + 28.0f, py + 256.0f, 32.0f, 26.0f, "2", 0xFF0284C7);
        g_fonts.DrawText(px + 74.0f, py + 259.0f, "Siga o guia rapido em f3nix.cloud para conectar sua nuvem",
                         FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_BODY);

        DrawBadge(px + 28.0f, py + 302.0f, 32.0f, 26.0f, "3", 0xFF1E293B);
        g_fonts.DrawText(px + 74.0f, py + 305.0f, "Ou configure manualmente agora mesmo pelo controle",
                         FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_BODY);

        if (!cb.statusMessage.empty()) {
            g_fonts.DrawText(px + 28.0f, py + 360.0f, TruncateText(cb.statusMessage, 60),
                             FenixTheme::COLOR_WARNING, FenixTheme::FONT_SM);
        }

        DrawActionPill(px + 28.0f, py + panelH - 80.0f, 268.0f, 46.0f,
                       FenixFont::XboxButton::A, "Conectar Minha Nuvem", true, true);
        DrawActionPill(px + 314.0f, py + panelH - 80.0f, 268.0f, 46.0f,
                       FenixFont::XboxButton::X, "Configurar Manualmente", false, false);

        // Right Pane: Crisp Scannable QR Code Card
        DrawPanel(rightX, py, rightW, panelH, false, FenixTheme::RADIUS_LG);
        g_fonts.DrawText(rightX + 34.0f, py + 28.0f, "Autenticar pelo Celular",
                         FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_SUBTITLE);
        g_fonts.DrawText(rightX + 34.0f, py + 62.0f, "Escaneie o codigo abaixo:",
                         FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_SM);

        float qrBox = 246.0f;
        float qrX = rightX + (rightW - qrBox) * 0.5f;
        float qrY = py + 114.0f;
        DrawRoundedRect(qrX, qrY, qrBox, qrBox, FenixTheme::RADIUS_MD, 0xFFFFFFFF);
        IDirect3DTexture9* qrTex = TryLoadCachedFile("game:\\Assets\\icons\\cloud_qr.png");
        if (qrTex) {
            DrawTexturedRect(qrX + 12.0f, qrY + 12.0f, qrBox - 24.0f, qrBox - 24.0f, qrTex);
        } else {
            g_fonts.DrawText(qrX + 54.0f, qrY + 110.0f, "f3nix.cloud", 0xFF0A0C10, FenixTheme::FONT_SUBTITLE);
        }

        g_fonts.DrawText(qrX + 46.0f, qrY + qrBox + 26.0f, "https://f3nix.cloud",
                         FenixTheme::COLOR_FOCUS, FenixTheme::FONT_BODY);
        g_fonts.DrawText(qrX + 14.0f, qrY + qrBox + 58.0f, "Compativel com PC, NAS e VPS",
                         FenixTheme::COLOR_TEXT_MUTED, 0.78f);

        float fy = FenixTheme::FOOTER_BAR_Y;
        SetColorPipeline();
        g_fonts.DrawXboxButtonGlyph(px + 14.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::A);
        g_fonts.DrawText(px + 34.0f, fy, "Conectar", FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_BODY);
        SetColorPipeline();
        g_fonts.DrawXboxButtonGlyph(px + 174.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::X);
        g_fonts.DrawText(px + 194.0f, fy, "Configurar Manualmente", FenixTheme::COLOR_FOCUS, FenixTheme::FONT_BODY);
        SetColorPipeline();
        g_fonts.DrawXboxButtonGlyph(px + 444.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::B);
        g_fonts.DrawText(px + 464.0f, fy, FenixI18n::Tr(FenixI18n::Key::BtnBack), FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);
        return;
    }

    if (cb.setupMode) {
        // Left Pane: Connect Your Own Cloud Form (interactive via Xbox Virtual Keyboard)
        DrawPanel(px, py, leftW, panelH, false, FenixTheme::RADIUS_MD);
        g_fonts.DrawText(px + 24.0f, py + 20.0f, "Conectar Sua Propria Nuvem",
                         FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_SUBTITLE);
        DrawRect(px + 24.0f, py + 54.0f, leftW - 48.0f, 1.0f, FenixTheme::COLOR_DIVIDER);

        char portBuf[16];
        F3NIX_SNPRINTF(portBuf, sizeof(portBuf), "%d", state.settings.cloudPort);
        std::string hostVal = state.settings.cloudHost.empty() ? "(Nao configurado)" : state.settings.cloudHost;
        std::string tokenVal = state.settings.cloudToken.empty() ? "(Opcional / Sem senha)" : "************";

        const char* fieldTitles[5] = {
            "Endereco do Servidor (IP ou Dominio)",
            "Porta de Conexao",
            "Chave / Token de Acesso",
            "Conectar e Testar Agora",
            "Desconectar Nuvem"
        };
        std::string fieldVals[5] = {
            hostVal,
            std::string(portBuf),
            tokenVal,
            "Salvar e Abrir",
            state.settings.cloudEnabled ? "Desativar" : "Desativada"
        };

        for (int i = 0; i < 5; ++i) {
            float ry = py + 72.0f + i * 74.0f;
            bool focused = (i == cb.setupCursor);
            D3DCOLOR bg = FenixTheme::COLOR_SURFACE_ALT;
            if (focused) {
                if (i == 3) bg = FenixTheme::COLOR_ACCENT_FENIX;
                else if (i == 4) bg = FenixTheme::COLOR_DANGER;
                else bg = FenixTheme::COLOR_SURFACE_FOCUS;
            }
            DrawRoundedRect(px + 24.0f, ry, leftW - 48.0f, 62.0f, FenixTheme::RADIUS_SM, bg);
            if (focused && i < 3) {
                DrawFocusBarLeft(px + 24.0f, ry + 10.0f, 42.0f);
            }
            g_fonts.DrawText(px + 42.0f, ry + 10.0f, fieldTitles[i],
                             FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_BODY);
            g_fonts.DrawText(px + 42.0f, ry + 36.0f, TruncateText(fieldVals[i], 46),
                             (focused && i >= 3) ? 0xEEFFFFFF : (i < 3 ? FenixTheme::COLOR_FOCUS : FenixTheme::COLOR_TEXT_SECONDARY),
                             FenixTheme::FONT_SM);
        }

        if (!cb.statusMessage.empty()) {
            g_fonts.DrawText(px + 24.0f, py + panelH - 38.0f, TruncateText(cb.statusMessage, 64),
                             cb.online ? FenixTheme::COLOR_SUCCESS : FenixTheme::COLOR_WARNING, FenixTheme::FONT_SM);
        }

        // Right Pane: Simple 3-Step Guide to Connect Any Personal Cloud
        DrawPanel(rightX, py, rightW, panelH, false, FenixTheme::RADIUS_MD);
        g_fonts.DrawText(rightX + 22.0f, py + 20.0f, "Como conectar",
                         FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_SUBTITLE);
        DrawRect(rightX + 22.0f, py + 54.0f, rightW - 44.0f, 1.0f, FenixTheme::COLOR_DIVIDER);

        DrawBadge(rightX + 22.0f, py + 72.0f, 76.0f, 24.0f, "PASSO 1", 0xFF1E293B);
        g_fonts.DrawText(rightX + 22.0f, py + 104.0f, "Use seu PC, NAS ou VPS", FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_BODY);
        g_fonts.DrawText(rightX + 22.0f, py + 130.0f, "Rode o F3NIX Bridge ou servidor HTTP", FenixTheme::COLOR_TEXT_SECONDARY, 0.78f);

        DrawBadge(rightX + 22.0f, py + 174.0f, 76.0f, 24.0f, "PASSO 2", 0xFF1E293B);
        g_fonts.DrawText(rightX + 22.0f, py + 206.0f, "Informe IP/Dominio e Token", FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_BODY);
        g_fonts.DrawText(rightX + 22.0f, py + 232.0f, "Pressione A para abrir o teclado", FenixTheme::COLOR_TEXT_SECONDARY, 0.78f);

        DrawBadge(rightX + 22.0f, py + 276.0f, 76.0f, 24.0f, "PASSO 3", 0xFF1E293B);
        g_fonts.DrawText(rightX + 22.0f, py + 308.0f, "Seus jogos e saves na nuvem", FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_BODY);
        g_fonts.DrawText(rightX + 22.0f, py + 334.0f, "Baixe jogos e sincronize backups", FenixTheme::COLOR_TEXT_SECONDARY, 0.78f);

        float fy = FenixTheme::FOOTER_BAR_Y;
        SetColorPipeline();
        g_fonts.DrawXboxButtonGlyph(px + 14.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::A);
        g_fonts.DrawText(px + 34.0f, fy, "Editar / Conectar", FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_BODY);
        SetColorPipeline();
        g_fonts.DrawXboxButtonGlyph(px + 234.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::B);
        g_fonts.DrawText(px + 254.0f, fy, FenixI18n::Tr(FenixI18n::Key::BtnBack), FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);
        return;
    }

    // Left Pane: Cloud File List
    DrawPanel(px, py, leftW, panelH, false, FenixTheme::RADIUS_MD);
    if (!cb.online) {
        DrawEmptyState(px, py, leftW, panelH, FenixI18n::Tr(FenixI18n::Key::CloudOffline),
                       "Pressione X para conectar sua propria nuvem.");
    } else if (cb.entries.empty()) {
        DrawEmptyState(px, py, leftW, panelH, FenixI18n::Tr(FenixI18n::Key::CloudEmpty),
                       "Pressione X para trocar de servidor ou Y para atualizar.");
    } else {
        const float rowH = 46.0f;
        int total = static_cast<int>(cb.entries.size());
        for (int row = 0; row < 10; ++row) {
            int idx = cb.scrollOffset + row;
            if (idx >= total) break;
            const FenixCloud::RemoteEntry& e = cb.entries[idx];
            float ry = py + 16.0f + row * rowH;
            bool focused = (idx == cb.selectedIndex);
            if (focused) {
                DrawRoundedRect(px + 12.0f, ry, leftW - 24.0f, rowH - 4.0f, FenixTheme::RADIUS_SM, FenixTheme::COLOR_SURFACE_FOCUS);
                DrawFocusBarLeft(px + 12.0f, ry + 7.0f, rowH - 18.0f);
            }
            DrawBadge(px + 26.0f, ry + 9.0f, 54.0f, 24.0f, e.isDirectory ? "DIR" : "ARQ",
                      e.isDirectory ? 0xFF0284C7 : 0xFF334155, 0xFFFFFFFF);
            g_fonts.DrawText(px + 94.0f, ry + 10.0f, TruncateText(e.name, 40),
                             focused ? FenixTheme::COLOR_TEXT_PRIMARY : FenixTheme::COLOR_TEXT_SECONDARY,
                             FenixTheme::FONT_BODY);
        }
    }

    // Right Pane: Contextual Selected Item Details & Download Progress
    DrawPanel(rightX, py, rightW, panelH, false, FenixTheme::RADIUS_MD);
    g_fonts.DrawText(rightX + 20.0f, py + 18.0f, FenixI18n::Tr(FenixI18n::Key::FmSelected),
                     FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_SM);
    DrawRect(rightX + 18.0f, py + 46.0f, rightW - 36.0f, 1.0f, FenixTheme::COLOR_DIVIDER);

    if (cb.online && !cb.entries.empty() && cb.selectedIndex < static_cast<int>(cb.entries.size())) {
        const FenixCloud::RemoteEntry& sel = cb.entries[cb.selectedIndex];
        DrawBadge(rightX + 20.0f, py + 64.0f, 96.0f, 26.0f,
                  sel.isDirectory ? FenixI18n::Tr(FenixI18n::Key::FmTypeFolder)
                                  : FenixI18n::Tr(FenixI18n::Key::FmTypeFile),
                  sel.isDirectory ? 0xFF0284C7 : 0xFF334155, 0xFFFFFFFF);
        g_fonts.DrawText(rightX + 20.0f, py + 104.0f, TruncateText(sel.name, 26),
                         FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_SUBTITLE);
        if (!sel.isDirectory) {
            if (sel.sizeBytes > 0) {
                g_fonts.DrawText(rightX + 20.0f, py + 144.0f,
                                 "Tamanho: " + FenixFileManager::FormatByteSize(sel.sizeBytes),
                                 FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_SM);
            }
            g_fonts.DrawText(rightX + 20.0f, py + 174.0f, FenixI18n::Tr(FenixI18n::Key::CloudDestLabel),
                             FenixTheme::COLOR_TEXT_MUTED, FenixTheme::FONT_SM);
        }

        DrawActionPill(rightX + 20.0f, py + panelH - 134.0f, rightW - 40.0f, 44.0f,
                       FenixFont::XboxButton::A,
                       sel.isDirectory ? FenixI18n::Tr(FenixI18n::Key::FmOpen)
                                       : FenixI18n::Tr(FenixI18n::Key::CloudDownload),
                       true, true);
    }

    DrawActionPill(rightX + 20.0f, py + panelH - 76.0f, rightW - 40.0f, 44.0f,
                   FenixFont::XboxButton::X, "Configurar Nuvem", false, false);

    if (cb.downloading) {
        float barX = rightX + 20.0f;
        float barY = py + 266.0f;
        float barW = rightW - 40.0f;
        g_fonts.DrawText(barX, barY - 28.0f, TruncateText(cb.downloadName, 26), FenixTheme::COLOR_FOCUS, FenixTheme::FONT_SM);
        DrawProgressBar(barX, barY, barW, 14.0f, cb.downloadProgress, FenixTheme::COLOR_ACCENT_FENIX);
        char progBuf[48];
        F3NIX_SNPRINTF(progBuf, sizeof(progBuf), "%d%%", static_cast<int>(cb.downloadProgress * 100.0f));
        g_fonts.DrawText(barX, barY + 22.0f, progBuf, FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_SM);
    } else if (!cb.statusMessage.empty()) {
        g_fonts.DrawText(rightX + 20.0f, py + 276.0f, TruncateText(cb.statusMessage, 32),
                         cb.online ? FenixTheme::COLOR_SUCCESS : FenixTheme::COLOR_WARNING, FenixTheme::FONT_SM);
    }

    float fy = FenixTheme::FOOTER_BAR_Y;
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 14.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::A);
    g_fonts.DrawText(px + 34.0f, fy, FenixI18n::Tr(FenixI18n::Key::FmOpen), FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_BODY);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 160.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::X);
    g_fonts.DrawText(px + 180.0f, fy, "Conectar Nuvem", FenixTheme::COLOR_FOCUS, FenixTheme::FONT_BODY);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 360.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::Y);
    g_fonts.DrawText(px + 380.0f, fy, FenixI18n::Tr(FenixI18n::Key::CloudRefresh), FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 510.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::B);
    g_fonts.DrawText(px + 530.0f, fy, FenixI18n::Tr(FenixI18n::Key::BtnBack), FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);
}

// ============================================================================
// Screen 3: Stream Play (Consistent Design System)
// ============================================================================

static void RenderStreamPlayScreen(const AppState& state) {
    const StreamPlayState& sp = state.streamPlay;
    std::string sub = state.settings.advancedMode ? ("Host: " + sp.config.hostIp) : "720p 60 FPS";
    DrawScreenHeader(FenixI18n::Tr(FenixI18n::Key::ScreenStreamPlay), sub,
                     sp.connected ? FenixI18n::Tr(FenixI18n::Key::SetOnline) : NULL, FenixTheme::COLOR_SUCCESS);

    static const char* kPresets[4] = {
        "NVIDIA GeForce NOW", "Steam Big Picture", "Epic / Game Pass", "Next-Gen Emulators"
    };
    static const char* kPresetArt[4] = {
        "game:\\Assets\\stream\\geforce_now.png",
        "game:\\Assets\\stream\\steam.jpg",
        "game:\\Assets\\stream\\epic_gamepass.jpg",
        "game:\\Assets\\stream\\nextgen_emulators.png"
    };

    float cardW = 268.0f;
    float cardH = 164.0f;
    float gap = 20.0f;
    float startX = FenixTheme::MARGIN_X;
    float startY = 136.0f;

    for (int i = 0; i < 4; ++i) {
        float x = startX + i * (cardW + gap);
        bool focused = (i == sp.selectedPreset);
        IDirect3DTexture9* artTex = TryLoadCachedFile(kPresetArt[i]);
        if (artTex) {
            DrawRoundedTexturedRect(x, startY, cardW, cardH, FenixTheme::RADIUS_MD, artTex,
                                    0.0f, 0.0f, 1.0f, 1.0f, focused ? 0xFFFFFFFF : 0xB8FFFFFF);
            DrawRoundedRectGradient(x, startY + cardH * 0.45f, cardW, cardH * 0.55f, FenixTheme::RADIUS_MD, 0x000A0C10, 0xE60A0C10);
        } else {
            DrawPanel(x, startY, cardW, cardH, focused, FenixTheme::RADIUS_MD);
        }
        if (focused) DrawFocusBarBottom(x + 20.0f, startY + cardH + 8.0f, cardW - 40.0f);
        g_fonts.DrawText(x + 16.0f, startY + cardH - 36.0f, kPresets[i],
                         focused ? FenixTheme::COLOR_TEXT_PRIMARY : FenixTheme::COLOR_TEXT_SECONDARY,
                         FenixTheme::FONT_BODY);
    }

    float statusY = 344.0f;
    DrawPanel(startX, statusY, FenixTheme::SCREEN_W - startX * 2.0f, 112.0f, sp.connected, FenixTheme::RADIUS_MD);
    g_fonts.DrawText(startX + 24.0f, statusY + 26.0f, sp.statusMessage,
                     sp.connected ? FenixTheme::COLOR_SUCCESS : FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_SUBTITLE);

    float fy = FenixTheme::FOOTER_BAR_Y;
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(startX + 14.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::A);
    g_fonts.DrawText(startX + 34.0f, fy,
                     sp.connected ? FenixI18n::Tr(FenixI18n::Key::StreamDisconnect)
                                  : FenixI18n::Tr(FenixI18n::Key::StreamConnect),
                     FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_BODY);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(startX + 214.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::B);
    g_fonts.DrawText(startX + 234.0f, fy, FenixI18n::Tr(FenixI18n::Key::BtnBack), FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);
}

// ============================================================================
// Screen 4: Settings (5 Clean Categories + Console Health Dashboard)
// ============================================================================

static void DrawSettingsRow(float x, float y, float w, bool focused,
                            const std::string& title, const std::string& desc,
                            bool hasToggle, bool toggleOn, const std::string& valueText = "") {
    DrawRoundedRect(x, y, w, 68.0f, FenixTheme::RADIUS_SM,
                    focused ? FenixTheme::COLOR_SURFACE_FOCUS : FenixTheme::COLOR_SURFACE_ALT);
    if (focused) {
        DrawFocusBarLeft(x, y + 10.0f, 48.0f);
    }
    g_fonts.DrawText(x + 20.0f, y + 12.0f, title, FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_BODY);
    if (!desc.empty()) {
        g_fonts.DrawText(x + 20.0f, y + 38.0f, desc, FenixTheme::COLOR_TEXT_SECONDARY, 0.78f);
    }
    if (hasToggle) {
        DrawToggleSwitch(x + w - 68.0f, y + 22.0f, toggleOn);
    } else if (!valueText.empty()) {
        g_fonts.DrawText(x + w - 160.0f, y + 22.0f, valueText,
                         focused ? FenixTheme::COLOR_FOCUS : FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);
    }
}

static void RenderSettingsScreen(const AppState& state) {
    const SettingsScreenState& st = state.settingsScreen;
    std::string sub = state.settings.advancedMode && st.launchCfg.fileFound
        ? ("Dashlaunch: " + st.launchCfg.loadedPath)
        : "F3NIX v0.2.0-alpha";
    DrawScreenHeader(FenixI18n::Tr(FenixI18n::Key::BtnSettings), sub);

    const float sx = FenixTheme::MARGIN_X;
    const float sy = 102.0f;
    const float sw = 280.0f;
    const float sh = 516.0f;
    const float rx = sx + sw + 20.0f;
    const float rw = FenixTheme::SCREEN_W - rx - sx;

    // Left Sidebar: 5 Focused Categories
    DrawPanel(sx, sy, sw, sh, false, FenixTheme::RADIUS_MD);
    const FenixI18n::Key::Value catKeys[5] = {
        FenixI18n::Key::SetCatGeneral,
        FenixI18n::Key::SetCatHealth,
        FenixI18n::Key::SetCatLibrary,
        FenixI18n::Key::SetCatNetwork,
        FenixI18n::Key::SetCatSecurity
    };
    for (int c = 0; c < 5; ++c) {
        float cy = sy + 18.0f + c * 56.0f;
        bool active = (c == st.categoryIndex);
        if (active) {
            DrawRoundedRect(sx + 12.0f, cy, sw - 24.0f, 46.0f, FenixTheme::RADIUS_SM, FenixTheme::COLOR_SURFACE_FOCUS);
            DrawFocusBarLeft(sx + 12.0f, cy + 8.0f, 30.0f);
        }
        g_fonts.DrawText(sx + 28.0f, cy + 12.0f, FenixI18n::Tr(catKeys[c]),
                         active ? FenixTheme::COLOR_TEXT_PRIMARY : FenixTheme::COLOR_TEXT_SECONDARY,
                         FenixTheme::FONT_BODY);
    }

    // Right Pane: Active Category Content
    DrawPanel(rx, sy, rw, sh, false, FenixTheme::RADIUS_MD);
    g_fonts.DrawText(rx + 24.0f, sy + 20.0f, FenixI18n::Tr(catKeys[st.categoryIndex]),
                     FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_SUBTITLE);
    DrawRect(rx + 24.0f, sy + 54.0f, rw - 48.0f, 1.0f, FenixTheme::COLOR_DIVIDER);

    float rowX = rx + 24.0f;
    float rowW = rw - 48.0f;
    float rowY = sy + 72.0f;

    if (st.categoryIndex == 0) {
        // Geral: Idioma + Modo Avancado
        DrawSettingsRow(rowX, rowY, rowW, st.selectedIndex == 0,
                        "Idioma / Language", "Altera o idioma de todas as telas do F3NIX",
                        false, false, FenixI18n::GetLanguageLabel(FenixI18n::GetLanguage()));
        DrawSettingsRow(rowX, rowY + 80.0f, rowW, st.selectedIndex == 1,
                        FenixI18n::Tr(FenixI18n::Key::SetAdvancedMode),
                        "Exibe caminhos tecnicos, IPs, servidor e temperatura no topo",
                        true, state.settings.advancedMode);
    } else if (st.categoryIndex == 1) {
        // Saude do Console (Console Status Dashboard)
        char fanBuf[24];
        if (state.settings.fanSpeedPercent <= 0) F3NIX_SNPRINTF(fanBuf, sizeof(fanBuf), "Auto");
        else F3NIX_SNPRINTF(fanBuf, sizeof(fanBuf), "%d%%", state.settings.fanSpeedPercent);

        DrawSettingsRow(rowX, rowY, rowW, st.selectedIndex == 0,
                        "Velocidade da Ventoinha (Cooler)", "Pressione A para alternar: Auto / 60% / 70% / 80%",
                        false, false, fanBuf);

        // Temperature Gauges
        const char* mNames[3] = { "CPU", "GPU", "eDRAM" };
        float mVals[3] = { state.temps.cpu, state.temps.gpu, state.temps.edram };
        float gy = rowY + 96.0f;
        float gw = (rowW - 32.0f) / 3.0f;
        for (int i = 0; i < 3; ++i) {
            float gx = rowX + i * (gw + 16.0f);
            DrawRoundedRect(gx, gy, gw, 112.0f, FenixTheme::RADIUS_SM, FenixTheme::COLOR_SURFACE_ALT);
            g_fonts.DrawText(gx + 18.0f, gy + 16.0f, mNames[i], FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_SM);
            char vbuf[16];
            F3NIX_SNPRINTF(vbuf, sizeof(vbuf), "%.0f C", mVals[i]);
            g_fonts.DrawText(gx + 18.0f, gy + 44.0f, vbuf, TempColor(mVals[i]), FenixTheme::FONT_TITLE);
            DrawProgressBar(gx + 18.0f, gy + 86.0f, gw - 36.0f, 8.0f, mVals[i] / 95.0f, TempColor(mVals[i]));
        }

        // System Status Summary Row
        float sy2 = gy + 132.0f;
        DrawRoundedRect(rowX, sy2, rowW, 120.0f, FenixTheme::RADIUS_SM, FenixTheme::COLOR_SURFACE_ALT);
        g_fonts.DrawText(rowX + 20.0f, sy2 + 16.0f, FenixI18n::Tr(FenixI18n::Key::SetConsoleHealth),
                         FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_BODY);
        DrawBadge(rowX + 20.0f, sy2 + 56.0f, 180.0f, 28.0f,
                  state.liveblockActive ? "LiveBlock Ativo" : "LiveBlock Inativo",
                  state.liveblockActive ? FenixTheme::COLOR_SUCCESS : FenixTheme::COLOR_WARNING);
        char libBuf[48];
        F3NIX_SNPRINTF(libBuf, sizeof(libBuf), "Biblioteca: %d itens", static_cast<int>(state.games.size()));
        DrawBadge(rowX + 216.0f, sy2 + 56.0f, 190.0f, 28.0f, libBuf, 0xFF1E293B);
        DrawBadge(rowX + 422.0f, sy2 + 56.0f, 180.0f, 28.0f,
                  state.systemLink.pingPatchEnabled ? "System Link OK" : "PingPatch OFF",
                  state.systemLink.pingPatchEnabled ? FenixTheme::COLOR_SUCCESS : 0xFF334155);
    } else if (st.categoryIndex == 2) {
        // Biblioteca
        DrawSettingsRow(rowX, rowY, rowW, st.selectedIndex == 0,
                        FenixI18n::Tr(FenixI18n::Key::SetUpdateCovers),
                        "Baixa capas e planos de fundo em alta definicao ausentes", false, false, "Executar");
        DrawSettingsRow(rowX, rowY + 80.0f, rowW, st.selectedIndex == 1,
                        FenixI18n::Tr(FenixI18n::Key::SetRescanLibrary),
                        "Atualiza a lista de jogos e emuladores no HD e USB", false, false, "Executar");
        DrawSettingsRow(rowX, rowY + 160.0f, rowW, st.selectedIndex == 2,
                        FenixI18n::Tr(FenixI18n::Key::SetOpenStore),
                        "Instale emuladores, utilitarios e traduccoes em 1 clique", false, false, "Abrir");
    } else if (st.categoryIndex == 3) {
        // Rede e Cloud
        std::string ftpDesc = state.settings.advancedMode
            ? ("Porta " + std::string("21") + "  |  Usuario: " + state.settings.ftpUser)
            : "Transferencia de arquivos pela rede local";
        DrawSettingsRow(rowX, rowY, rowW, st.selectedIndex == 0,
                        "Servidor FTP", ftpDesc, true, state.settings.ftpEnabled);
        DrawSettingsRow(rowX, rowY + 80.0f, rowW, st.selectedIndex == 1,
                        "Web Control API", "Permite gerenciar o console pelo navegador na rede local",
                        true, state.settings.webApiEnabled);
        DrawSettingsRow(rowX, rowY + 160.0f, rowW, st.selectedIndex == 2,
                        "System Link / XLink Kai", state.systemLink.summary,
                        true, state.systemLink.pingPatchEnabled);
        DrawSettingsRow(rowX, rowY + 240.0f, rowW, st.selectedIndex == 3,
                        "Backup Cloud Saves", "Envia seus saves do perfil para o F3NIX Cloud",
                        false, false, "Sincronizar");
    } else {
        // Seguranca e Sobre
        DrawSettingsRow(rowX, rowY, rowW, st.selectedIndex == 0,
                        "LiveBlock (Protecao)", "Bloqueia DNS da Xbox Live automaticamente",
                        true, st.launchCfg.liveblock);
        DrawSettingsRow(rowX, rowY + 80.0f, rowW, st.selectedIndex == 1,
                        "NoUpdater", "Impede atualizacoes acidentais de sistema",
                        true, st.launchCfg.noupdater);

        float abY = rowY + 180.0f;
        DrawRoundedRect(rowX, abY, rowW, 130.0f, FenixTheme::RADIUS_SM, FenixTheme::COLOR_SURFACE_ALT);
        g_fonts.DrawText(rowX + 20.0f, abY + 18.0f, "F3NIX Dashboard  —  v0.2.0-alpha",
                         FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_SUBTITLE);
        g_fonts.DrawText(rowX + 20.0f, abY + 54.0f, "Experiencia moderna e cinematografica para Xbox 360.",
                         FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_SM);
        if (state.settings.advancedMode) {
            g_fonts.DrawText(rowX + 20.0f, abY + 86.0f,
                             st.launchCfg.fileFound ? ("launch.ini: " + st.launchCfg.loadedPath) : "launch.ini nao encontrado",
                             FenixTheme::COLOR_TEXT_MUTED, 0.78f);
        }
    }

    if (!st.statusMessage.empty()) {
        g_fonts.DrawText(sx, 630.0f, TruncateText(st.statusMessage, 84), FenixTheme::COLOR_SUCCESS, FenixTheme::FONT_SM);
    }

    float fy = FenixTheme::FOOTER_BAR_Y;
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(sx + 14.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::A);
    g_fonts.DrawText(sx + 34.0f, fy, FenixI18n::Tr(FenixI18n::Key::BtnSelect), FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_BODY);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(sx + 194.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::B);
    g_fonts.DrawText(sx + 214.0f, fy, FenixI18n::Tr(FenixI18n::Key::BtnBack), FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);
    g_fonts.DrawText(sx + 360.0f, fy, "[LB / RB] Categoria", FenixTheme::COLOR_TEXT_MUTED, FenixTheme::FONT_SM);

    // Async Service Progress / Result Modal (never freezes the console!)
    if (st.taskRunning || st.taskDone) {
        DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xCC06080C);
        float mw = 540.0f, mh = 236.0f;
        float mx = (FenixTheme::SCREEN_W - mw) * 0.5f;
        float my = (FenixTheme::SCREEN_H - mh) * 0.5f;
        DrawPanel(mx, my, mw, mh, true, FenixTheme::RADIUS_LG);

        if (st.taskRunning) {
            g_fonts.DrawText(mx + 28.0f, my + 26.0f, st.taskTitle, FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_SUBTITLE);
            g_fonts.DrawText(mx + 28.0f, my + 66.0f, TruncateText(st.taskDetail, 46), FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_SM);
            float p = st.taskProgress;
            if (p < 0.06f) p = 0.06f;
            if (p > 1.0f) p = 1.0f;
            DrawProgressBar(mx + 28.0f, my + 120.0f, mw - 56.0f, 16.0f, p, FenixTheme::COLOR_FOCUS);
            char pctBuf[32];
            F3NIX_SNPRINTF(pctBuf, sizeof(pctBuf), "%d%%", static_cast<int>(p * 100.0f));
            g_fonts.DrawText(mx + 28.0f, my + 150.0f, pctBuf, FenixTheme::COLOR_FOCUS, FenixTheme::FONT_BODY);
            g_fonts.DrawText(mx + 100.0f, my + 152.0f, "Processando em segundo plano...", FenixTheme::COLOR_TEXT_MUTED, FenixTheme::FONT_SM);
        } else {
            g_fonts.DrawText(mx + 28.0f, my + 26.0f,
                             st.taskSuccess ? "Servico concluido" : "Aviso do servico",
                             st.taskSuccess ? FenixTheme::COLOR_SUCCESS : FenixTheme::COLOR_WARNING,
                             FenixTheme::FONT_SUBTITLE);
            g_fonts.DrawText(mx + 28.0f, my + 68.0f, TruncateText(st.taskDetail, 48), FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_BODY);
            DrawActionPill(mx + 180.0f, my + 158.0f, 180.0f, 44.0f, FenixFont::XboxButton::A, "OK", true, true);
        }
    }
}

// ============================================================================
// Screen 5: Emulator Hub (Consistent Visuals)
// ============================================================================

static void RenderEmulatorHubScreen(const AppState& state) {
    const EmulatorHubState& eh = state.emulatorHub;
    DrawScreenHeader(FenixI18n::Tr(FenixI18n::Key::TabEmulators), "");

    float px = FenixTheme::MARGIN_X;
    float py = 102.0f;
    float pw = FenixTheme::SCREEN_W - px * 2.0f;
    float ph = 516.0f;
    DrawPanel(px, py, pw, ph, false, FenixTheme::RADIUS_MD);

    int total = static_cast<int>(eh.emulators.size());
    const float rowH = 46.0f;
    for (int row = 0; row < 10; ++row) {
        int idx = eh.scrollOffset + row;
        if (idx >= total) break;
        const FenixEmulators::EmulatorProfile& emu = eh.emulators[idx];
        float ry = py + 16.0f + row * rowH;
        bool focused = (idx == eh.selectedIndex);
        if (focused) {
            DrawRoundedRect(px + 12.0f, ry, pw - 24.0f, rowH - 4.0f, FenixTheme::RADIUS_SM, FenixTheme::COLOR_SURFACE_FOCUS);
            DrawFocusBarLeft(px + 12.0f, ry + 7.0f, rowH - 18.0f);
        }
        DrawBadge(px + 26.0f, ry + 9.0f, 108.0f, 24.0f,
                  emu.installed ? FenixI18n::Tr(FenixI18n::Key::StoreInstalled) : FenixI18n::Tr(FenixI18n::Key::StoreAvailable),
                  emu.installed ? FenixTheme::COLOR_SUCCESS : 0xFF334155);
        char line[160];
        F3NIX_SNPRINTF(line, sizeof(line), "%s (%s)  -  %d ROMs", emu.name.c_str(), emu.system.c_str(), emu.romCount);
        g_fonts.DrawText(px + 148.0f, ry + 10.0f, line,
                         focused ? FenixTheme::COLOR_TEXT_PRIMARY : FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);
    }

    float fy = FenixTheme::FOOTER_BAR_Y;
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 14.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::A);
    g_fonts.DrawText(px + 34.0f, fy, FenixI18n::Tr(FenixI18n::Key::BtnPlay), FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_BODY);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 164.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::B);
    g_fonts.DrawText(px + 184.0f, fy, FenixI18n::Tr(FenixI18n::Key::BtnBack), FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);
}

// ============================================================================
// Screen 6: F3NIX Store (Artwork-First + Unified Design System)
// ============================================================================

static bool IsPackageInstalledLocally(const FenixStore::StorePackage& pkg) {
    if (pkg.installDir.empty()) return false;
#ifdef _XBOX
    std::string xex = FenixStore::ResolvePackageLaunchXex(pkg);
    if (!xex.empty()) {
        DWORD xattr = GetFileAttributesA(xex.c_str());
        if (xattr != INVALID_FILE_ATTRIBUTES && !(xattr & FILE_ATTRIBUTE_DIRECTORY)) return true;
    }
    DWORD attr = GetFileAttributesA(pkg.installDir.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY));
#else
    return false;
#endif
}

static const char* StoreDestinationLabel(const FenixStore::StorePackage& pkg) {
    if (pkg.category == "Homebrew") return "Destino: Aba Games";
    if (pkg.category == "EmulatorRom" || pkg.category == "Emulator") return "Destino: Aba Emuladores";
    if (pkg.category == "Translation" || pkg.category == "Mod") return "Destino: Pasta do Jogo";
    if (pkg.installDir.find("Emuladores") != std::string::npos ||
        pkg.installDir.find("Emulators") != std::string::npos) {
        return "Destino: Aba Emuladores";
    }
    if (pkg.installDir.find("\\Games\\") != std::string::npos) {
        return "Destino: Aba Games";
    }
    return "Destino: Emuladores / Apps";
}

static void DrawWrappedText2Lines(float x, float y, const std::string& text,
                                  D3DCOLOR color, float scale, std::size_t maxPerLine, float lineStep) {
    if (text.size() <= maxPerLine) {
        g_fonts.DrawText(x, y, text, color, scale);
        return;
    }
    std::size_t split = text.rfind(' ', maxPerLine);
    if (split == std::string::npos || split < maxPerLine / 2) split = maxPerLine;
    std::string line1 = text.substr(0, split);
    std::string line2 = (split < text.size()) ? text.substr(split) : "";
    while (!line2.empty() && line2[0] == ' ') line2.erase(0, 1);
    g_fonts.DrawText(x, y, line1, color, scale);
    if (!line2.empty()) {
        g_fonts.DrawText(x, y + lineStep, TruncateText(line2, maxPerLine), color, scale);
    }
}

static IDirect3DTexture9* ResolveStorePackageArt(const FenixStore::StorePackage& pkg) {
    // 1. Translations & Mods: show the actual installed game's HD backdrop or cover!
    if (!pkg.targetTitleId.empty()) {
        IDirect3DTexture9* t = TryLoadCachedFile("game:\\Assets\\Backdrops\\" + pkg.targetTitleId + ".jpg");
        if (t) return t;
        t = TryLoadCachedFile("game:\\Assets\\Covers\\" + pkg.targetTitleId + ".jpg");
        if (t) return t;
    }
    // 2. Store homebrew / utility custom artwork (bundled or auto-downloaded from VPS)
    if (!pkg.id.empty()) {
        IDirect3DTexture9* t = TryLoadCachedFile("game:\\Assets\\store\\" + pkg.id + ".jpg");
        if (t) return t;
        t = TryLoadCachedFile("game:\\Assets\\Backdrops\\" + pkg.id + ".jpg");
        if (t) return t;
        t = TryLoadCachedFile("game:\\Assets\\Covers\\" + pkg.id + ".jpg");
        if (t) return t;
    }
    // 3. Installed Apps (Orbita & Emulators): use studio HD emulator artwork
    std::string emuArt = ResolveEmulatorArtPath(pkg.id + " " + pkg.name, false);
    if (!emuArt.empty()) {
        return TryLoadCachedFile(emuArt);
    }
    return NULL;
}

static void RenderStoreScreen(const AppState& state) {
    const StoreScreenState& ss = state.storeScreen;
    const float px = FenixTheme::MARGIN_X;
    const float pw = FenixTheme::SCREEN_W - px * 2.0f;

    // Matte obsidian Netflix/Xbox-Store dark canvas
    DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, FenixTheme::COLOR_BG_BASE);

    const FenixStore::StorePackage* activePkg = NULL;
    if (!ss.rows.empty() && ss.selectedRow < static_cast<int>(ss.rows.size())) {
        const StoreRow& curRow = ss.rows[ss.selectedRow];
        if (!curRow.items.empty() && curRow.selectedCol < static_cast<int>(curRow.items.size())) {
            activePkg = &curRow.items[curRow.selectedCol];
        }
    }

    // --- Top Cinematic Hero Showcase (y = 0..296) ---
    if (activePkg) {
        IDirect3DTexture9* heroArt = ResolveStorePackageArt(*activePkg);
        if (heroArt) {
            DrawTexturedRect(430.0f, 0.0f, 850.0f, 304.0f, heroArt);
            DrawRectHGradient(400.0f, 0.0f, 540.0f, 304.0f, 0xFF0A0C10, 0x160A0C10);
            DrawRectGradient(0.0f, 176.0f, FenixTheme::SCREEN_W, 128.0f, 0x000A0C10, 0xFF0A0C10);
            DrawRectGradient(0.0f, 0.0f, FenixTheme::SCREEN_W, 64.0f, 0xAA0A0C10, 0x000A0C10);
        }
    }

    // Top Bar
    g_fonts.DrawText(px, 18.0f, "F3NIX Store", FenixTheme::COLOR_TEXT_PRIMARY, 1.18f);
    g_fonts.DrawText(px + 158.0f, 24.0f, "100% Open Source & Gratis", FenixTheme::COLOR_TEXT_MUTED, 0.78f);
    IDirect3DTexture9* wm = TryLoadCachedFile("game:\\Assets\\f3nix_wordmark.png");
    if (wm) {
        DrawTexturedRect(FenixTheme::SCREEN_W - px - 108.0f, 18.0f, 108.0f, 29.0f, wm);
    }

    // Left Hero Metadata for Focused Item (clean, airy, single metadata line)
    if (activePkg) {
        bool installed = IsPackageInstalledLocally(*activePkg);
        const char* catLabel = activePkg->category.c_str();
        if (activePkg->category == "Homebrew") catLabel = "Game Xbox 360";
        else if (activePkg->category == "EmulatorRom") catLabel = "Game Retro";
        else if (activePkg->category == "Translation") catLabel = "Traducao PT-BR";
        else if (activePkg->category == "Mod") catLabel = "Mod / Patch";
        else if (activePkg->category == "Utility") catLabel = "Utilitario";
        else if (activePkg->category == "InstalledApp") catLabel = "Emulador / App";

        std::string metaLine = std::string(catLabel) + "  •  " +
            (activePkg->sizeLabel.empty() ? std::string("Pacote F3NIX") : activePkg->sizeLabel) +
            "  •  " + (installed ? "INSTALADO" : "GRATIS");
        g_fonts.DrawText(px, 68.0f, metaLine,
                         installed ? FenixTheme::COLOR_SUCCESS : FenixTheme::COLOR_FOCUS, 0.80f);

        g_fonts.DrawText(px, 96.0f, TruncateText(activePkg->name, 34), FenixTheme::COLOR_TEXT_PRIMARY, 1.48f);
        std::string desc = !activePkg->description.empty()
            ? activePkg->description
            : "Pacote oficial open-source do ecossistema F3NIX com instalacao em 1 clique.";
        DrawWrappedText2Lines(px, 148.0f, desc, FenixTheme::COLOR_TEXT_SECONDARY, 0.82f, 64, 22.0f);

        // Clean Hero Action Pills
        DrawRoundedRect(px, 206.0f, 152.0f, 38.0f, 19.0f, FenixTheme::COLOR_ACCENT_FENIX);
        SetColorPipeline();
        g_fonts.DrawXboxButtonGlyph(px + 20.0f, 225.0f, 10.0f, FenixFont::XboxButton::A);
        g_fonts.DrawText(px + 38.0f, 215.0f,
                         installed ? FenixI18n::Tr(FenixI18n::Key::BtnPlay) : FenixI18n::Tr(FenixI18n::Key::StoreDetails),
                         0xFFFFFFFF, 0.84f);

        DrawRoundedRect(px + 166.0f, 206.0f, 178.0f, 38.0f, 19.0f, 0xCC12161F);
        DrawRoundedRing(px + 166.0f, 206.0f, 178.0f, 38.0f, 19.0f, 1.0f, FenixTheme::COLOR_BORDER_SUBTLE);
        SetColorPipeline();
        g_fonts.DrawXboxButtonGlyph(px + 186.0f, 225.0f, 10.0f, FenixFont::XboxButton::X);
        g_fonts.DrawText(px + 204.0f, 215.0f,
                         installed ? "Atualizar" : FenixI18n::Tr(FenixI18n::Key::StoreInstall),
                         FenixTheme::COLOR_TEXT_PRIMARY, 0.84f);
    } else {
        DrawEmptyState(px, 80.0f, pw, 160.0f, FenixI18n::Tr(FenixI18n::Key::StoreEmpty), "");
    }

    // --- Clean Wide Cinematic Shelves (2 Full Rows, 3 Spacious Cards per Row) ---
    const int numRows = static_cast<int>(ss.rows.size());
    const float shelfStartY = 268.0f;
    const float shelfStepY  = 192.0f;
    const float cardW = 368.0f;
    const float cardH = 148.0f;
    const float cardGap = 24.0f;

    for (int vis = 0; vis < 2; ++vis) {
        int rIdx = ss.scrollRow + vis;
        if (rIdx >= numRows) break;
        const StoreRow& row = ss.rows[rIdx];
        bool rowFocused = (rIdx == ss.selectedRow);
        float sy = shelfStartY + vis * shelfStepY;

        g_fonts.DrawText(px, sy, row.title,
                         rowFocused ? FenixTheme::COLOR_TEXT_PRIMARY : FenixTheme::COLOR_TEXT_SECONDARY,
                         rowFocused ? 0.98f : 0.90f);
        char cntBuf[32];
        F3NIX_SNPRINTF(cntBuf, sizeof(cntBuf), "%d / %d",
                       row.items.empty() ? 0 : (row.selectedCol + 1),
                       static_cast<int>(row.items.size()));
        g_fonts.DrawText(FenixTheme::SCREEN_W - px - 64.0f, sy + 2.0f, cntBuf,
                         rowFocused ? FenixTheme::COLOR_FOCUS : FenixTheme::COLOR_TEXT_MUTED, 0.80f);

        float cardY = sy + 30.0f;
        int nItems = static_cast<int>(row.items.size());
        for (int col = 0; col < 3; ++col) {
            int idx = row.scrollCol + col;
            if (idx >= nItems) break;
            const FenixStore::StorePackage& pkg = row.items[idx];
            float cx = px + col * (cardW + cardGap);
            bool focused = rowFocused && (idx == row.selectedCol);
            float cy = focused ? (cardY - 6.0f) : cardY;
            bool pkgInstalled = IsPackageInstalledLocally(pkg);
            IDirect3DTexture9* art = ResolveStorePackageArt(pkg);

            if (focused) {
                DrawRoundedRect(cx + 2.0f, cy + 10.0f, cardW, cardH, FenixTheme::RADIUS_MD, 0x99000000);
            }
            if (art) {
                DrawRoundedTexturedRect(cx, cy, cardW, cardH, FenixTheme::RADIUS_MD, art,
                                        0.0f, 0.0f, 1.0f, 1.0f, focused ? 0xFFFFFFFF : 0xCCFFFFFF);
                DrawRoundedRectGradient(cx, cy + cardH * 0.42f, cardW, cardH * 0.58f, FenixTheme::RADIUS_MD, 0x000A0C10, 0xEE0A0C10);
            } else {
                DrawPanel(cx, cy, cardW, cardH, focused, FenixTheme::RADIUS_MD);
            }

            // Subtle top-right size tag & top-left installed dot
            if (!pkg.sizeLabel.empty()) {
                DrawRoundedRect(cx + cardW - 88.0f, cy + 10.0f, 78.0f, 22.0f, 11.0f, 0xAA0A0C10);
                g_fonts.DrawText(cx + cardW - 78.0f, cy + 13.0f, pkg.sizeLabel, FenixTheme::COLOR_TEXT_PRIMARY, 0.68f);
            }
            if (pkgInstalled) {
                DrawRoundedRect(cx + 10.0f, cy + 10.0f, 82.0f, 22.0f, 11.0f, 0xDD15803D);
                g_fonts.DrawText(cx + 18.0f, cy + 13.0f, "INSTALADO", 0xFFFFFFFF, 0.64f);
            }

            if (focused) {
                DrawRoundedRing(cx - 1.5f, cy - 1.5f, cardW + 3.0f, cardH + 3.0f, FenixTheme::RADIUS_MD + 1.5f, 2.5f, FenixTheme::COLOR_FOCUS);
                DrawFocusBarBottom(cx + 36.0f, cy + cardH + 6.0f, cardW - 72.0f);
            }

            g_fonts.DrawText(cx + 16.0f, cy + cardH - 36.0f, TruncateText(pkg.name, 28),
                             focused ? 0xFFFFFFFF : FenixTheme::COLOR_TEXT_PRIMARY,
                             focused ? 0.94f : 0.86f);
        }
    }

    // Subtle vertical shelf progress dots on right edge
    if (numRows > 1) {
        float dotX = FenixTheme::SCREEN_W - 26.0f;
        float dotY0 = 360.0f;
        for (int r = 0; r < numRows; ++r) {
            bool active = (r == ss.selectedRow);
            DrawRoundedRect(dotX, dotY0 + r * 20.0f, 6.0f, active ? 14.0f : 6.0f, 3.0f,
                            active ? FenixTheme::COLOR_FOCUS : 0x44FFFFFF);
        }
    }

    if (!ss.statusMessage.empty()) {
        g_fonts.DrawText(px, 646.0f, TruncateText(ss.statusMessage, 82), FenixTheme::COLOR_SUCCESS, 0.80f);
    }

    // Minimal unified footer
    g_fonts.DrawText(px, FenixTheme::FOOTER_BAR_Y + 4.0f,
                     "[Cima/Baixo] Secoes     [Esq/Dir] Navegar     [A] Detalhes/Jogar     [X] Instalar     [B] Voltar",
                     FenixTheme::COLOR_TEXT_MUTED, 0.76f);

    // Store Item Detail Modal
    if (ss.detailOpen && activePkg) {
        const FenixStore::StorePackage& pkg = *activePkg;
        bool pkgInstalled = IsPackageInstalledLocally(pkg);
        DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xCC06080C);
        float mw = 760.0f, mh = 430.0f;
        float mx = (FenixTheme::SCREEN_W - mw) * 0.5f;
        float my = (FenixTheme::SCREEN_H - mh) * 0.5f;
        DrawPanel(mx, my, mw, mh, true, FenixTheme::RADIUS_LG);

        IDirect3DTexture9* artTex = ResolveStorePackageArt(pkg);
        if (artTex) {
            DrawRoundedTexturedRect(mx + 26.0f, my + 26.0f, 310.0f, 174.0f, FenixTheme::RADIUS_MD, artTex);
        }

        float infoX = artTex ? (mx + 358.0f) : (mx + 28.0f);
        DrawBadge(infoX, my + 28.0f, 136.0f, 24.0f, pkg.category, 0xFF1E293B, FenixTheme::COLOR_FOCUS);
        if (!pkg.sizeLabel.empty()) {
            DrawBadge(infoX + 144.0f, my + 28.0f, 108.0f, 24.0f, pkg.sizeLabel, 0xFF172030, FenixTheme::COLOR_TEXT_PRIMARY);
        }
        g_fonts.DrawText(infoX, my + 66.0f, TruncateText(pkg.name, 26), FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_TITLE);
        g_fonts.DrawText(infoX, my + 112.0f, StoreDestinationLabel(pkg), FenixTheme::COLOR_FOCUS, 0.84f);
        if (!pkg.installDir.empty()) {
            g_fonts.DrawText(infoX, my + 138.0f, "Pasta: " + TruncateText(pkg.installDir, 36), FenixTheme::COLOR_TEXT_MUTED, 0.76f);
        }

        std::string desc = !pkg.description.empty()
            ? pkg.description
            : "Pacote oficial verificado do ecossistema F3NIX. Pronto para instalacao em 1 clique.";
        DrawWrappedText2Lines(mx + 26.0f, my + 224.0f, desc, FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY, 76, 24.0f);
        if (!ss.statusMessage.empty()) {
            g_fonts.DrawText(mx + 26.0f, my + 292.0f, ss.statusMessage, FenixTheme::COLOR_SUCCESS, FenixTheme::FONT_BODY);
        }

        DrawActionPill(mx + 26.0f, my + mh - 70.0f, 236.0f, 44.0f,
                       FenixFont::XboxButton::X,
                       pkgInstalled ? "Reinstalar / Atualizar" : FenixI18n::Tr(FenixI18n::Key::StoreInstall),
                       true, true);
        if (pkgInstalled) {
            DrawActionPill(mx + 278.0f, my + mh - 70.0f, 160.0f, 44.0f,
                           FenixFont::XboxButton::A, FenixI18n::Tr(FenixI18n::Key::BtnPlay), false, false);
            DrawActionPill(mx + 454.0f, my + mh - 70.0f, 150.0f, 44.0f,
                           FenixFont::XboxButton::B, FenixI18n::Tr(FenixI18n::Key::BtnClose), false, false);
        } else {
            DrawActionPill(mx + 278.0f, my + mh - 70.0f, 170.0f, 44.0f,
                           FenixFont::XboxButton::B, FenixI18n::Tr(FenixI18n::Key::BtnClose), false, false);
        }
    }

    // Store Live Install Progress / Completion Modal
    if (ss.installRunning || ss.installDone) {
        DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xCC06080C);
        float mw = 580.0f, mh = 256.0f;
        float mx = (FenixTheme::SCREEN_W - mw) * 0.5f;
        float my = (FenixTheme::SCREEN_H - mh) * 0.5f;
        DrawPanel(mx, my, mw, mh, true, FenixTheme::RADIUS_LG);

        if (ss.installRunning) {
            g_fonts.DrawText(mx + 28.0f, my + 26.0f, "Instalando " + TruncateText(ss.installName, 26) + "...",
                             FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_SUBTITLE);
            if (!ss.installSizeLabel.empty()) {
                DrawBadge(mx + mw - 134.0f, my + 26.0f, 106.0f, 24.0f, ss.installSizeLabel, 0xFF172030, FenixTheme::COLOR_FOCUS);
            }
            float p = ss.installProgress;
            if (p < 0.02f) p = 0.02f;
            if (p > 1.0f) p = 1.0f;
            DrawProgressBar(mx + 28.0f, my + 104.0f, mw - 56.0f, 18.0f, p, FenixTheme::COLOR_ACCENT_FENIX);
            char pctBuf[32];
            F3NIX_SNPRINTF(pctBuf, sizeof(pctBuf), "%d%%", static_cast<int>(p * 100.0f));
            g_fonts.DrawText(mx + 28.0f, my + 136.0f, pctBuf, FenixTheme::COLOR_FOCUS, FenixTheme::FONT_SUBTITLE);
            std::string detail = !ss.installStatusDetail.empty() ? ss.installStatusDetail : "Baixando e instalando no console...";
            g_fonts.DrawText(mx + 104.0f, my + 140.0f, TruncateText(detail, 48), FenixTheme::COLOR_TEXT_MUTED, FenixTheme::FONT_SM);
        } else {
            g_fonts.DrawText(mx + 28.0f, my + 26.0f,
                             ss.installSuccess ? "Instalacao concluida!" : "Aviso da Store",
                             ss.installSuccess ? FenixTheme::COLOR_SUCCESS : FenixTheme::COLOR_WARNING,
                             FenixTheme::FONT_SUBTITLE);
            DrawWrappedText2Lines(mx + 28.0f, my + 72.0f, ss.installResult, FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_BODY, 54, 24.0f);
            DrawActionPill(mx + 200.0f, my + 174.0f, 180.0f, 44.0f, FenixFont::XboxButton::A, "OK", true, true);
        }
    }
}
static IDirect3DTexture9* g_tvFrameTex = NULL;
static uint32_t g_tvLastLoadedSeq = 0;
static CRITICAL_SECTION g_tvFrameCs;
static bool g_tvFrameCsInit = false;
static std::vector<uint8_t> g_tvPendingJpeg;
static uint32_t g_tvPendingSeq = 0;

void Renderer::PushTvFrameBytes(const uint8_t* data, std::size_t size) {
    if (!data || size < 512 || !g_tvFrameCsInit) return;
    EnterCriticalSection(&g_tvFrameCs);
    g_tvPendingJpeg.assign(data, data + size);
    g_tvPendingSeq++;
    LeaveCriticalSection(&g_tvFrameCs);
}

void Renderer::ClearTvFrameBytes() {
    if (!g_tvFrameCsInit) return;
    EnterCriticalSection(&g_tvFrameCs);
    g_tvPendingJpeg.clear();
    g_tvPendingSeq = 0;
    LeaveCriticalSection(&g_tvFrameCs);
}

static void RenderFenixTVScreen(const AppState& state) {
    const FenixTVState& tv = state.fenixTV;
    const float px = FenixTheme::MARGIN_X;
    const float pw = FenixTheme::SCREEN_W - px * 2.0f;

    // Free TV texture RAM immediately when player is closed
    if (!tv.playerOpen && g_tvFrameTex) {
        g_tvFrameTex->Release();
        g_tvFrameTex = NULL;
        g_tvLastLoadedSeq = 0;
    }

    // ---- Native Fullscreen In-App Video Player (Zero-Disk RAM MJPEG) ----
    if (tv.playerOpen) {
        DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xFF000000);
        if (g_tvFrameCsInit && g_tvPendingSeq != g_tvLastLoadedSeq && g_tvPendingSeq > 0) {
            std::vector<uint8_t> localJpeg;
            uint32_t seqSnap = 0;
            EnterCriticalSection(&g_tvFrameCs);
            if (!g_tvPendingJpeg.empty()) {
                localJpeg.swap(g_tvPendingJpeg);
                seqSnap = g_tvPendingSeq;
            }
            LeaveCriticalSection(&g_tvFrameCs);

            if (!localJpeg.empty()) {
                IDirect3DTexture9* fresh = NULL;
                if (SUCCEEDED(D3DXCreateTextureFromFileInMemoryEx(
                        g_device, &localJpeg[0], static_cast<UINT>(localJpeg.size()),
                        D3DX_DEFAULT_NONPOW2, D3DX_DEFAULT_NONPOW2, 1, 0,
                        D3DFMT_R5G6B5, D3DPOOL_DEFAULT,
                        D3DX_FILTER_LINEAR, D3DX_FILTER_NONE, 0, NULL, NULL, &fresh)) && fresh) {
                    if (g_tvFrameTex) g_tvFrameTex->Release();
                    g_tvFrameTex = fresh;
                    g_tvLastLoadedSeq = seqSnap;
                }
            }
        }

        if (g_tvFrameTex) {
            DrawTexturedRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, g_tvFrameTex);
        } else {
            DrawRoundedRect(410.0f, 316.0f, 460.0f, 88.0f, 16.0f, 0xDD0F172A);
            DrawRoundedRing(410.0f, 316.0f, 460.0f, 88.0f, 16.0f, 1.5f, 0xFFEF4444);
            g_fonts.DrawText(456.0f, 336.0f, "Conectando ao sinal ao vivo...", 0xFFFFFFFF, 0.96f);
            g_fonts.DrawText(456.0f, 366.0f, TruncateText(tv.playingChannelName, 34), 0xFF94A3B8, 0.80f);
        }

        static const char* const kQualLabels[3] = { "360p", "480p", "720p" };
        static const char* const kSpeedLabels[3] = { "1.0x", "1.5x", "2.0x" };
        static const char* const kAudioLabels[2] = { "PT-BR", "ORIG" };

        if (tv.osdFrames > 0 || tv.playerPaused || !g_tvFrameTex) {
            // Top OSD Gradient & Channel Info
            DrawRectGradient(0.0f, 0.0f, FenixTheme::SCREEN_W, 112.0f, 0xDD06080C, 0x0006080C);
            DrawBadge(px, 24.0f, 88.0f, 26.0f, tv.playerPaused ? "PAUSADO" : "AO VIVO",
                      tv.playerPaused ? 0xFFB45309 : 0xFFDC2626, 0xFFFFFFFF);
            g_fonts.DrawText(px + 102.0f, 23.0f, TruncateText(tv.playingChannelName, 34), 0xFFFFFFFF, 1.12f);

            // Top-right Stream Settings Pills
            DrawBadge(FenixTheme::SCREEN_W - px - 364.0f, 24.0f, 74.0f, 26.0f, kQualLabels[tv.qualityIndex % 3], 0xCC1E293B, FenixTheme::COLOR_FOCUS);
            DrawBadge(FenixTheme::SCREEN_W - px - 282.0f, 24.0f, 66.0f, 26.0f, kSpeedLabels[tv.speedIndex % 3], 0xCC1E293B, 0xFFFFFFFF);
            DrawBadge(FenixTheme::SCREEN_W - px - 208.0f, 24.0f, 92.0f, 26.0f, tv.subtitlesOn ? "LEG: PT" : "LEG: OFF", 0xCC1E293B, tv.subtitlesOn ? 0xFF86EFAC : 0xFF94A3B8);
            DrawBadge(FenixTheme::SCREEN_W - px - 108.0f, 24.0f, 108.0f, 26.0f, std::string("AUD: ") + kAudioLabels[tv.audioTrackIndex % 2], 0xCC1E293B, 0xFFFFFFFF);

            // Bottom Smart TV Control Bar
            DrawRectGradient(0.0f, FenixTheme::SCREEN_H - 132.0f, FenixTheme::SCREEN_W, 132.0f, 0x0006080C, 0xEE06080C);
            DrawRoundedRect(px, FenixTheme::SCREEN_H - 86.0f, pw, 54.0f, 14.0f, 0xCC0F172A);
            DrawRoundedRing(px, FenixTheme::SCREEN_H - 86.0f, pw, 54.0f, 14.0f, 1.0f, 0x33FFFFFF);
            g_fonts.DrawText(px + 20.0f, FenixTheme::SCREEN_H - 68.0f,
                             "[A] Pausar   [LB/RB] Prox/Ant   [Y] Qualidade   [X] Legendas   [START] Audio   [Esq/Dir] Vel.   [B] Voltar",
                             0xFFE2E8F0, 0.78f);
        }
        return;
    }

    // Cinematic obsidian TV canvas with subtle red/blue broadcast glow
    DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, FenixTheme::COLOR_BG_BASE);
    DrawRectGradient(0.0f, 0.0f, FenixTheme::SCREEN_W, 240.0f, 0x44DC2626, 0x000A0C10);

    // Top Header
    g_fonts.DrawText(px, 18.0f, "F3NIX TV", FenixTheme::COLOR_TEXT_PRIMARY, 1.24f);
    DrawBadge(px + 136.0f, 22.0f, 146.0f, 24.0f, "AO VIVO  •  GRATIS", 0xFFDC2626, 0xFFFFFFFF);
    if (tv.online) {
        char cntBuf[32];
        F3NIX_SNPRINTF(cntBuf, sizeof(cntBuf), "%d canais", static_cast<int>(tv.allChannels.size()));
        DrawBadge(FenixTheme::SCREEN_W - px - 116.0f, 22.0f, 116.0f, 24.0f, cntBuf, 0xFF1E293B, FenixTheme::COLOR_FOCUS);
    }

    // Category Filter Pills (LB / RB)
    float pillY = 66.0f;
    float gx = px;
    int numCats = static_cast<int>(tv.categories.size());
    for (int c = 0; c < numCats && c < 7; ++c) {
        bool act = (c == tv.activeCategoryIndex);
        std::string lbl = TruncateText(tv.categories[c], 15);
        float bw = 28.0f + static_cast<float>(lbl.size()) * 8.4f;
        if (bw < 76.0f) bw = 76.0f;
        if (gx + bw > FenixTheme::SCREEN_W - 210.0f) break;
        DrawRoundedRect(gx, pillY, bw, 28.0f, 14.0f, act ? 0xFFDC2626 : 0xAA12161F);
        if (!act) DrawRoundedRing(gx, pillY, bw, 28.0f, 14.0f, 1.0f, FenixTheme::COLOR_BORDER_SUBTLE);
        SetColorPipeline();
        g_fonts.DrawText(gx + 14.0f, pillY + 5.0f, lbl, act ? 0xFFFFFFFF : FenixTheme::COLOR_TEXT_SECONDARY, 0.78f);
        gx += bw + 10.0f;
    }
    g_fonts.DrawText(FenixTheme::SCREEN_W - px - 186.0f, pillY + 6.0f, "[LB/RB] Categoria", FenixTheme::COLOR_TEXT_MUTED, 0.74f);

    float bodyY = 110.0f;
    float bodyH = 524.0f;
    float leftW = 510.0f;
    float rightX = px + leftW + 22.0f;
    float rightW = pw - leftW - 22.0f;

    // Left Pane: Scrollable Live Channel List
    DrawPanel(px, bodyY, leftW, bodyH, false, FenixTheme::RADIUS_LG);
    int total = static_cast<int>(tv.filteredIndices.size());
    if (total == 0) {
        g_fonts.DrawText(px + 24.0f, bodyY + 40.0f,
                         tv.online ? "Nenhum canal nesta categoria." : "Conectando ao F3NIX TV na VPS...",
                         FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);
    } else {
        const int maxVis = 8;
        for (int row = 0; row < maxVis; ++row) {
            int idx = tv.scrollOffset + row;
            if (idx >= total) break;
            const FenixTVChannel& ch = tv.allChannels[tv.filteredIndices[idx]];
            bool sel = (idx == tv.selectedIndex);
            float ry = bodyY + 18.0f + row * 61.0f;

            DrawRoundedRect(px + 14.0f, ry, leftW - 28.0f, 54.0f, 10.0f,
                            sel ? 0xEE1E293B : 0x8811161F);
            if (sel) {
                DrawRoundedRing(px + 14.0f, ry, leftW - 28.0f, 54.0f, 10.0f, 2.0f, 0xFFEF4444);
                DrawFocusBarLeft(px + 14.0f, ry + 10.0f, 34.0f);
            }
            // Live pulse dot
            DrawRoundedRect(px + 28.0f, ry + 22.0f, 10.0f, 10.0f, 5.0f, 0xFFEF4444);
            g_fonts.DrawText(px + 48.0f, ry + 9.0f, TruncateText(ch.name, 26),
                             sel ? 0xFFFFFFFF : FenixTheme::COLOR_TEXT_PRIMARY, 0.88f);
            g_fonts.DrawText(px + 48.0f, ry + 32.0f, ch.category + "  •  AO VIVO",
                             sel ? 0xFFFCA5A5 : FenixTheme::COLOR_TEXT_MUTED, 0.70f);
        }
    }

    // Right Pane: Cinematic TV Showcase Card
    DrawPanel(rightX, bodyY, rightW, bodyH, true, FenixTheme::RADIUS_LG);
    if (total > 0 && tv.selectedIndex < total) {
        const FenixTVChannel& active = tv.allChannels[tv.filteredIndices[tv.selectedIndex]];

        // Stylized Broadcast Monitor Preview Box
        float monX = rightX + 24.0f, monY = bodyY + 24.0f, monW = rightW - 48.0f, monH = 210.0f;
        DrawRoundedRect(monX, monY, monW, monH, FenixTheme::RADIUS_MD, 0xFF0B1120);
        DrawRoundedRectGradient(monX, monY, monW, monH, FenixTheme::RADIUS_MD, 0x55EF4444, 0xCC0A0C10);
        DrawRoundedRing(monX, monY, monW, monH, FenixTheme::RADIUS_MD, 1.5f, 0x55FFFFFF);

        DrawBadge(monX + 18.0f, monY + 18.0f, 88.0f, 24.0f, "AO VIVO", 0xFFDC2626, 0xFFFFFFFF);
        DrawBadge(monX + 114.0f, monY + 18.0f, 134.0f, 24.0f, active.category, 0xCC1E293B, FenixTheme::COLOR_FOCUS);
        g_fonts.DrawText(monX + 20.0f, monY + 78.0f, TruncateText(active.name, 26), 0xFFFFFFFF, 1.38f);
        g_fonts.DrawText(monX + 20.0f, monY + 132.0f, "720p MPEG-TS  •  Remux F3NIX Proxy (Gratuito)",
                         0xFFCBD5E1, 0.80f);
        g_fonts.DrawText(monX + 20.0f, monY + 164.0f, "100% Legal  •  Sinal Aberto / YouTube / Pluto TV",
                         0xFF94A3B8, 0.72f);

        // Description & Status
        std::string desc = !active.description.empty() ? active.description : "Canal aberto gratuito transmitido via F3NIX TV.";
        DrawWrappedText2Lines(rightX + 24.0f, bodyY + 258.0f, desc, FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY, 54, 24.0f);

        if (!tv.statusMessage.empty()) {
            DrawRoundedRect(rightX + 24.0f, bodyY + 324.0f, rightW - 48.0f, 44.0f, 10.0f, 0xCC11261A);
            g_fonts.DrawText(rightX + 38.0f, bodyY + 336.0f, TruncateText(tv.statusMessage, 54),
                             0xFF86EFAC, 0.78f);
        }

        // Action Pills
        DrawActionPill(rightX + 24.0f, bodyY + bodyH - 76.0f, 224.0f, 46.0f,
                       FenixFont::XboxButton::A, "Assistir Agora", true, true);
        DrawActionPill(rightX + 266.0f, bodyY + bodyH - 76.0f, 198.0f, 46.0f,
                       FenixFont::XboxButton::Y, "Atualizar Canais", false, false);
    }

    g_fonts.DrawText(px, FenixTheme::FOOTER_BAR_Y + 4.0f,
                     "[Cima/Baixo] Canais     [LB/RB] Categoria     [A] Assistir     [Y] Atualizar     [B] Voltar",
                     FenixTheme::COLOR_TEXT_MUTED, 0.76f);
}

#endif

bool Renderer::Init() {
#ifdef _XBOX
    g_d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (!g_d3d) return false;

    D3DPRESENT_PARAMETERS d3dpp;
    ZeroMemory(&d3dpp, sizeof(d3dpp));
    d3dpp.BackBufferWidth = static_cast<UINT>(FenixTheme::SCREEN_W);
    d3dpp.BackBufferHeight = static_cast<UINT>(FenixTheme::SCREEN_H);
    d3dpp.BackBufferFormat = D3DFMT_A8R8G8B8;
    d3dpp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;

    HRESULT hr = g_d3d->CreateDevice(
        0, D3DDEVTYPE_HAL, NULL,
        D3DCREATE_HARDWARE_VERTEXPROCESSING,
        &d3dpp, &g_device
    );
    if (FAILED(hr)) return false;

    g_device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);

    if (!InitShaders()) return false;
    if (!g_tvFrameCsInit) {
        InitializeCriticalSection(&g_tvFrameCs);
        g_tvFrameCsInit = true;
    }
    g_textures.Init(g_device);
    g_fonts.Init(
        g_device,
        "game:\\Assets\\font_atlas.png",
        g_vdeclColor, g_vsColor, g_psColor,
        g_vdeclTex, g_vsTex, g_psTex
    );
    return true;
#else
    return true;
#endif
}

void Renderer::InvalidateArtCache() {
#ifdef _XBOX
    g_textures.Clear();
    g_knownPresentFiles.clear();
    g_missingFileNextCheck.clear();
    g_activeBackdropTex = NULL;
    g_lastSelectedIdx = -1;
#endif
}

void Renderer::Shutdown() {
#ifdef _XBOX
    if (g_tvFrameTex) { g_tvFrameTex->Release(); g_tvFrameTex = NULL; }
    if (g_tvFrameCsInit) {
        DeleteCriticalSection(&g_tvFrameCs);
        g_tvFrameCsInit = false;
    }
    g_fonts.Shutdown();
    g_textures.Clear();
    if (g_vdeclColor)     { g_vdeclColor->Release();     g_vdeclColor = NULL; }
    if (g_vdeclTex)       { g_vdeclTex->Release();       g_vdeclTex = NULL; }
    if (g_vsColor)        { g_vsColor->Release();        g_vsColor = NULL; }
    if (g_psColor)        { g_psColor->Release();        g_psColor = NULL; }
    if (g_vsTex)          { g_vsTex->Release();          g_vsTex = NULL; }
    if (g_psTex)          { g_psTex->Release();          g_psTex = NULL; }
    if (g_psRoundedColor) { g_psRoundedColor->Release(); g_psRoundedColor = NULL; }
    if (g_psRoundedTex)   { g_psRoundedTex->Release();   g_psRoundedTex = NULL; }
    if (g_psRoundedRing)  { g_psRoundedRing->Release();  g_psRoundedRing = NULL; }
    if (g_device)         { g_device->Release();         g_device = NULL; }
    if (g_d3d)            { g_d3d->Release();            g_d3d = NULL; }
#endif
}

#ifdef _XBOX
static void DrawAchievementToastOverlay(const FenixAchievements::ToastPopup& toast) {
    if (!toast.active || toast.framesRemaining <= 0) return;
    int elapsed = toast.totalFrames - toast.framesRemaining;
    float slide = 1.0f;
    if (elapsed < 18) {
        slide = static_cast<float>(elapsed) / 18.0f;
    } else if (toast.framesRemaining < 18) {
        slide = static_cast<float>(toast.framesRemaining) / 18.0f;
    }

    float tw = 490.0f, th = 76.0f;
    float tx = (FenixTheme::SCREEN_W - tw) * 0.5f;
    float targetY = FenixTheme::SCREEN_H - th - 46.0f;
    float ty = targetY + (1.0f - slide) * 110.0f;

    DrawRoundedRect(tx + 3.0f, ty + 6.0f, tw, th, 38.0f, 0xAA000000);
    DrawRoundedRect(tx, ty, tw, th, 38.0f, 0xEE11161D);
    DrawRoundedRing(tx, ty, tw, th, 38.0f, 2.5f, 0xFF22C55E);

    DrawRoundedRect(tx + 12.0f, ty + 12.0f, 52.0f, 52.0f, 26.0f, 0xFF16A34A);
    DrawRoundedRing(tx + 12.0f, ty + 12.0f, 52.0f, 52.0f, 26.0f, 2.0f, 0xFF86EFAC);
    g_fonts.DrawText(tx + 28.0f, ty + 23.0f, "G", 0xFFFFFFFF, 1.32f);

    g_fonts.DrawText(tx + 80.0f, ty + 15.0f, "CONQUISTA DESBLOQUEADA", 0xFF86EFAC, 0.78f);
    char lineBuf[128];
    F3NIX_SNPRINTF(lineBuf, sizeof(lineBuf), "%dG  -  %s", toast.gamerscore, TruncateText(toast.title, 30).c_str());
    g_fonts.DrawText(tx + 80.0f, ty + 40.0f, lineBuf, 0xFFFFFFFF, 0.94f);
}

static void DrawScreenshotFeedbackOverlay(const AppState& state) {
    if (state.screenshotFlashDelay > 0 || state.screenshotFlashFrames <= 0) {
        return;
    }
    // Minimal, clean console camera-shutter border + subtle localized pill (no dev jargon)
    const float b = 5.0f;
    DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, b, 0xCC38BDF8);
    DrawRect(0.0f, FenixTheme::SCREEN_H - b, FenixTheme::SCREEN_W, b, 0xCC38BDF8);
    DrawRect(0.0f, 0.0f, b, FenixTheme::SCREEN_H, 0xCC38BDF8);
    DrawRect(FenixTheme::SCREEN_W - b, 0.0f, b, FenixTheme::SCREEN_H, 0xCC38BDF8);

    float pw = 224.0f, ph = 36.0f;
    float px = FenixTheme::SCREEN_W - pw - 28.0f;
    float py = 20.0f;
    DrawRoundedRect(px, py, pw, ph, 18.0f, 0xEB0E121A);
    DrawRoundedRing(px, py, pw, ph, 18.0f, 1.2f, FenixTheme::COLOR_FOCUS);
    DrawRoundedRect(px + 14.0f, py + 13.0f, 10.0f, 10.0f, 5.0f, FenixTheme::COLOR_SUCCESS);
    g_fonts.DrawText(px + 34.0f, py + 8.0f, FenixI18n::Tr(FenixI18n::Key::SnapSaved),
                     FenixTheme::COLOR_TEXT_PRIMARY, 0.84f);
}

static void DrawScreenTransitionFade(Screen::Value currentScreen) {
    if (currentScreen != g_lastScreen) {
        g_lastScreen = currentScreen;
        g_screenFadeFrames = 10;
    }
    if (g_screenFadeFrames > 0) {
        unsigned int alpha = static_cast<unsigned int>((g_screenFadeFrames * 210) / 10);
        if (alpha > 255) alpha = 255;
        DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, (alpha << 24) | 0x000A0C10);
        g_screenFadeFrames--;
    }
}
#endif

// ============================================================================
// Main Frame Render (Home + Sub-Screens + Modals)
// ============================================================================

void Renderer::RenderFrame(const AppState& state) {
#ifdef _XBOX
    if (!g_device) return;

    g_frameTexLoads = 0;
    g_device->Clear(0, NULL, D3DCLEAR_TARGET, FenixTheme::COLOR_BG_BASE, 1.0f, 0);
    g_device->BeginScene();
    SetColorPipeline();

    if (state.splashActive) {
        DrawRectGradient(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xFF0E121A, FenixTheme::COLOR_BG_BASE);
        IDirect3DTexture9* logoTex = g_textures.GetOrLoadFromFile("game:\\Assets\\f3nix_logo.png");
        if (!logoTex) logoTex = g_textures.GetOrLoadFromFile("Usb0:\\F3NIX\\Assets\\f3nix_logo.png");
        if (!logoTex) logoTex = g_textures.GetOrLoadFromFile("Hdd1:\\F3NIX\\Assets\\f3nix_logo.png");
        if (logoTex) {
            DrawTexturedRect(440.0f, 130.0f, 400.0f, 360.0f, logoTex);
        } else {
            g_fonts.DrawText(540.0f, 280.0f, "F3NIX", FenixTheme::COLOR_ACCENT_FENIX, 2.2f);
        }
        const char* statusMsg = !state.launchIniFound
            ? "F3NIX  |  Offline Mode"
            : (state.liveblockActive
                ? FenixI18n::Tr(FenixI18n::Key::SplashUnlockOn)
                : FenixI18n::Tr(FenixI18n::Key::SplashUnlockOff));
        D3DCOLOR statusCol = (state.launchIniFound && state.liveblockActive)
            ? FenixTheme::COLOR_SUCCESS
            : FenixTheme::COLOR_WARNING;
        g_fonts.DrawText(460.0f, 540.0f, statusMsg, statusCol, FenixTheme::FONT_BODY);
        g_device->EndScene();
        g_device->Present(NULL, NULL, NULL, NULL);
        return;
    }

    if (state.activeScreen != Screen::Home) {
        if (state.activeScreen == Screen::FileManager) RenderFileManagerScreen(state);
        else if (state.activeScreen == Screen::CloudBrowser) RenderCloudBrowserScreen(state);
        else if (state.activeScreen == Screen::StreamPlay) RenderStreamPlayScreen(state);
        else if (state.activeScreen == Screen::Settings) RenderSettingsScreen(state);
        else if (state.activeScreen == Screen::EmulatorHub) RenderEmulatorHubScreen(state);
        else if (state.activeScreen == Screen::Store) RenderStoreScreen(state);
        else if (state.activeScreen == Screen::FenixTV) RenderFenixTVScreen(state);

        DrawScreenTransitionFade(state.activeScreen);
        DrawAchievementToastOverlay(state.achievementToast);
        DrawScreenshotFeedbackOverlay(state);
        g_device->EndScene();
        g_device->Present(NULL, NULL, NULL, NULL);
        return;
    }

    // ========================================================================
    // HOME SCREEN — Modern Xbox 360 Cinematic Layout
    // Hierarchy: 1) Highlighted Game & Title + Play CTA
    //            2) Uniform Horizontal Game Row
    //            3) Compact "Apps & Services" Bar
    // ========================================================================

    bool gamesTab = (state.activeCategory == FenixScanner::Category::Games);
    bool emusTab  = !gamesTab;
    DrawCategoryFallbackBackdrop(emusTab);

    if (!state.filteredIndices.empty()) {
        int selIdx = state.selectedIndex;
        DWORD nowTick = GetTickCount();
        if (selIdx != g_lastSelectedIdx) {
            g_lastSelectedIdx = selIdx;
            g_selectionChangedTick = nowTick;
        }
        const FenixScanner::GameEntry& active = state.games[state.filteredIndices[selIdx]];
        std::string artId = ResolveArtId(active);
        std::string bdPath = !artId.empty() ? ("game:\\Assets\\Backdrops\\" + artId + ".jpg") : "";
        bool bdAlreadyInRam = !bdPath.empty() && (g_knownPresentFiles.find(bdPath) != g_knownPresentFiles.end());
        IDirect3DTexture9* activeBgTex = NULL;
        bool activeBgIsWrap = false;
        if (bdAlreadyInRam || (nowTick - g_selectionChangedTick) >= 240) {
            activeBgTex = ResolveGameArtwork(active, true, &activeBgIsWrap);
            if (!activeBgTex && emusTab) {
                std::string emuArt = ResolveEmulatorArtPath(active.title);
                if (!emuArt.empty()) activeBgTex = TryLoadCachedFile(emuArt);
            }
        }
        g_activeBackdropTex = activeBgTex;
        g_activeBackdropIsWrap = activeBgIsWrap;
        if (g_activeBackdropTex) {
            if (g_activeBackdropIsWrap) {
                DrawTexturedRectUV(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, g_activeBackdropTex, 0.55f, 0.16f, 0.98f, 0.88f);
            } else {
                // Aspect-preserving full-screen 16:9 "object-fit: cover" (never stretches 1920x620 Steam heroes!)
                float bu0 = 0.0f, bv0 = 0.0f, bu1 = 1.0f, bv1 = 1.0f;
                D3DSURFACE_DESC bdesc;
                if (SUCCEEDED(g_activeBackdropTex->GetLevelDesc(0, &bdesc)) && bdesc.Width > 0 && bdesc.Height > 0) {
                    float bAspect = static_cast<float>(bdesc.Width) / static_cast<float>(bdesc.Height);
                    float sAspect = FenixTheme::SCREEN_W / FenixTheme::SCREEN_H;
                    if (bAspect > sAspect * 1.02f) {
                        float keep = sAspect / bAspect;
                        float trim = (1.0f - keep) * 0.5f;
                        bu0 = trim;
                        bu1 = 1.0f - trim;
                    } else if (bAspect < sAspect * 0.98f) {
                        float keep = bAspect / sAspect;
                        float trim = (1.0f - keep);
                        bv0 = trim * 0.35f;
                        bv1 = 1.0f - trim * 0.65f;
                    }
                }
                DrawTexturedRectUV(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, g_activeBackdropTex, bu0, bv0, bu1, bv1);
            }
            // 3-stop horizontal cinematic scrim:
            // Left: ~84% dark | Center: ~41% dark | Right: ~15% dark
            const float midX = FenixTheme::SCREEN_W * 0.48f;
            DrawRectHGradient(0.0f, 0.0f, midX, FenixTheme::SCREEN_H, 0xD80A0C10, 0x680A0C10);
            DrawRectHGradient(midX, 0.0f, FenixTheme::SCREEN_W - midX, FenixTheme::SCREEN_H, 0x680A0C10, 0x260A0C10);
            DrawRectGradient(0.0f, 0.0f, FenixTheme::SCREEN_W, 108.0f, 0xA80A0C10, 0x000A0C10);
            DrawRectGradient(0.0f, FenixTheme::SCREEN_H * 0.46f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H * 0.54f, 0x000A0C10, 0xF20A0C10);
        }
    }

    // --- Minimal Top Bar ---
    IDirect3DTexture9* wordmarkTex = TryLoadCachedFile("game:\\Assets\\f3nix_wordmark.png");
    if (wordmarkTex) {
        DrawTexturedRect(FenixTheme::MARGIN_X, 20.0f, 128.0f, 34.0f, wordmarkTex);
    } else {
        g_fonts.DrawText(FenixTheme::MARGIN_X, 22.0f, "F3NIX", FenixTheme::COLOR_ACCENT_FENIX, 1.25f);
    }

    g_fonts.DrawText(224.0f, 25.0f, FenixI18n::Tr(FenixI18n::Key::TabGames),
                     gamesTab ? FenixTheme::COLOR_TEXT_PRIMARY : FenixTheme::COLOR_TEXT_SECONDARY,
                     gamesTab ? 1.06f : 0.96f);
    g_fonts.DrawText(324.0f, 25.0f, FenixI18n::Tr(FenixI18n::Key::TabEmulators),
                     emusTab ? FenixTheme::COLOR_TEXT_PRIMARY : FenixTheme::COLOR_TEXT_SECONDARY,
                     emusTab ? 1.06f : 0.96f);
    if (gamesTab) {
        DrawRoundedRect(224.0f, 54.0f, 64.0f, 3.0f, 1.5f, FenixTheme::COLOR_ACCENT_FENIX);
    } else {
        DrawRoundedRect(324.0f, 54.0f, 96.0f, 3.0f, 1.5f, FenixTheme::COLOR_FOCUS);
    }

    SYSTEMTIME st;
    GetLocalTime(&st);
    char clockBuf[32];
    std::sprintf(clockBuf, "%02d:%02d", static_cast<int>(st.wHour), static_cast<int>(st.wMinute));

    bool isOfflineUser = (state.activeUser.gamertag.find("Offline") != std::string::npos);
    if (state.profileGamerscore > 0) {
        char gsBuf[24];
        F3NIX_SNPRINTF(gsBuf, sizeof(gsBuf), "%dG", state.profileGamerscore);
        DrawBadge(862.0f, 22.0f, 94.0f, 26.0f, gsBuf, 0xCC14532D, 0xFF86EFAC);
    } else if (state.settings.advancedMode) {
        char tempBuf[32];
        std::sprintf(tempBuf, "CPU %dC", static_cast<int>(state.temps.cpu));
        DrawBadge(860.0f, 22.0f, 96.0f, 26.0f, tempBuf, 0xAA12161F, TempColor(state.temps.cpu));
    }
    DrawRoundedRect(976.0f, 30.0f, 9.0f, 9.0f, 4.5f, isOfflineUser ? FenixTheme::COLOR_TEXT_MUTED : FenixTheme::COLOR_SUCCESS);
    g_fonts.DrawText(992.0f, 24.0f, TruncateText(state.activeUser.gamertag, 14),
                     FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_SM);
    g_fonts.DrawText(1152.0f, 22.0f, clockBuf, FenixTheme::COLOR_TEXT_PRIMARY, 1.06f);

    // --- 1. Hero Section: Highlighted Game / Emulator + Primary Action ---
    const float heroY = 144.0f;
    if (!state.filteredIndices.empty()) {
        const FenixScanner::GameEntry& active = state.games[state.filteredIndices[state.selectedIndex]];
        std::string playKey = active.titleId.empty() ? active.title : active.titleId;
        std::string playStr = state.playtime.FormatPlaytime(playKey);
        bool hasPlaytime = !playStr.empty() && playStr.find("0m") == std::string::npos && playStr.find("Never") == std::string::npos;

        if (emusTab) {
            if (active.isRomEntry && !active.subtitle.empty()) {
                g_fonts.DrawText(FenixTheme::MARGIN_X, heroY - 26.0f, active.subtitle, FenixTheme::COLOR_FOCUS, 0.80f);
            } else {
                g_fonts.DrawText(FenixTheme::MARGIN_X, heroY - 26.0f, "EMULADOR INSTALADO", FenixTheme::COLOR_FOCUS, 0.78f);
            }
        } else if (hasPlaytime) {
            g_fonts.DrawText(FenixTheme::MARGIN_X, heroY - 26.0f,
                             FenixI18n::Tr(FenixI18n::Key::HomeContinuePlaying),
                             FenixTheme::COLOR_FOCUS, 0.78f);
        }

        g_fonts.DrawText(FenixTheme::MARGIN_X + 2.0f, heroY + 2.0f, TruncateText(active.title, 34), 0xBB000000, FenixTheme::FONT_HERO);
        g_fonts.DrawText(FenixTheme::MARGIN_X, heroY, TruncateText(active.title, 34), FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_HERO);

        if (emusTab) {
            if (active.isRomEntry && !active.subtitle.empty()) {
                g_fonts.DrawText(FenixTheme::MARGIN_X, heroY + 56.0f, active.subtitle,
                                 FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);
            } else {
                DrawBadge(FenixTheme::MARGIN_X, heroY + 56.0f, 114.0f, 24.0f,
                          FenixI18n::Tr(FenixI18n::Key::StoreInstalled), FenixTheme::COLOR_SUCCESS);
                g_fonts.DrawText(FenixTheme::MARGIN_X + 128.0f, heroY + 58.0f,
                                 "Pronto para executar", FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_SM);
            }
        } else if (hasPlaytime) {
            g_fonts.DrawText(FenixTheme::MARGIN_X, heroY + 56.0f, playStr, FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);
        }

        // Compact, non-selectable controller prompt hints (highlight ONLY when pressed!)
        const float ctaY = heroY + 96.0f;
        bool playPressed = (state.playBtnPressFrames > 0);
        bool optPressed  = (state.optBtnPressFrames > 0);

        DrawRoundedRect(FenixTheme::MARGIN_X, ctaY, 134.0f, 34.0f, 17.0f,
                        playPressed ? FenixTheme::COLOR_ACCENT_FENIX : 0xB812161F);
        DrawRoundedRing(FenixTheme::MARGIN_X, ctaY, 134.0f, 34.0f, 17.0f, 1.0f,
                        playPressed ? FenixTheme::COLOR_ACCENT_FENIX : FenixTheme::COLOR_BORDER_SUBTLE);
        SetColorPipeline();
        g_fonts.DrawXboxButtonGlyph(FenixTheme::MARGIN_X + 18.0f, ctaY + 17.0f, 10.0f, FenixFont::XboxButton::A);
        g_fonts.DrawText(FenixTheme::MARGIN_X + 36.0f, ctaY + 7.0f,
                         FenixI18n::Tr(FenixI18n::Key::BtnPlay), FenixTheme::COLOR_TEXT_PRIMARY, 0.84f);

        float optX = FenixTheme::MARGIN_X + 148.0f;
        DrawRoundedRect(optX, ctaY, 136.0f, 34.0f, 17.0f,
                        optPressed ? FenixTheme::COLOR_ACCENT_FENIX : 0xB812161F);
        DrawRoundedRing(optX, ctaY, 136.0f, 34.0f, 17.0f, 1.0f,
                        optPressed ? FenixTheme::COLOR_ACCENT_FENIX : FenixTheme::COLOR_BORDER_SUBTLE);
        SetColorPipeline();
        g_fonts.DrawXboxButtonGlyph(optX + 18.0f, ctaY + 17.0f, 10.0f, FenixFont::XboxButton::X);
        g_fonts.DrawText(optX + 36.0f, ctaY + 7.0f,
                         FenixI18n::Tr(FenixI18n::Key::BtnOptions), FenixTheme::COLOR_TEXT_SECONDARY, 0.84f);
    } else {
        g_fonts.DrawText(FenixTheme::MARGIN_X, heroY, FenixI18n::Tr(FenixI18n::Key::HomeEmptyTitle),
                         FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_TITLE);
        g_fonts.DrawText(FenixTheme::MARGIN_X, heroY + 46.0f, FenixI18n::Tr(FenixI18n::Key::HomeEmptyHint),
                         FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);
    }

    // --- 2. Horizontal Game / Emulator Row ---
    // On Emulators tab, show sleek Emulator Filter Pills right above the infinite game tile carousel!
    if (emusTab && !state.emulatorGroups.empty()) {
        float pillBarY = 356.0f;
        float gx = FenixTheme::MARGIN_X;
        int maxPills = static_cast<int>(state.emulatorGroups.size());
        if (maxPills > 6) maxPills = 6;
        for (int gIdx = 0; gIdx < maxPills; ++gIdx) {
            bool activeG = (gIdx == state.activeEmulatorGroup);
            std::string label = TruncateText(state.emulatorGroups[gIdx], 18);
            float bw = 28.0f + static_cast<float>(label.size()) * 8.2f;
            if (bw < 74.0f) bw = 74.0f;
            if (gx + bw > FenixTheme::SCREEN_W - 210.0f) break;
            DrawRoundedRect(gx, pillBarY, bw, 28.0f, 14.0f,
                            activeG ? FenixTheme::COLOR_ACCENT_FENIX : 0xAA12161F);
            if (!activeG) {
                DrawRoundedRing(gx, pillBarY, bw, 28.0f, 14.0f, 1.0f, FenixTheme::COLOR_BORDER_SUBTLE);
            }
            SetColorPipeline();
            g_fonts.DrawText(gx + 14.0f, pillBarY + 5.0f, label,
                             activeG ? 0xFFFFFFFF : FenixTheme::COLOR_TEXT_SECONDARY, 0.76f);
            gx += bw + 10.0f;
        }
        g_fonts.DrawText(FenixTheme::SCREEN_W - FenixTheme::MARGIN_X - 156.0f, pillBarY + 6.0f,
                         "[Y] Trocar Emulador", FenixTheme::COLOR_FOCUS, 0.74f);
    }

    // Uniform cinematic game tiles (100px idle / 126px lifted focus) for Games AND Emulator ROMs!
    const float rowBaseY = 408.0f;
    const float gap      = FenixTheme::TILE_GAP;
    float curX = FenixTheme::MARGIN_X;
    int totalGames = static_cast<int>(state.filteredIndices.size());
    bool hasAnyRom = false;
    for (int k = 0; emusTab && k < totalGames; ++k) {
        if (state.games[state.filteredIndices[k]].isRomEntry) { hasAnyRom = true; break; }
    }
    bool useSquareTiles = gamesTab || hasAnyRom;
    int maxVisible = useSquareTiles ? ((totalGames < 7) ? totalGames : 7) : ((totalGames < 5) ? totalGames : 5);

    for (int step = 0; step < maxVisible; ++step) {
        int i = (state.selectedIndex + step) % totalGames;
        bool focused = (!state.focusQuickStrip) && (step == 0);
        float tileW = useSquareTiles
            ? (focused ? FenixTheme::TILE_FOCUS_SIZE : FenixTheme::TILE_IDLE_SIZE)
            : (focused ? 236.0f : 184.0f);
        float tileH = useSquareTiles
            ? (focused ? FenixTheme::TILE_FOCUS_SIZE : FenixTheme::TILE_IDLE_SIZE)
            : (focused ? 134.0f : 104.0f);
        float ty = focused ? (rowBaseY - 14.0f) : rowBaseY;
        const FenixScanner::GameEntry& g = state.games[state.filteredIndices[i]];

        bool isWrapCover = false;
        IDirect3DTexture9* coverTex = ResolveGameArtwork(g, false, &isWrapCover);
        DrawGameTile(curX, ty, tileW, tileH, focused, coverTex, isWrapCover);
        if (!useSquareTiles) {
            DrawRoundedRectGradient(curX, ty + tileH * 0.48f, tileW, tileH * 0.52f, FenixTheme::RADIUS_MD, 0x000A0C10, 0xE60A0C10);
            g_fonts.DrawText(curX + 14.0f, ty + tileH - 34.0f, TruncateText(g.title, focused ? 20 : 15),
                             FenixTheme::COLOR_TEXT_PRIMARY, focused ? FenixTheme::FONT_BODY : FenixTheme::FONT_SM);
        } else if (!coverTex) {
            g_fonts.DrawText(curX + 10.0f, ty + tileH - 28.0f, TruncateText(g.title, 12),
                             FenixTheme::COLOR_TEXT_PRIMARY, 0.76f);
        }
        curX += tileW + gap;
    }

    // --- 3. Compact "Apps e servicos" Strip (Focused pill expands, others stay compact) ---
    g_fonts.DrawText(FenixTheme::MARGIN_X, FenixTheme::APP_STRIP_Y - 26.0f,
                     FenixI18n::Tr(FenixI18n::Key::HomeAppsAndServices),
                     FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_SM);

    const char* shortLabels[6] = { "Store", "TV", "Orbita", "Cloud", "Arquivos", "Ajustes" };
    const char* fullLabels[6] = {
        "F3NIX Store",
        "F3NIX TV",
        "Orbita",
        "F3NIX Cloud",
        FenixI18n::Tr(FenixI18n::Key::ScreenFileManager),
        FenixI18n::Tr(FenixI18n::Key::BtnSettings)
    };
    static const char* kQuickCards[6] = {
        "game:\\Assets\\icons\\app_store.png",
        "game:\\Assets\\icons\\app_tv.png",
        "game:\\Assets\\icons\\app_orbita.png",
        "game:\\Assets\\icons\\app_cloud.png",
        "game:\\Assets\\icons\\app_files.png",
        "game:\\Assets\\icons\\app_settings.png"
    };
    const float stripBaseY = FenixTheme::APP_STRIP_Y;
    float pillX = FenixTheme::MARGIN_X;
    for (int i = 0; i < 6; ++i) {
        bool focused = state.focusQuickStrip && (i == state.quickStripIndex);
        float pw = focused ? 210.0f : (state.focusQuickStrip ? 132.0f : 144.0f);
        float ph = focused ? 52.0f : 44.0f;
        float py = focused ? (stripBaseY - 4.0f) : stripBaseY;
        DrawPanel(pillX, py, pw, ph, focused, FenixTheme::RADIUS_MD);
        IDirect3DTexture9* thumb = TryLoadCachedFile(kQuickCards[i]);
        if (thumb) {
            float iconSz = focused ? 34.0f : 28.0f;
            float iconOff = (ph - iconSz) * 0.5f;
            DrawRoundedTexturedRect(pillX + 10.0f, py + iconOff, iconSz, iconSz, 7.0f, thumb,
                                    0.0f, 0.0f, 1.0f, 1.0f, focused ? 0xFFFFFFFF : 0xB8FFFFFF);
        }
        const char* lbl = focused ? fullLabels[i] : shortLabels[i];
        g_fonts.DrawText(pillX + (focused ? 52.0f : 44.0f), py + (ph - 20.0f) * 0.5f,
                         TruncateText(lbl, focused ? 15 : 10),
                         focused ? FenixTheme::COLOR_TEXT_PRIMARY : FenixTheme::COLOR_TEXT_SECONDARY,
                         focused ? 0.86f : 0.78f);
        if (focused) {
            DrawFocusBarBottom(pillX + 18.0f, py + ph + 5.0f, pw - 36.0f);
        }
        pillX += pw + 14.0f;
    }

    // Single unified subtle footer bar (zero duplicate navigation hints)
    g_fonts.DrawText(FenixTheme::MARGIN_X, FenixTheme::FOOTER_BAR_Y + 4.0f,
                     "[LB / RB] Trocar aba     [A] Selecionar     [X] Opcoes",
                     FenixTheme::COLOR_TEXT_MUTED, 0.76f);

    // ========================================================================
    // Modals (Options, Delete Progress/Confirm, OTA Update)
    // ========================================================================

    if (state.quickMenuOpen) {
        DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xCC06080C);
        float mw = 460.0f, mh = 432.0f;
        float mx = (FenixTheme::SCREEN_W - mw) * 0.5f;
        float my = (FenixTheme::SCREEN_H - mh) * 0.5f;
        DrawPanel(mx, my, mw, mh, true, FenixTheme::RADIUS_LG);

        std::string hdrTitle = !state.filteredIndices.empty()
            ? state.games[state.filteredIndices[state.selectedIndex]].title
            : FenixI18n::Tr(FenixI18n::Key::BtnOptions);
        g_fonts.DrawText(mx + 24.0f, my + 22.0f, TruncateText(hdrTitle, 28), FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_SUBTITLE);
        DrawRect(mx + 24.0f, my + 56.0f, mw - 48.0f, 1.0f, FenixTheme::COLOR_DIVIDER);

        const char* optLabels[6] = {
            FenixI18n::Tr(FenixI18n::Key::OptEditName),
            FenixI18n::Tr(FenixI18n::Key::OptRefreshArt),
            FenixI18n::Tr(FenixI18n::Key::OptHideGame),
            FenixI18n::Tr(FenixI18n::Key::OptSystemSettings),
            "Conquistas (Gamerscore)",
            FenixI18n::Tr(FenixI18n::Key::OptUninstall)
        };
        for (int i = 0; i < 6; ++i) {
            float ry = my + 72.0f + i * 50.0f;
            bool sel = (i == state.quickMenuCursor);
            D3DCOLOR bg = sel ? ((i == 5) ? FenixTheme::COLOR_DANGER : FenixTheme::COLOR_SURFACE_FOCUS) : FenixTheme::COLOR_SURFACE_ALT;
            DrawRoundedRect(mx + 20.0f, ry, mw - 40.0f, 42.0f, FenixTheme::RADIUS_SM, bg);
            if (sel && i != 5) DrawFocusBarLeft(mx + 20.0f, ry + 7.0f, 28.0f);
            g_fonts.DrawText(mx + 36.0f, ry + 10.0f, optLabels[i],
                             sel ? 0xFFFFFFFF : ((i == 5) ? 0xFFFCA5A5 : FenixTheme::COLOR_TEXT_SECONDARY),
                             FenixTheme::FONT_BODY);
        }

        SetColorPipeline();
        g_fonts.DrawXboxButtonGlyph(mx + 32.0f, my + mh - 28.0f, 11.0f, FenixFont::XboxButton::A);
        g_fonts.DrawText(mx + 52.0f, my + mh - 38.0f, FenixI18n::Tr(FenixI18n::Key::BtnSelect), FenixTheme::COLOR_TEXT_PRIMARY, 0.84f);
        SetColorPipeline();
        g_fonts.DrawXboxButtonGlyph(mx + 196.0f, my + mh - 28.0f, 11.0f, FenixFont::XboxButton::B);
        g_fonts.DrawText(mx + 216.0f, my + mh - 38.0f, FenixI18n::Tr(FenixI18n::Key::BtnClose), FenixTheme::COLOR_TEXT_SECONDARY, 0.84f);
    }

    if (state.achievementsModalOpen) {
        DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xD806080C);
        float mw = 840.0f, mh = 540.0f;
        float mx = (FenixTheme::SCREEN_W - mw) * 0.5f;
        float my = (FenixTheme::SCREEN_H - mh) * 0.5f;
        DrawPanel(mx, my, mw, mh, true, FenixTheme::RADIUS_LG);

        const FenixAchievements::GameAchievementSummary& sum = state.achievementsModalData;
        g_fonts.DrawText(mx + 28.0f, my + 24.0f, "Conquistas  -  " + TruncateText(state.achievementsModalTitle, 32),
                         FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_SUBTITLE);
        char sumBuf[64];
        F3NIX_SNPRINTF(sumBuf, sizeof(sumBuf), "%d / %d  (%dG / %dG)",
                       sum.unlockedCount, sum.totalCount, sum.earnedG, sum.totalG);
        DrawBadge(mx + mw - 236.0f, my + 24.0f, 208.0f, 28.0f, sumBuf, 0xCC14532D, 0xFF86EFAC);

        float prog = (sum.totalCount > 0) ? (static_cast<float>(sum.unlockedCount) / static_cast<float>(sum.totalCount)) : 0.0f;
        DrawProgressBar(mx + 28.0f, my + 66.0f, mw - 56.0f, 10.0f, prog, 0xFF22C55E);

        int maxVis = 6;
        int totalIt = static_cast<int>(sum.items.size());
        if (totalIt == 0) {
            g_fonts.DrawText(mx + 28.0f, my + 120.0f, "Nenhuma conquista registrada ainda para este titulo.",
                             FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);
        } else {
            for (int row = 0; row < maxVis; ++row) {
                int idx = state.achievementsScroll + row;
                if (idx >= totalIt) break;
                const FenixAchievements::AchievementItem& it = sum.items[idx];
                float ry = my + 92.0f + row * 64.0f;
                DrawRoundedRect(mx + 24.0f, ry, mw - 48.0f, 56.0f, 10.0f,
                                it.unlocked ? 0xCC11261A : 0xAA12161F);
                DrawRoundedRing(mx + 24.0f, ry, mw - 48.0f, 56.0f, 10.0f, 1.0f,
                                it.unlocked ? 0xFF22C55E : FenixTheme::COLOR_BORDER_SUBTLE);
                char gBuf[16];
                F3NIX_SNPRINTF(gBuf, sizeof(gBuf), "%dG", it.gamerscore);
                DrawBadge(mx + 36.0f, ry + 15.0f, 64.0f, 26.0f, gBuf,
                          it.unlocked ? 0xFF16A34A : 0xFF1E293B, 0xFFFFFFFF);
                g_fonts.DrawText(mx + 114.0f, ry + 8.0f, TruncateText(it.title, 44),
                                 it.unlocked ? 0xFFFFFFFF : FenixTheme::COLOR_TEXT_SECONDARY, 0.88f);
                g_fonts.DrawText(mx + 114.0f, ry + 32.0f, TruncateText(it.description, 64),
                                 FenixTheme::COLOR_TEXT_MUTED, 0.72f);
                g_fonts.DrawText(mx + mw - 146.0f, ry + 18.0f,
                                 it.unlocked ? "DESBLOQUEADA" : "BLOQUEADA",
                                 it.unlocked ? 0xFF86EFAC : FenixTheme::COLOR_TEXT_MUTED, 0.70f);
            }
        }
        g_fonts.DrawText(mx + 28.0f, my + mh - 36.0f, "[Cima/Baixo] Rolar     [B] Fechar",
                         FenixTheme::COLOR_TEXT_MUTED, 0.76f);
    }

    if (state.deleteConfirmOpen || state.deleteInProgress || state.deleteDone) {
        DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xCC06080C);
        float mw = 500.0f, mh = 232.0f;
        float mx = (FenixTheme::SCREEN_W - mw) * 0.5f;
        float my = (FenixTheme::SCREEN_H - mh) * 0.5f;
        DrawPanel(mx, my, mw, mh, true, FenixTheme::RADIUS_LG);

        if (state.deleteInProgress) {
            g_fonts.DrawText(mx + 26.0f, my + 26.0f, "Desinstalando...", FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_SUBTITLE);
            g_fonts.DrawText(mx + 26.0f, my + 64.0f, TruncateText(state.deleteTargetTitle, 36), FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);
            DrawProgressBar(mx + 26.0f, my + 122.0f, mw - 52.0f, 16.0f, state.deleteProgress, FenixTheme::COLOR_ACCENT_FENIX);
        } else if (state.deleteDone) {
            g_fonts.DrawText(mx + 26.0f, my + 26.0f,
                             state.deleteSuccess ? "Concluido" : "Erro",
                             state.deleteSuccess ? FenixTheme::COLOR_SUCCESS : FenixTheme::COLOR_DANGER, FenixTheme::FONT_SUBTITLE);
            g_fonts.DrawText(mx + 26.0f, my + 68.0f, TruncateText(state.deleteResultMessage, 42), FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_BODY);
            DrawActionPill(mx + 160.0f, my + 156.0f, 180.0f, 44.0f, FenixFont::XboxButton::A, "OK", true, true);
        } else if (!state.filteredIndices.empty()) {
            const FenixScanner::GameEntry& target = state.games[state.filteredIndices[state.selectedIndex]];
            g_fonts.DrawText(mx + 26.0f, my + 26.0f, FenixI18n::Tr(FenixI18n::Key::DeletePrompt), FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_SUBTITLE);
            g_fonts.DrawText(mx + 26.0f, my + 68.0f, TruncateText(target.title, 36), FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_BODY);

            DrawRoundedRect(mx + 26.0f, my + 156.0f, 206.0f, 44.0f, 22.0f, FenixTheme::COLOR_DANGER);
            SetColorPipeline();
            g_fonts.DrawXboxButtonGlyph(mx + 54.0f, my + 178.0f, 12.0f, FenixFont::XboxButton::A);
            g_fonts.DrawText(mx + 78.0f, my + 167.0f, FenixI18n::Tr(FenixI18n::Key::BtnConfirm), 0xFFFFFFFF, FenixTheme::FONT_BODY);

            DrawActionPill(mx + 256.0f, my + 156.0f, 206.0f, 44.0f,
                           FenixFont::XboxButton::B, FenixI18n::Tr(FenixI18n::Key::BtnCancel), false, false);
        }
    }

    if (state.updateModal.open) {
        DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xCC06080C);
        float mw = 540.0f, mh = 240.0f;
        float mx = (FenixTheme::SCREEN_W - mw) * 0.5f;
        float my = (FenixTheme::SCREEN_H - mh) * 0.5f;
        DrawPanel(mx, my, mw, mh, true, FenixTheme::RADIUS_LG);

        std::string title = "F3NIX v" + state.updateModal.info.version;
        g_fonts.DrawText(mx + 26.0f, my + 24.0f, title, FenixTheme::COLOR_TEXT_PRIMARY, FenixTheme::FONT_SUBTITLE);
        if (!state.updateModal.info.notes.empty()) {
            g_fonts.DrawText(mx + 26.0f, my + 64.0f, TruncateText(state.updateModal.info.notes, 54),
                             FenixTheme::COLOR_TEXT_SECONDARY, FenixTheme::FONT_SM);
        }

        if (state.updateModal.installing) {
            DrawProgressBar(mx + 26.0f, my + 124.0f, mw - 52.0f, 16.0f, state.updateModal.progress, FenixTheme::COLOR_FOCUS);
            g_fonts.DrawText(mx + 26.0f, my + 154.0f, state.updateModal.statusMessage, FenixTheme::COLOR_SUCCESS, FenixTheme::FONT_SM);
        } else {
            DrawActionPill(mx + 26.0f, my + 166.0f, 214.0f, 44.0f, FenixFont::XboxButton::A, "Atualizar", true, true);
            DrawActionPill(mx + 260.0f, my + 166.0f, 180.0f, 44.0f, FenixFont::XboxButton::B, FenixI18n::Tr(FenixI18n::Key::BtnCancel), false, false);
        }
    }

    DrawScreenTransitionFade(state.activeScreen);
    DrawAchievementToastOverlay(state.achievementToast);
    DrawScreenshotFeedbackOverlay(state);
    g_device->EndScene();
#ifdef F3NIX_DEV_CAPTURE
    FenixDevCapture::CaptureFrame(g_device);
#endif
    g_device->Present(NULL, NULL, NULL, NULL);
#else
    (void)state;
#endif
}

} // namespace FenixUI
