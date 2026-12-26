#include "ui_renderer.h"
#include "asset_loader.h"
#include "font_renderer.h"
#include "i18n.h"
#include "theme_nextgen.h"

#ifdef _XBOX
#include <xtl.h>
#include <d3d9.h>
#endif

namespace FenixUI {

#ifdef _XBOX
static IDirect3D9* g_d3d = nullptr;
static IDirect3DDevice9* g_device = nullptr;
static FenixAssets::TextureCache g_textures;
static FenixFont::FontRenderer g_fonts;

struct Vertex2D {
    float x, y, z, rhw;
    D3DCOLOR color;
};

struct TexturedVertex2D {
    float x, y, z, rhw;
    D3DCOLOR color;
    float u, v;
};

static void DrawRectGradient(float x, float y, float w, float h, D3DCOLOR topColor, D3DCOLOR botColor) {
    Vertex2D verts[4] = {
        { x,     y,     0.0f, 1.0f, topColor },
        { x + w, y,     0.0f, 1.0f, topColor },
        { x,     y + h, 0.0f, 1.0f, botColor },
        { x + w, y + h, 0.0f, 1.0f, botColor },
    };
    g_device->SetTexture(0, nullptr);
    g_device->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
    g_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, verts, sizeof(Vertex2D));
}

static void DrawTexturedRect(float x, float y, float w, float h, IDirect3DTexture9* tex) {
    if (!tex) return;
    TexturedVertex2D verts[4] = {
        { x,     y,     0.0f, 1.0f, 0xFFFFFFFF, 0.0f, 0.0f },
        { x + w, y,     0.0f, 1.0f, 0xFFFFFFFF, 1.0f, 0.0f },
        { x,     y + h, 0.0f, 1.0f, 0xFFFFFFFF, 0.0f, 1.0f },
        { x + w, y + h, 0.0f, 1.0f, 0xFFFFFFFF, 1.0f, 1.0f },
    };
    g_device->SetTexture(0, tex);
    g_device->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
    g_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, verts, sizeof(TexturedVertex2D));
    g_device->SetTexture(0, nullptr);
}

static void DrawRect(float x, float y, float w, float h, D3DCOLOR color) {
    DrawRectGradient(x, y, w, h, color, color);
}

// Sombra projetada suave (profundidade 3D)
static void DrawDropShadow(float x, float y, float w, float h, float elevation) {
    DrawRect(x - 3.0f, y + elevation, w + 6.0f, h + 4.0f, FenixTheme::COLOR_SHADOW_SOFT);
}

// Anel de foco estilo PS5 separado por gap de 4px
static void DrawFocusRing(float x, float y, float w, float h) {
    constexpr float gap = 4.0f;
    constexpr float t = 2.0f;
    D3DCOLOR c = FenixTheme::COLOR_BORDER_FOCUS;
    DrawRect(x - gap, y - gap, w + gap * 2.0f, t, c);                 // Topo
    DrawRect(x - gap, y + h + gap - t, w + gap * 2.0f, t, c);         // Base
    DrawRect(x - gap, y - gap, t, h + gap * 2.0f, c);                 // Esquerda
    DrawRect(x + w + gap - t, y - gap, t, h + gap * 2.0f, c);         // Direita
}

// Card Liquid Glass contínuo (sem blocos internos artificiais) + textura opcional de capa
static void DrawLiquidGlassCard(float x, float y, float w, float h, bool focused, IDirect3DTexture9* coverTex = nullptr) {
    DrawDropShadow(x, y, w, h, focused ? 12.0f : 6.0f);

    if (coverTex) {
        DrawTexturedRect(x, y, w, h, coverTex);
        // Gradiente escuro suave na base para leitura do título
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
        0, D3DDEVTYPE_HAL, nullptr,
        D3DCREATE_HARDWARE_VERTEXPROCESSING,
        &d3dpp, &g_device
    );
    if (FAILED(hr)) return false;

    g_device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);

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
    if (g_device) { g_device->Release(); g_device = nullptr; }
    if (g_d3d) { g_d3d->Release(); g_d3d = nullptr; }
#endif
}

void Renderer::RenderFrame(const AppState& state) {
#ifdef _XBOX
    if (!g_device) return;

    g_device->Clear(0, nullptr, D3DCLEAR_TARGET, FenixTheme::COLOR_BG_BASE, 1.0f, 0);
    g_device->BeginScene();

    // 0. Fast Boot Splash Screen (~0.9s com logo F3NIX + status LiveBlock)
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
        g_device->Present(nullptr, nullptr, nullptr, nullptr);
        return;
    }

    // 1. Wallpaper do jogo selecionado (se existir em disco)
    if (!state.filteredIndices.empty()) {
        const auto& active = state.games[state.filteredIndices[state.selectedIndex]];
        IDirect3DTexture9* bgTex = g_textures.GetOrLoadFromFile(active.bgPath);
        if (bgTex) {
            DrawTexturedRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, bgTex);
        }
    }

    // Vinheta inferior suave
    DrawRectGradient(0.0f, FenixTheme::SCREEN_H * 0.55f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H * 0.45f,
                     0x00060911, 0xE6060911);

    // 2. Indicador térmico minimalista no topo direito
    DrawRect(FenixTheme::SCREEN_W - FenixTheme::MARGIN_X - 10.0f, FenixTheme::TOP_BAR_Y + 4.0f,
             8.0f, 16.0f, TempColor(state.temps.cpu));

    // 3. Fileira Superior de Ícones 1:1 com capas reais (STFS PNG ou arquivo)
    float curX = FenixTheme::MARGIN_X;
    for (int i = state.selectedIndex; i < static_cast<int>(state.filteredIndices.size()) && curX < FenixTheme::SCREEN_W - 60.0f; ++i) {
        bool focused = (i == state.selectedIndex);
        float size = focused ? FenixTheme::TILE_FOCUS_SIZE : FenixTheme::TILE_IDLE_SIZE;
        const auto& g = state.games[state.filteredIndices[i]];

        IDirect3DTexture9* coverTex = nullptr;
        if (!g.coverPath.empty()) {
            coverTex = g_textures.GetOrLoadFromFile(g.coverPath);
        } else if (!g.embeddedIconPng.empty()) {
            coverTex = g_textures.GetOrLoadFromMemory(g.titleId.empty() ? g.title : g.titleId, g.embeddedIconPng);
        }

        DrawLiquidGlassCard(curX, FenixTheme::TOP_ROW_Y, size, size, focused, coverTex);
        curX += size + FenixTheme::TILE_GAP;
    }

    // 4. Botões pílula Liquid Glass com ícones coloridos reais do controle Xbox 360
    DrawLiquidGlassCard(FenixTheme::HERO_X, FenixTheme::HERO_CTA_Y, 168.0f, 48.0f, true);
    g_fonts.DrawXboxButtonGlyph(FenixTheme::HERO_X + 32.0f, FenixTheme::HERO_CTA_Y + 24.0f, 13.0f, FenixFont::XboxButton::A);
    g_fonts.DrawText(FenixTheme::HERO_X + 56.0f, FenixTheme::HERO_CTA_Y + 12.0f, FenixI18n::Tr(FenixI18n::Key::BtnPlay), FenixTheme::COLOR_TEXT_PRIMARY);

    DrawLiquidGlassCard(FenixTheme::HERO_X + 186.0f, FenixTheme::HERO_CTA_Y, 170.0f, 48.0f, false);
    g_fonts.DrawXboxButtonGlyph(FenixTheme::HERO_X + 218.0f, FenixTheme::HERO_CTA_Y + 24.0f, 13.0f, FenixFont::XboxButton::Y);
    g_fonts.DrawText(FenixTheme::HERO_X + 242.0f, FenixTheme::HERO_CTA_Y + 12.0f, FenixI18n::Tr(FenixI18n::Key::BtnFan), FenixTheme::COLOR_TEXT_SECONDARY);

    DrawLiquidGlassCard(FenixTheme::HERO_X + 374.0f, FenixTheme::HERO_CTA_Y, 164.0f, 48.0f, false);
    g_fonts.DrawXboxButtonGlyph(FenixTheme::HERO_X + 406.0f, FenixTheme::HERO_CTA_Y + 24.0f, 13.0f, FenixFont::XboxButton::X);
    g_fonts.DrawText(FenixTheme::HERO_X + 430.0f, FenixTheme::HERO_CTA_Y + 12.0f, FenixI18n::Tr(FenixI18n::Key::BtnOptions), FenixTheme::COLOR_TEXT_SECONDARY);

    // 5. Faixa Inferior de Acesso Rápido 16:9
    for (int i = 0; i < 6; ++i) {
        float x = FenixTheme::MARGIN_X + i * (FenixTheme::QUICK_CARD_W + FenixTheme::QUICK_CARD_GAP);
        DrawLiquidGlassCard(x, FenixTheme::BOTTOM_ROW_Y, FenixTheme::QUICK_CARD_W, FenixTheme::QUICK_CARD_H, false);
    }

    // 5b. Rodapé inferior direito: ícone de Configurações + Avatar/Gamertag do Xbox
    g_fonts.DrawXboxButtonGlyph(910.0f, FenixTheme::FOOTER_BAR_Y + 10.0f, 11.0f, FenixFont::XboxButton::Start);
    g_fonts.DrawText(930.0f, FenixTheme::FOOTER_BAR_Y, FenixI18n::Tr(FenixI18n::Key::BtnSettings), FenixTheme::COLOR_TEXT_SECONDARY);
    g_fonts.DrawText(1098.0f, FenixTheme::FOOTER_BAR_Y, state.activeUser.gamertag, FenixTheme::COLOR_TEXT_PRIMARY);

    // 6. Overlay do Menu Rápido (START — Fan Control / Rescan / NXE)
    if (state.quickMenuOpen) {
        DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0x99000000);
        float mw = 420.0f, mh = 260.0f;
        float mx = (FenixTheme::SCREEN_W - mw) * 0.5f;
        float my = (FenixTheme::SCREEN_H - mh) * 0.5f;
        DrawLiquidGlassCard(mx, my, mw, mh, true);

        float itemY = my + 74.0f + state.quickMenuCursor * 54.0f;
        DrawRect(mx + 20.0f, itemY, mw - 40.0f, 42.0f, 0x5538BDF8);
    }

    // 7. Diálogo de Confirmação de Exclusão de App (X -> A Confirmar / B Cancelar)
    if (state.deleteConfirmOpen && !state.filteredIndices.empty()) {
        DrawRect(0.0f, 0.0f, FenixTheme::SCREEN_W, FenixTheme::SCREEN_H, 0xAA000000);
        float mw = 480.0f, mh = 220.0f;
        float mx = (FenixTheme::SCREEN_W - mw) * 0.5f;
        float my = (FenixTheme::SCREEN_H - mh) * 0.5f;
        DrawLiquidGlassCard(mx, my, mw, mh, true);

        const auto& target = state.games[state.filteredIndices[state.selectedIndex]];
        g_fonts.DrawText(mx + 28.0f, my + 28.0f, FenixI18n::Tr(FenixI18n::Key::DeletePrompt), FenixTheme::COLOR_TEXT_PRIMARY);
        g_fonts.DrawText(mx + 28.0f, my + 72.0f, target.title, FenixTheme::COLOR_TEXT_SECONDARY);

        g_fonts.DrawXboxButtonGlyph(mx + 44.0f, my + 168.0f, 13.0f, FenixFont::XboxButton::A);
        g_fonts.DrawText(mx + 68.0f, my + 156.0f, FenixI18n::Tr(FenixI18n::Key::BtnConfirm), FenixTheme::COLOR_TEMP_HOT);

        g_fonts.DrawXboxButtonGlyph(mx + 260.0f, my + 168.0f, 13.0f, FenixFont::XboxButton::B);
        g_fonts.DrawText(mx + 284.0f, my + 156.0f, FenixI18n::Tr(FenixI18n::Key::BtnCancel), FenixTheme::COLOR_TEXT_PRIMARY);
    }

    g_device->EndScene();
    g_device->Present(nullptr, nullptr, nullptr, nullptr);
#else
    (void)state;
#endif
}

} // namespace FenixUI
