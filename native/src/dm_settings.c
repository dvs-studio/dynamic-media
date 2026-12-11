#include "dm_settings.h"
#include "dm_paths.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

static const DmCommandMeta kCommandRegistry[] = {
    { DM_CMD_BACK,              "back",              "Back",       "Go back (Alt+Left)" },
    { DM_CMD_FORWARD,           "forward",           "Forward",    "Go forward (Alt+Right)" },
    { DM_CMD_UP,                "up",                "Up",         "Parent folder (Alt+Up)" },
    { DM_CMD_HOME,              "home",              "Home",       "Quick Access bookmarks (Alt+Home)" },
    { DM_CMD_BOOKMARK,          "bookmark",          "Bookmark",   "Pin or unpin current folder" },
    { DM_CMD_REFRESH,           "refresh",           "Refresh",    "Refresh current folder (F5)" },
    { DM_CMD_SORT,              "sort",              "Sort",       "Change sort order" },
    { DM_CMD_FILTER,            "filter",            "Filter",     "Filter by media type" },
    { DM_CMD_TILE_SIZE,         "tile_size",         "Tiles",      "Change gallery tile size" },
    { DM_CMD_TOGGLE_NAV,        "toggle_nav",        "Folders",    "Show/hide folder navigation pane" },
    { DM_CMD_TOGGLE_INSPECTOR,  "toggle_inspector",  "Inspector",  "Show/hide selected item inspector" },
    { DM_CMD_QUICKLOOK,         "quicklook",         "QuickLook",  "Preview selected file in QuickLook (Space)" },
    { DM_CMD_CUSTOMIZE_TOOLBAR, "customize_toolbar", "Customize",  "Customize toolbar buttons" },
    { DM_CMD_SETTINGS,          "settings",          "Settings",   "Open Settings (Ctrl+,)" },
    { DM_CMD_BROWSE_LOCATION,   "browse_location",   "Reveal",     "Open item location in Windows Explorer" },
    { DM_CMD_DJV,               "djv",               "DJV",        "Open clip or image sequence in DJV" },
    { DM_CMD_EVERYTHING,        "everything",        "Everything", "Search in Everything Search" }
};

static const DmCommandId kDefaultToolbarLayout[] = {
    DM_CMD_BACK,
    DM_CMD_FORWARD,
    DM_CMD_UP,
    DM_CMD_HOME,
    DM_CMD_SEPARATOR,
    DM_CMD_BOOKMARK,
    DM_CMD_REFRESH,
    DM_CMD_SEPARATOR,
    DM_CMD_SORT,
    DM_CMD_FILTER,
    DM_CMD_TILE_SIZE,
    DM_CMD_SEPARATOR,
    DM_CMD_TOGGLE_NAV,
    DM_CMD_TOGGLE_INSPECTOR,
    DM_CMD_SEPARATOR,
    DM_CMD_QUICKLOOK,
    DM_CMD_CUSTOMIZE_TOOLBAR,
    DM_CMD_SETTINGS
};

size_t dm_toolbar_command_count(void) {
    return sizeof(kCommandRegistry) / sizeof(kCommandRegistry[0]);
}

const DmCommandMeta *dm_toolbar_command_at(size_t index) {
    if (index >= dm_toolbar_command_count()) {
        return NULL;
    }
    return &kCommandRegistry[index];
}

const DmCommandMeta *dm_toolbar_find_command(DmCommandId id) {
    for (size_t i = 0; i < dm_toolbar_command_count(); ++i) {
        if (kCommandRegistry[i].id == id) {
            return &kCommandRegistry[i];
        }
    }
    return NULL;
}

DmCommandId dm_toolbar_token_to_id(const char *token) {
    if (!token || !*token) {
        return DM_CMD_NONE;
    }
    if (dm_strcasecmp_ascii(token, "sep") == 0 || dm_strcasecmp_ascii(token, "separator") == 0) {
        return DM_CMD_SEPARATOR;
    }
    for (size_t i = 0; i < dm_toolbar_command_count(); ++i) {
        if (dm_strcasecmp_ascii(token, kCommandRegistry[i].token) == 0) {
            return kCommandRegistry[i].id;
        }
    }
    return DM_CMD_NONE;
}

const char *dm_toolbar_id_to_token(DmCommandId id) {
    if (id == DM_CMD_SEPARATOR) {
        return "sep";
    }
    const DmCommandMeta *meta = dm_toolbar_find_command(id);
    return meta ? meta->token : NULL;
}

void dm_toolbar_reset_default(DmCommandId *out_items, size_t *out_count, size_t cap) {
    if (!out_items || !out_count || cap == 0) return;
    size_t def_count = sizeof(kDefaultToolbarLayout) / sizeof(kDefaultToolbarLayout[0]);
    size_t n = def_count < cap ? def_count : cap;
    memcpy(out_items, kDefaultToolbarLayout, n * sizeof(DmCommandId));
    *out_count = n;
}

void dm_toolbar_validate_list(DmCommandId *items, size_t *in_out_count, size_t cap) {
    if (!items || !in_out_count || cap == 0) return;
    DmCommandId clean[DM_MAX_TOOLBAR_ITEMS];
    size_t clean_count = 0;
    size_t raw_count = *in_out_count;
    if (raw_count > cap) raw_count = cap;
    if (raw_count > DM_MAX_TOOLBAR_ITEMS) raw_count = DM_MAX_TOOLBAR_ITEMS;

    for (size_t i = 0; i < raw_count; ++i) {
        DmCommandId id = items[i];
        if (id == DM_CMD_SEPARATOR) {
            if (clean_count == 0 || clean[clean_count - 1] == DM_CMD_SEPARATOR) {
                continue;
            }
            clean[clean_count++] = id;
            continue;
        }
        if (!dm_toolbar_find_command(id)) {
            continue;
        }
        bool dup = false;
        for (size_t j = 0; j < clean_count; ++j) {
            if (clean[j] == id) {
                dup = true;
                break;
            }
        }
        if (!dup) {
            clean[clean_count++] = id;
        }
    }

    while (clean_count > 0 && clean[clean_count - 1] == DM_CMD_SEPARATOR) {
        --clean_count;
    }

    if (clean_count == 0) {
        dm_toolbar_reset_default(items, in_out_count, cap);
        return;
    }

    memcpy(items, clean, clean_count * sizeof(DmCommandId));
    *in_out_count = clean_count;
}

static char *trim_whitespace(char *s) {
    while (*s && isspace((unsigned char)*s)) ++s;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) {
        s[--len] = '\0';
    }
    return s;
}

bool dm_toolbar_parse_layout(const char *csv, DmCommandId *out_items, size_t *out_count, size_t cap) {
    if (!csv || !*csv || !out_items || !out_count || cap == 0) {
        return false;
    }
    char buf[1024];
    dm_copy_str(buf, sizeof(buf), csv);

    size_t count = 0;
    char *cursor = buf;
    while (cursor && *cursor && count < cap) {
        char *comma = strchr(cursor, ',');
        if (comma) *comma = '\0';
        char *tok = trim_whitespace(cursor);
        DmCommandId id = dm_toolbar_token_to_id(tok);
        if (id != DM_CMD_NONE) {
            out_items[count++] = id;
        }
        cursor = comma ? (comma + 1) : NULL;
    }

    if (count == 0) {
        return false;
    }
    dm_toolbar_validate_list(out_items, &count, cap);
    *out_count = count;
    return count > 0;
}

bool dm_toolbar_serialize_layout(const DmCommandId *items, size_t count, char *out_csv, size_t out_cap) {
    if (!items || count == 0 || !out_csv || out_cap < 8) {
        return false;
    }
    out_csv[0] = '\0';
    size_t used = 0;
    for (size_t i = 0; i < count; ++i) {
        const char *tok = dm_toolbar_id_to_token(items[i]);
        if (!tok) continue;
        size_t tlen = strlen(tok);
        size_t need = tlen + (used > 0 ? 1u : 0u);
        if (used + need + 1 > out_cap) {
            return false;
        }
        if (used > 0) {
            out_csv[used++] = ',';
        }
        memcpy(out_csv + used, tok, tlen);
        used += tlen;
        out_csv[used] = '\0';
    }
    return used > 0;
}

bool dm_toolbar_list_contains(const DmCommandId *items, size_t count, DmCommandId id) {
    if (!items) return false;
    for (size_t i = 0; i < count; ++i) {
        if (items[i] == id) return true;
    }
    return false;
}

static bool parse_bool_strict(const char *val, bool *out) {
    if (!val || !*val) return false;
    if (strcmp(val, "1") == 0 || dm_strcasecmp_ascii(val, "true") == 0 ||
        dm_strcasecmp_ascii(val, "on") == 0 || dm_strcasecmp_ascii(val, "yes") == 0) {
        *out = true;
        return true;
    }
    if (strcmp(val, "0") == 0 || dm_strcasecmp_ascii(val, "false") == 0 ||
        dm_strcasecmp_ascii(val, "off") == 0 || dm_strcasecmp_ascii(val, "no") == 0) {
        *out = false;
        return true;
    }
    return false;
}

static bool parse_int_strict(const char *val, int32_t *out) {
    if (!val || !*val) return false;
    char *end = NULL;
    long v = strtol(val, &end, 10);
    if (end == val || *end != '\0') return false;
    if (v < -1000000L || v > 10000000L) return false;
    *out = (int32_t)v;
    return true;
}

static bool is_valid_hex6_str(const char *s) {
    if (!s || s[0] != '#' || strlen(s) != 7) {
        return false;
    }
    for (int i = 1; i < 7; ++i) {
        if (!isxdigit((unsigned char)s[i])) {
            return false;
        }
    }
    return true;
}

static void init_general(DmSettings *s) {
    s->startup_page = DM_STARTUP_QUICK_ACCESS;
    s->remember_last_folder = true;
    s->last_folder[0] = '\0';
    s->restore_window_geometry = true;
    s->start_maximized = false;
    s->confirm_clear_cache = true;
    s->confirm_remove_bookmark = true;
    s->single_click_folder = false;
    s->show_status_bar = true;

    s->window_x = -1;
    s->window_y = -1;
    s->window_w = 1320;
    s->window_h = 840;
    s->window_maximized = false;
    s->nav_width = 240;
    s->inspector_width = 340;
}

static void init_appearance(DmSettings *s) {
    s->theme = DM_THEME_DARK;
    dm_copy_str(s->accent_color, sizeof(s->accent_color), "#54A6FF");
    s->theme_preset = DM_PRESET_GRAPHITE_STUDIO;
    dm_copy_str(s->custom_bg_hex, sizeof(s->custom_bg_hex), "#171A20");
    dm_copy_str(s->custom_surface1_hex, sizeof(s->custom_surface1_hex), "#202630");
    dm_copy_str(s->custom_surface2_hex, sizeof(s->custom_surface2_hex), "#29313D");
    dm_copy_str(s->custom_surface3_hex, sizeof(s->custom_surface3_hex), "#11161D");
    dm_copy_str(s->custom_border_hex, sizeof(s->custom_border_hex), "#323C4A");
    dm_copy_str(s->custom_accent_hex, sizeof(s->custom_accent_hex), "#54A6FF");
    s->text_colour_mode = DM_TEXT_AUTO;
    dm_copy_str(s->text_primary_custom_hex, sizeof(s->text_primary_custom_hex), "#F2F5F9");
    dm_copy_str(s->text_secondary_custom_hex, sizeof(s->text_secondary_custom_hex), "#B8C2D0");
    s->icon_colour_mode = DM_ICON_AUTO;
    dm_copy_str(s->icon_custom_hex, sizeof(s->icon_custom_hex), "#F2F5F9");
    s->icon_accent_selected = true;
    s->font_profile = DM_FONT_WINDOWS_FLUENT;
    dm_copy_str(s->font_ui_custom, sizeof(s->font_ui_custom), "Segoe UI Variable Text");
    dm_copy_str(s->font_heading_custom, sizeof(s->font_heading_custom), "Segoe UI Variable Display");
    dm_copy_str(s->font_mono_custom, sizeof(s->font_mono_custom), "Cascadia Mono");
    s->font_size_pct = 100;
    s->font_bold_ui = false;
    s->material_enabled = true;
    s->material_mode = DM_MATERIAL_MICA;
    s->material_tint_enabled = true;
    dm_copy_str(s->material_tint_hex, sizeof(s->material_tint_hex), "#171A20");
    s->material_tint_opacity_pct = 75;
    s->material_scope = DM_MAT_SCOPE_WINDOW;
    s->ui_scale_pct = 0;
    s->density = DM_DENSITY_COMFORTABLE;
    s->tile_size = DM_TILE_MEDIUM;
    s->show_nav_pane = true;
    s->show_inspector_pane = true;
    s->show_filename = true;
    s->show_media_badge = true;
    s->show_preview_meta = true;
    s->toolbar_labels = DM_TOOLBAR_LABELS_AUTO;
    s->saw_theme_preset_key = false;
}

static void init_navigation(DmSettings *s) {
    s->show_drives = true;
    s->show_network = true;
    s->show_hidden = false;
    s->show_other_files = false;
    s->use_thumbnails_for_other_files = true;
    s->show_folders_in_gallery = true;
    s->sort_by = DM_SORT_NAME;
    s->sort_asc = true;
    s->folders_first = true;
    s->watch_current_folder = true;
    s->restore_selection_refresh = true;
    s->ctrl_click_reveals_explorer = true;
    s->history_limit = 20;
}

static void init_gallery(DmSettings *s) {
    s->animate_eligible = true;
    s->gallery_preview_seconds = DM_GALLERY_PREVIEW_SECONDS;
    s->gallery_preview_muted = true;
    s->quality_preset = DM_QUALITY_BALANCED;
    s->target_fps = DM_GALLERY_DEFAULT_FPS;
    s->concurrent_jobs = DM_GALLERY_DEFAULT_JOBS;
    s->max_preview_dim = DM_GALLERY_DEFAULT_MAX_DIM;
    s->preview_memory_mb = 96;
    s->selected_still_max_dim = DM_SELECTED_STILL_DEFAULT_DIM;
    s->loop_mode = DM_LOOP_INFINITE;
    s->blend_loop_boundary = false;
    s->loop_animated_images = true;
    s->pause_offscreen = true;
    s->pause_inactive = true;
    s->show_muted_badge = true;
    s->restart_on_reenter = true;

    s->video_cache_enabled = true;
    s->video_cache_preset = DM_VCACHE_BALANCED;
    s->video_cache_fps = 8;
    s->video_cache_max_dim_px = 240;
    dm_copy_str(s->video_cache_codec, sizeof(s->video_cache_codec), "auto");
    s->video_cache_concurrent_jobs = 1;

    s->audio_hover_preview_enabled = true;
    s->audio_preview_loop = false;
    s->audio_preview_volume_pct = 30;
    s->audio_hover_delay_ms = 300;
    s->audio_stop_fade_ms = 100;
    s->saw_loop_mode_key = false;
    s->saw_audio_delay_v2 = false;
}

static void init_quicklook(DmSettings *s) {
    s->quicklook_enabled = true;
    s->quicklook_exe_path[0] = '\0';
    s->quicklook_bridge_path[0] = '\0';
    s->quicklook_method = DM_QL_METHOD_AUTO;
    s->djv_exe_path[0] = '\0';
    s->djv_sequence_fps = 24;
    s->everything_exe_path[0] = '\0';
}

static void init_toolbar(DmSettings *s) {
    dm_toolbar_reset_default(s->toolbar_items, &s->toolbar_count, DM_MAX_TOOLBAR_ITEMS);
}

static void init_cache(DmSettings *s) {
    s->cache_mode = DM_CACHE_AUTO;
    s->thumb_max_dim = DM_THUMB_MAX_DIM;
    s->max_cache_size_mb = 2048;
    s->auto_clean_obsolete = true;
    s->retain_posters = true;
    s->show_cache_telemetry = true;

    s->models_generate_thumbnails = true;
    s->models_thumb_size_px = 512;
    s->models_bg_style = DM_MODEL_BG_DARK;
    s->models_default_renderer = DM_MODEL_RENDERER_BUILTIN;
    s->models_prefer_shell_thumbnail = false;
    s->models_blender_fallback_enabled = false;
    s->models_blender_exe_path[0] = '\0';
}

static void init_explorer(DmSettings *s) {
    s->use_thumbnails_for_other_files = true;
    s->shell_register_3d_thumbnail_provider = false;
}

void dm_settings_apply_quality_preset(DmSettings *s, DmQualityPreset preset) {
    if (!s) return;
    s->quality_preset = preset;
    switch (preset) {
        case DM_QUALITY_EFFICIENT:
            s->thumb_max_dim = 192;
            s->max_preview_dim = 240;
            s->target_fps = 12;
            s->concurrent_jobs = 1;
            s->preview_memory_mb = 48;
            break;
        case DM_QUALITY_BALANCED:
            s->thumb_max_dim = 256;
            s->max_preview_dim = 320;
            s->target_fps = 15;
            s->concurrent_jobs = 2;
            s->preview_memory_mb = 96;
            break;
        case DM_QUALITY_HIGH:
            s->thumb_max_dim = 384;
            s->max_preview_dim = 480;
            s->target_fps = 24;
            s->concurrent_jobs = 1;
            s->preview_memory_mb = 128;
            break;
        case DM_QUALITY_CUSTOM:
        default:
            break;
    }
    dm_settings_validate(s);
}

void dm_settings_apply_video_cache_preset(DmSettings *s, DmVideoCachePreset preset) {
    if (!s) return;
    s->video_cache_preset = preset;
    switch (preset) {
        case DM_VCACHE_ECONOMY:
            s->video_cache_max_dim_px = 160;
            s->video_cache_fps = 6;
            break;
        case DM_VCACHE_BALANCED:
            s->video_cache_max_dim_px = 240;
            s->video_cache_fps = 8;
            break;
        case DM_VCACHE_HIGH:
            s->video_cache_max_dim_px = 480;
            s->video_cache_fps = 15;
            break;
        case DM_VCACHE_CUSTOM:
        default:
            break;
    }
    dm_settings_validate(s);
}

void dm_settings_init_defaults(DmSettings *s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    init_general(s);
    init_appearance(s);
    init_navigation(s);
    init_gallery(s);
    init_quicklook(s);
    init_toolbar(s);
    init_cache(s);
    init_explorer(s);
}

void dm_settings_reset_category(DmSettings *s, DmSettingsCategory cat) {
    if (!s) return;
    switch (cat) {
        case DM_SCAT_GENERAL:    init_general(s); break;
        case DM_SCAT_APPEARANCE: init_appearance(s); break;
        case DM_SCAT_NAVIGATION: init_navigation(s); break;
        case DM_SCAT_GALLERY:    init_gallery(s); break;
        case DM_SCAT_QUICKLOOK:  init_quicklook(s); break;
        case DM_SCAT_TOOLBAR:    init_toolbar(s); break;
        case DM_SCAT_CACHE:      init_cache(s); break;
        case DM_SCAT_EXPLORER:   init_explorer(s); break;
        default: break;
    }
    dm_settings_validate(s);
}

void dm_settings_reset_all(DmSettings *s) {
    dm_settings_init_defaults(s);
}

void dm_settings_validate(DmSettings *s) {
    if (!s) return;

    /* Fixed non-negotiable video preview contract */
    s->gallery_preview_seconds = DM_GALLERY_PREVIEW_SECONDS;
    s->gallery_preview_muted = true;

    if (s->window_w < 640) s->window_w = 1320;
    if (s->window_h < 440) s->window_h = 840;
    if (s->nav_width < 160 || s->nav_width > 520) s->nav_width = 240;
    if (s->inspector_width < 220 || s->inspector_width > 640) s->inspector_width = 340;

    if (s->ui_scale_pct != 0 && s->ui_scale_pct != 100 &&
        s->ui_scale_pct != 125 && s->ui_scale_pct != 150 && s->ui_scale_pct != 200) {
        s->ui_scale_pct = 0;
    }

    if (s->font_size_pct != 90 && s->font_size_pct != 100 && s->font_size_pct != 110 &&
        s->font_size_pct != 120 && s->font_size_pct != 130) {
        s->font_size_pct = 100;
    }

    if (!is_valid_hex6_str(s->custom_bg_hex)) dm_copy_str(s->custom_bg_hex, sizeof(s->custom_bg_hex), "#171A20");
    if (!is_valid_hex6_str(s->custom_surface1_hex)) dm_copy_str(s->custom_surface1_hex, sizeof(s->custom_surface1_hex), "#202630");
    if (!is_valid_hex6_str(s->custom_surface2_hex)) dm_copy_str(s->custom_surface2_hex, sizeof(s->custom_surface2_hex), "#29313D");
    if (!is_valid_hex6_str(s->custom_surface3_hex)) dm_copy_str(s->custom_surface3_hex, sizeof(s->custom_surface3_hex), "#11161D");
    if (!is_valid_hex6_str(s->custom_border_hex)) dm_copy_str(s->custom_border_hex, sizeof(s->custom_border_hex), "#323C4A");
    if (!is_valid_hex6_str(s->custom_accent_hex)) dm_copy_str(s->custom_accent_hex, sizeof(s->custom_accent_hex), "#54A6FF");
    if (!is_valid_hex6_str(s->text_primary_custom_hex)) dm_copy_str(s->text_primary_custom_hex, sizeof(s->text_primary_custom_hex), "#F2F5F9");
    if (!is_valid_hex6_str(s->text_secondary_custom_hex)) dm_copy_str(s->text_secondary_custom_hex, sizeof(s->text_secondary_custom_hex), "#B8C2D0");
    if (!is_valid_hex6_str(s->icon_custom_hex)) dm_copy_str(s->icon_custom_hex, sizeof(s->icon_custom_hex), "#F2F5F9");
    if (!is_valid_hex6_str(s->material_tint_hex)) dm_copy_str(s->material_tint_hex, sizeof(s->material_tint_hex), "#171A20");

    if (s->material_tint_opacity_pct < 0) s->material_tint_opacity_pct = 0;
    if (s->material_tint_opacity_pct > 95) s->material_tint_opacity_pct = 95;

    if (s->history_limit < 5) s->history_limit = 5;
    if (s->history_limit > 100) s->history_limit = 100;

    if (s->target_fps < 8 || s->target_fps > 30) {
        s->target_fps = DM_GALLERY_DEFAULT_FPS;
    }
    if (s->concurrent_jobs < 1 || s->concurrent_jobs > 4) {
        s->concurrent_jobs = DM_GALLERY_DEFAULT_JOBS;
    }
    if (s->max_preview_dim < 192 || s->max_preview_dim > 480) {
        s->max_preview_dim = DM_GALLERY_DEFAULT_MAX_DIM;
    }
    if (s->preview_memory_mb < 32 || s->preview_memory_mb > 256) {
        s->preview_memory_mb = 96;
    }
    if (s->selected_still_max_dim < 512) s->selected_still_max_dim = 512;
    if (s->selected_still_max_dim > DM_SELECTED_STILL_MAX_DIM) s->selected_still_max_dim = DM_SELECTED_STILL_MAX_DIM;

    if ((int)s->loop_mode < (int)DM_LOOP_SOURCE || (int)s->loop_mode > (int)DM_LOOP_OFF) {
        s->loop_mode = DM_LOOP_INFINITE;
    }
    s->loop_animated_images = (s->loop_mode != DM_LOOP_OFF);

    if ((int)s->video_cache_preset < (int)DM_VCACHE_ECONOMY ||
        (int)s->video_cache_preset > (int)DM_VCACHE_CUSTOM) {
        s->video_cache_preset = DM_VCACHE_BALANCED;
    }
    if (s->video_cache_fps < 1) s->video_cache_fps = 1;
    if (s->video_cache_fps > 30) s->video_cache_fps = 30;
    if (s->video_cache_max_dim_px < 128) s->video_cache_max_dim_px = 128;
    if (s->video_cache_max_dim_px > 1920) s->video_cache_max_dim_px = 1920;
    if (s->video_cache_concurrent_jobs < 1) s->video_cache_concurrent_jobs = 1;
    if (s->video_cache_concurrent_jobs > 4) s->video_cache_concurrent_jobs = 4;
    if (!s->video_cache_codec[0]) {
        dm_copy_str(s->video_cache_codec, sizeof(s->video_cache_codec), "auto");
    }

    if (s->audio_preview_volume_pct < 0) s->audio_preview_volume_pct = 0;
    if (s->audio_preview_volume_pct > 100) s->audio_preview_volume_pct = 100;
    if (s->audio_hover_delay_ms < 100) s->audio_hover_delay_ms = 100;
    if (s->audio_hover_delay_ms > 2000) s->audio_hover_delay_ms = 2000;
    if (s->audio_stop_fade_ms < 0) s->audio_stop_fade_ms = 0;
    if (s->audio_stop_fade_ms > 300) s->audio_stop_fade_ms = 300;

    if (s->djv_sequence_fps < 1) s->djv_sequence_fps = 1;
    if (s->djv_sequence_fps > 120) s->djv_sequence_fps = 120;

    if (s->thumb_max_dim < 64 || s->thumb_max_dim > 512) {
        s->thumb_max_dim = DM_THUMB_MAX_DIM;
    }
    if (s->max_cache_size_mb < 64 || s->max_cache_size_mb > 32768) {
        s->max_cache_size_mb = 2048;
    }
    if (s->models_thumb_size_px < 128) s->models_thumb_size_px = 128;
    if (s->models_thumb_size_px > 1024) s->models_thumb_size_px = 1024;
    if ((int)s->models_bg_style < (int)DM_MODEL_BG_DARK ||
        (int)s->models_bg_style > (int)DM_MODEL_BG_LIGHT) {
        s->models_bg_style = DM_MODEL_BG_DARK;
    }
    if ((int)s->models_default_renderer < (int)DM_MODEL_RENDERER_BUILTIN ||
        (int)s->models_default_renderer > (int)DM_MODEL_RENDERER_BLENDER) {
        s->models_default_renderer = DM_MODEL_RENDERER_BUILTIN;
    }

    dm_toolbar_validate_list(s->toolbar_items, &s->toolbar_count, DM_MAX_TOOLBAR_ITEMS);
}

static DmThemePreset parse_theme_preset(const char *v, bool *ok) {
    if (ok) *ok = true;
    if (dm_strcasecmp_ascii(v, "graphite_studio") == 0) return DM_PRESET_GRAPHITE_STUDIO;
    if (dm_strcasecmp_ascii(v, "arctic_slate") == 0)    return DM_PRESET_ARCTIC_SLATE;
    if (dm_strcasecmp_ascii(v, "carbon_cyan") == 0)     return DM_PRESET_CARBON_CYAN;
    if (dm_strcasecmp_ascii(v, "forest_night") == 0)    return DM_PRESET_FOREST_NIGHT;
    if (dm_strcasecmp_ascii(v, "warm_sand") == 0)       return DM_PRESET_WARM_SAND;
    if (dm_strcasecmp_ascii(v, "custom") == 0)          return DM_PRESET_CUSTOM;
    if (ok) *ok = false;
    return DM_PRESET_GRAPHITE_STUDIO;
}

static const char *theme_preset_str(DmThemePreset p) {
    switch (p) {
        case DM_PRESET_ARCTIC_SLATE:    return "arctic_slate";
        case DM_PRESET_CARBON_CYAN:     return "carbon_cyan";
        case DM_PRESET_FOREST_NIGHT:    return "forest_night";
        case DM_PRESET_WARM_SAND:       return "warm_sand";
        case DM_PRESET_CUSTOM:          return "custom";
        default:                        return "graphite_studio";
    }
}

bool dm_settings_apply_kv(DmSettings *s, const char *key, const char *value) {
    if (!s || !key || !*key || !value) {
        return false;
    }
    bool bval = false;
    int32_t ival = 0;

    /* General */
    if (strcmp(key, "general.startup_page") == 0) {
        if (dm_strcasecmp_ascii(value, "last_folder") == 0) s->startup_page = DM_STARTUP_LAST_FOLDER;
        else if (dm_strcasecmp_ascii(value, "quick_access") == 0) s->startup_page = DM_STARTUP_QUICK_ACCESS;
        return true;
    }
    if (strcmp(key, "general.remember_last_folder") == 0 && parse_bool_strict(value, &bval)) { s->remember_last_folder = bval; return true; }
    if (strcmp(key, "general.last_folder") == 0) { dm_copy_str(s->last_folder, sizeof(s->last_folder), value); return true; }
    if (strcmp(key, "general.restore_window_geometry") == 0 && parse_bool_strict(value, &bval)) { s->restore_window_geometry = bval; return true; }
    if (strcmp(key, "general.start_maximized") == 0 && parse_bool_strict(value, &bval)) { s->start_maximized = bval; return true; }
    if (strcmp(key, "general.confirm_clear_cache") == 0 && parse_bool_strict(value, &bval)) { s->confirm_clear_cache = bval; return true; }
    if (strcmp(key, "general.confirm_remove_bookmark") == 0 && parse_bool_strict(value, &bval)) { s->confirm_remove_bookmark = bval; return true; }
    if (strcmp(key, "general.single_click_folder") == 0 && parse_bool_strict(value, &bval)) { s->single_click_folder = bval; return true; }
    if (strcmp(key, "general.show_status_bar") == 0 && parse_bool_strict(value, &bval)) { s->show_status_bar = bval; return true; }

    /* Window */
    if (strcmp(key, "window.x") == 0 && parse_int_strict(value, &ival)) { s->window_x = ival; return true; }
    if (strcmp(key, "window.y") == 0 && parse_int_strict(value, &ival)) { s->window_y = ival; return true; }
    if (strcmp(key, "window.w") == 0 && parse_int_strict(value, &ival)) { s->window_w = ival; return true; }
    if (strcmp(key, "window.h") == 0 && parse_int_strict(value, &ival)) { s->window_h = ival; return true; }
    if (strcmp(key, "window.maximized") == 0 && parse_bool_strict(value, &bval)) { s->window_maximized = bval; return true; }
    if (strcmp(key, "window.nav_width") == 0 && parse_int_strict(value, &ival)) { s->nav_width = ival; return true; }
    if (strcmp(key, "window.inspector_width") == 0 && parse_int_strict(value, &ival)) { s->inspector_width = ival; return true; }

    /* Appearance */
    if (strcmp(key, "appearance.theme") == 0) {
        if (dm_strcasecmp_ascii(value, "system") == 0) s->theme = DM_THEME_SYSTEM;
        else if (dm_strcasecmp_ascii(value, "light") == 0) {
            s->theme = DM_THEME_LIGHT;
            if (!s->saw_theme_preset_key) s->theme_preset = DM_PRESET_ARCTIC_SLATE;
        } else if (dm_strcasecmp_ascii(value, "dark") == 0) {
            s->theme = DM_THEME_DARK;
            if (!s->saw_theme_preset_key) s->theme_preset = DM_PRESET_GRAPHITE_STUDIO;
        }
        return true;
    }
    if (strcmp(key, "appearance.theme_preset") == 0) {
        bool ok = false;
        DmThemePreset tp = parse_theme_preset(value, &ok);
        if (ok) {
            s->theme_preset = tp;
            s->saw_theme_preset_key = true;
        }
        return true;
    }
    if (strcmp(key, "appearance.accent_color") == 0 && *value) { dm_copy_str(s->accent_color, sizeof(s->accent_color), value); return true; }
    if (strcmp(key, "appearance.custom_bg_hex") == 0 && is_valid_hex6_str(value)) { dm_copy_str(s->custom_bg_hex, sizeof(s->custom_bg_hex), value); return true; }
    if (strcmp(key, "appearance.custom_surface1_hex") == 0 && is_valid_hex6_str(value)) { dm_copy_str(s->custom_surface1_hex, sizeof(s->custom_surface1_hex), value); return true; }
    if (strcmp(key, "appearance.custom_surface2_hex") == 0 && is_valid_hex6_str(value)) { dm_copy_str(s->custom_surface2_hex, sizeof(s->custom_surface2_hex), value); return true; }
    if (strcmp(key, "appearance.custom_surface3_hex") == 0 && is_valid_hex6_str(value)) { dm_copy_str(s->custom_surface3_hex, sizeof(s->custom_surface3_hex), value); return true; }
    if (strcmp(key, "appearance.custom_border_hex") == 0 && is_valid_hex6_str(value)) { dm_copy_str(s->custom_border_hex, sizeof(s->custom_border_hex), value); return true; }
    if (strcmp(key, "appearance.custom_accent_hex") == 0 && is_valid_hex6_str(value)) { dm_copy_str(s->custom_accent_hex, sizeof(s->custom_accent_hex), value); return true; }
    if (strcmp(key, "appearance.text_colour_mode") == 0) {
        if (dm_strcasecmp_ascii(value, "light") == 0) s->text_colour_mode = DM_TEXT_LIGHT;
        else if (dm_strcasecmp_ascii(value, "dark") == 0) s->text_colour_mode = DM_TEXT_DARK;
        else if (dm_strcasecmp_ascii(value, "custom") == 0) s->text_colour_mode = DM_TEXT_CUSTOM;
        else s->text_colour_mode = DM_TEXT_AUTO;
        return true;
    }
    if (strcmp(key, "appearance.text_primary_custom") == 0 && is_valid_hex6_str(value)) { dm_copy_str(s->text_primary_custom_hex, sizeof(s->text_primary_custom_hex), value); return true; }
    if (strcmp(key, "appearance.text_secondary_custom") == 0 && is_valid_hex6_str(value)) { dm_copy_str(s->text_secondary_custom_hex, sizeof(s->text_secondary_custom_hex), value); return true; }
    if (strcmp(key, "appearance.icon_colour_mode") == 0) {
        if (dm_strcasecmp_ascii(value, "match_text") == 0) s->icon_colour_mode = DM_ICON_MATCH_TEXT;
        else if (dm_strcasecmp_ascii(value, "custom") == 0) s->icon_colour_mode = DM_ICON_CUSTOM;
        else s->icon_colour_mode = DM_ICON_AUTO;
        return true;
    }
    if (strcmp(key, "appearance.icon_custom") == 0 && is_valid_hex6_str(value)) { dm_copy_str(s->icon_custom_hex, sizeof(s->icon_custom_hex), value); return true; }
    if (strcmp(key, "appearance.icon_accent_selected") == 0 && parse_bool_strict(value, &bval)) { s->icon_accent_selected = bval; return true; }
    if (strcmp(key, "appearance.font_profile") == 0) {
        if (dm_strcasecmp_ascii(value, "classic_windows") == 0) s->font_profile = DM_FONT_CLASSIC_WINDOWS;
        else if (dm_strcasecmp_ascii(value, "compact_studio") == 0) s->font_profile = DM_FONT_COMPACT_STUDIO;
        else if (dm_strcasecmp_ascii(value, "custom") == 0) s->font_profile = DM_FONT_CUSTOM;
        else s->font_profile = DM_FONT_WINDOWS_FLUENT;
        return true;
    }
    if (strcmp(key, "appearance.font_ui_custom") == 0 && *value) { dm_copy_str(s->font_ui_custom, sizeof(s->font_ui_custom), value); return true; }
    if (strcmp(key, "appearance.font_heading_custom") == 0 && *value) { dm_copy_str(s->font_heading_custom, sizeof(s->font_heading_custom), value); return true; }
    if (strcmp(key, "appearance.font_mono_custom") == 0 && *value) { dm_copy_str(s->font_mono_custom, sizeof(s->font_mono_custom), value); return true; }
    if (strcmp(key, "appearance.font_size_pct") == 0 && parse_int_strict(value, &ival)) { s->font_size_pct = ival; dm_settings_validate(s); return true; }
    if (strcmp(key, "appearance.font_bold_ui") == 0 && parse_bool_strict(value, &bval)) { s->font_bold_ui = bval; return true; }
    if (strcmp(key, "appearance.material_enabled") == 0 && parse_bool_strict(value, &bval)) { s->material_enabled = bval; return true; }
    if (strcmp(key, "appearance.material_mode") == 0) {
        if (dm_strcasecmp_ascii(value, "mica") == 0) s->material_mode = DM_MATERIAL_MICA;
        else if (dm_strcasecmp_ascii(value, "acrylic") == 0) s->material_mode = DM_MATERIAL_ACRYLIC;
        else if (dm_strcasecmp_ascii(value, "tinted") == 0) s->material_mode = DM_MATERIAL_TINTED;
        else s->material_mode = DM_MATERIAL_SOLID;
        return true;
    }
    if (strcmp(key, "appearance.material_tint_enabled") == 0 && parse_bool_strict(value, &bval)) { s->material_tint_enabled = bval; return true; }
    if (strcmp(key, "appearance.material_tint_hex") == 0 && is_valid_hex6_str(value)) { dm_copy_str(s->material_tint_hex, sizeof(s->material_tint_hex), value); return true; }
    if (strcmp(key, "appearance.material_tint_opacity_pct") == 0 && parse_int_strict(value, &ival)) { s->material_tint_opacity_pct = ival; dm_settings_validate(s); return true; }
    if (strcmp(key, "appearance.material_scope") == 0) {
        if (dm_strcasecmp_ascii(value, "chrome") == 0) s->material_scope = DM_MAT_SCOPE_CHROME;
        else if (dm_strcasecmp_ascii(value, "panels") == 0) s->material_scope = DM_MAT_SCOPE_PANELS;
        else if (dm_strcasecmp_ascii(value, "transient") == 0) s->material_scope = DM_MAT_SCOPE_TRANSIENT;
        else s->material_scope = DM_MAT_SCOPE_WINDOW;
        return true;
    }

    if (strcmp(key, "appearance.ui_scale_pct") == 0 && parse_int_strict(value, &ival)) { s->ui_scale_pct = ival; dm_settings_validate(s); return true; }
    if (strcmp(key, "appearance.density") == 0) {
        if (dm_strcasecmp_ascii(value, "compact") == 0) s->density = DM_DENSITY_COMPACT;
        else if (dm_strcasecmp_ascii(value, "comfortable") == 0) s->density = DM_DENSITY_COMFORTABLE;
        return true;
    }
    if (strcmp(key, "appearance.tile_size") == 0) {
        if (dm_strcasecmp_ascii(value, "small") == 0) s->tile_size = DM_TILE_SMALL;
        else if (dm_strcasecmp_ascii(value, "medium") == 0) s->tile_size = DM_TILE_MEDIUM;
        else if (dm_strcasecmp_ascii(value, "large") == 0) s->tile_size = DM_TILE_LARGE;
        else if (dm_strcasecmp_ascii(value, "auto") == 0) s->tile_size = DM_TILE_AUTO;
        return true;
    }
    if (strcmp(key, "appearance.show_nav_pane") == 0 && parse_bool_strict(value, &bval)) { s->show_nav_pane = bval; return true; }
    if (strcmp(key, "appearance.show_inspector_pane") == 0 && parse_bool_strict(value, &bval)) { s->show_inspector_pane = bval; return true; }
    if (strcmp(key, "appearance.show_filename") == 0 && parse_bool_strict(value, &bval)) { s->show_filename = bval; return true; }
    if (strcmp(key, "appearance.show_media_badge") == 0 && parse_bool_strict(value, &bval)) { s->show_media_badge = bval; return true; }
    if (strcmp(key, "appearance.show_preview_meta") == 0 && parse_bool_strict(value, &bval)) { s->show_preview_meta = bval; return true; }
    if (strcmp(key, "appearance.toolbar_labels") == 0) {
        if (dm_strcasecmp_ascii(value, "icons") == 0) s->toolbar_labels = DM_TOOLBAR_LABELS_ICONS;
        else if (dm_strcasecmp_ascii(value, "icons_text") == 0) s->toolbar_labels = DM_TOOLBAR_LABELS_ICONS_TEXT;
        else if (dm_strcasecmp_ascii(value, "auto") == 0) s->toolbar_labels = DM_TOOLBAR_LABELS_AUTO;
        return true;
    }

    /* Navigation */
    if (strcmp(key, "navigation.show_drives") == 0 && parse_bool_strict(value, &bval)) { s->show_drives = bval; return true; }
    if (strcmp(key, "navigation.show_network") == 0 && parse_bool_strict(value, &bval)) { s->show_network = bval; return true; }
    if (strcmp(key, "navigation.show_hidden") == 0 && parse_bool_strict(value, &bval)) { s->show_hidden = bval; return true; }
    if (strcmp(key, "navigation.show_other_files") == 0 && parse_bool_strict(value, &bval)) { s->show_other_files = bval; return true; }
    if (strcmp(key, "shell.use_thumbnails_for_other_files") == 0 && parse_bool_strict(value, &bval)) { s->use_thumbnails_for_other_files = bval; return true; }
    if (strcmp(key, "navigation.show_folders_in_gallery") == 0 && parse_bool_strict(value, &bval)) { s->show_folders_in_gallery = bval; return true; }
    if (strcmp(key, "navigation.sort_by") == 0) {
        if (dm_strcasecmp_ascii(value, "name") == 0) s->sort_by = DM_SORT_NAME;
        else if (dm_strcasecmp_ascii(value, "type") == 0) s->sort_by = DM_SORT_TYPE;
        else if (dm_strcasecmp_ascii(value, "date") == 0) s->sort_by = DM_SORT_DATE;
        else if (dm_strcasecmp_ascii(value, "size") == 0) s->sort_by = DM_SORT_SIZE;
        return true;
    }
    if (strcmp(key, "navigation.sort_asc") == 0 && parse_bool_strict(value, &bval)) { s->sort_asc = bval; return true; }
    if (strcmp(key, "navigation.folders_first") == 0 && parse_bool_strict(value, &bval)) { s->folders_first = bval; return true; }
    if ((strcmp(key, "navigation.watch_current_folder") == 0 || strcmp(key, "live_watch_enabled") == 0) &&
        parse_bool_strict(value, &bval)) {
        s->watch_current_folder = bval;
        return true;
    }
    if (strcmp(key, "navigation.restore_selection_refresh") == 0 && parse_bool_strict(value, &bval)) { s->restore_selection_refresh = bval; return true; }
    if (strcmp(key, "navigation.ctrl_click_reveals_explorer") == 0 && parse_bool_strict(value, &bval)) { s->ctrl_click_reveals_explorer = bval; return true; }
    if (strcmp(key, "navigation.history_limit") == 0 && parse_int_strict(value, &ival)) { s->history_limit = ival; dm_settings_validate(s); return true; }

    /* Gallery & Quality Presets */
    if (strcmp(key, "gallery.animate_eligible") == 0 && parse_bool_strict(value, &bval)) { s->animate_eligible = bval; return true; }
    if (strcmp(key, "gallery.quality_preset") == 0) {
        if (dm_strcasecmp_ascii(value, "efficient") == 0) s->quality_preset = DM_QUALITY_EFFICIENT;
        else if (dm_strcasecmp_ascii(value, "high") == 0) s->quality_preset = DM_QUALITY_HIGH;
        else if (dm_strcasecmp_ascii(value, "custom") == 0) s->quality_preset = DM_QUALITY_CUSTOM;
        else s->quality_preset = DM_QUALITY_BALANCED;
        return true;
    }
    if (strcmp(key, "gallery.target_fps") == 0 && parse_int_strict(value, &ival)) { s->target_fps = ival; dm_settings_validate(s); return true; }
    if (strcmp(key, "gallery.concurrent_jobs") == 0 && parse_int_strict(value, &ival)) { s->concurrent_jobs = ival; dm_settings_validate(s); return true; }
    if (strcmp(key, "gallery.max_preview_dim") == 0 && parse_int_strict(value, &ival)) { s->max_preview_dim = ival; dm_settings_validate(s); return true; }
    if (strcmp(key, "gallery.preview_memory_mb") == 0 && parse_int_strict(value, &ival)) { s->preview_memory_mb = ival; dm_settings_validate(s); return true; }
    if (strcmp(key, "gallery.selected_still_max_dim") == 0 && parse_int_strict(value, &ival)) { s->selected_still_max_dim = ival; dm_settings_validate(s); return true; }
    if (strcmp(key, "gallery.loop_mode") == 0) {
        s->saw_loop_mode_key = true;
        if (dm_strcasecmp_ascii(value, "source") == 0) s->loop_mode = DM_LOOP_SOURCE;
        else if (dm_strcasecmp_ascii(value, "loop") == 0) s->loop_mode = DM_LOOP_LOOP;
        else if (dm_strcasecmp_ascii(value, "off") == 0) s->loop_mode = DM_LOOP_OFF;
        else s->loop_mode = DM_LOOP_INFINITE;
        s->loop_animated_images = (s->loop_mode != DM_LOOP_OFF);
        return true;
    }
    if (strcmp(key, "gallery.blend_loop_boundary") == 0 && parse_bool_strict(value, &bval)) { s->blend_loop_boundary = bval; return true; }
    if (strcmp(key, "gallery.loop_animated_images") == 0 && parse_bool_strict(value, &bval)) {
        s->loop_animated_images = bval;
        if (!s->saw_loop_mode_key) {
            s->loop_mode = bval ? DM_LOOP_SOURCE : DM_LOOP_OFF;
        }
        return true;
    }
    if (strcmp(key, "gallery.pause_offscreen") == 0 && parse_bool_strict(value, &bval)) { s->pause_offscreen = bval; return true; }
    if (strcmp(key, "gallery.pause_inactive") == 0 && parse_bool_strict(value, &bval)) { s->pause_inactive = bval; return true; }
    if (strcmp(key, "gallery.show_muted_badge") == 0 && parse_bool_strict(value, &bval)) { s->show_muted_badge = bval; return true; }
    if (strcmp(key, "gallery.restart_on_reenter") == 0 && parse_bool_strict(value, &bval)) { s->restart_on_reenter = bval; return true; }

    /* Compressed Video Preview Cache Bake */
    if (strcmp(key, "video.cache_enabled") == 0 && parse_bool_strict(value, &bval)) { s->video_cache_enabled = bval; return true; }
    if (strcmp(key, "video.cache_preset") == 0) {
        if (dm_strcasecmp_ascii(value, "economy") == 0) s->video_cache_preset = DM_VCACHE_ECONOMY;
        else if (dm_strcasecmp_ascii(value, "high") == 0) s->video_cache_preset = DM_VCACHE_HIGH;
        else if (dm_strcasecmp_ascii(value, "custom") == 0) s->video_cache_preset = DM_VCACHE_CUSTOM;
        else s->video_cache_preset = DM_VCACHE_BALANCED;
        return true;
    }
    if (strcmp(key, "video.cache_fps") == 0 && parse_int_strict(value, &ival)) { s->video_cache_fps = ival; dm_settings_validate(s); return true; }
    if (strcmp(key, "video.cache_max_dim_px") == 0 && parse_int_strict(value, &ival)) { s->video_cache_max_dim_px = ival; dm_settings_validate(s); return true; }
    if (strcmp(key, "video.cache_codec") == 0 && *value) { dm_copy_str(s->video_cache_codec, sizeof(s->video_cache_codec), value); dm_settings_validate(s); return true; }
    if (strcmp(key, "video.cache_concurrent_jobs") == 0 && parse_int_strict(value, &ival)) { s->video_cache_concurrent_jobs = ival; dm_settings_validate(s); return true; }

    /* Audio Hover Preview */
    if (strcmp(key, "settings.audio_delay_v2") == 0 && parse_bool_strict(value, &bval)) { s->saw_audio_delay_v2 = bval; return true; }
    if (strcmp(key, "audio.hover_preview_enabled") == 0 && parse_bool_strict(value, &bval)) { s->audio_hover_preview_enabled = bval; return true; }
    if (strcmp(key, "audio.preview_loop") == 0 && parse_bool_strict(value, &bval)) { s->audio_preview_loop = bval; return true; }
    if (strcmp(key, "audio.preview_duration_ms") == 0) return true; /* Legacy key ignored: audio now plays to EOF. */
    if (strcmp(key, "audio.preview_volume_pct") == 0 && parse_int_strict(value, &ival)) { s->audio_preview_volume_pct = ival; dm_settings_validate(s); return true; }
    if (strcmp(key, "audio.hover_delay_ms") == 0 && parse_int_strict(value, &ival)) { s->audio_hover_delay_ms = ival; dm_settings_validate(s); return true; }
    if (strcmp(key, "audio.stop_fade_ms") == 0 && parse_int_strict(value, &ival)) { s->audio_stop_fade_ms = ival; dm_settings_validate(s); return true; }

    /* Fixed contracts regardless of INI/SQLite edits */
    if (strcmp(key, "gallery_preview_seconds") == 0 || strcmp(key, "gallery.preview_seconds") == 0) {
        s->gallery_preview_seconds = DM_GALLERY_PREVIEW_SECONDS;
        return true;
    }
    if (strcmp(key, "gallery_preview_muted") == 0 || strcmp(key, "gallery.preview_muted") == 0) {
        s->gallery_preview_muted = true;
        return true;
    }

    /* QuickLook & External Tools */
    if (strcmp(key, "quicklook.enabled") == 0 && parse_bool_strict(value, &bval)) { s->quicklook_enabled = bval; return true; }
    if (strcmp(key, "quicklook.exe_path") == 0) { dm_copy_str(s->quicklook_exe_path, sizeof(s->quicklook_exe_path), value); return true; }
    if (strcmp(key, "quicklook.bridge_path") == 0) { dm_copy_str(s->quicklook_bridge_path, sizeof(s->quicklook_bridge_path), value); return true; }
    if (strcmp(key, "quicklook.preferred_method") == 0) {
        if (dm_strcasecmp_ascii(value, "bridge") == 0) s->quicklook_method = DM_QL_METHOD_BRIDGE;
        else if (dm_strcasecmp_ascii(value, "exe") == 0) s->quicklook_method = DM_QL_METHOD_EXE;
        else if (dm_strcasecmp_ascii(value, "auto") == 0) s->quicklook_method = DM_QL_METHOD_AUTO;
        return true;
    }
    if (strcmp(key, "integrations.djv_exe_path") == 0) { dm_copy_str(s->djv_exe_path, sizeof(s->djv_exe_path), value); return true; }
    if (strcmp(key, "integrations.djv_sequence_fps") == 0 && parse_int_strict(value, &ival)) { s->djv_sequence_fps = ival; dm_settings_validate(s); return true; }
    if (strcmp(key, "integrations.everything_exe_path") == 0) { dm_copy_str(s->everything_exe_path, sizeof(s->everything_exe_path), value); return true; }

    /* Toolbar */
    if (strcmp(key, "toolbar.layout") == 0) {
        DmCommandId parsed[DM_MAX_TOOLBAR_ITEMS];
        size_t parsed_count = 0;
        if (dm_toolbar_parse_layout(value, parsed, &parsed_count, DM_MAX_TOOLBAR_ITEMS)) {
            memcpy(s->toolbar_items, parsed, parsed_count * sizeof(DmCommandId));
            s->toolbar_count = parsed_count;
        }
        return true;
    }

    /* Cache & 3D Models */
    if (strcmp(key, "cache.mode") == 0 || strcmp(key, "xcache_mode") == 0) {
        if (dm_strcasecmp_ascii(value, "portable") == 0) s->cache_mode = DM_CACHE_PORTABLE;
        else if (dm_strcasecmp_ascii(value, "auto") == 0) s->cache_mode = DM_CACHE_AUTO;
        return true;
    }
    if ((strcmp(key, "cache.thumb_max_dim") == 0 || strcmp(key, "thumb_max_dim") == 0) &&
        parse_int_strict(value, &ival)) {
        s->thumb_max_dim = ival;
        dm_settings_validate(s);
        return true;
    }
    if (strcmp(key, "cache.max_size_mb") == 0 && parse_int_strict(value, &ival)) { s->max_cache_size_mb = ival; dm_settings_validate(s); return true; }
    if (strcmp(key, "cache.auto_clean_obsolete") == 0 && parse_bool_strict(value, &bval)) { s->auto_clean_obsolete = bval; return true; }
    if (strcmp(key, "cache.retain_posters") == 0 && parse_bool_strict(value, &bval)) { s->retain_posters = bval; return true; }
    if (strcmp(key, "cache.show_telemetry") == 0 && parse_bool_strict(value, &bval)) { s->show_cache_telemetry = bval; return true; }

    if (strcmp(key, "models.generate_thumbnails") == 0 && parse_bool_strict(value, &bval)) { s->models_generate_thumbnails = bval; return true; }
    if (strcmp(key, "models.thumb_size_px") == 0 && parse_int_strict(value, &ival)) { s->models_thumb_size_px = ival; dm_settings_validate(s); return true; }
    if (strcmp(key, "models.background_style") == 0) {
        if (dm_strcasecmp_ascii(value, "mid") == 0) s->models_bg_style = DM_MODEL_BG_MID;
        else if (dm_strcasecmp_ascii(value, "light") == 0) s->models_bg_style = DM_MODEL_BG_LIGHT;
        else s->models_bg_style = DM_MODEL_BG_DARK;
        return true;
    }
    if (strcmp(key, "models.default_renderer") == 0) {
        s->models_default_renderer = (dm_strcasecmp_ascii(value, "blender") == 0)
            ? DM_MODEL_RENDERER_BLENDER
            : DM_MODEL_RENDERER_BUILTIN;
        return true;
    }
    if (strcmp(key, "models.prefer_shell_thumbnail") == 0 && parse_bool_strict(value, &bval)) { s->models_prefer_shell_thumbnail = bval; return true; }
    if (strcmp(key, "models.blender_fallback_enabled") == 0 && parse_bool_strict(value, &bval)) { s->models_blender_fallback_enabled = bval; return true; }
    if (strcmp(key, "models.blender_exe_path") == 0) { dm_copy_str(s->models_blender_exe_path, sizeof(s->models_blender_exe_path), value); return true; }
    if (strcmp(key, "shell.register_3d_thumbnail_provider") == 0 && parse_bool_strict(value, &bval)) { s->shell_register_3d_thumbnail_provider = bval; return true; }

    return false;
}

bool dm_settings_load_ini_file(DmSettings *s, const char *ini_path) {
    if (!s || !ini_path || !*ini_path) {
        return false;
    }
    FILE *fp = NULL;
#ifdef _WIN32
    wchar_t wpath[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, ini_path, -1, wpath, DM_MAX_PATH) > 0) {
        fp = _wfopen(wpath, L"rb");
    }
#else
    fp = fopen(ini_path, "rb");
#endif
    if (!fp) {
        return false;
    }

    char line[1280];
    while (fgets(line, sizeof(line), fp)) {
        char *p = trim_whitespace(line);
        if (!*p || *p == '#' || *p == ';' || *p == '[') {
            continue;
        }
        char *eq = strchr(p, '=');
        if (!eq) {
            continue;
        }
        *eq = '\0';
        char *k = trim_whitespace(p);
        char *v = trim_whitespace(eq + 1);
        dm_settings_apply_kv(s, k, v);
    }
    fclose(fp);
    dm_settings_validate(s);
    return true;
}

/* Important: legacy keys precede canonical keys so explicit keys win over legacy mirrors during batch load */
static const char *const kPersistedKeys[] = {
    "general.startup_page",
    "general.remember_last_folder",
    "general.last_folder",
    "general.restore_window_geometry",
    "general.start_maximized",
    "general.confirm_clear_cache",
    "general.confirm_remove_bookmark",
    "general.single_click_folder",
    "general.show_status_bar",
    "window.x",
    "window.y",
    "window.w",
    "window.h",
    "window.maximized",
    "window.nav_width",
    "window.inspector_width",
    "appearance.theme",
    "appearance.theme_preset",
    "appearance.accent_color",
    "appearance.custom_bg_hex",
    "appearance.custom_surface1_hex",
    "appearance.custom_surface2_hex",
    "appearance.custom_surface3_hex",
    "appearance.custom_border_hex",
    "appearance.custom_accent_hex",
    "appearance.text_colour_mode",
    "appearance.text_primary_custom",
    "appearance.text_secondary_custom",
    "appearance.icon_colour_mode",
    "appearance.icon_custom",
    "appearance.icon_accent_selected",
    "appearance.font_profile",
    "appearance.font_ui_custom",
    "appearance.font_heading_custom",
    "appearance.font_mono_custom",
    "appearance.font_size_pct",
    "appearance.font_bold_ui",
    "appearance.material_enabled",
    "appearance.material_mode",
    "appearance.material_tint_enabled",
    "appearance.material_tint_hex",
    "appearance.material_tint_opacity_pct",
    "appearance.material_scope",
    "appearance.ui_scale_pct",
    "appearance.density",
    "appearance.tile_size",
    "appearance.show_nav_pane",
    "appearance.show_inspector_pane",
    "appearance.show_filename",
    "appearance.show_media_badge",
    "appearance.show_preview_meta",
    "appearance.toolbar_labels",
    "navigation.show_drives",
    "navigation.show_network",
    "navigation.show_hidden",
    "navigation.show_other_files",
    "shell.use_thumbnails_for_other_files",
    "navigation.show_folders_in_gallery",
    "navigation.sort_by",
    "navigation.sort_asc",
    "navigation.folders_first",
    "navigation.watch_current_folder",
    "navigation.restore_selection_refresh",
    "navigation.ctrl_click_reveals_explorer",
    "navigation.history_limit",
    "gallery.animate_eligible",
    "gallery.quality_preset",
    "gallery.target_fps",
    "gallery.concurrent_jobs",
    "gallery.max_preview_dim",
    "gallery.preview_memory_mb",
    "gallery.selected_still_max_dim",
    "gallery.loop_animated_images",
    "gallery.loop_mode",
    "gallery.blend_loop_boundary",
    "gallery.pause_offscreen",
    "gallery.pause_inactive",
    "gallery.show_muted_badge",
    "gallery.restart_on_reenter",
    "video.cache_enabled",
    "video.cache_preset",
    "video.cache_fps",
    "video.cache_max_dim_px",
    "video.cache_codec",
    "video.cache_concurrent_jobs",
    "settings.audio_delay_v2",
    "audio.hover_preview_enabled",
    "audio.preview_loop",
    "audio.preview_volume_pct",
    "audio.hover_delay_ms",
    "audio.stop_fade_ms",
    "quicklook.enabled",
    "quicklook.exe_path",
    "quicklook.bridge_path",
    "quicklook.preferred_method",
    "integrations.djv_exe_path",
    "integrations.djv_sequence_fps",
    "integrations.everything_exe_path",
    "toolbar.layout",
    "cache.mode",
    "cache.thumb_max_dim",
    "cache.max_size_mb",
    "cache.auto_clean_obsolete",
    "cache.retain_posters",
    "cache.show_telemetry",
    "models.generate_thumbnails",
    "models.thumb_size_px",
    "models.background_style",
    "models.default_renderer",
    "models.prefer_shell_thumbnail",
    "models.blender_fallback_enabled",
    "models.blender_exe_path",
    "shell.register_3d_thumbnail_provider"
};

bool dm_settings_load_store(DmSettings *s, DmSettingGetFn get_fn, void *ctx) {
    if (!s || !get_fn) {
        return false;
    }
    char val[1024];
    for (size_t i = 0; i < sizeof(kPersistedKeys) / sizeof(kPersistedKeys[0]); ++i) {
        val[0] = '\0';
        if (get_fn(ctx, kPersistedKeys[i], val, sizeof(val))) {
            dm_settings_apply_kv(s, kPersistedKeys[i], val);
        }
    }
    /* One-time migration from legacy 1500ms audio hover default to responsive 300ms default */
    if (!s->saw_audio_delay_v2 && s->audio_hover_delay_ms == 1500) {
        s->audio_hover_delay_ms = 300;
    }
    dm_settings_validate(s);
    return true;
}

static const char *startup_str(DmStartupPage v) {
    return v == DM_STARTUP_LAST_FOLDER ? "last_folder" : "quick_access";
}
static const char *theme_str(DmThemeMode v) {
    if (v == DM_THEME_SYSTEM) return "system";
    if (v == DM_THEME_LIGHT) return "light";
    return "dark";
}
static const char *text_mode_str(DmTextColourMode v) {
    switch (v) {
        case DM_TEXT_LIGHT:  return "light";
        case DM_TEXT_DARK:   return "dark";
        case DM_TEXT_CUSTOM: return "custom";
        default:             return "auto";
    }
}
static const char *icon_mode_str(DmIconColourMode v) {
    switch (v) {
        case DM_ICON_MATCH_TEXT: return "match_text";
        case DM_ICON_CUSTOM:     return "custom";
        default:                 return "auto";
    }
}
static const char *font_profile_str(DmFontProfile v) {
    switch (v) {
        case DM_FONT_CLASSIC_WINDOWS: return "classic_windows";
        case DM_FONT_COMPACT_STUDIO:  return "compact_studio";
        case DM_FONT_CUSTOM:          return "custom";
        default:                      return "windows_fluent";
    }
}
static const char *material_mode_str(DmMaterialMode v) {
    switch (v) {
        case DM_MATERIAL_MICA:    return "mica";
        case DM_MATERIAL_ACRYLIC: return "acrylic";
        case DM_MATERIAL_TINTED:  return "tinted";
        default:                  return "solid";
    }
}
static const char *material_scope_str(DmMaterialScope v) {
    switch (v) {
        case DM_MAT_SCOPE_CHROME:    return "chrome";
        case DM_MAT_SCOPE_PANELS:    return "panels";
        case DM_MAT_SCOPE_TRANSIENT: return "transient";
        default:                     return "window";
    }
}
static const char *quality_preset_str(DmQualityPreset v) {
    switch (v) {
        case DM_QUALITY_EFFICIENT: return "efficient";
        case DM_QUALITY_HIGH:      return "high";
        case DM_QUALITY_CUSTOM:    return "custom";
        default:                   return "balanced";
    }
}
static const char *loop_mode_str(DmPreviewLoopMode v) {
    switch (v) {
        case DM_LOOP_SOURCE: return "source";
        case DM_LOOP_LOOP:   return "loop";
        case DM_LOOP_OFF:    return "off";
        default:             return "infinite";
    }
}
static const char *density_str(DmDensityMode v) {
    return v == DM_DENSITY_COMPACT ? "compact" : "comfortable";
}
static const char *tile_str(DmTileSize v) {
    switch (v) {
        case DM_TILE_SMALL: return "small";
        case DM_TILE_LARGE: return "large";
        case DM_TILE_AUTO:  return "auto";
        default:            return "medium";
    }
}
static const char *tb_labels_str(DmToolbarLabelMode v) {
    if (v == DM_TOOLBAR_LABELS_ICONS) return "icons";
    if (v == DM_TOOLBAR_LABELS_ICONS_TEXT) return "icons_text";
    return "auto";
}
static const char *sort_str(DmSortKey v) {
    switch (v) {
        case DM_SORT_TYPE: return "type";
        case DM_SORT_DATE: return "date";
        case DM_SORT_SIZE: return "size";
        default:           return "name";
    }
}
static const char *ql_str(DmQuickLookMethod v) {
    if (v == DM_QL_METHOD_BRIDGE) return "bridge";
    if (v == DM_QL_METHOD_EXE) return "exe";
    return "auto";
}
static const char *vcache_preset_str(DmVideoCachePreset v) {
    switch (v) {
        case DM_VCACHE_ECONOMY: return "economy";
        case DM_VCACHE_HIGH:    return "high";
        case DM_VCACHE_CUSTOM:  return "custom";
        default:                return "balanced";
    }
}
static const char *model_bg_str(DmModelBgStyle v) {
    switch (v) {
        case DM_MODEL_BG_MID:   return "mid";
        case DM_MODEL_BG_LIGHT: return "light";
        default:                return "dark";
    }
}

bool dm_settings_save_store(const DmSettings *s, DmSettingSetFn set_fn, void *ctx) {
    if (!s || !set_fn) {
        return false;
    }
    char buf[1024];
    bool ok = true;

    #define SET_B(k, val) ok = ok && set_fn(ctx, (k), (val) ? "1" : "0")
    #define SET_S(k, val) ok = ok && set_fn(ctx, (k), (val))
    #define SET_I(k, val) do { snprintf(buf, sizeof(buf), "%d", (int)(val)); ok = ok && set_fn(ctx, (k), buf); } while (0)

    SET_S("general.startup_page", startup_str(s->startup_page));
    SET_B("general.remember_last_folder", s->remember_last_folder);
    SET_S("general.last_folder", s->last_folder);
    SET_B("general.restore_window_geometry", s->restore_window_geometry);
    SET_B("general.start_maximized", s->start_maximized);
    SET_B("general.confirm_clear_cache", s->confirm_clear_cache);
    SET_B("general.confirm_remove_bookmark", s->confirm_remove_bookmark);
    SET_B("general.single_click_folder", s->single_click_folder);
    SET_B("general.show_status_bar", s->show_status_bar);

    SET_I("window.x", s->window_x);
    SET_I("window.y", s->window_y);
    SET_I("window.w", s->window_w);
    SET_I("window.h", s->window_h);
    SET_B("window.maximized", s->window_maximized);
    SET_I("window.nav_width", s->nav_width);
    SET_I("window.inspector_width", s->inspector_width);

    SET_S("appearance.theme", theme_str(s->theme));
    SET_S("appearance.theme_preset", theme_preset_str(s->theme_preset));
    SET_S("appearance.accent_color", s->accent_color);
    SET_S("appearance.custom_bg_hex", s->custom_bg_hex);
    SET_S("appearance.custom_surface1_hex", s->custom_surface1_hex);
    SET_S("appearance.custom_surface2_hex", s->custom_surface2_hex);
    SET_S("appearance.custom_surface3_hex", s->custom_surface3_hex);
    SET_S("appearance.custom_border_hex", s->custom_border_hex);
    SET_S("appearance.custom_accent_hex", s->custom_accent_hex);
    SET_S("appearance.text_colour_mode", text_mode_str(s->text_colour_mode));
    SET_S("appearance.text_primary_custom", s->text_primary_custom_hex);
    SET_S("appearance.text_secondary_custom", s->text_secondary_custom_hex);
    SET_S("appearance.icon_colour_mode", icon_mode_str(s->icon_colour_mode));
    SET_S("appearance.icon_custom", s->icon_custom_hex);
    SET_B("appearance.icon_accent_selected", s->icon_accent_selected);
    SET_S("appearance.font_profile", font_profile_str(s->font_profile));
    SET_S("appearance.font_ui_custom", s->font_ui_custom);
    SET_S("appearance.font_heading_custom", s->font_heading_custom);
    SET_S("appearance.font_mono_custom", s->font_mono_custom);
    SET_I("appearance.font_size_pct", s->font_size_pct);
    SET_B("appearance.font_bold_ui", s->font_bold_ui);
    SET_B("appearance.material_enabled", s->material_enabled);
    SET_S("appearance.material_mode", material_mode_str(s->material_mode));
    SET_B("appearance.material_tint_enabled", s->material_tint_enabled);
    SET_S("appearance.material_tint_hex", s->material_tint_hex);
    SET_I("appearance.material_tint_opacity_pct", s->material_tint_opacity_pct);
    SET_S("appearance.material_scope", material_scope_str(s->material_scope));
    SET_I("appearance.ui_scale_pct", s->ui_scale_pct);
    SET_S("appearance.density", density_str(s->density));
    SET_S("appearance.tile_size", tile_str(s->tile_size));
    SET_B("appearance.show_nav_pane", s->show_nav_pane);
    SET_B("appearance.show_inspector_pane", s->show_inspector_pane);
    SET_B("appearance.show_filename", s->show_filename);
    SET_B("appearance.show_media_badge", s->show_media_badge);
    SET_B("appearance.show_preview_meta", s->show_preview_meta);
    SET_S("appearance.toolbar_labels", tb_labels_str(s->toolbar_labels));

    SET_B("navigation.show_drives", s->show_drives);
    SET_B("navigation.show_network", s->show_network);
    SET_B("navigation.show_hidden", s->show_hidden);
    SET_B("navigation.show_other_files", s->show_other_files);
    SET_B("shell.use_thumbnails_for_other_files", s->use_thumbnails_for_other_files);
    SET_B("navigation.show_folders_in_gallery", s->show_folders_in_gallery);
    SET_S("navigation.sort_by", sort_str(s->sort_by));
    SET_B("navigation.sort_asc", s->sort_asc);
    SET_B("navigation.folders_first", s->folders_first);
    SET_B("navigation.watch_current_folder", s->watch_current_folder);
    SET_B("navigation.restore_selection_refresh", s->restore_selection_refresh);
    SET_B("navigation.ctrl_click_reveals_explorer", s->ctrl_click_reveals_explorer);
    SET_I("navigation.history_limit", s->history_limit);

    SET_B("gallery.animate_eligible", s->animate_eligible);
    SET_S("gallery.quality_preset", quality_preset_str(s->quality_preset));
    SET_I("gallery.target_fps", s->target_fps);
    SET_I("gallery.concurrent_jobs", s->concurrent_jobs);
    SET_I("gallery.max_preview_dim", s->max_preview_dim);
    SET_I("gallery.preview_memory_mb", s->preview_memory_mb);
    SET_I("gallery.selected_still_max_dim", s->selected_still_max_dim);
    SET_S("gallery.loop_mode", loop_mode_str(s->loop_mode));
    SET_B("gallery.blend_loop_boundary", s->blend_loop_boundary);
    SET_B("gallery.loop_animated_images", s->loop_mode != DM_LOOP_OFF);
    SET_B("gallery.pause_offscreen", s->pause_offscreen);
    SET_B("gallery.pause_inactive", s->pause_inactive);
    SET_B("gallery.show_muted_badge", s->show_muted_badge);
    SET_B("gallery.restart_on_reenter", s->restart_on_reenter);

    SET_B("video.cache_enabled", s->video_cache_enabled);
    SET_S("video.cache_preset", vcache_preset_str(s->video_cache_preset));
    SET_I("video.cache_fps", s->video_cache_fps);
    SET_I("video.cache_max_dim_px", s->video_cache_max_dim_px);
    SET_S("video.cache_codec", s->video_cache_codec);
    SET_I("video.cache_concurrent_jobs", s->video_cache_concurrent_jobs);

    SET_B("settings.audio_delay_v2", true);
    SET_B("audio.hover_preview_enabled", s->audio_hover_preview_enabled);
    SET_B("audio.preview_loop", s->audio_preview_loop);
    SET_I("audio.preview_volume_pct", s->audio_preview_volume_pct);
    SET_I("audio.hover_delay_ms", s->audio_hover_delay_ms);
    SET_I("audio.stop_fade_ms", s->audio_stop_fade_ms);

    SET_B("quicklook.enabled", s->quicklook_enabled);
    SET_S("quicklook.exe_path", s->quicklook_exe_path);
    SET_S("quicklook.bridge_path", s->quicklook_bridge_path);
    SET_S("quicklook.preferred_method", ql_str(s->quicklook_method));
    SET_S("integrations.djv_exe_path", s->djv_exe_path);
    SET_I("integrations.djv_sequence_fps", s->djv_sequence_fps);
    SET_S("integrations.everything_exe_path", s->everything_exe_path);

    if (dm_toolbar_serialize_layout(s->toolbar_items, s->toolbar_count, buf, sizeof(buf))) {
        SET_S("toolbar.layout", buf);
    }

    SET_S("cache.mode", s->cache_mode == DM_CACHE_PORTABLE ? "portable" : "auto");
    SET_I("cache.thumb_max_dim", s->thumb_max_dim);
    SET_I("cache.max_size_mb", s->max_cache_size_mb);
    SET_B("cache.auto_clean_obsolete", s->auto_clean_obsolete);
    SET_B("cache.retain_posters", s->retain_posters);
    SET_B("cache.show_telemetry", s->show_cache_telemetry);

    SET_B("models.generate_thumbnails", s->models_generate_thumbnails);
    SET_I("models.thumb_size_px", s->models_thumb_size_px);
    SET_S("models.background_style", model_bg_str(s->models_bg_style));
    SET_S("models.default_renderer", s->models_default_renderer == DM_MODEL_RENDERER_BLENDER ? "blender" : "builtin");
    SET_B("models.prefer_shell_thumbnail", s->models_prefer_shell_thumbnail);
    SET_B("models.blender_fallback_enabled", s->models_blender_fallback_enabled);
    SET_S("models.blender_exe_path", s->models_blender_exe_path);
    SET_B("shell.register_3d_thumbnail_provider", s->shell_register_3d_thumbnail_provider);

    #undef SET_B
    #undef SET_S
    #undef SET_I
    return ok;
}

bool dm_settings_load_all(
    DmSettings *s,
    const char *ini_path,
    DmSettingGetFn get_fn,
    void *ctx
) {
    if (!s) return false;
    dm_settings_init_defaults(s);
    if (ini_path && *ini_path) {
        dm_settings_load_ini_file(s, ini_path);
    }
    if (get_fn) {
        dm_settings_load_store(s, get_fn, ctx);
    }
    dm_settings_validate(s);
    return true;
}

uint32_t dm_settings_accent_rgb(const DmSettings *s) {
    if (!s) return 0x00FFA654UL; /* COLORREF 0x00BBGGRR for #54A6FF */
    if (dm_strcasecmp_ascii(s->accent_color, "blue") == 0)    return 0x00F6823BUL; /* #3B82F6 */
    if (dm_strcasecmp_ascii(s->accent_color, "emerald") == 0) return 0x0099D334UL; /* #34D399 */
    if (dm_strcasecmp_ascii(s->accent_color, "amber") == 0)   return 0x000B9EF5UL; /* #F59E0B */
    if (dm_strcasecmp_ascii(s->accent_color, "violet") == 0)  return 0x00F65C8BUL; /* #8B5CF6 */
    if (dm_strcasecmp_ascii(s->accent_color, "rose") == 0)    return 0x005E3FF4UL; /* #F43F5E */
    if (s->accent_color[0] == '#' && strlen(s->accent_color) == 7) {
        unsigned int r = 84, g = 166, b = 255;
        if (sscanf(s->accent_color + 1, "%2x%2x%2x", &r, &g, &b) == 3) {
            return (uint32_t)((r & 0xFFu) | ((g & 0xFFu) << 8) | ((b & 0xFFu) << 16));
        }
    }
    return 0x00FFA654UL; /* #54A6FF */
}
