#pragma once

// ============================================================================
// F3NIX Dashboard — Modern Xbox 360 Design System Tokens
// Direction: "Modern Xbox 360, cinematic, technical only when needed"
// Native resolution: 1280x720 (16:9) — Shared tokens with web/styles.css
// ============================================================================

#include "f3nix_compat.h"

namespace FenixTheme {

static const float SCREEN_W = 1280.0f;
static const float SCREEN_H = 720.0f;

// --- Core Palette (ARGB 0xAARRGGBB) ---
// Deep obsidian background, matte dark surfaces, brand orange primary action,
// sky blue focus/navigation, green healthy state, red danger/delete only.
static const uint32_t COLOR_BG_BASE        = 0xFF0A0C10;
static const uint32_t COLOR_SURFACE        = 0xFF12161F;
static const uint32_t COLOR_SURFACE_ALT    = 0xFF161C27;
static const uint32_t COLOR_SURFACE_FOCUS  = 0xFF1D2636;
static const uint32_t COLOR_SURFACE_OVERLAY = 0xE60C1018;
static const uint32_t COLOR_DIVIDER        = 0x1FFFFFFF;
static const uint32_t COLOR_BORDER_SUBTLE  = 0x24FFFFFF;

static const uint32_t COLOR_ACCENT_FENIX   = 0xFFFF6B2B; // Brand Orange (Primary Action)
static const uint32_t COLOR_ACCENT_DARK    = 0xFFD9480F;
static const uint32_t COLOR_FOCUS          = 0xFF38BDF8; // Brand Blue (Focus & Navigation)
static const uint32_t COLOR_FOCUS_SOFT     = 0x2E38BDF8;
static const uint32_t COLOR_SUCCESS        = 0xFF22C55E; // Healthy / Installed / Online
static const uint32_t COLOR_WARNING        = 0xFFF59E0B; // Attention / Offline
static const uint32_t COLOR_DANGER         = 0xFFEF4444; // Risk / Delete ONLY

static const uint32_t COLOR_TEXT_PRIMARY   = 0xFFF8FAFC;
static const uint32_t COLOR_TEXT_SECONDARY = 0xFF94A3B8;
static const uint32_t COLOR_TEXT_MUTED     = 0xFF64748B;

// Legacy aliases kept for compatibility across modules
static const uint32_t COLOR_BORDER_FOCUS   = COLOR_FOCUS;
static const uint32_t COLOR_TEMP_OK        = COLOR_SUCCESS;
static const uint32_t COLOR_TEMP_WARN      = COLOR_WARNING;
static const uint32_t COLOR_TEMP_HOT       = COLOR_DANGER;

// --- Spacing Scale ---
static const float SPACE_XS         = 8.0f;
static const float SPACE_SM         = 12.0f;
static const float SPACE_MD         = 20.0f;
static const float SPACE_LG         = 32.0f;
static const float MARGIN_X         = 56.0f;

// --- Border Radii ---
static const float RADIUS_SM        = 8.0f;
static const float RADIUS_MD        = 12.0f;
static const float RADIUS_LG        = 16.0f;
static const float RADIUS_PILL      = 22.0f;

// --- Typography Scale (TV-legible hierarchy) ---
static const float FONT_SM          = 0.80f;
static const float FONT_BODY        = 0.92f;
static const float FONT_SUBTITLE    = 1.06f;
static const float FONT_TITLE       = 1.32f;
static const float FONT_HERO        = 1.92f;

// --- Layout Metrics ---
static const float HEADER_H         = 84.0f;
static const float FOOTER_BAR_Y     = 666.0f;

// Home Carousel (Uniform tile size, expressive 1.25x focus scale)
static const float TILE_IDLE_SIZE   = 100.0f;
static const float TILE_FOCUS_SIZE  = 126.0f;
static const float TILE_GAP         = 16.0f;

// Home Apps & Services Strip (Compact pills, focused item expands)
static const float APP_STRIP_Y      = 588.0f;
static const float APP_STRIP_H      = 46.0f;
static const float APP_STRIP_GAP    = 12.0f;

} // namespace FenixTheme
