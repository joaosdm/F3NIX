#pragma once

// ============================================================================
// F3NIX Dashboard — Tema Liquid Glass 3D (Inspiração PS5 Home UI)
// Resolução nativa: 1280x720 (16:9)
// ============================================================================

#include "f3nix_compat.h"

namespace FenixTheme {

static const float SCREEN_W = 1280.0f;
static const float SCREEN_H = 720.0f;

// Paleta ARGB (0xAARRGGBB) — Liquid Glass 3D
static const uint32_t COLOR_BG_BASE        = 0xFF060911;
static const uint32_t COLOR_SHADOW_SOFT    = 0x77000000;
static const uint32_t COLOR_SHADOW_CORE    = 0xAA000000;
static const uint32_t COLOR_GLASS_PILL     = 0x771E293B;
static const uint32_t COLOR_GLASS_PILL_HI  = 0xCC3B4E6B;
static const uint32_t COLOR_GLASS_CARD_TOP = 0x55364C6E;
static const uint32_t COLOR_GLASS_CARD_BOT = 0xE20A101C;
static const uint32_t COLOR_BEVEL_LIGHT    = 0x99FFFFFF;
static const uint32_t COLOR_BEVEL_DARK     = 0x66000000;
static const uint32_t COLOR_BORDER_IDLE    = 0x5594A3B8;
static const uint32_t COLOR_BORDER_FOCUS   = 0xFFFFFFFF;
static const uint32_t COLOR_GLOW_FOCUS     = 0x7738BDF8;
static const uint32_t COLOR_ACCENT_FENIX   = 0xFFFF6B2B;
static const uint32_t COLOR_TEXT_PRIMARY   = 0xFFF8FAFC;
static const uint32_t COLOR_TEXT_SECONDARY = 0xFFCBD5E1;
static const uint32_t COLOR_TEMP_OK        = 0xFF4ADE80;
static const uint32_t COLOR_TEMP_WARN      = 0xFFFACC15;
static const uint32_t COLOR_TEMP_HOT       = 0xFFF87171;

static const float MARGIN_X         = 56.0f;
static const float TOP_BAR_Y        = 28.0f;
static const float TOP_ROW_Y        = 82.0f;
static const float TILE_FOCUS_SIZE  = 128.0f;
static const float TILE_IDLE_SIZE   = 82.0f;
static const float TILE_GAP         = 16.0f;

static const float HERO_X           = 56.0f;
static const float HERO_TITLE_Y     = 328.0f;
static const float HERO_CTA_Y       = 412.0f;

static const float BOTTOM_LABEL_Y   = 514.0f;
static const float BOTTOM_ROW_Y     = 544.0f;
static const float QUICK_CARD_W     = 180.0f;
static const float QUICK_CARD_H     = 96.0f;
static const float QUICK_CARD_GAP   = 18.0f;
static const float FOOTER_BAR_Y     = 668.0f;

} // namespace FenixTheme
