#include "ui_renderer.h"
#include "asset_loader.h"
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
static FenixAssets::TextureCache g_textures;
static FenixFont::FontRenderer g_fonts;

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

static void DrawTexturedRect(float x, float y, float w, float h, IDirect3DTexture9* tex) {
    if (!tex) return;
    TexturedVertex2D verts[4] = {
        { x,     y,     0xFFFFFFFF, 0.0f, 0.0f },
        { x + w, y,     0xFFFFFFFF, 1.0f, 0.0f },
        { x,     y + h, 0xFFFFFFFF, 0.0f, 1.0f },
        { x + w, y + h, 0xFFFFFFFF, 1.0f, 1.0f },
    };
    g_device->SetTexture(0, tex);
    g_device->SetVertexDeclaration(g_vdeclTex);
    g_device->SetVertexShader(g_vsTex);
    g_device->SetPixelShader(g_psTex);
    g_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, verts, sizeof(TexturedVertex2D));
    SetColorPipeline();
}

static void DrawRect(float x, float y, float w, float h, D3DCOLOR color) {
    DrawRectGradient(x, y, w, h, color, color);
}

static void DrawDropShadow(float x, float y, float w, float h, float elevation) {
    DrawRect(x - 3.0f, y + elevation, w + 6.0f, h + 4.0f, FenixTheme::COLOR_SHADOW_SOFT);
}

static void DrawFocusRing(float x, float y, float w, float h) {
    const float gap = 4.0f;
    const float t = 2.0f;
    D3DCOLOR c = FenixTheme::COLOR_BORDER_FOCUS;
    DrawRect(x - gap, y - gap, w + gap * 2.0f, t, c);
    DrawRect(x - gap, y + h + gap - t, w + gap * 2.0f, t, c);
    DrawRect(x - gap, y - gap, t, h + gap * 2.0f, c);
    DrawRect(x + w + gap - t, y - gap, t, h + gap * 2.0f, c);
}

static void DrawLiquidGlassCard(float x, float y, float w, float h, bool focused, IDirect3DTexture9* coverTex = NULL) {
    DrawDropShadow(x, y, w, h, focused ? 12.0f : 6.0f);

    if (coverTex) {
        DrawTexturedRect(x, y, w, h, coverTex);
        DrawRectGradient(x, y + h * 0.55f, w, h * 0.45f, 0x00000000, 0xAA000000);
    } else {
        DrawRectGradient(x, y, w, h, FenixTheme::COLOR_GLASS_CARD_TOP, FenixTheme::COLOR_GLASS_CARD_BOT);
    }

    if (focused) {
        DrawFocusRing(x, y, w, h);
    }
}

static D3DCOLOR TempColor(float tempC) {
    if (tempC >= 76.0f) return FenixTheme::COLOR_TEMP_HOT;
    if (tempC >= 70.0f) return FenixTheme::COLOR_TEMP_WARN;
    return FenixTheme::COLOR_TEMP_OK;
}

static void DrawSubScreenHeader(const char* title, const std::string& subtitle) {
    DrawRectGradient(0.0f, 0.0f, FenixTheme::SCREEN_W, 96.0f, 0xCC0B1220, 0x440B1220);
    g_fonts.DrawText(FenixTheme::MARGIN_X, 24.0f, title, FenixTheme::COLOR_TEXT_PRIMARY);
    if (!subtitle.empty()) {
        g_fonts.DrawText(FenixTheme::MARGIN_X, 58.0f, subtitle, FenixTheme::COLOR_TEXT_SECONDARY);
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
    std::string sub = cb.currentPath + "  |  " + (cb.online ? "ONLINE" : "OFFLINE");
    DrawSubScreenHeader(FenixI18n::Tr(FenixI18n::Key::ScreenCloudBrowser), sub);

    float px = FenixTheme::MARGIN_X;
    float py = 112.0f;
    float pw = FenixTheme::SCREEN_W - FenixTheme::MARGIN_X * 2.0f;
    float ph = 496.0f;
    DrawLiquidGlassCard(px, py, pw, ph, false);

    if (!cb.online) {
        g_fonts.DrawText(px + 32.0f, py + 40.0f, FenixI18n::Tr(FenixI18n::Key::CloudOffline), FenixTheme::COLOR_TEMP_WARN);
    } else {
        const float rowH = 44.0f;
        int total = static_cast<int>(cb.entries.size());
        for (int row = 0; row < 10; ++row) {
            int idx = cb.scrollOffset + row;
            if (idx >= total) break;
            const FenixCloud::RemoteEntry& e = cb.entries[idx];
            float ry = py + 18.0f + row * rowH;
            bool focused = (idx == cb.selectedIndex);
            if (focused) {
                DrawRect(px + 14.0f, ry, pw - 28.0f, rowH - 4.0f, 0x5538BDF8);
            }
            std::string label = (e.isDirectory ? "[CLOUD] " : "        ") + e.name;
            g_fonts.DrawText(px + 28.0f, ry + 10.0f, label,
                             focused ? FenixTheme::COLOR_TEXT_PRIMARY : FenixTheme::COLOR_TEXT_SECONDARY);
        }
    }

    if (cb.downloading) {
        float barX = px;
        float barY = 618.0f;
        float barW = pw;
        float barH = 22.0f;
        float p = cb.downloadProgress;
        if (p < 0.0f) p = 0.0f;
        if (p > 1.0f) p = 1.0f;
        DrawRect(barX, barY, barW, barH, 0x881E293B);
        DrawRect(barX, barY, barW * p, barH, 0xFF38BDF8);
        char progBuf[96];
        F3NIX_SNPRINTF(progBuf, sizeof(progBuf), "%s (%d%%)", cb.downloadName.c_str(), static_cast<int>(p * 100.0f));
        g_fonts.DrawText(barX + 10.0f, barY + 3.0f, progBuf, FenixTheme::COLOR_TEXT_PRIMARY, 0.85f);
    } else if (!cb.statusMessage.empty()) {
        g_fonts.DrawText(px, 622.0f, cb.statusMessage,
                         cb.online ? FenixTheme::COLOR_TEMP_OK : FenixTheme::COLOR_TEMP_WARN);
    }

    float fy = FenixTheme::FOOTER_BAR_Y;
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 14.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::A);
    g_fonts.DrawText(px + 34.0f, fy, FenixI18n::Tr(FenixI18n::Key::CloudDownload), FenixTheme::COLOR_TEXT_PRIMARY);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 194.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::Y);
    g_fonts.DrawText(px + 214.0f, fy, FenixI18n::Tr(FenixI18n::Key::CloudRefresh), FenixTheme::COLOR_TEXT_SECONDARY);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 364.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::B);
    g_fonts.DrawText(px + 384.0f, fy, FenixI18n::Tr(FenixI18n::Key::BtnBack), FenixTheme::COLOR_TEXT_SECONDARY);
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

    float cardW = 264.0f;
    float cardH = 154.0f;
    float gap = 22.0f;
    float startX = FenixTheme::MARGIN_X;
    float startY = 148.0f;

    for (int i = 0; i < 4; ++i) {
        float x = startX + i * (cardW + gap);
        bool focused = (i == sp.selectedPreset);
        DrawLiquidGlassCard(x, startY, cardW, cardH, focused);
        g_fonts.DrawText(x + 20.0f, startY + 62.0f, kPresets[i],
                         focused ? FenixTheme::COLOR_TEXT_PRIMARY : FenixTheme::COLOR_TEXT_SECONDARY);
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

static void RenderSettingsScreen(const AppState& state) {
    const SettingsScreenState& st = state.settingsScreen;
    std::string sub = st.launchCfg.fileFound
        ? ("launch.ini: " + st.launchCfg.loadedPath)
        : "launch.ini: NOT FOUND (will create on Hdd1:\\launch.ini)";
    DrawSubScreenHeader(FenixI18n::Tr(FenixI18n::Key::BtnSettings), sub);

    float px = FenixTheme::MARGIN_X;
    float py = 112.0f;
    float pw = FenixTheme::SCREEN_W - FenixTheme::MARGIN_X * 2.0f;
    float ph = 460.0f;
    DrawLiquidGlassCard(px, py, pw, ph, false);

    char fanBuf[32];
    if (state.settings.fanSpeedPercent <= 0) {
        F3NIX_SNPRINTF(fanBuf, sizeof(fanBuf), "Auto");
    } else {
        F3NIX_SNPRINTF(fanBuf, sizeof(fanBuf), "%d%%", state.settings.fanSpeedPercent);
    }

    std::string rows[10];
    rows[0] = std::string("Language:             ") + FenixI18n::GetLanguageLabel(FenixI18n::GetLanguage());
    rows[1] = std::string("Fan Speed (SMC):      ") + fanBuf;
    rows[2] = std::string("FTP Server:           ") + (state.settings.ftpEnabled ? "ON" : "OFF");
    rows[3] = std::string("Web Control API:      ") + (state.settings.webApiEnabled ? "ON" : "OFF");
    rows[4] = std::string("Dashlaunch liveblock: ") + (st.launchCfg.liveblock ? "ON" : "OFF");
    rows[5] = std::string("Dashlaunch noupdater: ") + (st.launchCfg.noupdater ? "ON" : "OFF");
    rows[6] = std::string("System Link / XLink:  ") + (state.systemLink.pingPatchEnabled ? "READY (pingpatch ON)" : "Enable pingpatch");
    rows[7] = "Cloud Saves:          Backup Profile Saves Now";
    rows[8] = "Cover Art Scraper:    Fetch Missing Covers";
    rows[9] = "F3NIX Homebrew Store: Open Catalog (1-Click Install)";

    for (int i = 0; i < 10; ++i) {
        float ry = py + 14.0f + i * 43.0f;
        bool focused = (i == st.selectedIndex);
        if (focused) {
            DrawRect(px + 16.0f, ry, pw - 32.0f, 38.0f, 0x5538BDF8);
        }
        g_fonts.DrawText(px + 32.0f, ry + 9.0f, rows[i],
                         focused ? FenixTheme::COLOR_TEXT_PRIMARY : FenixTheme::COLOR_TEXT_SECONDARY, 0.9f);
    }

    if (!st.statusMessage.empty()) {
        g_fonts.DrawText(px, 600.0f, st.statusMessage, FenixTheme::COLOR_TEMP_OK);
    }

    float fy = FenixTheme::FOOTER_BAR_Y;
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 14.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::A);
    g_fonts.DrawText(px + 34.0f, fy, "Toggle / Save", FenixTheme::COLOR_TEXT_PRIMARY);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 234.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::B);
    g_fonts.DrawText(px + 254.0f, fy, FenixI18n::Tr(FenixI18n::Key::BtnBack), FenixTheme::COLOR_TEXT_SECONDARY);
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
    DrawSubScreenHeader("F3NIX Homebrew Store", "1-Click Install via F3NIX Cloud Bridge (/Store/)");

    float px = FenixTheme::MARGIN_X;
    float py = 112.0f;
    float pw = FenixTheme::SCREEN_W - FenixTheme::MARGIN_X * 2.0f;
    float ph = 496.0f;
    DrawLiquidGlassCard(px, py, pw, ph, false);

    const float rowH = 44.0f;
    int total = static_cast<int>(ss.packages.size());
    for (int row = 0; row < 10; ++row) {
        int idx = ss.scrollOffset + row;
        if (idx >= total) break;
        const FenixStore::StorePackage& pkg = ss.packages[idx];
        float ry = py + 18.0f + row * rowH;
        bool focused = (idx == ss.selectedIndex);
        if (focused) {
            DrawRect(px + 14.0f, ry, pw - 28.0f, rowH - 4.0f, 0x5538BDF8);
        }
        std::string line = "[" + pkg.category + "] " + pkg.name + "  ->  " + pkg.installDir;
        g_fonts.DrawText(px + 28.0f, ry + 10.0f, line,
                         focused ? FenixTheme::COLOR_TEXT_PRIMARY : FenixTheme::COLOR_TEXT_SECONDARY, 0.9f);
    }

    if (!ss.statusMessage.empty()) {
        g_fonts.DrawText(px, 622.0f, ss.statusMessage, FenixTheme::COLOR_TEMP_OK);
    }

    float fy = FenixTheme::FOOTER_BAR_Y;
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 14.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::A);
    g_fonts.DrawText(px + 34.0f, fy, "Install", FenixTheme::COLOR_TEXT_PRIMARY);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(px + 174.0f, fy + 10.0f, 11.0f, FenixFont::XboxButton::B);
    g_fonts.DrawText(px + 194.0f, fy, FenixI18n::Tr(FenixI18n::Key::BtnBack), FenixTheme::COLOR_TEXT_SECONDARY);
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
    g_fonts.Init(g_device);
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
    if (g_vsTex)      { g_vsTex->Release();      g_vsTex = NULL; }
    if (g_psTex)      { g_psTex->Release();      g_psTex = NULL; }
    if (g_device)     { g_device->Release();     g_device = NULL; }
    if (g_d3d)        { g_d3d->Release();        g_d3d = NULL; }
#endif
}

void Renderer::RenderFrame(const AppState& state) {
#ifdef _XBOX
    if (!g_device) return;

    g_device->Clear(0, NULL, D3DCLEAR_TARGET, FenixTheme::COLOR_BG_BASE, 1.0f, 0);
    g_device->BeginScene();
    SetColorPipeline();

    if (state.splashActive) {
        IDirect3DTexture9* logoTex = g_textures.GetOrLoadFromFile("Hdd1:\\F3NIX\\Assets\\f3nix_logo.png");
        if (logoTex) {
            DrawTexturedRect(320.0f, 140.0f, 640.0f, 360.0f, logoTex);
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
        g_device->EndScene();
        g_device->Present(NULL, NULL, NULL, NULL);
        return;
    }
    if (state.activeScreen == Screen::CloudBrowser) {
        RenderCloudBrowserScreen(state);
        g_device->EndScene();
        g_device->Present(NULL, NULL, NULL, NULL);
        return;
    }
    if (state.activeScreen == Screen::StreamPlay) {
        RenderStreamPlayScreen(state);
        g_device->EndScene();
        g_device->Present(NULL, NULL, NULL, NULL);
        return;
    }
    if (state.activeScreen == Screen::Settings) {
        RenderSettingsScreen(state);
        g_device->EndScene();
        g_device->Present(NULL, NULL, NULL, NULL);
        return;
    }
    if (state.activeScreen == Screen::EmulatorHub) {
        RenderEmulatorHubScreen(state);
        g_device->EndScene();
        g_device->Present(NULL, NULL, NULL, NULL);
        return;
    }
    if (state.activeScreen == Screen::Store) {
        RenderStoreScreen(state);
        g_device->EndScene();
        g_device->Present(NULL, NULL, NULL, NULL);
        return;
    }

    if (!state.filteredIndices.empty()) {
        const FenixScanner::GameEntry& active = state.games[state.filteredIndices[state.selectedIndex]];
        IDirect3DTexture9* bgTex = g_textures.GetOrLoadFromFile(active.bgPath);
        if (bgTex) {
            DrawTexturedRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, bgTex);
        }
    }

    DrawRectGradient(0.0f, FenixTheme::SCREEN_H * 0.55f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H * 0.45f,
                     0x00060911, 0xE6060911);

    DrawRect(FenixTheme::SCREEN_W - FenixTheme::MARGIN_X - 10.0f, FenixTheme::TOP_BAR_Y + 4.0f,
             8.0f, 16.0f, TempColor(state.temps.cpu));

    float curX = FenixTheme::MARGIN_X;
    for (int i = state.selectedIndex; i < static_cast<int>(state.filteredIndices.size()) && curX < FenixTheme::SCREEN_W - 60.0f; ++i) {
        bool focused = (i == state.selectedIndex);
        float size = focused ? FenixTheme::TILE_FOCUS_SIZE : FenixTheme::TILE_IDLE_SIZE;
        const FenixScanner::GameEntry& g = state.games[state.filteredIndices[i]];

        IDirect3DTexture9* coverTex = NULL;
        if (!g.coverPath.empty()) {
            coverTex = g_textures.GetOrLoadFromFile(g.coverPath);
        } else if (!g.embeddedIconPng.empty()) {
            coverTex = g_textures.GetOrLoadFromMemory(g.titleId.empty() ? g.title : g.titleId, g.embeddedIconPng);
        }

        DrawLiquidGlassCard(curX, FenixTheme::TOP_ROW_Y, size, size, focused, coverTex);
        curX += size + FenixTheme::TILE_GAP;
    }

    if (!state.filteredIndices.empty()) {
        const FenixScanner::GameEntry& active = state.games[state.filteredIndices[state.selectedIndex]];
        g_fonts.DrawText(FenixTheme::HERO_X, FenixTheme::HERO_TITLE_Y, active.title, FenixTheme::COLOR_TEXT_PRIMARY, 1.35f);
        std::string playStr = state.playtime.FormatPlaytime(active.titleId.empty() ? active.title : active.titleId);
        g_fonts.DrawText(FenixTheme::HERO_X, FenixTheme::HERO_TITLE_Y + 38.0f, playStr, FenixTheme::COLOR_TEXT_SECONDARY, 0.9f);
    }

    DrawLiquidGlassCard(FenixTheme::HERO_X, FenixTheme::HERO_CTA_Y, 168.0f, 48.0f, true);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(FenixTheme::HERO_X + 32.0f, FenixTheme::HERO_CTA_Y + 24.0f, 13.0f, FenixFont::XboxButton::A);
    g_fonts.DrawText(FenixTheme::HERO_X + 56.0f, FenixTheme::HERO_CTA_Y + 12.0f, FenixI18n::Tr(FenixI18n::Key::BtnPlay), FenixTheme::COLOR_TEXT_PRIMARY);

    DrawLiquidGlassCard(FenixTheme::HERO_X + 186.0f, FenixTheme::HERO_CTA_Y, 170.0f, 48.0f, false);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(FenixTheme::HERO_X + 218.0f, FenixTheme::HERO_CTA_Y + 24.0f, 13.0f, FenixFont::XboxButton::Y);
    g_fonts.DrawText(FenixTheme::HERO_X + 242.0f, FenixTheme::HERO_CTA_Y + 12.0f, FenixI18n::Tr(FenixI18n::Key::BtnFan), FenixTheme::COLOR_TEXT_SECONDARY);

    DrawLiquidGlassCard(FenixTheme::HERO_X + 374.0f, FenixTheme::HERO_CTA_Y, 164.0f, 48.0f, false);
    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(FenixTheme::HERO_X + 406.0f, FenixTheme::HERO_CTA_Y + 24.0f, 13.0f, FenixFont::XboxButton::X);
    g_fonts.DrawText(FenixTheme::HERO_X + 430.0f, FenixTheme::HERO_CTA_Y + 12.0f, FenixI18n::Tr(FenixI18n::Key::BtnOptions), FenixTheme::COLOR_TEXT_SECONDARY);

    static const char* kQuickLabels[6] = {
        "File Manager", "F3NIX Cloud", "Stream Play", "Orbita", "Emulators", "Settings"
    };
    for (int i = 0; i < 6; ++i) {
        float x = FenixTheme::MARGIN_X + i * (FenixTheme::QUICK_CARD_W + FenixTheme::QUICK_CARD_GAP);
        bool focused = state.focusQuickStrip && (i == state.quickStripIndex);
        DrawLiquidGlassCard(x, FenixTheme::BOTTOM_ROW_Y, FenixTheme::QUICK_CARD_W, FenixTheme::QUICK_CARD_H, focused);
        g_fonts.DrawText(x + 14.0f, FenixTheme::BOTTOM_ROW_Y + 36.0f, kQuickLabels[i],
                         focused ? FenixTheme::COLOR_TEXT_PRIMARY : FenixTheme::COLOR_TEXT_SECONDARY);
    }

    SetColorPipeline();
    g_fonts.DrawXboxButtonGlyph(910.0f, FenixTheme::FOOTER_BAR_Y + 10.0f, 11.0f, FenixFont::XboxButton::Start);
    g_fonts.DrawText(930.0f, FenixTheme::FOOTER_BAR_Y, FenixI18n::Tr(FenixI18n::Key::BtnSettings), FenixTheme::COLOR_TEXT_SECONDARY);
    g_fonts.DrawText(1098.0f, FenixTheme::FOOTER_BAR_Y, state.activeUser.gamertag, FenixTheme::COLOR_TEXT_PRIMARY);

    if (state.quickMenuOpen) {
        DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0x99000000);
        float mw = 420.0f, mh = 260.0f;
        float mx = (FenixTheme::SCREEN_W - mw) * 0.5f;
        float my = (FenixTheme::SCREEN_H - mh) * 0.5f;
        DrawLiquidGlassCard(mx, my, mw, mh, true);

        float itemY = my + 74.0f + state.quickMenuCursor * 54.0f;
        DrawRect(mx + 20.0f, itemY, mw - 40.0f, 42.0f, 0x5538BDF8);
    }

    if (state.deleteConfirmOpen && !state.filteredIndices.empty()) {
        DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xAA000000);
        float mw = 480.0f, mh = 220.0f;
        float mx = (FenixTheme::SCREEN_W - mw) * 0.5f;
        float my = (FenixTheme::SCREEN_H - mh) * 0.5f;
        DrawLiquidGlassCard(mx, my, mw, mh, true);

        const FenixScanner::GameEntry& target = state.games[state.filteredIndices[state.selectedIndex]];
        g_fonts.DrawText(mx + 28.0f, my + 28.0f, FenixI18n::Tr(FenixI18n::Key::DeletePrompt), FenixTheme::COLOR_TEXT_PRIMARY);
        g_fonts.DrawText(mx + 28.0f, my + 72.0f, target.title, FenixTheme::COLOR_TEXT_SECONDARY);

        SetColorPipeline();
        g_fonts.DrawXboxButtonGlyph(mx + 44.0f, my + 168.0f, 13.0f, FenixFont::XboxButton::A);
        g_fonts.DrawText(mx + 68.0f, my + 156.0f, FenixI18n::Tr(FenixI18n::Key::BtnConfirm), FenixTheme::COLOR_TEMP_HOT);

        SetColorPipeline();
        g_fonts.DrawXboxButtonGlyph(mx + 260.0f, my + 168.0f, 13.0f, FenixFont::XboxButton::B);
        g_fonts.DrawText(mx + 284.0f, my + 156.0f, FenixI18n::Tr(FenixI18n::Key::BtnCancel), FenixTheme::COLOR_TEXT_PRIMARY);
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
