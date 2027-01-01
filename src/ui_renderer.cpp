#include "ui_renderer.h"
#include "asset_loader.h"
#include <cstdio>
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

static IDirect3DTexture9* TryLoadCachedFile(const std::string& path) {
    if (path.empty()) return NULL;
    // Fast RAM path: already known on disk -> TextureCache returns RAM pointer in O(log N) with ZERO USB I/O!
    if (g_knownPresentFiles.find(path) != g_knownPresentFiles.end()) {
        return g_textures.GetOrLoadFromFile(path);
    }
    // Budget: decode at most 1 new image from USB per frame so scrolling stays locked at 60 FPS!
    if (g_frameTexLoads >= 1) {
        return NULL;
    }
    // Missing file cooldown: never hit USB more than once every 6 seconds per missing file!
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

// Shaders HLSL nativos do Xbox 360 (converte pixels 1280x720 -> NDC [-1, 1])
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

// PS5-style anti-aliased SDF rounded-rectangle shaders (ps_2_0, Xbox 360 Xenos GPU)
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

static void DrawTexturedRectUV(float x, float y, float w, float h, IDirect3DTexture9* tex, float u0, float v0, float u1, float v1) {
    if (!tex) return;
    TexturedVertex2D verts[4] = {
        { x,     y,     0xFFFFFFFF, u0, v0 },
        { x + w, y,     0xFFFFFFFF, u1, v0 },
        { x,     y + h, 0xFFFFFFFF, u0, v1 },
        { x + w, y + h, 0xFFFFFFFF, u1, v1 },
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
    DrawTexturedRectUV(x, y, w, h, tex, 0.0f, 0.0f, 1.0f, 1.0f);
}

static void DrawRect(float x, float y, float w, float h, D3DCOLOR color) {
    DrawRectGradient(x, y, w, h, color, color);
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

static void DrawRoundedTexturedRect(float x, float y, float w, float h, float radius, IDirect3DTexture9* tex, float u0 = 0.0f, float v0 = 0.0f, float u1 = 1.0f, float v1 = 1.0f, D3DCOLOR tint = 0xFFFFFFFF) {
    if (!tex) return;
    if (!g_psRoundedTex) {
        DrawTexturedRectUV(x, y, w, h, tex, u0, v0, u1, v1);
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

static void DrawDropShadow(float x, float y, float w, float h, float elevation) {
    DrawRoundedRect(x - 2.0f, y + elevation, w + 4.0f, h + 4.0f, 16.0f, 0x55000000);
}

static void DrawFocusRing(float x, float y, float w, float h, float radius = 16.0f) {
    const float gap = 4.0f;
    if (g_psRoundedRing) {
        DrawRoundedRing(x - gap, y - gap, w + gap * 2.0f, h + gap * 2.0f, radius + gap, 2.5f, 0xF2FFFFFF);
        return;
    }
    const float t = 2.0f;
    D3DCOLOR c = FenixTheme::COLOR_BORDER_FOCUS;
    DrawRect(x - gap, y - gap, w + gap * 2.0f, t, c);
    DrawRect(x - gap, y + h + gap - t, w + gap * 2.0f, t, c);
    DrawRect(x - gap, y - gap, t, h + gap * 2.0f, c);
    DrawRect(x + w + gap - t, y - gap, t, h + gap * 2.0f, c);
}

static void DrawLiquidGlassCard(float x, float y, float w, float h, bool focused, IDirect3DTexture9* coverTex = NULL, bool cropFrontBoxArt = false, float radius = 14.0f) {
    DrawDropShadow(x, y, w, h, focused ? 10.0f : 5.0f);

    if (coverTex) {
        if (cropFrontBoxArt) {
            // XboxUnity Cover.jpg is a full DVD wrap with green Xbox 360 top bar; crop pure clean front artwork!
            DrawRoundedTexturedRect(x, y, w, h, radius, coverTex, 0.545f, 0.145f, 0.985f, 0.97f);
        } else {
            DrawRoundedTexturedRect(x, y, w, h, radius, coverTex, 0.0f, 0.0f, 1.0f, 1.0f);
        }
    } else {
        DrawRoundedRectGradient(x, y, w, h, radius, 0xCC111A2E, 0xEE070B14);
        DrawRoundedRing(x, y, w, h, radius, 1.2f, 0x33FFFFFF);
    }

    if (focused) {
        DrawFocusRing(x, y, w, h, radius);
    }
}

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

static std::string ResolveEmulatorArtPath(const std::string& idOrName) {
    std::string low = idOrName;
    for (std::size_t i = 0; i < low.size(); ++i) {
        if (low[i] >= 'A' && low[i] <= 'Z') low[i] = static_cast<char>(low[i] - 'A' + 'a');
    }
    if (low.find("snes") != std::string::npos) return "game:\\Assets\\emulators\\emu_snes360.jpg";
    if (low.find("pcsx") != std::string::npos || low.find("ps1") != std::string::npos || low.find("psx") != std::string::npos) return "game:\\Assets\\emulators\\emu_pcsxr.jpg";
    if (low.find("retroarch") != std::string::npos) return "game:\\Assets\\emulators\\emu_retroarch.jpg";
    if (low.find("fba") != std::string::npos || low.find("arcade") != std::string::npos) return "game:\\Assets\\emulators\\emu_fbanext.jpg";
    if (low.find("genesis") != std::string::npos || low.find("mega") != std::string::npos) return "game:\\Assets\\emulators\\emu_genesis.jpg";
    if (low.find("fce") != std::string::npos || low.find("nes") != std::string::npos) return "game:\\Assets\\emulators\\emu_fce360.jpg";
    if (low.find("vba") != std::string::npos || low.find("gba") != std::string::npos) return "game:\\Assets\\emulators\\emu_vba360.jpg";
    if (low.find("mupen") != std::string::npos || low.find("n64") != std::string::npos) return "game:\\Assets\\emulators\\emu_mupen64.jpg";
    if (low.find("ppsspp") != std::string::npos || low.find("psp") != std::string::npos) return "game:\\Assets\\emulators\\emu_ppsspp.jpg";
    if (low.find("scumm") != std::string::npos) return "game:\\Assets\\emulators\\emu_scummvm.jpg";
    if (low.find("dosbox") != std::string::npos || low.find("dos") != std::string::npos) return "game:\\Assets\\emulators\\emu_dosbox.jpg";
    return "";
}

static IDirect3DTexture9* ResolveGameArtwork(const FenixScanner::GameEntry& g, bool preferBg, bool* outIsWrapCover = NULL) {
    if (outIsWrapCover) *outIsWrapCover = false;
    std::string artId = ResolveArtId(g);
    if (preferBg) {
        if (!g.bgPath.empty() && g.bgPath.find("Covers\\") == std::string::npos) {
            IDirect3DTexture9* t = TryLoadCachedFile(g.bgPath);
            if (t) return t;
        }
        if (!artId.empty()) {
            IDirect3DTexture9* t = TryLoadCachedFile("game:\\Assets\\Backdrops\\" + artId + ".jpg");
            if (t) return t;
        }
        // Never stretch a box cover or 64x64 icon as a full-screen wallpaper!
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
            // Only apply XboxUnity wrap UV crop if it's a real 8-hex Xbox 360 TitleID (not a Steam portrait cover)
            if (outIsWrapCover && !g.titleId.empty()) *outIsWrapCover = true;
            return t;
        }
    }
    // If this entry is an emulator, use its custom emulator artwork!
    if (g.type == FenixScanner::GameType::Emulator) {
        std::string emuArt = ResolveEmulatorArtPath(g.title);
        if (!emuArt.empty()) {
            IDirect3DTexture9* t = TryLoadCachedFile(emuArt);
            if (t) return t;
        }
    }
    // Never stretch tiny 64x64 embedded STFS icons as full-screen 720p wallpapers!
    if (!preferBg && !g.embeddedIconPng.empty()) {
        return g_textures.GetOrLoadFromMemory(artId.empty() ? g.title : artId, g.embeddedIconPng);
    }
    return NULL;
}

static D3DCOLOR TempColor(float tempC) {
    if (tempC >= 76.0f) return FenixTheme::COLOR_TEMP_HOT;
    if (tempC >= 70.0f) return FenixTheme::COLOR_TEMP_WARN;
    return FenixTheme::COLOR_TEMP_OK;
}

static void DrawSubScreenHeader(const char* title, const std::string& subtitle) {
    // Rich F3NIX Liquid Glass atmospheric backdrop for all sub-screens
    DrawRectGradient(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xFF0D1629, 0xFF050810);
    DrawRectGradient(0.0f, 0.0f, FenixTheme::SCREEN_W, 240.0f, 0x2638BDF8, 0x00050810);
    DrawRectGradient(0.0f, 0.0f, 520.0f, 180.0f, 0x22FF6B2B, 0x00050810);

    // Subtle frosted header band + brand wordmark on top-right
    DrawRectGradient(0.0f, 0.0f, FenixTheme::SCREEN_W, 92.0f, 0xAA080E1C, 0x00080E1C);
    DrawRect(FenixTheme::MARGIN_X, 88.0f, FenixTheme::SCREEN_W - FenixTheme::MARGIN_X * 2.0f, 1.0f, 0x26FFFFFF);
    g_fonts.DrawText(FenixTheme::MARGIN_X, 20.0f, title, 0xFFFFFFFF, 1.25f);
    if (!subtitle.empty()) {
        g_fonts.DrawText(FenixTheme::MARGIN_X, 56.0f, subtitle, 0xAAFFFFFF, 0.86f);
    }
    IDirect3DTexture9* wm = TryLoadCachedFile("game:\\Assets\\f3nix_wordmark.png");
    if (wm) {
        DrawTexturedRect(FenixTheme::SCREEN_W - FenixTheme::MARGIN_X - 126.0f, 22.0f, 126.0f, 34.0f, wm);
    }
}

static void RenderFileManagerScreen(const AppState& state) {
    const FileManagerState& fm = state.fileManager;
    std::string pathLabel = fm.currentPath.empty() ? "Drives (Hdd1 / Usb0 / HddX)" : fm.currentPath;
    DrawSubScreenHeader(FenixI18n::Tr(FenixI18n::Key::ScreenFileManager), pathLabel);

    float px = FenixTheme::MARGIN_X;
    float py = 112.0f;
    float pw = FenixTheme::SCREEN_W - FenixTheme::MARGIN_X * 2.0f;
    float ph = 496.0f;
    DrawLiquidGlassCard(px, py, pw, ph, false);

    const float rowH = 44.0f;
    int total = static_cast<int>(fm.items.size());
    for (int row = 0; row < 10; ++row) {
        int idx = fm.scrollOffset + row;
        if (idx >= total) break;
        const FenixFileManager::FileItem& item = fm.items[idx];
        float ry = py + 18.0f + row * rowH;
        bool focused = (idx == fm.selectedIndex);
        if (focused) {
            DrawRect(px + 14.0f, ry, pw - 28.0f, rowH - 4.0f, 0x5538BDF8);
        }
        std::string label = (item.isDirectory ? "[DIR] " : "      ") + item.name;
        g_fonts.DrawText(px + 28.0f, ry + 10.0f, label,
                         focused ? FenixTheme::COLOR_TEXT_PRIMARY : FenixTheme::COLOR_TEXT_SECONDARY);
    }

    if (!fm.statusMessage.empty()) {
        g_fonts.DrawText(px, 622.0f, fm.statusMessage, FenixTheme::COLOR_TEMP_OK);
    }

    float fy = FenixTheme::FOOTER_BAR_Y;
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 14.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::A);
    g_fonts.DrawText(px + 34.0f, fy, FenixI18n::Tr(FenixI18n::Key::FmOpen), FenixTheme::COLOR_TEXT_PRIMARY);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 154.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::X);
    g_fonts.DrawText(px + 174.0f, fy, FenixI18n::Tr(FenixI18n::Key::FmCopy), FenixTheme::COLOR_TEXT_SECONDARY);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 294.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::Y);
    g_fonts.DrawText(px + 314.0f, fy, FenixI18n::Tr(FenixI18n::Key::FmPaste), FenixTheme::COLOR_TEXT_SECONDARY);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 444.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::B);
    g_fonts.DrawText(px + 464.0f, fy, FenixI18n::Tr(FenixI18n::Key::BtnBack), FenixTheme::COLOR_TEXT_SECONDARY);
}

static void RenderCloudBrowserScreen(const AppState& state) {
    const CloudBrowserState& cb = state.cloudBrowser;
    std::string sub = "Servidor: " + state.settings.cloudHost + "   |   Pasta: " + cb.currentPath;
    DrawSubScreenHeader("F3NIX Cloud — Nuvem Pessoal & Saves", sub);

    float px = FenixTheme::MARGIN_X;
    float py = 106.0f;
    float leftW = 742.0f;
    float rightX = px + leftW + 22.0f;
    float rightW = FenixTheme::SCREEN_W - rightX - px;
    float panelH = 498.0f;

    // Left Pane: Cloud Drive Explorer (rounded Liquid Glass)
    DrawRoundedRectGradient(px, py, leftW, panelH, 16.0f, 0xCC0E172B, 0xEE070B14);
    DrawRoundedRing(px, py, leftW, panelH, 16.0f, 1.2f, 0x2EFFFFFF);

    if (!cb.online) {
        g_fonts.DrawText(px + 28.0f, py + 36.0f, "Nuvem indisponivel ou sem token privado", 0xFFF59E0B, 1.05f);
        g_fonts.DrawText(px + 28.0f, py + 78.0f, "Verifique sua conexao e o token em fenix.ini.", 0xAAFFFFFF, 0.88f);
    } else if (cb.entries.empty()) {
        g_fonts.DrawText(px + 28.0f, py + 36.0f, "Nenhum arquivo nesta pasta na nuvem.", 0xCCFFFFFF, 1.0f);
        g_fonts.DrawText(px + 28.0f, py + 74.0f, "Envie jogos ou saves pelo painel f3nix-admin na VPS.", 0x99FFFFFF, 0.86f);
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
                DrawRoundedRectGradient(px + 14.0f, ry, leftW - 28.0f, rowH - 6.0f, 12.0f, 0xDDFF7A3D, 0xDDE04E14);
            } else {
                DrawRoundedRect(px + 14.0f, ry, leftW - 28.0f, rowH - 6.0f, 12.0f, 0x33162238);
            }
            // Badge pill [DIR] or [ARQ]
            DrawRoundedRect(px + 24.0f, ry + 8.0f, 64.0f, 24.0f, 12.0f,
                            e.isDirectory ? (focused ? 0x44FFFFFF : 0x5538BDF8) : 0x4494A3B8);
            g_fonts.DrawText(px + 34.0f, ry + 11.0f, e.isDirectory ? "DIR" : "ARQ", 0xFFFFFFFF, 0.78f);
            std::string nameShow = e.name.size() > 38 ? (e.name.substr(0, 37) + "...") : e.name;
            g_fonts.DrawText(px + 102.0f, ry + 10.0f, nameShow,
                             focused ? 0xFFFFFFFF : 0xDDFFFFFF, 0.92f);
        }
    }

    // Right Pane: Cloud Status & Purpose Summary Card
    DrawRoundedRectGradient(rightX, py, rightW, panelH, 16.0f, 0xCC101B32, 0xEE070B14);
    DrawRoundedRing(rightX, py, rightW, panelH, 16.0f, 1.2f, cb.online ? 0x5538BDF8 : 0x55F59E0B);

    // Status Pill
    DrawRoundedRect(rightX + 24.0f, py + 24.0f, 136.0f, 30.0f, 15.0f, cb.online ? 0xFF16A34A : 0xFFD97706);
    g_fonts.DrawText(rightX + 42.0f, py + 29.0f, cb.online ? "ONLINE" : "OFFLINE", 0xFFFFFFFF, 0.88f);

    g_fonts.DrawText(rightX + 24.0f, py + 74.0f, "Seu Servidor Privado", 0xFFFFFFFF, 1.12f);
    g_fonts.DrawText(rightX + 24.0f, py + 110.0f, state.settings.cloudHost, 0xFF38BDF8, 0.90f);
    DrawRect(rightX + 24.0f, py + 148.0f, rightW - 48.0f, 1.0f, 0x22FFFFFF);

    g_fonts.DrawText(rightX + 24.0f, py + 168.0f, "O que voce pode fazer:", 0xEEFFFFFF, 0.94f);
    g_fonts.DrawText(rightX + 24.0f, py + 206.0f, "- Baixar jogos de /Games para o HD", 0xBBFFFFFF, 0.84f);
    g_fonts.DrawText(rightX + 24.0f, py + 238.0f, "- Acessar backups de /Saves", 0xBBFFFFFF, 0.84f);
    g_fonts.DrawText(rightX + 24.0f, py + 270.0f, "- Sincronizar capas e metadados", 0xBBFFFFFF, 0.84f);

    if (cb.downloading) {
        float barX = rightX + 24.0f;
        float barY = py + 340.0f;
        float barW = rightW - 48.0f;
        float p = cb.downloadProgress;
        if (p < 0.0f) p = 0.0f;
        if (p > 1.0f) p = 1.0f;
        g_fonts.DrawText(barX, barY - 28.0f, "Baixando arquivo...", 0xFF38BDF8, 0.88f);
        DrawRoundedRect(barX, barY, barW, 20.0f, 10.0f, 0x661E293B);
        DrawRoundedRectGradient(barX, barY, barW * p, 20.0f, 10.0f, 0xFFFF7A3D, 0xFFE04E14);
        char progBuf[96];
        F3NIX_SNPRINTF(progBuf, sizeof(progBuf), "%d%% concluido", static_cast<int>(p * 100.0f));
        g_fonts.DrawText(barX, barY + 28.0f, progBuf, 0xEEFFFFFF, 0.85f);
    } else if (!cb.statusMessage.empty()) {
        DrawRoundedRect(rightX + 24.0f, py + 332.0f, rightW - 48.0f, 64.0f, 12.0f, 0x44162238);
        g_fonts.DrawText(rightX + 36.0f, py + 352.0f, cb.statusMessage,
                         cb.online ? 0xFF4ADE80 : 0xFFFBBF24, 0.84f);
    }

    float fy = FenixTheme::FOOTER_BAR_Y;
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 14.0f, fy + 10.0f, 12.0f, FenixFont::XboxButton::A);
    g_fonts.DrawText(px + 36.0f, fy, "Abrir / Baixar", 0xFFFFFFFF, 0.92f);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 214.0f, fy + 10.0f, 12.0f, FenixFont::XboxButton::Y);
    g_fonts.DrawText(px + 236.0f, fy, "Atualizar", 0xCCFFFFFF, 0.92f);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 374.0f, fy + 10.0f, 12.0f, FenixFont::XboxButton::B);
    g_fonts.DrawText(px + 396.0f, fy, FenixI18n::Tr(FenixI18n::Key::BtnBack), 0xCCFFFFFF, 0.92f);
}

static void RenderStreamPlayScreen(const AppState& state) {
    const StreamPlayState& sp = state.streamPlay;
    std::string sub = "Host: " + sp.config.hostIp + "  |  UDP 47990 / 720p 60 FPS";
    DrawSubScreenHeader(FenixI18n::Tr(FenixI18n::Key::ScreenStreamPlay), sub);

    static const char* kPresets[4] = {
        "NVIDIA GeForce NOW",
        "Steam Big Picture",
        "Epic / Game Pass",
        "Next-Gen Emulators"
    };
    static const char* kPresetArt[4] = {
        "game:\\Assets\\stream\\geforce_now.png",
        "game:\\Assets\\stream\\steam.jpg",
        "game:\\Assets\\stream\\epic_gamepass.jpg",
        "game:\\Assets\\stream\\nextgen_emulators.png"
    };

    float cardW = 264.0f;
    float cardH = 164.0f;
    float gap = 22.0f;
    float startX = FenixTheme::MARGIN_X;
    float startY = 144.0f;

    for (int i = 0; i < 4; ++i) {
        float x = startX + i * (cardW + gap);
        bool focused = (i == sp.selectedPreset);
        IDirect3DTexture9* artTex = TryLoadCachedFile(kPresetArt[i]);
        DrawLiquidGlassCard(x, startY, cardW, cardH, focused, artTex, false, 16.0f);
        if (artTex) {
            DrawRoundedRectGradient(x, startY + cardH * 0.45f, cardW, cardH * 0.55f, 16.0f, 0x00060911, 0xEE060911);
        }
        g_fonts.DrawText(x + 18.0f, startY + cardH - 36.0f, kPresets[i],
                         focused ? 0xFFFFFFFF : 0xCCFFFFFF, 0.92f);
    }

    float statusY = 348.0f;
    DrawLiquidGlassCard(startX, statusY, FenixTheme::SCREEN_W - startX * 2.0f, 130.0f, sp.connected);
    g_fonts.DrawText(startX + 28.0f, statusY + 32.0f, sp.statusMessage,
                     sp.connected ? FenixTheme::COLOR_TEMP_OK : FenixTheme::COLOR_TEXT_PRIMARY);
    g_fonts.DrawText(startX + 28.0f, statusY + 74.0f,
                     "Run tools/f3nix_stream_host.py on your PC to receive XInput & stream video.",
                     FenixTheme::COLOR_TEXT_SECONDARY);

    float fy = FenixTheme::FOOTER_BAR_Y;
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(startX + 14.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::A);
    g_fonts.DrawText(startX + 34.0f, fy,
                     sp.connected ? FenixI18n::Tr(FenixI18n::Key::StreamDisconnect)
                                  : FenixI18n::Tr(FenixI18n::Key::StreamConnect),
                     FenixTheme::COLOR_TEXT_PRIMARY);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(startX + 234.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::X);
    g_fonts.DrawText(startX + 254.0f, fy, "Edit Host IP", FenixTheme::COLOR_TEXT_SECONDARY);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(startX + 434.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::B);
    g_fonts.DrawText(startX + 454.0f, fy, FenixI18n::Tr(FenixI18n::Key::BtnBack), FenixTheme::COLOR_TEXT_SECONDARY);
}

static void DrawTogglePill(float x, float y, bool on) {
    D3DCOLOR bg = on ? 0xFF16A34A : 0xFF334155;
    DrawRoundedRect(x, y, 52.0f, 26.0f, 13.0f, bg);
    DrawRoundedRing(x, y, 52.0f, 26.0f, 13.0f, 1.0f, 0x44FFFFFF);
    float kx = on ? (x + 29.0f) : (x + 3.0f);
    DrawRoundedRect(kx, y + 3.0f, 20.0f, 20.0f, 10.0f, 0xFFFFFFFF);
}

static void RenderSettingsScreen(const AppState& state) {
    const SettingsScreenState& st = state.settingsScreen;
    std::string sub = st.launchCfg.fileFound
        ? ("Dashlaunch ativo: " + st.launchCfg.loadedPath)
        : "Dashlaunch: launch.ini nao encontrado";
    DrawSubScreenHeader(FenixI18n::Tr(FenixI18n::Key::BtnSettings), sub);

    // Left Sidebar (PS5 Rounded Liquid Glass navigation)
    float sx = FenixTheme::MARGIN_X;
    float sy = 104.0f;
    float sw = 314.0f;
    float sh = 516.0f;
    DrawRoundedRectGradient(sx, sy, sw, sh, 16.0f, 0xCC0E172B, 0xEE070B14);
    DrawRoundedRing(sx, sy, sw, sh, 16.0f, 1.2f, 0x2AFFFFFF);

    char fanBuf[24];
    if (state.settings.fanSpeedPercent <= 0) {
        F3NIX_SNPRINTF(fanBuf, sizeof(fanBuf), "Auto");
    } else {
        F3NIX_SNPRINTF(fanBuf, sizeof(fanBuf), "%d%%", state.settings.fanSpeedPercent);
    }

    static const char* kNavLabels[10] = {
        "Idioma / Language",
        "Cooler (SMC Fan)",
        "Servidor FTP",
        "Web Control API",
        "LiveBlock (Protecao)",
        "NoUpdater",
        "System Link / XLink",
        "Backup Cloud Saves",
        "Atualizar Capas HD",
        "Abrir F3NIX Store"
    };

    for (int i = 0; i < 10; ++i) {
        float ry = sy + 14.0f + i * 48.0f;
        bool focused = (i == st.selectedIndex);
        if (focused) {
            DrawRoundedRectGradient(sx + 12.0f, ry, sw - 24.0f, 40.0f, 12.0f, 0xEEFF7A3D, 0xEEE04E14);
        } else {
            DrawRoundedRect(sx + 12.0f, ry, sw - 24.0f, 40.0f, 12.0f, 0x22162238);
        }
        g_fonts.DrawText(sx + 26.0f, ry + 10.0f, kNavLabels[i],
                         focused ? 0xFFFFFFFF : 0xCCFFFFFF, 0.88f);
    }

    // Right Pane — Top Card: System Link / XLink Kai Hero
    float rx = 392.0f;
    float rw = FenixTheme::SCREEN_W - rx - FenixTheme::MARGIN_X;
    DrawRoundedRectGradient(rx, sy, rw, 134.0f, 16.0f, 0xCC111D36, 0xEE070B14);
    DrawRoundedRing(rx, sy, rw, 134.0f, 16.0f, 1.3f, state.systemLink.pingPatchEnabled ? 0x6622C55E : 0x44FFFFFF);
    D3DCOLOR slBadge = state.systemLink.pingPatchEnabled ? 0xFF16A34A : 0xFFD97706;
    DrawRoundedRect(rx + 24.0f, sy + 18.0f, 194.0f, 26.0f, 13.0f, slBadge);
    g_fonts.DrawText(rx + 36.0f, sy + 22.0f,
                     state.systemLink.pingPatchEnabled ? "SYSTEM LINK READY" : "PINGPATCH OFF",
                     0xFFFFFFFF, 0.78f);
    g_fonts.DrawText(rx + 24.0f, sy + 56.0f, "Multiplayer Online Gratis (XLink Kai / LiNK)",
                     0xFFFFFFFF, 1.02f);
    g_fonts.DrawText(rx + 24.0f, sy + 92.0f, state.systemLink.summary,
                     0xAAFFFFFF, 0.85f);

    // Right Pane — 2x2 Rounded Glass Toggle Cards
    const char* cardTitles[4] = {
        "Dashlaunch LiveBlock",
        "Dashlaunch NoUpdater",
        "FTP & Web Control",
        "Idioma & Regiao"
    };
    std::string cardSubs[4];
    cardSubs[0] = st.launchCfg.liveblock ? "DNS Xbox Live bloqueado" : "Desativado (use offline)";
    cardSubs[1] = st.launchCfg.noupdater ? "Updates bloqueados" : "Updates permitidos";
    cardSubs[2] = std::string(state.settings.ftpEnabled ? "FTP ON" : "FTP OFF") + " | " +
                  (state.settings.webApiEnabled ? "Web ON" : "Web OFF");
    cardSubs[3] = FenixI18n::GetLanguageLabel(FenixI18n::GetLanguage());
    bool cardOn[4] = {
        st.launchCfg.liveblock,
        st.launchCfg.noupdater,
        state.settings.ftpEnabled || state.settings.webApiEnabled,
        true
    };

    float cw = (rw - 20.0f) * 0.5f;
    float ch = 104.0f;
    for (int idx = 0; idx < 4; ++idx) {
        int col = idx % 2;
        int row = idx / 2;
        float cx = rx + col * (cw + 20.0f);
        float cy = sy + 152.0f + row * (ch + 16.0f);
        DrawRoundedRectGradient(cx, cy, cw, ch, 14.0f, 0xCC101A2F, 0xEE070B14);
        DrawRoundedRing(cx, cy, cw, ch, 14.0f, 1.1f, 0x2AFFFFFF);
        g_fonts.DrawText(cx + 20.0f, cy + 22.0f, cardTitles[idx], 0xFFFFFFFF, 0.92f);
        g_fonts.DrawText(cx + 20.0f, cy + 56.0f, cardSubs[idx], 0xAAFFFFFF, 0.80f);
        DrawTogglePill(cx + cw - 72.0f, cy + 38.0f, cardOn[idx]);
    }

    // Right Pane — Bottom SMC Hardware Telemetry Bar
    float ty = sy + 394.0f;
    DrawRoundedRectGradient(rx, ty, rw, 122.0f, 16.0f, 0xCC101A2F, 0xEE070B14);
    DrawRoundedRing(rx, ty, rw, 122.0f, 16.0f, 1.1f, 0x2AFFFFFF);
    g_fonts.DrawText(rx + 24.0f, ty + 16.0f, "Telemetria de Hardware (SMC)", 0xAAFFFFFF, 0.85f);

    const char* mNames[4] = { "CPU", "GPU", "eDRAM", "FAN" };
    float mVals[4] = { state.temps.cpu, state.temps.gpu, state.temps.edram,
                       state.settings.fanSpeedPercent > 0 ? static_cast<float>(state.settings.fanSpeedPercent) : 60.0f };
    for (int i = 0; i < 4; ++i) {
        float mx = rx + 24.0f + i * ((rw - 48.0f) * 0.25f);
        char vbuf[24];
        if (i < 3) {
            F3NIX_SNPRINTF(vbuf, sizeof(vbuf), "%.0fC", mVals[i]);
        } else {
            F3NIX_SNPRINTF(vbuf, sizeof(vbuf), "%s", fanBuf);
        }
        g_fonts.DrawText(mx, ty + 48.0f, mNames[i], 0xAAFFFFFF, 0.82f);
        g_fonts.DrawText(mx + 68.0f, ty + 46.0f, vbuf, 0xFFFFFFFF, 0.95f);
        float pct = mVals[i] / 100.0f;
        if (pct < 0.05f) pct = 0.05f;
        if (pct > 1.0f) pct = 1.0f;
        DrawRoundedRect(mx, ty + 84.0f, 152.0f, 10.0f, 5.0f, 0x661E293B);
        DrawRoundedRect(mx, ty + 84.0f, 152.0f * pct, 10.0f, 5.0f, i < 3 ? TempColor(mVals[i]) : FenixTheme::COLOR_ACCENT_FENIX);
    }

    if (!st.statusMessage.empty()) {
        g_fonts.DrawText(sx, 632.0f, st.statusMessage, 0xFF4ADE80, 0.88f);
    }

    float fy = FenixTheme::FOOTER_BAR_Y;
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(sx + 14.0f, fy + 10.0f, 12.0f, FenixFont::XboxButton::A);
    g_fonts.DrawText(sx + 36.0f, fy, "Alternar / Executar", 0xFFFFFFFF, 0.92f);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(sx + 254.0f, fy + 10.0f, 12.0f, FenixFont::XboxButton::B);
    g_fonts.DrawText(sx + 276.0f, fy, FenixI18n::Tr(FenixI18n::Key::BtnBack), 0xCCFFFFFF, 0.92f);
}

static void RenderEmulatorHubScreen(const AppState& state) {
    const EmulatorHubState& eh = state.emulatorHub;
    DrawSubScreenHeader(FenixI18n::Tr(FenixI18n::Key::TabEmulators), "Hdd1:\\Emuladores  |  Usb0:\\Emuladores");

    float px = FenixTheme::MARGIN_X;
    float py = 112.0f;
    float pw = FenixTheme::SCREEN_W - FenixTheme::MARGIN_X * 2.0f;
    float ph = 496.0f;
    DrawLiquidGlassCard(px, py, pw, ph, false);

    const float rowH = 44.0f;
    int total = static_cast<int>(eh.emulators.size());
    for (int row = 0; row < 10; ++row) {
        int idx = eh.scrollOffset + row;
        if (idx >= total) break;
        const FenixEmulators::EmulatorProfile& emu = eh.emulators[idx];
        float ry = py + 18.0f + row * rowH;
        bool focused = (idx == eh.selectedIndex);
        if (focused) {
            DrawRect(px + 14.0f, ry, pw - 28.0f, rowH - 4.0f, 0x5538BDF8);
        }
        char line[160];
        F3NIX_SNPRINTF(line, sizeof(line), "[%s] %s (%s) - %d ROMs",
                       emu.installed ? "OK" : "--", emu.name.c_str(), emu.system.c_str(), emu.romCount);
        D3DCOLOR col = focused
            ? FenixTheme::COLOR_TEXT_PRIMARY
            : (emu.installed ? FenixTheme::COLOR_TEMP_OK : FenixTheme::COLOR_TEXT_SECONDARY);
        g_fonts.DrawText(px + 28.0f, ry + 10.0f, line, col);
    }

    if (!eh.statusMessage.empty()) {
        g_fonts.DrawText(px, 622.0f, eh.statusMessage, FenixTheme::COLOR_TEMP_WARN);
    }

    float fy = FenixTheme::FOOTER_BAR_Y;
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 14.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::A);
    g_fonts.DrawText(px + 34.0f, fy, FenixI18n::Tr(FenixI18n::Key::BtnPlay), FenixTheme::COLOR_TEXT_PRIMARY);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 174.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::Y);
    g_fonts.DrawText(px + 194.0f, fy, FenixI18n::Tr(FenixI18n::Key::CloudRefresh), FenixTheme::COLOR_TEXT_SECONDARY);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 344.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::B);
    g_fonts.DrawText(px + 364.0f, fy, FenixI18n::Tr(FenixI18n::Key::BtnBack), FenixTheme::COLOR_TEXT_SECONDARY);
}

static void RenderStoreScreen(const AppState& state) {
    const StoreScreenState& ss = state.storeScreen;
    int tabIdx = (ss.categoryFilter >= 0 && ss.categoryFilter < 5) ? ss.categoryFilter : 0;
    DrawSubScreenHeader("F3NIX Store", "Emuladores, Homebrew, Mods e Traducoes 1-Clique");

    float px = FenixTheme::MARGIN_X;
    float pw = FenixTheme::SCREEN_W - px * 2.0f;
    int total = static_cast<int>(ss.packages.size());

    // Rounded Category Tab Pills ([LB] ... [RB])
    static const char* const kTabNames[5] = { "Todos", "Emuladores", "Utilitarios", "Mods", "Traducoes" };
    float tx = px;
    float ty = 100.0f;
    for (int t = 0; t < 5; ++t) {
        float tw = (t == 0) ? 104.0f : 146.0f;
        bool active = (t == tabIdx);
        if (active) {
            DrawRoundedRectGradient(tx, ty, tw, 34.0f, 17.0f, 0xFFFF7A3D, 0xFFE04E14);
        } else {
            DrawRoundedRect(tx, ty, tw, 34.0f, 17.0f, 0x55162238);
            DrawRoundedRing(tx, ty, tw, 34.0f, 17.0f, 1.0f, 0x26FFFFFF);
        }
        g_fonts.DrawText(tx + 18.0f, ty + 7.0f, kTabNames[t], active ? 0xFFFFFFFF : 0xBBFFFFFF, 0.86f);
        tx += tw + 12.0f;
    }

    // Featured Hero Banner (Rounded Liquid Glass + Large Artwork Preview on Right)
    float heroY = 148.0f;
    float heroH = 204.0f;
    DrawRoundedRectGradient(px, heroY, pw, heroH, 18.0f, 0xDD121E38, 0xEE070B14);
    DrawRoundedRing(px, heroY, pw, heroH, 18.0f, 1.4f, 0x4438BDF8);
    if (total > 0 && ss.selectedIndex < total) {
        const FenixStore::StorePackage& active = ss.packages[ss.selectedIndex];
        std::string heroArtPath = ResolveEmulatorArtPath(active.id + " " + active.name);
        IDirect3DTexture9* heroArt = !heroArtPath.empty() ? TryLoadCachedFile(heroArtPath) : NULL;
        if (heroArt) {
            DrawRoundedTexturedRect(px + pw - 336.0f, heroY + 14.0f, 316.0f, 176.0f, 14.0f, heroArt);
            DrawRoundedRing(px + pw - 336.0f, heroY + 14.0f, 316.0f, 176.0f, 14.0f, 1.2f, 0x44FFFFFF);
        }
        D3DCOLOR badgeCol = 0xFF0284C7;
        if (active.category == "Emulator") badgeCol = 0xFFE04E14;
        else if (active.category == "Mod") badgeCol = 0xFF7C3AED;
        else if (active.category == "Translation") badgeCol = 0xFF16A34A;
        DrawRoundedRect(px + 28.0f, heroY + 20.0f, 152.0f, 26.0f, 13.0f, badgeCol);
        g_fonts.DrawText(px + 42.0f, heroY + 24.0f, active.category, 0xFFFFFFFF, 0.82f);
        g_fonts.DrawText(px + 28.0f, heroY + 58.0f, active.name, 0xFFFFFFFF, 1.45f);
        std::string sub = !active.description.empty()
            ? active.description
            : "Pacote verificado  |  Instalacao automatica 1-Clique";
        if (sub.size() > 64) sub = sub.substr(0, 63) + "...";
        g_fonts.DrawText(px + 28.0f, heroY + 102.0f, sub, 0xBBFFFFFF, 0.88f);

        // Two Hero Pill Buttons: [A] Ver Detalhes + [X] Instalar Agora
        DrawRoundedRectGradient(px + 28.0f, heroY + 140.0f, 198.0f, 44.0f, 22.0f, 0xFFFF8347, 0xFFD9480F);
        DrawRoundedRectGradient(px + 36.0f, heroY + 142.0f, 182.0f, 16.0f, 8.0f, 0x38FFFFFF, 0x00FFFFFF);
        SetColorPipeline();
        g_fonts.DrawXboxButtonGlyph(px + 56.0f, heroY + 162.0f, 12.0f, FenixFont::XboxButton::A);
        g_fonts.DrawText(px + 80.0f, heroY + 152.0f, "Ver Detalhes", 0xFFFFFFFF, 0.94f);

        DrawRoundedRect(px + 242.0f, heroY + 140.0f, 194.0f, 44.0f, 22.0f, 0x88162238);
        DrawRoundedRing(px + 242.0f, heroY + 140.0f, 194.0f, 44.0f, 22.0f, 1.2f, 0x44FFFFFF);
        SetColorPipeline();
        g_fonts.DrawXboxButtonGlyph(px + 270.0f, heroY + 162.0f, 12.0f, FenixFont::XboxButton::X);
        g_fonts.DrawText(px + 294.0f, heroY + 152.0f, "Instalar", 0xFFFFFFFF, 0.94f);
    }

    // 4-Column Rounded Liquid Glass Store Cards (with real emulator artwork + live horizontal scroll!)
    char catHdr[64];
    F3NIX_SNPRINTF(catHdr, sizeof(catHdr), "Catalogo Disponivel (%d/%d)", total > 0 ? (ss.selectedIndex + 1) : 0, total);
    g_fonts.DrawText(px, 368.0f, catHdr, 0xCCFFFFFF, 0.94f);
    float cw = 274.0f;
    float ch = 198.0f;
    float gap = 24.0f;
    static const D3DCOLOR kAccents[4] = { 0xFFE04E14, 0xFF0284C7, 0xFF7C3AED, 0xFF16A34A };

    int startIdx = ss.scrollOffset;
    for (int col = 0; col < 4; ++col) {
        int idx = startIdx + col;
        if (idx >= total) break;
        const FenixStore::StorePackage& pkg = ss.packages[idx];
        float cx = px + col * (cw + gap);
        float cy = 402.0f;
        bool focused = (idx == ss.selectedIndex);
        std::string cardArtPath = ResolveEmulatorArtPath(pkg.id + " " + pkg.name);
        IDirect3DTexture9* cardArt = !cardArtPath.empty() ? TryLoadCachedFile(cardArtPath) : NULL;

        if (cardArt) {
            DrawLiquidGlassCard(cx, cy, cw, ch, focused, cardArt, false, 16.0f);
            DrawRoundedRectGradient(cx, cy + 88.0f, cw, ch - 88.0f, 16.0f, 0x00060911, 0xEE060911);
            std::string pkgName = pkg.name.size() > 19 ? (pkg.name.substr(0, 18) + "...") : pkg.name;
            g_fonts.DrawText(cx + 18.0f, cy + 132.0f, pkgName, 0xFFFFFFFF, 0.96f);
            g_fonts.DrawText(cx + 18.0f, cy + 162.0f, pkg.category, 0xCC38BDF8, 0.80f);
        } else {
            DrawDropShadow(cx, cy, cw, ch, focused ? 10.0f : 5.0f);
            DrawRoundedRectGradient(cx, cy, cw, ch, 16.0f,
                                    focused ? 0xEE182848 : 0xCC0E172B,
                                    focused ? 0xF20A101E : 0xEE070B14);
            if (focused) DrawFocusRing(cx, cy, cw, ch, 16.0f);
            else DrawRoundedRing(cx, cy, cw, ch, 16.0f, 1.1f, 0x2AFFFFFF);

            DrawRoundedRect(cx + 20.0f, cy + 20.0f, 52.0f, 52.0f, 14.0f, kAccents[col % 4]);
            std::string abbr = pkg.id.size() >= 3 ? pkg.id.substr(0, 3) : pkg.id;
            g_fonts.DrawText(cx + 29.0f, cy + 36.0f, abbr, 0xFFFFFFFF, 0.92f);

            std::string pkgName = pkg.name.size() > 18 ? (pkg.name.substr(0, 17) + "...") : pkg.name;
            g_fonts.DrawText(cx + 20.0f, cy + 92.0f, pkgName, 0xFFFFFFFF, 0.94f);
            g_fonts.DrawText(cx + 20.0f, cy + 124.0f, pkg.category, 0xAAFFFFFF, 0.80f);
            DrawRoundedRect(cx + 20.0f, cy + 154.0f, 126.0f, 24.0f, 12.0f, focused ? 0x55FF6B2B : 0x4438BDF8);
            g_fonts.DrawText(cx + 32.0f, cy + 157.0f, "1-Clique", 0xFFFFFFFF, 0.78f);
        }
    }

    if (!ss.statusMessage.empty()) {
        g_fonts.DrawText(px, 616.0f, ss.statusMessage, 0xFF4ADE80, 0.90f);
    }

    float fy = FenixTheme::FOOTER_BAR_Y;
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 14.0f, fy + 10.0f, 12.0f, FenixFont::XboxButton::A);
    g_fonts.DrawText(px + 36.0f, fy, "Ver Detalhes", 0xFFFFFFFF, 0.92f);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 194.0f, fy + 10.0f, 12.0f, FenixFont::XboxButton::X);
    g_fonts.DrawText(px + 216.0f, fy, "Instalar Direto", 0xFF38BDF8, 0.92f);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 394.0f, fy + 10.0f, 12.0f, FenixFont::XboxButton::B);
    g_fonts.DrawText(px + 416.0f, fy, FenixI18n::Tr(FenixI18n::Key::BtnBack), 0xCCFFFFFF, 0.92f);
    g_fonts.DrawText(px + 540.0f, fy, "[LB / RB] Categoria", 0xAAFFFFFF, 0.90f);

    // Store Item Detail Modal (opened with [A])
    if (ss.detailOpen && total > 0 && ss.selectedIndex < total) {
        const FenixStore::StorePackage& pkg = ss.packages[ss.selectedIndex];
        DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xBB04070E);
        float mw = 760.0f, mh = 430.0f;
        float mx = (FenixTheme::SCREEN_W - mw) * 0.5f;
        float my = (FenixTheme::SCREEN_H - mh) * 0.5f;
        DrawRoundedRectGradient(mx, my, mw, mh, 20.0f, 0xF2121E38, 0xF8070B14);
        DrawRoundedRing(mx, my, mw, mh, 20.0f, 1.5f, 0x6638BDF8);

        std::string artPath = ResolveEmulatorArtPath(pkg.id + " " + pkg.name);
        IDirect3DTexture9* artTex = !artPath.empty() ? TryLoadCachedFile(artPath) : NULL;
        if (artTex) {
            DrawRoundedTexturedRect(mx + 28.0f, my + 28.0f, 320.0f, 180.0f, 14.0f, artTex);
            DrawRoundedRing(mx + 28.0f, my + 28.0f, 320.0f, 180.0f, 14.0f, 1.2f, 0x44FFFFFF);
        }

        float infoX = artTex ? (mx + 372.0f) : (mx + 32.0f);
        DrawRoundedRect(infoX, my + 32.0f, 146.0f, 26.0f, 13.0f, 0xFFE04E14);
        g_fonts.DrawText(infoX + 14.0f, my + 36.0f, pkg.category, 0xFFFFFFFF, 0.82f);
        g_fonts.DrawText(infoX, my + 72.0f, pkg.name, 0xFFFFFFFF, 1.35f);
        g_fonts.DrawText(infoX, my + 116.0f, "ID: " + pkg.id, 0xAAFFFFFF, 0.85f);
        if (!pkg.installDir.empty()) {
            g_fonts.DrawText(infoX, my + 146.0f, "Destino: " + pkg.installDir, 0xFF38BDF8, 0.82f);
        }

        std::string desc = !pkg.description.empty()
            ? pkg.description
            : "Pacote oficial verificado pelo ecossistema F3NIX. Pronto para instalacao automatica 1-Clique.";
        g_fonts.DrawText(mx + 28.0f, my + 236.0f, desc, 0xDDFFFFFF, 0.90f);
        if (!ss.statusMessage.empty()) {
            g_fonts.DrawText(mx + 28.0f, my + 286.0f, ss.statusMessage, 0xFF4ADE80, 0.92f);
        }

        // Action Pills inside Detail Modal
        DrawRoundedRectGradient(mx + 28.0f, my + mh - 74.0f, 240.0f, 46.0f, 23.0f, 0xFFFF8347, 0xFFD9480F);
        SetColorPipeline();
        g_fonts.DrawXboxButtonGlyph(mx + 56.0f, my + mh - 51.0f, 12.0f, FenixFont::XboxButton::X);
        g_fonts.DrawText(mx + 82.0f, my + mh - 61.0f, "Instalar Agora", 0xFFFFFFFF, 0.96f);

        DrawRoundedRect(mx + 288.0f, my + mh - 74.0f, 176.0f, 46.0f, 23.0f, 0x88162238);
        DrawRoundedRing(mx + 288.0f, my + mh - 74.0f, 176.0f, 46.0f, 23.0f, 1.2f, 0x44FFFFFF);
        SetColorPipeline();
        g_fonts.DrawXboxButtonGlyph(mx + 316.0f, my + mh - 51.0f, 12.0f, FenixFont::XboxButton::B);
        g_fonts.DrawText(mx + 342.0f, my + mh - 61.0f, "Fechar", 0xEEFFFFFF, 0.96f);
    }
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

void Renderer::Shutdown() {
#ifdef _XBOX
    g_fonts.Shutdown();
    g_textures.Clear();
    if (g_vdeclColor) { g_vdeclColor->Release(); g_vdeclColor = NULL; }
    if (g_vdeclTex)   { g_vdeclTex->Release();   g_vdeclTex = NULL; }
    if (g_vsColor)    { g_vsColor->Release();    g_vsColor = NULL; }
    if (g_psColor)    { g_psColor->Release();    g_psColor = NULL; }
    if (g_vsTex)          { g_vsTex->Release();          g_vsTex = NULL; }
    if (g_psTex)          { g_psTex->Release();          g_psTex = NULL; }
    if (g_psRoundedColor) { g_psRoundedColor->Release(); g_psRoundedColor = NULL; }
    if (g_psRoundedTex)   { g_psRoundedTex->Release();   g_psRoundedTex = NULL; }
    if (g_psRoundedRing)  { g_psRoundedRing->Release();  g_psRoundedRing = NULL; }
    if (g_device)     { g_device->Release();     g_device = NULL; }
    if (g_d3d)        { g_d3d->Release();        g_d3d = NULL; }
#endif
}

static void DrawScreenshotFeedbackOverlay(const AppState& state) {
    DWORD now = GetTickCount();
    if (state.screenshotFlashEnd == 0 || now < state.screenshotFlashStart || now > state.screenshotFlashEnd) {
        return;
    }
    // Crisp glowing camera-shutter border frame around all 4 edges + top-center toast pill
    const float b = 8.0f;
    DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, b, 0xEE38BDF8);
    DrawRect(0.0f, FenixTheme::SCREEN_H - b, FenixTheme::SCREEN_W, b, 0xEE38BDF8);
    DrawRect(0.0f, 0.0f, b, FenixTheme::SCREEN_H, 0xEE38BDF8);
    DrawRect(FenixTheme::SCREEN_W - b, 0.0f, b, FenixTheme::SCREEN_H, 0xEE38BDF8);
    DrawRoundedRing(6.0f, 6.0f, FenixTheme::SCREEN_W - 12.0f, FenixTheme::SCREEN_H - 12.0f, 14.0f, 3.0f, 0xFFFFFFFF);

    float pw = 292.0f, ph = 42.0f;
    float px = (FenixTheme::SCREEN_W - pw) * 0.5f;
    float py = 20.0f;
    DrawRoundedRectGradient(px, py, pw, ph, 21.0f, 0xEE0E172B, 0xF5070B14);
    DrawRoundedRing(px, py, pw, ph, 21.0f, 1.5f, 0xEE38BDF8);
    DrawRoundedRect(px + 16.0f, py + 15.0f, 12.0f, 12.0f, 6.0f, 0xFF4ADE80);
    g_fonts.DrawText(px + 38.0f, py + 10.0f, "Screenshot salvo no PC!", 0xFFFFFFFF, 0.90f);
}

void Renderer::RenderFrame(const AppState& state) {
#ifdef _XBOX
    if (!g_device) return;

    g_frameTexLoads = 0;
    g_device->Clear(0, NULL, D3DCLEAR_TARGET, FenixTheme::COLOR_BG_BASE, 1.0f, 0);
    g_device->BeginScene();
    SetColorPipeline();

    if (state.splashActive) {
        DrawRectGradient(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xFF0B1426, 0xFF060911);
        IDirect3DTexture9* logoTex = g_textures.GetOrLoadFromFile("game:\\Assets\\f3nix_logo.png");
        if (!logoTex) logoTex = g_textures.GetOrLoadFromFile("Usb0:\\F3NIX\\Assets\\f3nix_logo.png");
        if (!logoTex) logoTex = g_textures.GetOrLoadFromFile("Hdd1:\\F3NIX\\Assets\\f3nix_logo.png");
        if (logoTex) {
            DrawTexturedRect(440.0f, 130.0f, 400.0f, 360.0f, logoTex);
        } else {
            g_fonts.DrawText(540.0f, 280.0f, "F3NIX", 0xFFFF6B2B, 2.2f);
        }
        const char* statusMsg = !state.launchIniFound
            ? "F3NIX  |  launch.ini NOT FOUND (Use Offline)"
            : (state.liveblockActive
                ? FenixI18n::Tr(FenixI18n::Key::SplashUnlockOn)
                : FenixI18n::Tr(FenixI18n::Key::SplashUnlockOff));
        D3DCOLOR statusCol = (state.launchIniFound && state.liveblockActive)
            ? FenixTheme::COLOR_TEMP_OK
            : FenixTheme::COLOR_TEMP_WARN;
        g_fonts.DrawText(460.0f, 540.0f, statusMsg, statusCol);
        g_device->EndScene();
        g_device->Present(NULL, NULL, NULL, NULL);
        return;
    }

    if (state.activeScreen == Screen::FileManager) {
        RenderFileManagerScreen(state);
        DrawScreenshotFeedbackOverlay(state);
        g_device->EndScene();
        g_device->Present(NULL, NULL, NULL, NULL);
        return;
    }
    if (state.activeScreen == Screen::CloudBrowser) {
        RenderCloudBrowserScreen(state);
        DrawScreenshotFeedbackOverlay(state);
        g_device->EndScene();
        g_device->Present(NULL, NULL, NULL, NULL);
        return;
    }
    if (state.activeScreen == Screen::StreamPlay) {
        RenderStreamPlayScreen(state);
        DrawScreenshotFeedbackOverlay(state);
        g_device->EndScene();
        g_device->Present(NULL, NULL, NULL, NULL);
        return;
    }
    if (state.activeScreen == Screen::Settings) {
        RenderSettingsScreen(state);
        DrawScreenshotFeedbackOverlay(state);
        g_device->EndScene();
        g_device->Present(NULL, NULL, NULL, NULL);
        return;
    }
    if (state.activeScreen == Screen::EmulatorHub) {
        RenderEmulatorHubScreen(state);
        DrawScreenshotFeedbackOverlay(state);
        g_device->EndScene();
        g_device->Present(NULL, NULL, NULL, NULL);
        return;
    }
    if (state.activeScreen == Screen::Store) {
        RenderStoreScreen(state);
        DrawScreenshotFeedbackOverlay(state);
        g_device->EndScene();
        g_device->Present(NULL, NULL, NULL, NULL);
        return;
    }

    // Ambient F3NIX Liquid Glass backdrop (#060911 obsidian + subtle Phoenix Orange & Sky Cyan glow)
    DrawRectGradient(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xFF0B1120, 0xFF060911);
    DrawRectGradient(0.0f, 0.0f, FenixTheme::SCREEN_W, 280.0f, 0x2438BDF8, 0x00060911);
    DrawRectGradient(0.0f, 0.0f, 540.0f, 220.0f, 0x22FF6B2B, 0x00060911);

    if (!state.filteredIndices.empty()) {
        int selIdx = state.selectedIndex;
        DWORD nowTick = GetTickCount();
        if (selIdx != g_lastSelectedIdx) {
            g_lastSelectedIdx = selIdx;
            g_selectionChangedTick = nowTick;
        }
        const FenixScanner::GameEntry& active = state.games[state.filteredIndices[selIdx]];
        // Debounce new USB backdrop decode by 320ms so rapid Left/Right scrolling stays 100% fluid!
        std::string artId = ResolveArtId(active);
        std::string bdPath = !artId.empty() ? ("game:\\Assets\\Backdrops\\" + artId + ".jpg") : "";
        bool bdAlreadyInRam = !bdPath.empty() && (g_knownPresentFiles.find(bdPath) != g_knownPresentFiles.end());
        if (bdAlreadyInRam || (nowTick - g_selectionChangedTick) >= 320) {
            bool bgIsWrap = false;
            IDirect3DTexture9* resolvedBg = ResolveGameArtwork(active, true, &bgIsWrap);
            g_activeBackdropTex = resolvedBg;
            g_activeBackdropIsWrap = bgIsWrap;
        }
        if (g_activeBackdropTex) {
            if (g_activeBackdropIsWrap) {
                // Clean bannerless HD front artwork crop (zero back-cover text or green Xbox bar!)
                DrawTexturedRectUV(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, g_activeBackdropTex, 0.55f, 0.16f, 0.98f, 0.88f);
            } else {
                DrawTexturedRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, g_activeBackdropTex);
            }
            // Light cinematic vignette so the full-screen wallpaper shines vibrantly
            DrawRectGradient(0.0f, 0.0f, FenixTheme::SCREEN_W, 140.0f, 0x88060911, 0x00060911);
            DrawRectGradient(0.0f, FenixTheme::SCREEN_H * 0.45f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H * 0.55f,
                             0x00060911, 0xDE060911);
            DrawRectGradient(0.0f, 0.0f, FenixTheme::SCREEN_W * 0.52f, FenixTheme::SCREEN_H, 0x48060911, 0x00060911);
        }
    }

    // Floating F3NIX Top Bar (official wordmark + Games/Emulators + live telemetry & clock)
    IDirect3DTexture9* wordmarkTex = TryLoadCachedFile("game:\\Assets\\f3nix_wordmark.png");
    if (wordmarkTex) {
        DrawTexturedRect(56.0f, 18.0f, 142.0f, 38.0f, wordmarkTex);
    } else {
        g_fonts.DrawText(56.0f, 22.0f, "F3NIX", 0xFFFF6B2B, 1.25f);
    }

    bool gamesTab = (state.activeCategory == FenixScanner::Category::Games);
    g_fonts.DrawText(238.0f, 25.0f, "Games", gamesTab ? 0xFFFFFFFF : 0x99FFFFFF, gamesTab ? 1.12f : 1.02f);
    g_fonts.DrawText(334.0f, 25.0f, "Emulators", !gamesTab ? 0xFFFFFFFF : 0x99FFFFFF, !gamesTab ? 1.12f : 1.02f);
    if (gamesTab) {
        DrawRoundedRect(238.0f, 54.0f, 64.0f, 3.0f, 1.5f, 0xFFFF6B2B);
    } else {
        DrawRoundedRect(334.0f, 54.0f, 94.0f, 3.0f, 1.5f, 0xFF38BDF8);
    }

    SYSTEMTIME st;
    GetLocalTime(&st);
    char clockBuf[32];
    std::sprintf(clockBuf, "%02d:%02d", static_cast<int>(st.wHour), static_cast<int>(st.wMinute));
    char tempBuf[48];
    std::sprintf(tempBuf, "CPU %dC", static_cast<int>(state.temps.cpu));

    DrawRoundedRect(962.0f, 20.0f, 118.0f, 30.0f, 15.0f, 0x66060911);
    DrawRoundedRing(962.0f, 20.0f, 118.0f, 30.0f, 15.0f, 1.0f, 0x28FFFFFF);
    DrawRoundedRect(972.0f, 30.0f, 10.0f, 10.0f, 5.0f, TempColor(state.temps.cpu));
    g_fonts.DrawText(990.0f, 24.0f, tempBuf, 0xEEFFFFFF, 0.85f);
    g_fonts.DrawText(1136.0f, 22.0f, clockBuf, 0xFFFFFFFF, 1.10f);

    // Larger, Bannerless PS5-style Rounded Game Carousel (infinite wrap-around display!)
    const float kTileRowY = 76.0f;
    const float kFocusSz  = 132.0f;
    const float kIdleSz   = 96.0f;
    const float kTileGap  = 16.0f;
    float curX = 56.0f;
    int totalGames = static_cast<int>(state.filteredIndices.size());
    for (int step = 0; step < totalGames && curX < FenixTheme::SCREEN_W - 56.0f; ++step) {
        int i = (state.selectedIndex + step) % totalGames;
        bool focused = (!state.focusQuickStrip) && (step == 0);
        float size = focused ? kFocusSz : kIdleSz;
        float rad  = focused ? 18.0f : 14.0f;
        const FenixScanner::GameEntry& g = state.games[state.filteredIndices[i]];

        bool isWrapCover = false;
        IDirect3DTexture9* coverTex = ResolveGameArtwork(g, false, &isWrapCover);

        DrawLiquidGlassCard(curX, kTileRowY, size, size, focused, coverTex, isWrapCover, rad);
        if (!coverTex) {
            std::string shortTitle = g.title.size() > 13 ? (g.title.substr(0, 12) + ".") : g.title;
            g_fonts.DrawText(curX + 10.0f, kTileRowY + size - 30.0f,
                             shortTitle, 0xFFFFFFFF, 0.78f);
        }
        curX += size + kTileGap;
    }

    // Hero Title & Clean Subtitle (without GOD/XBLA/XEX technical badges)
    const float kHeroY = 334.0f;
    if (!state.filteredIndices.empty()) {
        const FenixScanner::GameEntry& active = state.games[state.filteredIndices[state.selectedIndex]];
        g_fonts.DrawText(58.0f, kHeroY + 2.0f, active.title, 0xAA000000, 1.85f);
        g_fonts.DrawText(56.0f, kHeroY, active.title, 0xFFFFFFFF, 1.85f);
        std::string playStr = state.playtime.FormatPlaytime(active.titleId.empty() ? active.title : active.titleId);
        g_fonts.DrawText(58.0f, kHeroY + 52.0f, playStr, 0xCCFFFFFF, 0.92f);
    } else {
        g_fonts.DrawText(56.0f, kHeroY, "F3NIX Next-Gen", 0xFFFFFFFF, 1.85f);
        g_fonts.DrawText(56.0f, kHeroY + 52.0f, "Press LB/RB to switch category", 0xCCFFFFFF, 0.92f);
    }

    // F3NIX Liquid Glass Glossy Pill CTA Buttons (Play + Options)
    const float kCtaY = 424.0f;
    bool playFocused = !state.focusQuickStrip;
    DrawDropShadow(56.0f, kCtaY, 192.0f, 48.0f, 6.0f);
    if (playFocused) {
        DrawRoundedRectGradient(56.0f, kCtaY, 192.0f, 48.0f, 24.0f, 0xFFFF8347, 0xFFD9480F);
        DrawRoundedRectGradient(64.0f, kCtaY + 2.0f, 176.0f, 18.0f, 9.0f, 0x44FFFFFF, 0x00FFFFFF);
        DrawRoundedRing(52.0f, kCtaY - 4.0f, 200.0f, 56.0f, 28.0f, 2.0f, 0xCCFFFFFF);
    } else {
        DrawRoundedRectGradient(56.0f, kCtaY, 192.0f, 48.0f, 24.0f, 0xAA162238, 0xCC0A101E);
        DrawRoundedRing(56.0f, kCtaY, 192.0f, 48.0f, 24.0f, 1.2f, 0x44FFFFFF);
    }
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(86.0f, kCtaY + 24.0f, 13.0f, FenixFont::XboxButton::A);
    g_fonts.DrawText(112.0f, kCtaY + 13.0f, FenixI18n::Tr(FenixI18n::Key::BtnPlay), 0xFFFFFFFF, 1.02f);

    DrawDropShadow(266.0f, kCtaY, 172.0f, 48.0f, 5.0f);
    DrawRoundedRectGradient(266.0f, kCtaY, 172.0f, 48.0f, 24.0f, 0xAA162238, 0xCC0A101E);
    DrawRoundedRectGradient(274.0f, kCtaY + 2.0f, 156.0f, 16.0f, 8.0f, 0x26FFFFFF, 0x00FFFFFF);
    DrawRoundedRing(266.0f, kCtaY, 172.0f, 48.0f, 24.0f, 1.2f, 0x44FFFFFF);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(294.0f, kCtaY + 24.0f, 13.0f, FenixFont::XboxButton::X);
    g_fonts.DrawText(320.0f, kCtaY + 13.0f, FenixI18n::Tr(FenixI18n::Key::BtnOptions), 0xF0FFFFFF, 0.98f);

    // Bottom Full-Bleed PS5-style "Quick Access" Row (5 spacious cards — Emulators is in top tab!)
    g_fonts.DrawText(56.0f, 514.0f, "Quick Access", 0xBBFFFFFF, 0.90f);

    static const char* kQuickLabels[5] = {
        "F3NIX Store", "Orbita", "F3NIX Cloud", "File Manager", "Settings"
    };
    static const char* kQuickCards[5] = {
        "game:\\Assets\\cards\\card_store.jpg",
        "game:\\Assets\\cards\\card_orbita.jpg",
        "game:\\Assets\\cards\\card_cloud.jpg",
        "game:\\Assets\\cards\\card_files.jpg",
        "game:\\Assets\\cards\\card_settings.jpg"
    };
    const float kStripY = 544.0f;
    const float kCardW  = 222.0f;
    const float kCardH  = 96.0f;
    const float kCardGap = 14.0f;
    for (int i = 0; i < 5; ++i) {
        float x = 56.0f + i * (kCardW + kCardGap);
        bool focused = state.focusQuickStrip && (i == state.quickStripIndex);
        IDirect3DTexture9* cardTex = TryLoadCachedFile(kQuickCards[i]);
        DrawLiquidGlassCard(x, kStripY, kCardW, kCardH, focused, cardTex, false, 14.0f);
        if (cardTex) {
            DrawRoundedRectGradient(x, kStripY + 38.0f, kCardW, kCardH - 38.0f, 14.0f, 0x00060911, 0xD8060911);
        }
        g_fonts.DrawText(x + 17.0f, kStripY + 63.0f, kQuickLabels[i], 0xAA000000, 0.95f);
        g_fonts.DrawText(x + 16.0f, kStripY + 62.0f, kQuickLabels[i], 0xFFFFFFFF, 0.95f);
    }

    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(740.0f, 668.0f, 11.0f, FenixFont::XboxButton::Start);
    g_fonts.DrawText(760.0f, 658.0f, FenixI18n::Tr(FenixI18n::Key::BtnSettings), 0xBBFFFFFF, 0.88f);
    g_fonts.DrawText(1030.0f, 658.0f, state.activeUser.gamertag, 0xFFFFFFFF, 0.88f);

    if (state.quickMenuOpen) {
        DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xAA04070E);
        float mw = 480.0f, mh = 392.0f;
        float mx = (FenixTheme::SCREEN_W - mw) * 0.5f;
        float my = (FenixTheme::SCREEN_H - mh) * 0.5f;
        DrawRoundedRectGradient(mx, my, mw, mh, 18.0f, 0xEE10192D, 0xF5070B14);
        DrawRoundedRing(mx, my, mw, mh, 18.0f, 1.5f, 0x4438BDF8);

        std::string hdrTitle = !state.filteredIndices.empty()
            ? state.games[state.filteredIndices[state.selectedIndex]].title
            : "Opcoes do Jogo";
        if (hdrTitle.size() > 28) hdrTitle = hdrTitle.substr(0, 27) + "...";
        g_fonts.DrawText(mx + 26.0f, my + 24.0f, hdrTitle, 0xFFFFFFFF, 1.15f);
        DrawRect(mx + 26.0f, my + 60.0f, mw - 52.0f, 1.0f, 0x33FFFFFF);

        static const char* kOptItems[5] = {
            "Editar Nome do Jogo",
            "Atualizar Capa e Wallpaper",
            "Ocultar Jogo",
            "Configuracoes do Sistema",
            "Desinstalar Jogo"
        };
        for (int i = 0; i < 5; ++i) {
            float ry = my + 76.0f + i * 52.0f;
            bool sel = (i == state.quickMenuCursor);
            if (sel) {
                DrawRoundedRectGradient(mx + 20.0f, ry, mw - 40.0f, 44.0f, 12.0f,
                    (i == 4) ? 0xCCEF4444 : 0xDDFF6B2B,
                    (i == 4) ? 0xCC991B1B : 0xDDE04E14);
            } else {
                DrawRoundedRect(mx + 20.0f, ry, mw - 40.0f, 44.0f, 12.0f, 0x44152238);
            }
            g_fonts.DrawText(mx + 38.0f, ry + 11.0f, kOptItems[i],
                sel ? 0xFFFFFFFF : ((i == 4) ? 0xFFFCA5A5 : 0xDDFFFFFF), 0.95f);
        }

        SetColorPipeline();
        g_fonts.DrawXboxButtonGlyph(mx + 36.0f, my + mh - 28.0f, 11.0f, FenixFont::XboxButton::A);
        g_fonts.DrawText(mx + 56.0f, my + mh - 38.0f, "Selecionar", 0xEEFFFFFF, 0.85f);
        SetColorPipeline();
        g_fonts.DrawXboxButtonGlyph(mx + 210.0f, my + mh - 28.0f, 11.0f, FenixFont::XboxButton::B);
        g_fonts.DrawText(mx + 230.0f, my + mh - 38.0f, "Fechar", 0xBBFFFFFF, 0.85f);
    }

    if (state.deleteConfirmOpen || state.deleteInProgress || state.deleteDone) {
        DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xBB04070E);
        float mw = 520.0f, mh = 240.0f;
        float mx = (FenixTheme::SCREEN_W - mw) * 0.5f;
        float my = (FenixTheme::SCREEN_H - mh) * 0.5f;
        DrawRoundedRectGradient(mx, my, mw, mh, 18.0f, 0xEE10192D, 0xF5070B14);
        DrawRoundedRing(mx, my, mw, mh, 18.0f, 1.5f,
                        state.deleteDone ? (state.deleteSuccess ? 0xAA22C55E : 0xAAEF4444) : 0x88FF6B2B);

        if (state.deleteInProgress) {
            g_fonts.DrawText(mx + 28.0f, my + 28.0f, "Desinstalando jogo...", 0xFFFFFFFF, 1.15f);
            g_fonts.DrawText(mx + 28.0f, my + 68.0f, state.deleteTargetTitle, 0xCCFFFFFF, 0.92f);
            float bx = mx + 28.0f, by = my + 126.0f, bw = mw - 56.0f, bh = 22.0f;
            float p = state.deleteProgress;
            if (p < 0.08f) p = 0.08f;
            if (p > 1.0f) p = 1.0f;
            DrawRoundedRect(bx, by, bw, bh, 11.0f, 0x661E293B);
            DrawRoundedRectGradient(bx, by, bw * p, bh, 11.0f, 0xFFFF7A3D, 0xFFE04E14);
            g_fonts.DrawText(bx, by + 34.0f, "Removendo arquivos do armazenamento...", 0xAAFFFFFF, 0.85f);
        } else if (state.deleteDone) {
            g_fonts.DrawText(mx + 28.0f, my + 28.0f,
                             state.deleteSuccess ? "Desinstalacao concluida" : "Falha ao desinstalar",
                             state.deleteSuccess ? 0xFF4ADE80 : 0xFFF87171, 1.15f);
            g_fonts.DrawText(mx + 28.0f, my + 74.0f, state.deleteResultMessage, 0xEEFFFFFF, 0.92f);
            DrawRoundedRectGradient(mx + 170.0f, my + 162.0f, 180.0f, 44.0f, 22.0f, 0xFFFF7A3D, 0xFFE04E14);
            SetColorPipeline();
            g_fonts.DrawXboxButtonGlyph(mx + 206.0f, my + 184.0f, 12.0f, FenixFont::XboxButton::A);
            g_fonts.DrawText(mx + 232.0f, my + 173.0f, "OK", 0xFFFFFFFF, 1.0f);
        } else if (!state.filteredIndices.empty()) {
            const FenixScanner::GameEntry& target = state.games[state.filteredIndices[state.selectedIndex]];
            g_fonts.DrawText(mx + 28.0f, my + 28.0f, FenixI18n::Tr(FenixI18n::Key::DeletePrompt), 0xFFFFFFFF, 1.10f);
            g_fonts.DrawText(mx + 28.0f, my + 72.0f, target.title, 0xCCFFFFFF, 0.95f);

            DrawRoundedRectGradient(mx + 28.0f, my + 162.0f, 210.0f, 44.0f, 22.0f, 0xFFEF4444, 0xFF991B1B);
            SetColorPipeline();
            g_fonts.DrawXboxButtonGlyph(mx + 56.0f, my + 184.0f, 12.0f, FenixFont::XboxButton::A);
            g_fonts.DrawText(mx + 80.0f, my + 173.0f, FenixI18n::Tr(FenixI18n::Key::BtnConfirm), 0xFFFFFFFF, 0.95f);

            DrawRoundedRect(mx + 266.0f, my + 162.0f, 210.0f, 44.0f, 22.0f, 0x88162238);
            DrawRoundedRing(mx + 266.0f, my + 162.0f, 210.0f, 44.0f, 22.0f, 1.2f, 0x44FFFFFF);
            SetColorPipeline();
            g_fonts.DrawXboxButtonGlyph(mx + 294.0f, my + 184.0f, 12.0f, FenixFont::XboxButton::B);
            g_fonts.DrawText(mx + 318.0f, my + 173.0f, FenixI18n::Tr(FenixI18n::Key::BtnCancel), 0xEEFFFFFF, 0.95f);
        }
    }

    if (state.updateModal.open) {
        DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xAA000000);
        float mw = 560.0f, mh = 250.0f;
        float mx = (FenixTheme::SCREEN_W - mw) * 0.5f;
        float my = (FenixTheme::SCREEN_H - mh) * 0.5f;
        DrawLiquidGlassCard(mx, my, mw, mh, true);

        std::string title = "F3NIX Update Available: v" + state.updateModal.info.version;
        g_fonts.DrawText(mx + 28.0f, my + 26.0f, title, FenixTheme::COLOR_TEXT_PRIMARY);
        if (!state.updateModal.info.notes.empty()) {
            g_fonts.DrawText(mx + 28.0f, my + 68.0f, state.updateModal.info.notes, FenixTheme::COLOR_TEXT_SECONDARY, 0.85f);
        }

        if (state.updateModal.installing) {
            float bx = mx + 28.0f, by = my + 130.0f, bw = mw - 56.0f, bh = 24.0f;
            float p = state.updateModal.progress;
            if (p < 0.0f) p = 0.0f;
            if (p > 1.0f) p = 1.0f;
            DrawRect(bx, by, bw, bh, 0x881E293B);
            DrawRect(bx, by, bw * p, bh, 0xFF38BDF8);
            g_fonts.DrawText(bx, by + 34.0f, state.updateModal.statusMessage, FenixTheme::COLOR_TEMP_OK, 0.85f);
        } else {
            if (!state.updateModal.statusMessage.empty()) {
                g_fonts.DrawText(mx + 28.0f, my + 118.0f, state.updateModal.statusMessage, FenixTheme::COLOR_TEMP_WARN, 0.85f);
            }
            SetColorPipeline();
            g_fonts.DrawXboxButtonGlyph(mx + 44.0f, my + 196.0f, 13.0f, FenixFont::XboxButton::A);
            g_fonts.DrawText(mx + 68.0f, my + 184.0f, "Update Now", FenixTheme::COLOR_TEMP_OK);

            SetColorPipeline();
            g_fonts.DrawXboxButtonGlyph(mx + 290.0f, my + 196.0f, 13.0f, FenixFont::XboxButton::B);
            g_fonts.DrawText(mx + 314.0f, my + 184.0f, "Later", FenixTheme::COLOR_TEXT_PRIMARY);
        }
    }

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
