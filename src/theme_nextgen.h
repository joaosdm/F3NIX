#pragma once

// ============================================================================
// Fenix Dashboard — Tema Liquid Glass 3D (Inspiração PS5 Home UI)
// Resolução nativa: 1280x720 (16:9)
// ============================================================================

#include <stdint.h>

namespace FenixTheme {

constexpr float SCREEN_W = 1280.0f;
constexpr float SCREEN_H = 720.0f;

// Paleta ARGB (0xAARRGGBB) — Liquid Glass 3D (Sombras + Iluminação Especular)
constexpr uint32_t COLOR_BG_BASE        = 0xFF060911; // Fundo escuro profundo
constexpr uint32_t COLOR_SHADOW_SOFT    = 0x77000000; // Sombra projetada suave (camada externa)
constexpr uint32_t COLOR_SHADOW_CORE    = 0xAA000000; // Sombra projetada densa (base do card)
constexpr uint32_t COLOR_GLASS_PILL     = 0x771E293B; // Vidro translúcido (botões/cards)
constexpr uint32_t COLOR_GLASS_PILL_HI  = 0xCC3B4E6B; // Vidro iluminado
constexpr uint32_t COLOR_GLASS_CARD_TOP = 0x55364C6E; // Face superior iluminada
constexpr uint32_t COLOR_GLASS_CARD_BOT = 0xE20A101C; // Base escura com profundidade
constexpr uint32_t COLOR_BEVEL_LIGHT    = 0x99FFFFFF; // Linha de luz 3D no topo do card
constexpr uint32_t COLOR_BEVEL_DARK     = 0x66000000; // Chanfro escuro na base do card
constexpr uint32_t COLOR_BORDER_IDLE    = 0x5594A3B8; // Borda vidro sutil
constexpr uint32_t COLOR_BORDER_FOCUS   = 0xFFFFFFFF; // Borda branca nítida
constexpr uint32_t COLOR_GLOW_FOCUS     = 0x7738BDF8; // Halo ciano Liquid Glass
constexpr uint32_t COLOR_ACCENT_FENIX   = 0xFFFF6B2B; // Laranja Fenix
constexpr uint32_t COLOR_TEXT_PRIMARY   = 0xFFF8FAFC; // Branco puro suave
constexpr uint32_t COLOR_TEXT_SECONDARY = 0xFFCBD5E1; // Cinza claro translúcido
constexpr uint32_t COLOR_TEMP_OK        = 0xFF4ADE80;
constexpr uint32_t COLOR_TEMP_WARN      = 0xFFFACC15;
constexpr uint32_t COLOR_TEMP_HOT       = 0xFFF87171;

// Margens globais
constexpr float MARGIN_X         = 56.0f;

// 1. Topo minimalista
constexpr float TOP_BAR_Y        = 28.0f;

// 2. Fileira superior de tiles quadrados com elevação 3D
constexpr float TOP_ROW_Y        = 82.0f;
constexpr float TILE_FOCUS_SIZE  = 128.0f; // Card ativo elevado e maior
constexpr float TILE_IDLE_SIZE   = 82.0f;
constexpr float TILE_GAP         = 16.0f;

// 3. Hero limpo (sem Title ID ou caminho — apenas título + botões 3D)
constexpr float HERO_X           = 56.0f;
constexpr float HERO_TITLE_Y     = 328.0f;
constexpr float HERO_CTA_Y       = 412.0f;

// 4. Faixa inferior 16:9 com respiro para o rodapé de Configurações + Perfil Xbox
constexpr float BOTTOM_LABEL_Y   = 514.0f;
constexpr float BOTTOM_ROW_Y     = 544.0f;
constexpr float QUICK_CARD_W     = 180.0f;
constexpr float QUICK_CARD_H     = 96.0f;
constexpr float QUICK_CARD_GAP   = 18.0f;
constexpr float FOOTER_BAR_Y     = 668.0f;

} // namespace FenixTheme
