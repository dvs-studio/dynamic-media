#include "dm_theme.h"
#include "dm_paths.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

uint32_t dm_rgb_to_colorref(uint32_t rgb) {
    uint32_t r = (rgb >> 16) & 0xFFu;
    uint32_t g = (rgb >> 8) & 0xFFu;
    uint32_t b = rgb & 0xFFu;
    return (b << 16) | (g << 8) | r;
}

uint32_t dm_colorref_to_rgb(uint32_t cref) {
    uint32_t r = cref & 0xFFu;
    uint32_t g = (cref >> 8) & 0xFFu;
    uint32_t b = (cref >> 16) & 0xFFu;
    return (r << 16) | (g << 8) | b;
}

bool dm_theme_parse_hex_rgb(const char *hex, uint32_t *out_rgb) {
    if (!hex || !out_rgb) return false;
    if (hex[0] == '#') ++hex;
    if (strlen(hex) != 6) return false;
    for (int i = 0; i < 6; ++i) {
        if (!isxdigit((unsigned char)hex[i])) return false;
    }
    unsigned int r = 0, g = 0, b = 0;
    if (sscanf(hex, "%2x%2x%2x", &r, &g, &b) != 3) {
        return false;
    }
    *out_rgb = ((uint32_t)(r & 0xFFu) << 16) | ((uint32_t)(g & 0xFFu) << 8) | (uint32_t)(b & 0xFFu);
    return true;
}

void dm_theme_format_hex_rgb(uint32_t rgb, char *out_hex, size_t out_cap) {
    if (!out_hex || out_cap < 8) return;
    snprintf(out_hex, out_cap, "#%02X%02X%02X",
             (unsigned)((rgb >> 16) & 0xFFu),
             (unsigned)((rgb >> 8) & 0xFFu),
             (unsigned)(rgb & 0xFFu));
}

static double srgb_channel_to_linear(uint8_t c) {
    double v = (double)c / 255.0;
    if (v <= 0.03928) {
        return v / 12.92;
    }
    return pow((v + 0.055) / 1.055, 2.4);
}

double dm_theme_relative_luminance(uint32_t rgb) {
    uint8_t r = (uint8_t)((rgb >> 16) & 0xFFu);
    uint8_t g = (uint8_t)((rgb >> 8) & 0xFFu);
    uint8_t b = (uint8_t)(rgb & 0xFFu);
    return 0.2126 * srgb_channel_to_linear(r) +
           0.7152 * srgb_channel_to_linear(g) +
           0.0722 * srgb_channel_to_linear(b);
}

double dm_theme_contrast_ratio(uint32_t rgb_a, uint32_t rgb_b) {
    double la = dm_theme_relative_luminance(rgb_a);
    double lb = dm_theme_relative_luminance(rgb_b);
    double hi = la > lb ? la : lb;
    double lo = la > lb ? lb : la;
    return (hi + 0.05) / (lo + 0.05);
}

uint32_t dm_theme_pick_auto_foreground(uint32_t bg_rgb, uint32_t light_candidate, uint32_t dark_candidate) {
    double cr_light = dm_theme_contrast_ratio(bg_rgb, light_candidate);
    double cr_dark = dm_theme_contrast_ratio(bg_rgb, dark_candidate);
    return (cr_light >= cr_dark) ? light_candidate : dark_candidate;
}

uint32_t dm_theme_blend_rgb(uint32_t base_rgb, uint32_t overlay_rgb, int alpha_pct) {
    if (alpha_pct <= 0) return base_rgb;
    if (alpha_pct >= 100) return overlay_rgb;
    int r0 = (int)((base_rgb >> 16) & 0xFFu), g0 = (int)((base_rgb >> 8) & 0xFFu), b0 = (int)(base_rgb & 0xFFu);
    int r1 = (int)((overlay_rgb >> 16) & 0xFFu), g1 = (int)((overlay_rgb >> 8) & 0xFFu), b1 = (int)(overlay_rgb & 0xFFu);
    int inv = 100 - alpha_pct;
    int r = (r0 * inv + r1 * alpha_pct + 50) / 100;
    int g = (g0 * inv + g1 * alpha_pct + 50) / 100;
    int b = (b0 * inv + b1 * alpha_pct + 50) / 100;
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

const char *dm_theme_preset_label(DmThemePreset preset) {
    switch (preset) {
        case DM_PRESET_GRAPHITE_STUDIO: return "Graphite Studio";
        case DM_PRESET_ARCTIC_SLATE:    return "Arctic Slate";
        case DM_PRESET_CARBON_CYAN:     return "Carbon Cyan";
        case DM_PRESET_FOREST_NIGHT:    return "Forest Night";
        case DM_PRESET_WARM_SAND:       return "Warm Sand";
        case DM_PRESET_CUSTOM:          return "Custom Theme";
        default:                        return "Graphite Studio";
    }
}

void dm_theme_get_preset_palette(DmThemePreset preset, DmThemePalette *out_pal) {
    if (!out_pal) return;
    memset(out_pal, 0, sizeof(*out_pal));
    out_pal->preset = preset;
    out_pal->font_size_pct = 100;
    dm_copy_str(out_pal->ui_font, sizeof(out_pal->ui_font), "Segoe UI");
    dm_copy_str(out_pal->heading_font, sizeof(out_pal->heading_font), "Segoe UI Semibold");
    dm_copy_str(out_pal->mono_font, sizeof(out_pal->mono_font), "Consolas");

    switch (preset) {
        case DM_PRESET_ARCTIC_SLATE:
            out_pal->is_dark = false;
            out_pal->window_bg = 0xF3F6FAu;
            out_pal->surface_1 = 0xE8EDF4u;
            out_pal->surface_2 = 0xFFFFFFu;
            out_pal->surface_3 = 0xDDE5EFu;
            out_pal->border = 0xC6D1DEu;
            out_pal->text_primary = 0x17212Fu;
            out_pal->text_secondary = 0x526174u;
            out_pal->text_muted = 0x6C7B8Eu;
            out_pal->text_disabled = 0x9AA6B6u;
            out_pal->accent = 0x1769D2u;
            out_pal->accent_hover = 0x1E7AEFu;
            out_pal->accent_pressed = 0x1152A6u;
            out_pal->selection_bg = 0xDCEAFBu;
            out_pal->focus_ring = 0x1769D2u;
            out_pal->success = 0x15803Du;
            out_pal->warning = 0xB45309u;
            out_pal->error = 0xDC2626u;
            out_pal->overlay_scrim = 0xE8EDF4u;
            break;

        case DM_PRESET_CARBON_CYAN:
            out_pal->is_dark = true;
            out_pal->window_bg = 0x111820u;
            out_pal->surface_1 = 0x18232Du;
            out_pal->surface_2 = 0x22313Du;
            out_pal->surface_3 = 0x0C131Au;
            out_pal->border = 0x2B3D4Bu;
            out_pal->text_primary = 0xF1F7FAu;
            out_pal->text_secondary = 0xB3C5D0u;
            out_pal->text_muted = 0x7F96A5u;
            out_pal->text_disabled = 0x546876u;
            out_pal->accent = 0x38C6D9u;
            out_pal->accent_hover = 0x57D6E6u;
            out_pal->accent_pressed = 0x249EB0u;
            out_pal->selection_bg = 0x183947u;
            out_pal->focus_ring = 0x38C6D9u;
            out_pal->success = 0x34D399u;
            out_pal->warning = 0xF59E0Bu;
            out_pal->error = 0xF87171u;
            out_pal->overlay_scrim = 0x0A1016u;
            break;

        case DM_PRESET_FOREST_NIGHT:
            out_pal->is_dark = true;
            out_pal->window_bg = 0x151C19u;
            out_pal->surface_1 = 0x1D2923u;
            out_pal->surface_2 = 0x29372Fu;
            out_pal->surface_3 = 0x101713u;
            out_pal->border = 0x34463Cu;
            out_pal->text_primary = 0xF0F5F0u;
            out_pal->text_secondary = 0xB8C8BCu;
            out_pal->text_muted = 0x85998Bu;
            out_pal->text_disabled = 0x5A6D60u;
            out_pal->accent = 0x65C58Au;
            out_pal->accent_hover = 0x7FD6A0u;
            out_pal->accent_pressed = 0x4CA36Eu;
            out_pal->selection_bg = 0x213E2Eu;
            out_pal->focus_ring = 0x65C58Au;
            out_pal->success = 0x4ADE80u;
            out_pal->warning = 0xFBBF24u;
            out_pal->error = 0xFB7185u;
            out_pal->overlay_scrim = 0x0C120Fu;
            break;

        case DM_PRESET_WARM_SAND:
            out_pal->is_dark = true;
            out_pal->window_bg = 0x24211Du;
            out_pal->surface_1 = 0x302B25u;
            out_pal->surface_2 = 0x3B342Cu;
            out_pal->surface_3 = 0x1B1815u;
            out_pal->border = 0x4B4238u;
            out_pal->text_primary = 0xFAF3E8u;
            out_pal->text_secondary = 0xD0C2AEu;
            out_pal->text_muted = 0x9B8D7Bu;
            out_pal->text_disabled = 0x6D6153u;
            out_pal->accent = 0xE2A65Au;
            out_pal->accent_hover = 0xEEB974u;
            out_pal->accent_pressed = 0xC2883Fu;
            out_pal->selection_bg = 0x453726u;
            out_pal->focus_ring = 0xE2A65Au;
            out_pal->success = 0x4ADE80u;
            out_pal->warning = 0xF59E0Bu;
            out_pal->error = 0xF87171u;
            out_pal->overlay_scrim = 0x14120Fu;
            break;

        case DM_PRESET_GRAPHITE_STUDIO:
        case DM_PRESET_CUSTOM:
        default:
            out_pal->is_dark = true;
            out_pal->window_bg = 0x171A20u;
            out_pal->surface_1 = 0x202630u;
            out_pal->surface_2 = 0x29313Du;
            out_pal->surface_3 = 0x11161Du;
            out_pal->border = 0x313B48u;
            out_pal->text_primary = 0xF2F5F9u;
            out_pal->text_secondary = 0xB8C2D0u;
            out_pal->text_muted = 0x8592A6u;
            out_pal->text_disabled = 0x5A6577u;
            out_pal->accent = 0x54A6FFu;
            out_pal->accent_hover = 0x74B8FFu;
            out_pal->accent_pressed = 0x3B87DBu;
            out_pal->selection_bg = 0x1F3552u;
            out_pal->focus_ring = 0x54A6FFu;
            out_pal->success = 0x34D399u;
            out_pal->warning = 0xFBBF24u;
            out_pal->error = 0xF87171u;
            out_pal->overlay_scrim = 0x0E1116u;
            break;
    }

    out_pal->icon_primary = out_pal->text_primary;
    out_pal->icon_secondary = out_pal->text_secondary;
    out_pal->icon_disabled = out_pal->text_disabled;
    out_pal->text_contrast_ratio = dm_theme_contrast_ratio(out_pal->surface_1, out_pal->text_primary);
}

#ifdef _WIN32
static int CALLBACK enum_font_cb(const LOGFONTW *lf, const TEXTMETRICW *tm, DWORD type, LPARAM lp) {
    (void)lf;
    (void)tm;
    (void)type;
    bool *found = (bool *)lp;
    *found = true;
    return 0;
}

static bool font_family_available(const char *name) {
    if (!name || !*name) return false;
    wchar_t wname[64];
    if (MultiByteToWideChar(CP_UTF8, 0, name, -1, wname, 64) <= 0) return false;
    HDC hdc = GetDC(NULL);
    if (!hdc) return false;
    LOGFONTW lf;
    memset(&lf, 0, sizeof(lf));
    lf.lfCharSet = DEFAULT_CHARSET;
    wcsncpy(lf.lfFaceName, wname, LF_FACESIZE - 1);
    bool found = false;
    EnumFontFamiliesExW(hdc, &lf, enum_font_cb, (LPARAM)&found, 0);
    ReleaseDC(NULL, hdc);
    return found;
}
#endif

static void resolve_font_triplet(const DmSettings *s, DmThemePalette *pal) {
    pal->font_size_pct = (s && s->font_size_pct >= 90 && s->font_size_pct <= 130) ? s->font_size_pct : 100;
    pal->font_bold_ui = s ? s->font_bold_ui : false;
    pal->compact_metrics = (s && s->font_profile == DM_FONT_COMPACT_STUDIO);

    const char *ui_pref = "Segoe UI Variable Text";
    const char *hd_pref = "Segoe UI Variable Display";
    const char *mo_pref = "Cascadia Mono";

    if (s) {
        switch (s->font_profile) {
            case DM_FONT_CLASSIC_WINDOWS:
                ui_pref = "Segoe UI";
                hd_pref = "Segoe UI Semibold";
                mo_pref = "Consolas";
                break;
            case DM_FONT_COMPACT_STUDIO:
                ui_pref = "Segoe UI Variable Text";
                hd_pref = "Segoe UI Semibold";
                mo_pref = "Cascadia Mono";
                break;
            case DM_FONT_CUSTOM:
                ui_pref = s->font_ui_custom[0] ? s->font_ui_custom : "Segoe UI";
                hd_pref = s->font_heading_custom[0] ? s->font_heading_custom : "Segoe UI Semibold";
                mo_pref = s->font_mono_custom[0] ? s->font_mono_custom : "Consolas";
                break;
            case DM_FONT_WINDOWS_FLUENT:
            default:
                break;
        }
    }

#ifdef _WIN32
    /*
     * A custom profile is an explicit user choice: preserve the requested
     * family names even when they are not installed on this machine. GDI
     * performs its normal font substitution at creation time; rewriting the
     * saved choice here would make custom profiles machine-dependent and
     * prevents settings/tests from round-tripping accurately.
     * Built-in profiles still select an installed fallback when necessary.
     */
    const bool custom_profile = s && s->font_profile == DM_FONT_CUSTOM;
    dm_copy_str(pal->ui_font, sizeof(pal->ui_font),
                (custom_profile || font_family_available(ui_pref)) ? ui_pref : "Segoe UI");
    dm_copy_str(pal->heading_font, sizeof(pal->heading_font),
                (custom_profile || font_family_available(hd_pref)) ? hd_pref : "Segoe UI Semibold");
    dm_copy_str(pal->mono_font, sizeof(pal->mono_font),
                (custom_profile || font_family_available(mo_pref)) ? mo_pref : "Consolas");
#else
    dm_copy_str(pal->ui_font, sizeof(pal->ui_font), ui_pref);
    dm_copy_str(pal->heading_font, sizeof(pal->heading_font), hd_pref);
    dm_copy_str(pal->mono_font, sizeof(pal->mono_font), mo_pref);
#endif
}

void dm_theme_resolve_palette(const DmSettings *settings, DmThemePalette *out_pal) {
    if (!out_pal) return;
    DmThemePreset preset = settings ? settings->theme_preset : DM_PRESET_GRAPHITE_STUDIO;
    dm_theme_get_preset_palette(preset, out_pal);

    if (!settings) {
        return;
    }

    if (preset == DM_PRESET_CUSTOM) {
        uint32_t c = 0;
        if (dm_theme_parse_hex_rgb(settings->custom_bg_hex, &c)) out_pal->window_bg = c;
        if (dm_theme_parse_hex_rgb(settings->custom_surface1_hex, &c)) out_pal->surface_1 = c;
        if (dm_theme_parse_hex_rgb(settings->custom_surface2_hex, &c)) out_pal->surface_2 = c;
        if (dm_theme_parse_hex_rgb(settings->custom_surface3_hex, &c)) out_pal->surface_3 = c;
        if (dm_theme_parse_hex_rgb(settings->custom_border_hex, &c)) out_pal->border = c;
        if (dm_theme_parse_hex_rgb(settings->custom_accent_hex, &c)) out_pal->accent = c;
        out_pal->is_dark = (dm_theme_relative_luminance(out_pal->window_bg) < 0.35);
    }

    /* Respect accent_color if user chose an explicit accent hex or named color */
    if (preset == DM_PRESET_CUSTOM) {
        uint32_t acc = out_pal->accent;
        if (dm_theme_parse_hex_rgb(settings->custom_accent_hex, &acc)) {
            out_pal->accent = acc;
        }
    } else if (settings->accent_color[0]) {
        uint32_t acc = 0;
        if (dm_theme_parse_hex_rgb(settings->accent_color, &acc)) {
            out_pal->accent = acc;
        } else if (dm_strcasecmp_ascii(settings->accent_color, "emerald") == 0) {
            out_pal->accent = 0x34D399u;
        } else if (dm_strcasecmp_ascii(settings->accent_color, "amber") == 0) {
            out_pal->accent = 0xF59E0Bu;
        } else if (dm_strcasecmp_ascii(settings->accent_color, "violet") == 0) {
            out_pal->accent = 0x8B5CF6u;
        } else if (dm_strcasecmp_ascii(settings->accent_color, "rose") == 0) {
            out_pal->accent = 0xF43F5Eu;
        }
    }

    out_pal->accent_hover = dm_theme_blend_rgb(out_pal->accent, 0xFFFFFFu, 18);
    out_pal->accent_pressed = dm_theme_blend_rgb(out_pal->accent, 0x000000u, 18);
    out_pal->selection_bg = dm_theme_blend_rgb(out_pal->surface_2, out_pal->accent, out_pal->is_dark ? 26 : 18);
    out_pal->focus_ring = out_pal->accent;

    /* Resolve text foreground contrast */
    uint32_t auto_light = 0xF2F5F9u;
    uint32_t auto_dark = 0x17212Fu;
    if (preset == DM_PRESET_WARM_SAND) auto_light = 0xFAF3E8u;

    switch (settings->text_colour_mode) {
        case DM_TEXT_LIGHT:
            out_pal->text_primary = auto_light;
            out_pal->text_secondary = 0xC4CEDAu;
            out_pal->text_muted = 0x8C97A8u;
            out_pal->text_disabled = 0x616B7Au;
            break;
        case DM_TEXT_DARK:
            out_pal->text_primary = auto_dark;
            out_pal->text_secondary = 0x4A586Bu;
            out_pal->text_muted = 0x68768Au;
            out_pal->text_disabled = 0x94A0B0u;
            break;
        case DM_TEXT_CUSTOM: {
            uint32_t p = out_pal->text_primary, s = out_pal->text_secondary;
            dm_theme_parse_hex_rgb(settings->text_primary_custom_hex, &p);
            dm_theme_parse_hex_rgb(settings->text_secondary_custom_hex, &s);
            out_pal->text_primary = p;
            out_pal->text_secondary = s;
            out_pal->text_muted = dm_theme_blend_rgb(s, out_pal->surface_1, 35);
            out_pal->text_disabled = dm_theme_blend_rgb(s, out_pal->surface_1, 58);
            break;
        }
        case DM_TEXT_AUTO:
        default: {
            uint32_t fg = dm_theme_pick_auto_foreground(out_pal->surface_1, auto_light, auto_dark);
            out_pal->text_primary = fg;
            bool fg_light = (fg == auto_light);
            out_pal->text_secondary = dm_theme_blend_rgb(fg, out_pal->surface_1, fg_light ? 25 : 28);
            out_pal->text_muted = dm_theme_blend_rgb(fg, out_pal->surface_1, fg_light ? 45 : 42);
            out_pal->text_disabled = dm_theme_blend_rgb(fg, out_pal->surface_1, fg_light ? 65 : 58);
            break;
        }
    }

    double cr_win = dm_theme_contrast_ratio(out_pal->window_bg, out_pal->text_primary);
    double cr_s1 = dm_theme_contrast_ratio(out_pal->surface_1, out_pal->text_primary);
    out_pal->text_contrast_ratio = cr_win < cr_s1 ? cr_win : cr_s1;
    if (out_pal->text_contrast_ratio < 4.5) {
        out_pal->low_contrast_warning = true;
        snprintf(out_pal->contrast_warning_msg, sizeof(out_pal->contrast_warning_msg),
                 "Low text contrast (%.2f:1 < 4.5:1 recommended).", out_pal->text_contrast_ratio);
    } else {
        out_pal->low_contrast_warning = false;
        out_pal->contrast_warning_msg[0] = '\0';
    }

    /* Icon colour resolution */
    switch (settings->icon_colour_mode) {
        case DM_ICON_CUSTOM: {
            uint32_t ic = out_pal->text_primary;
            dm_theme_parse_hex_rgb(settings->icon_custom_hex, &ic);
            out_pal->icon_primary = ic;
            out_pal->icon_secondary = dm_theme_blend_rgb(ic, out_pal->surface_1, 30);
            out_pal->icon_disabled = dm_theme_blend_rgb(ic, out_pal->surface_1, 60);
            break;
        }
        case DM_ICON_MATCH_TEXT:
            out_pal->icon_primary = out_pal->text_primary;
            out_pal->icon_secondary = out_pal->text_secondary;
            out_pal->icon_disabled = out_pal->text_disabled;
            break;
        case DM_ICON_AUTO:
        default: {
            uint32_t fg = dm_theme_pick_auto_foreground(out_pal->surface_1, auto_light, auto_dark);
            out_pal->icon_primary = fg;
            out_pal->icon_secondary = dm_theme_blend_rgb(fg, out_pal->surface_1, 28);
            out_pal->icon_disabled = dm_theme_blend_rgb(fg, out_pal->surface_1, 60);
            break;
        }
    }

    resolve_font_triplet(settings, out_pal);
}

void dm_theme_compute_chrome_colors(const DmThemePalette *pal, DmThemeChromeColors *out_colors) {
    if (!out_colors) return;
    DmThemePalette fallback;
    if (!pal) {
        dm_theme_get_preset_palette(DM_PRESET_GRAPHITE_STUDIO, &fallback);
        pal = &fallback;
    }
    memset(out_colors, 0, sizeof(*out_colors));
    out_colors->dark_mode_hint = pal->is_dark;
    out_colors->caption_rgb = pal->window_bg;

    double cr = dm_theme_contrast_ratio(out_colors->caption_rgb, pal->text_primary);
    if (cr >= 4.5) {
        out_colors->text_rgb = pal->text_primary;
    } else {
        out_colors->text_rgb = dm_theme_pick_auto_foreground(out_colors->caption_rgb, 0xF2F5F9u, 0x17212Fu);
    }

    out_colors->active_border_rgb = pal->border;
    out_colors->inactive_border_rgb = dm_theme_blend_rgb(pal->window_bg, pal->border, 55);

    out_colors->caption_colorref = dm_rgb_to_colorref(out_colors->caption_rgb);
    out_colors->text_colorref = dm_rgb_to_colorref(out_colors->text_rgb);
    out_colors->active_border_colorref = dm_rgb_to_colorref(out_colors->active_border_rgb);
    out_colors->inactive_border_colorref = dm_rgb_to_colorref(out_colors->inactive_border_rgb);
}

#ifdef _WIN32

static uint32_t compute_palette_hash(const DmThemePalette *pal, int32_t dpi) {
    uint32_t h = 2166136261u;
    h = (h ^ (uint32_t)dpi) * 16777619u;
    h = (h ^ pal->window_bg) * 16777619u;
    h = (h ^ pal->surface_1) * 16777619u;
    h = (h ^ pal->surface_2) * 16777619u;
    h = (h ^ pal->surface_3) * 16777619u;
    h = (h ^ pal->border) * 16777619u;
    h = (h ^ pal->accent) * 16777619u;
    h = (h ^ pal->selection_bg) * 16777619u;
    h = (h ^ pal->focus_ring) * 16777619u;
    h = (h ^ pal->overlay_scrim) * 16777619u;
    h = (h ^ (uint32_t)pal->font_size_pct) * 16777619u;
    h = (h ^ (pal->font_bold_ui ? 1u : 0u)) * 16777619u;
    h = (h ^ (pal->compact_metrics ? 1u : 0u)) * 16777619u;
    for (const char *p = pal->ui_font; *p; ++p) h = (h ^ (uint8_t)*p) * 16777619u;
    for (const char *p = pal->heading_font; *p; ++p) h = (h ^ (uint8_t)*p) * 16777619u;
    for (const char *p = pal->mono_font; *p; ++p) h = (h ^ (uint8_t)*p) * 16777619u;
    return h;
}

static HFONT create_scaled_font(const char *face_utf8, int32_t pt_tenths, int32_t dpi, int weight) {
    wchar_t wface[64];
    if (MultiByteToWideChar(CP_UTF8, 0, face_utf8, -1, wface, 64) <= 0) {
        wcsncpy(wface, L"Segoe UI", 63);
        wface[63] = L'\0';
    }
    int px = -MulDiv(pt_tenths, dpi, 720);
    return CreateFontW(
        px, 0, 0, 0, weight, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, wface
    );
}

void dm_theme_gdi_init(DmThemeGdiCache *cache) {
    if (!cache) return;
    memset(cache, 0, sizeof(*cache));
}

void dm_theme_gdi_destroy(DmThemeGdiCache *cache) {
    if (!cache) return;
    #define DEL_OBJ(x) do { if (x) { DeleteObject(x); (x) = NULL; } } while (0)
    DEL_OBJ(cache->br_window_bg);
    DEL_OBJ(cache->br_surface_1);
    DEL_OBJ(cache->br_surface_2);
    DEL_OBJ(cache->br_surface_3);
    DEL_OBJ(cache->br_accent);
    DEL_OBJ(cache->br_selection_bg);
    DEL_OBJ(cache->br_overlay_scrim);
    DEL_OBJ(cache->pen_border);
    DEL_OBJ(cache->pen_accent);
    DEL_OBJ(cache->pen_focus);
    DEL_OBJ(cache->font_ui);
    DEL_OBJ(cache->font_ui_bold);
    DEL_OBJ(cache->font_heading);
    DEL_OBJ(cache->font_small);
    DEL_OBJ(cache->font_mono);
    #undef DEL_OBJ
    cache->valid = false;
}

void dm_theme_gdi_rebuild(DmThemeGdiCache *cache, const DmThemePalette *pal, int32_t dpi) {
    if (!cache || !pal) return;
    if (dpi <= 0) dpi = 96;
    uint32_t h = compute_palette_hash(pal, dpi);
    if (cache->valid && cache->dpi == dpi && cache->hash_key == h) {
        return;
    }

    DmThemeGdiCache next;
    memset(&next, 0, sizeof(next));
    next.dpi = dpi;
    next.hash_key = h;

    next.br_window_bg = CreateSolidBrush(dm_rgb_to_colorref(pal->window_bg));
    next.br_surface_1 = CreateSolidBrush(dm_rgb_to_colorref(pal->surface_1));
    next.br_surface_2 = CreateSolidBrush(dm_rgb_to_colorref(pal->surface_2));
    next.br_surface_3 = CreateSolidBrush(dm_rgb_to_colorref(pal->surface_3));
    next.br_accent = CreateSolidBrush(dm_rgb_to_colorref(pal->accent));
    next.br_selection_bg = CreateSolidBrush(dm_rgb_to_colorref(pal->selection_bg));
    next.br_overlay_scrim = CreateSolidBrush(dm_rgb_to_colorref(pal->overlay_scrim));

    next.pen_border = CreatePen(PS_SOLID, 1, dm_rgb_to_colorref(pal->border));
    next.pen_accent = CreatePen(PS_SOLID, 1, dm_rgb_to_colorref(pal->accent));
    next.pen_focus = CreatePen(PS_SOLID, 2, dm_rgb_to_colorref(pal->focus_ring));

    int32_t pct = (pal->font_size_pct >= 90 && pal->font_size_pct <= 130) ? pal->font_size_pct : 100;
    int32_t base_pt10 = (pal->compact_metrics ? 95 : 105) * pct / 100;
    int32_t head_pt10 = 135 * pct / 100;
    int32_t small_pt10 = 88 * pct / 100;
    int32_t mono_pt10 = 92 * pct / 100;
    int base_w = pal->font_bold_ui ? FW_MEDIUM : FW_NORMAL;

    next.font_ui = create_scaled_font(pal->ui_font, base_pt10, dpi, base_w);
    next.font_ui_bold = create_scaled_font(pal->ui_font, base_pt10, dpi, FW_SEMIBOLD);
    next.font_heading = create_scaled_font(pal->heading_font, head_pt10, dpi, FW_SEMIBOLD);
    next.font_small = create_scaled_font(pal->ui_font, small_pt10, dpi, base_w);
    next.font_mono = create_scaled_font(pal->mono_font, mono_pt10, dpi, FW_NORMAL);
    next.valid = true;

    dm_theme_gdi_destroy(cache);
    *cache = next;
}

typedef HRESULT (WINAPI *PFN_DwmSetWindowAttribute)(HWND, DWORD, LPCVOID, DWORD);
typedef HRESULT (WINAPI *PFN_DwmExtendFrameIntoClientArea)(HWND, const void *);
typedef LONG (WINAPI *PFN_RtlGetVersion)(OSVERSIONINFOW *);

static DWORD get_windows_build_number(void) {
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) return 0;
    PFN_RtlGetVersion rtl_ver = (PFN_RtlGetVersion)GetProcAddress(ntdll, "RtlGetVersion");
    if (!rtl_ver) return 0;
    OSVERSIONINFOW osv;
    memset(&osv, 0, sizeof(osv));
    osv.dwOSVersionInfoSize = sizeof(osv);
    if (rtl_ver(&osv) == 0) {
        return osv.dwBuildNumber;
    }
    return 0;
}

bool dm_theme_probe_dwm_backdrop_support(void) {
    DWORD build = get_windows_build_number();
    if (build < 22621u) {
        return false;
    }
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm) return false;
    PFN_DwmSetWindowAttribute pset = (PFN_DwmSetWindowAttribute)GetProcAddress(dwm, "DwmSetWindowAttribute");
    FreeLibrary(dwm);
    return pset != NULL;
}

void dm_theme_apply_window_material(
    HWND hwnd,
    const DmSettings *settings,
    const DmThemePalette *pal,
    bool is_transient_surface,
    DmThemeMaterialStatus *out_status
) {
    if (out_status) {
        memset(out_status, 0, sizeof(*out_status));
        out_status->active_mode = DM_MATERIAL_SOLID;
        dm_copy_str(out_status->description, sizeof(out_status->description), "Solid opaque theme surface");
    }
    if (!hwnd || !IsWindow(hwnd)) return;

    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm) {
        return;
    }
    PFN_DwmSetWindowAttribute pset = (PFN_DwmSetWindowAttribute)GetProcAddress(dwm, "DwmSetWindowAttribute");
    PFN_DwmExtendFrameIntoClientArea pext = (PFN_DwmExtendFrameIntoClientArea)GetProcAddress(dwm, "DwmExtendFrameIntoClientArea");

    BOOL dark_mode = (pal && pal->is_dark) ? TRUE : FALSE;
    if (pset) {
        /* DWMWA_USE_IMMERSIVE_DARK_MODE = 20 (Win10 2004+ / Win11) */
        pset(hwnd, 20u, &dark_mode, sizeof(dark_mode));
    }

    bool want_material = settings && settings->material_enabled &&
                         settings->material_mode != DM_MATERIAL_SOLID;
    DWORD build = get_windows_build_number();
    bool backdrop_supported = (build >= 22621u && pset != NULL);
    if (out_status) {
        out_status->supported = backdrop_supported;
    }

    /* Respect Windows Transparency Effects / animations where possible */
    BOOL anim_ok = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &anim_ok, 0);

    if (!want_material || !backdrop_supported || !pset) {
        if (pset && backdrop_supported) {
            int sb = 1; /* DWMSBT_NONE */
            pset(hwnd, 38u, &sb, sizeof(sb));
        }
        if (pext) {
            struct { int cxLeftWidth, cxRightWidth, cyTopHeight, cyBottomHeight; } m = { 0, 0, 0, 0 };
            pext(hwnd, &m);
        }
        if (out_status) {
            if (want_material && !backdrop_supported) {
                dm_copy_str(out_status->description, sizeof(out_status->description),
                            "Mica/Acrylic unavailable (requires Windows 11 22H2+) — using Solid");
            } else {
                dm_copy_str(out_status->description, sizeof(out_status->description), "Solid theme surface active");
            }
        }
        FreeLibrary(dwm);
        return;
    }

    int dwm_type = 1; /* DWMSBT_NONE */
    DmMaterialMode target_mode = settings->material_mode;
    if (is_transient_surface && target_mode == DM_MATERIAL_MICA) {
        target_mode = DM_MATERIAL_ACRYLIC;
    }
    if (target_mode == DM_MATERIAL_MICA || target_mode == DM_MATERIAL_TINTED) {
        dwm_type = 2; /* DWMSBT_MAINWINDOW */
    } else if (target_mode == DM_MATERIAL_ACRYLIC) {
        dwm_type = 3; /* DWMSBT_TRANSIENTWINDOW */
    }

    HRESULT hr = pset(hwnd, 38u, &dwm_type, sizeof(dwm_type));
    if (SUCCEEDED(hr) && dwm_type != 1) {
        if (pext) {
            struct { int cxLeftWidth, cxRightWidth, cyTopHeight, cyBottomHeight; } margins = { -1, -1, -1, -1 };
            pext(hwnd, &margins);
        }
        if (out_status) {
            out_status->active = true;
            out_status->active_mode = target_mode;
            dm_copy_str(
                out_status->description,
                sizeof(out_status->description),
                (dwm_type == 3)
                    ? (anim_ok ? "Windows Acrylic active" : "Windows Acrylic enabled (System transparency reduced)")
                    : "Windows Mica active"
            );
        }
    } else if (out_status) {
        dm_copy_str(out_status->description, sizeof(out_status->description),
                    "DWM backdrop declined by OS — using Solid");
    }

    FreeLibrary(dwm);
}

void dm_theme_apply_window_chrome(
    HWND hwnd,
    const DmSettings *settings,
    const DmThemePalette *pal,
    bool is_transient_surface,
    bool window_active,
    DmThemeChromeStatus *out_status
) {
    if (out_status) {
        memset(out_status, 0, sizeof(*out_status));
        out_status->active_border = window_active;
    }
    if (!hwnd || !IsWindow(hwnd)) return;

    DmThemePalette resolved;
    if (!pal) {
        dm_theme_resolve_palette(settings, &resolved);
        pal = &resolved;
    }

    DmThemeMaterialStatus mat;
    dm_theme_apply_window_material(hwnd, settings, pal, is_transient_surface, &mat);
    if (out_status) {
        out_status->material = mat;
    }

    DmThemeChromeColors colors;
    dm_theme_compute_chrome_colors(pal, &colors);

    DWORD build = get_windows_build_number();
    if (build < 22000u) {
        /* Windows 10 and earlier: keep native OS frame fallback plus dark-mode hint (attr 20). */
        return;
    }

    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm) {
        return;
    }
    PFN_DwmSetWindowAttribute pset = (PFN_DwmSetWindowAttribute)GetProcAddress(dwm, "DwmSetWindowAttribute");
    if (!pset) {
        FreeLibrary(dwm);
        return;
    }
    if (out_status) {
        out_status->supported = true;
    }

    /* DWMWA_CAPTION_COLOR = 35, DWMWA_TEXT_COLOR = 36, DWMWA_BORDER_COLOR = 34 (Win11 build >= 22000) */
    uint32_t cap_attr = mat.active ? 0xFFFFFFFFu /* DWMWA_COLOR_DEFAULT so Mica/Acrylic bleeds through */
                                   : colors.caption_colorref;
    HRESULT hr_cap = pset(hwnd, 35u, &cap_attr, sizeof(cap_attr));
    if (SUCCEEDED(hr_cap)) {
        if (out_status) out_status->applied_caption = true;
    } else {
        OutputDebugStringA("DynamicMedia: DwmSetWindowAttribute(DWMWA_CAPTION_COLOR) failed.\n");
    }

    uint32_t txt_attr = colors.text_colorref;
    HRESULT hr_txt = pset(hwnd, 36u, &txt_attr, sizeof(txt_attr));
    if (SUCCEEDED(hr_txt)) {
        if (out_status) out_status->applied_text = true;
    } else {
        OutputDebugStringA("DynamicMedia: DwmSetWindowAttribute(DWMWA_TEXT_COLOR) failed.\n");
    }

    uint32_t brd_attr = window_active ? colors.active_border_colorref : colors.inactive_border_colorref;
    HRESULT hr_brd = pset(hwnd, 34u, &brd_attr, sizeof(brd_attr));
    if (SUCCEEDED(hr_brd)) {
        if (out_status) out_status->applied_border = true;
    } else {
        OutputDebugStringA("DynamicMedia: DwmSetWindowAttribute(DWMWA_BORDER_COLOR) failed.\n");
    }

    FreeLibrary(dwm);
}

void dm_theme_paint_tinted_rect(HDC hdc, RECT rc, uint32_t rgb, int opacity_pct) {
    if (!hdc || rc.right <= rc.left || rc.bottom <= rc.top) return;
    if (opacity_pct <= 0) return;
    if (opacity_pct >= 100) {
        HBRUSH br = CreateSolidBrush(dm_rgb_to_colorref(rgb));
        FillRect(hdc, &rc, br);
        DeleteObject(br);
        return;
    }
    HDC mem = CreateCompatibleDC(hdc);
    if (!mem) return;
    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = 1;
    bi.bmiHeader.biHeight = -1;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    uint32_t *bits = NULL;
    HBITMAP bmp = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
    if (bmp && bits) {
        uint8_t a = (uint8_t)((opacity_pct * 255) / 100);
        uint8_t r = (uint8_t)(((rgb >> 16) & 0xFFu) * a / 255u);
        uint8_t g = (uint8_t)(((rgb >> 8) & 0xFFu) * a / 255u);
        uint8_t b = (uint8_t)((rgb & 0xFFu) * a / 255u);
        bits[0] = ((uint32_t)a << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;

        HGDIOBJ old = SelectObject(mem, bmp);
        BLENDFUNCTION bf;
        bf.BlendOp = AC_SRC_OVER;
        bf.BlendFlags = 0;
        bf.SourceConstantAlpha = 255;
        bf.AlphaFormat = AC_SRC_ALPHA;
        GdiAlphaBlend(hdc, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, mem, 0, 0, 1, 1, bf);
        SelectObject(mem, old);
        DeleteObject(bmp);
    }
    DeleteDC(mem);
}

#endif /* _WIN32 */
