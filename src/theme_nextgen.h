#pragma once

// ============================================================================
// F3NIX Dashboard — Official Redesign Design System Tokens (1280x720)
// Palette extracted directly from official F3NIX Phoenix Logo
// ============================================================================

#include "f3nix_compat.h"

namespace FenixTheme {

static const float SCREEN_W = 1280.0f;
static const float SCREEN_H = 720.0f;

// --- Official Palette (ARGB 0xAARRGGBB) ---
static const uint32_t COLOR_BG_BASE         = 0xFF080A0F; // #080A0F
static const uint32_t COLOR_SURFACE         = 0xC70F141E; // rgba(15, 20, 30, 0.78)
static const uint32_t COLOR_SURFACE_ALT     = 0xD9121824;
static const uint32_t COLOR_SURFACE_FOCUS   = 0xE01A2232; // rgba(26, 34, 50, 0.88)
static const uint32_t COLOR_SURFACE_OVERLAY = 0xF0080A0F; // rgba(8, 10, 15, 0.94)
static const uint32_t COLOR_DIVIDER         = 0x20C8D6E5;
static const uint32_t COLOR_BORDER_SUBTLE   = 0x24C8D6E5; // rgba(200, 214, 229, 0.14)

static const uint32_t COLOR_ACCENT_FENIX    = 0xFFFF6A1A; // #FF6A1A Phoenix Orange
static const uint32_t COLOR_ACCENT_GRAD_A   = 0xFFFF5514; // #FF5514 Gradient start
static const uint32_t COLOR_ACCENT_GRAD_B   = 0xFFFF9436; // #FF9436 Gradient end
static const uint32_t COLOR_ACCENT_DARK     = 0xFFD9480F;
static const uint32_t COLOR_FOCUS           = 0xFF4CC9F0; // #4CC9F0 Ice Cyan (wingtips)
static const uint32_t COLOR_FOCUS_SOFT      = 0x2E4CC9F0;
static const uint32_t COLOR_SUCCESS         = 0xFF22C55E; // #22C55E Online / Installed / OK
static const uint32_t COLOR_WARNING         = 0xFFF59E0B; // Attention / Star Gold
static const uint32_t COLOR_DANGER          = 0xFFEF4444; // #EF4444 LIVE / Danger

static const uint32_t COLOR_TEXT_PRIMARY    = 0xFFF4F7FA; // #F4F7FA Silver White
static const uint32_t COLOR_TEXT_SECONDARY  = 0xFF94A3B8; // #94A3B8 Slate
static const uint32_t COLOR_TEXT_MUTED      = 0xFF64748B;

// Legacy aliases kept for compatibility across modules
static const uint32_t COLOR_BORDER_FOCUS    = COLOR_FOCUS;
static const uint32_t COLOR_TEMP_OK         = COLOR_SUCCESS;
static const uint32_t COLOR_TEMP_WARN       = COLOR_WARNING;
static const uint32_t COLOR_TEMP_HOT        = COLOR_DANGER;

// --- Spacing Scale ---
static const float SPACE_XS         = 8.0f;
static const float SPACE_SM         = 12.0f;
static const float SPACE_MD         = 20.0f;
static const float SPACE_LG         = 32.0f;
static const float MARGIN_X         = 52.0f;

// --- Border Radii ---
static const float RADIUS_SM        = 8.0f;
static const float RADIUS_MD        = 12.0f;
static const float RADIUS_LG        = 16.0f;
static const float RADIUS_PILL      = 23.0f;

// --- Typography Scale (Base em = 22px @ 1.0f; never < 16px on TV) ---
static const float FONT_SM          = 0.78f; // ~17px (Metadata / Badges / Footer)
static const float FONT_BODY        = 0.94f; // ~21px (Body / Buttons / Lists)
static const float FONT_SUBTITLE    = 1.24f; // ~27px (Section Titles)
static const float FONT_TITLE       = 1.36f; // ~30px (Screen Titles)
static const float FONT_HERO        = 2.10f; // ~46px (Hero Game / Movie Titles)

// --- Layout Metrics ---
static const float HEADER_H         = 68.0f;
static const float FOOTER_BAR_Y     = 670.0f;

// Home PS5-style Top Carousel (3:4 Vertical Game Boxart Cards)
static const float TILE_IDLE_W      = 96.0f;
static const float TILE_IDLE_H      = 128.0f;
static const float TILE_FOCUS_W     = 122.0f;
static const float TILE_FOCUS_H     = 162.0f;
static const float TILE_IDLE_SIZE   = 96.0f;
static const float TILE_FOCUS_SIZE  = 122.0f;
static const float TILE_GAP         = 14.0f;

// Home Compact Quick Access Strip
static const float APP_STRIP_Y      = 588.0f;
static const float APP_STRIP_H      = 46.0f;
static const float APP_STRIP_GAP    = 14.0f;

} // namespace FenixTheme
