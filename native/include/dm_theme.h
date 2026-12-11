#ifndef DM_THEME_H
#define DM_THEME_H

#include "dm_settings.h"
#include "dm_types.h"

#ifdef _WIN32
#include <windows.h>
#endif

typedef struct DmThemePalette {
    DmThemePreset preset;
    bool is_dark;

    /* Core RGB (0x00RRGGBB in RGB form, plus COLORREF helpers 0x00BBGGRR) */
    uint32_t window_bg;
    uint32_t surface_1;
    uint32_t surface_2;
    uint32_t surface_3;
    uint32_t border;

    uint32_t text_primary;
    uint32_t text_secondary;
    uint32_t text_muted;
    uint32_t text_disabled;

    uint32_t icon_primary;
    uint32_t icon_secondary;
    uint32_t icon_disabled;

    uint32_t accent;
    uint32_t accent_hover;
    uint32_t accent_pressed;
    uint32_t selection_bg;
    uint32_t focus_ring;

    uint32_t success;
    uint32_t warning;
    uint32_t error;
    uint32_t overlay_scrim;

    double text_contrast_ratio;
    bool low_contrast_warning;
    char contrast_warning_msg[128];

    /* Resolved font names & scale */
    char ui_font[64];
    char heading_font[64];
    char mono_font[64];
    int32_t font_size_pct;
    bool font_bold_ui;
    bool compact_metrics;
} DmThemePalette;

typedef struct DmThemeMaterialStatus {
    bool supported;
    bool active;
    DmMaterialMode active_mode;
    char description[128];
} DmThemeMaterialStatus;

typedef struct DmThemeChromeColors {
    bool dark_mode_hint;
    uint32_t caption_rgb;
    uint32_t text_rgb;
    uint32_t active_border_rgb;
    uint32_t inactive_border_rgb;
    uint32_t caption_colorref;
    uint32_t text_colorref;
    uint32_t active_border_colorref;
    uint32_t inactive_border_colorref;
} DmThemeChromeColors;

typedef struct DmThemeChromeStatus {
    bool supported;
    bool applied_caption;
    bool applied_text;
    bool applied_border;
    bool active_border;
    DmThemeMaterialStatus material;
} DmThemeChromeStatus;

/* Converts between 0x00RRGGBB and Win32 COLORREF (0x00BBGGRR) */
uint32_t dm_rgb_to_colorref(uint32_t rgb);
uint32_t dm_colorref_to_rgb(uint32_t cref);

bool dm_theme_parse_hex_rgb(const char *hex, uint32_t *out_rgb);
void dm_theme_format_hex_rgb(uint32_t rgb, char *out_hex, size_t out_cap);

double dm_theme_relative_luminance(uint32_t rgb);
double dm_theme_contrast_ratio(uint32_t rgb_a, uint32_t rgb_b);
uint32_t dm_theme_pick_auto_foreground(uint32_t bg_rgb, uint32_t light_candidate, uint32_t dark_candidate);
uint32_t dm_theme_blend_rgb(uint32_t base_rgb, uint32_t overlay_rgb, int alpha_pct);

const char *dm_theme_preset_label(DmThemePreset preset);
void dm_theme_get_preset_palette(DmThemePreset preset, DmThemePalette *out_pal);
void dm_theme_resolve_palette(const DmSettings *settings, DmThemePalette *out_pal);
void dm_theme_compute_chrome_colors(const DmThemePalette *pal, DmThemeChromeColors *out_colors);

#ifdef _WIN32
typedef struct DmThemeGdiCache {
    bool valid;
    int32_t dpi;
    uint32_t hash_key;

    HBRUSH br_window_bg;
    HBRUSH br_surface_1;
    HBRUSH br_surface_2;
    HBRUSH br_surface_3;
    HBRUSH br_accent;
    HBRUSH br_selection_bg;
    HBRUSH br_overlay_scrim;

    HPEN pen_border;
    HPEN pen_accent;
    HPEN pen_focus;

    HFONT font_ui;
    HFONT font_ui_bold;
    HFONT font_heading;
    HFONT font_small;
    HFONT font_mono;
} DmThemeGdiCache;

void dm_theme_gdi_init(DmThemeGdiCache *cache);
void dm_theme_gdi_rebuild(DmThemeGdiCache *cache, const DmThemePalette *pal, int32_t dpi);
void dm_theme_gdi_destroy(DmThemeGdiCache *cache);

bool dm_theme_probe_dwm_backdrop_support(void);
void dm_theme_apply_window_material(
    HWND hwnd,
    const DmSettings *settings,
    const DmThemePalette *pal,
    bool is_transient_surface,
    DmThemeMaterialStatus *out_status
);
void dm_theme_apply_window_chrome(
    HWND hwnd,
    const DmSettings *settings,
    const DmThemePalette *pal,
    bool is_transient_surface,
    bool window_active,
    DmThemeChromeStatus *out_status
);
void dm_theme_paint_tinted_rect(
    HDC hdc,
    RECT rc,
    uint32_t rgb,
    int opacity_pct
);
#endif

#endif /* DM_THEME_H */
