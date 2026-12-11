#ifndef DM_SETTINGS_H
#define DM_SETTINGS_H

#include "dm_types.h"

#define DM_MAX_TOOLBAR_ITEMS 32

typedef enum DmStartupPage {
    DM_STARTUP_QUICK_ACCESS = 0,
    DM_STARTUP_LAST_FOLDER = 1
} DmStartupPage;

typedef enum DmThemeMode {
    DM_THEME_DARK = 0,
    DM_THEME_SYSTEM = 1,
    DM_THEME_LIGHT = 2
} DmThemeMode;

typedef enum DmDensityMode {
    DM_DENSITY_COMFORTABLE = 0,
    DM_DENSITY_COMPACT = 1
} DmDensityMode;

typedef enum DmToolbarLabelMode {
    DM_TOOLBAR_LABELS_AUTO = 0,
    DM_TOOLBAR_LABELS_ICONS = 1,
    DM_TOOLBAR_LABELS_ICONS_TEXT = 2
} DmToolbarLabelMode;

typedef enum DmQuickLookMethod {
    DM_QL_METHOD_AUTO = 0,
    DM_QL_METHOD_BRIDGE = 1,
    DM_QL_METHOD_EXE = 2
} DmQuickLookMethod;

typedef enum DmCacheMode {
    DM_CACHE_AUTO = 0,
    DM_CACHE_PORTABLE = 1
} DmCacheMode;

typedef enum DmCommandId {
    DM_CMD_NONE = 0,
    DM_CMD_BACK = 101,
    DM_CMD_FORWARD = 102,
    DM_CMD_UP = 103,
    DM_CMD_HOME = 104,
    DM_CMD_BOOKMARK = 105,
    DM_CMD_REFRESH = 106,
    DM_CMD_SORT = 107,
    DM_CMD_FILTER = 108,
    DM_CMD_TILE_SIZE = 109,
    DM_CMD_TOGGLE_NAV = 110,
    DM_CMD_TOGGLE_INSPECTOR = 111,
    DM_CMD_QUICKLOOK = 112,
    DM_CMD_CUSTOMIZE_TOOLBAR = 113,
    DM_CMD_SETTINGS = 114,
    DM_CMD_BROWSE_LOCATION = 115,
    DM_CMD_DJV = 116,
    DM_CMD_EVERYTHING = 117,
    DM_CMD_SEPARATOR = 199
} DmCommandId;

typedef enum DmSettingsCategory {
    DM_SCAT_GENERAL = 0,
    DM_SCAT_APPEARANCE = 1,
    DM_SCAT_NAVIGATION = 2,
    DM_SCAT_GALLERY = 3,
    DM_SCAT_QUICKLOOK = 4,
    DM_SCAT_TOOLBAR = 5,
    DM_SCAT_CACHE = 6,
    DM_SCAT_EXPLORER = 7,
    DM_SCAT_SHORTCUTS = 8,
    DM_SCAT_DIAGNOSTICS = 9,
    DM_SCAT_ABOUT = 10
} DmSettingsCategory;

typedef enum DmThemePreset {
    DM_PRESET_GRAPHITE_STUDIO = 0,
    DM_PRESET_ARCTIC_SLATE = 1,
    DM_PRESET_CARBON_CYAN = 2,
    DM_PRESET_FOREST_NIGHT = 3,
    DM_PRESET_WARM_SAND = 4,
    DM_PRESET_CUSTOM = 5
} DmThemePreset;

typedef enum DmTextColourMode {
    DM_TEXT_AUTO = 0,
    DM_TEXT_LIGHT = 1,
    DM_TEXT_DARK = 2,
    DM_TEXT_CUSTOM = 3
} DmTextColourMode;

typedef enum DmIconColourMode {
    DM_ICON_AUTO = 0,
    DM_ICON_MATCH_TEXT = 1,
    DM_ICON_CUSTOM = 2
} DmIconColourMode;

typedef enum DmFontProfile {
    DM_FONT_WINDOWS_FLUENT = 0,
    DM_FONT_CLASSIC_WINDOWS = 1,
    DM_FONT_COMPACT_STUDIO = 2,
    DM_FONT_CUSTOM = 3
} DmFontProfile;

typedef enum DmMaterialMode {
    DM_MATERIAL_SOLID = 0,
    DM_MATERIAL_MICA = 1,
    DM_MATERIAL_ACRYLIC = 2,
    DM_MATERIAL_TINTED = 3
} DmMaterialMode;

typedef enum DmMaterialScope {
    DM_MAT_SCOPE_WINDOW = 0,
    DM_MAT_SCOPE_CHROME = 1,
    DM_MAT_SCOPE_PANELS = 2,
    DM_MAT_SCOPE_TRANSIENT = 3
} DmMaterialScope;

typedef enum DmVideoCachePreset {
    DM_VCACHE_ECONOMY = 0,
    DM_VCACHE_BALANCED = 1,
    DM_VCACHE_HIGH = 2,
    DM_VCACHE_CUSTOM = 3
} DmVideoCachePreset;

typedef enum DmModelBgStyle {
    DM_MODEL_BG_DARK = 0,
    DM_MODEL_BG_MID = 1,
    DM_MODEL_BG_LIGHT = 2
} DmModelBgStyle;

typedef struct DmCommandMeta {
    DmCommandId id;
    const char *token;
    const char *label;
    const char *tooltip;
} DmCommandMeta;

typedef struct DmSettings {
    /* General */
    DmStartupPage startup_page;
    bool remember_last_folder;
    char last_folder[DM_MAX_PATH];
    bool restore_window_geometry;
    bool start_maximized;
    bool confirm_clear_cache;
    bool confirm_remove_bookmark;
    bool single_click_folder;
    bool show_status_bar;

    /* Window & Pane Geometry */
    int32_t window_x;
    int32_t window_y;
    int32_t window_w;
    int32_t window_h;
    bool window_maximized;
    int32_t nav_width;
    int32_t inspector_width;

    /* Appearance & Layout */
    DmThemeMode theme;
    char accent_color[32];
    DmThemePreset theme_preset;
    char custom_bg_hex[16];
    char custom_surface1_hex[16];
    char custom_surface2_hex[16];
    char custom_surface3_hex[16];
    char custom_border_hex[16];
    char custom_accent_hex[16];
    DmTextColourMode text_colour_mode;
    char text_primary_custom_hex[16];
    char text_secondary_custom_hex[16];
    DmIconColourMode icon_colour_mode;
    char icon_custom_hex[16];
    bool icon_accent_selected;
    DmFontProfile font_profile;
    char font_ui_custom[64];
    char font_heading_custom[64];
    char font_mono_custom[64];
    int32_t font_size_pct; /* 90, 100, 110, 120, 130 */
    bool font_bold_ui;
    bool material_enabled;
    DmMaterialMode material_mode;
    bool material_tint_enabled;
    char material_tint_hex[16];
    int32_t material_tint_opacity_pct; /* 0..95 */
    DmMaterialScope material_scope;
    int32_t ui_scale_pct; /* 0=System, 100, 125, 150, 200 */
    DmDensityMode density;
    DmTileSize tile_size;
    bool show_nav_pane;
    bool show_inspector_pane;
    bool show_filename;
    bool show_media_badge;
    bool show_preview_meta;
    DmToolbarLabelMode toolbar_labels;

    /* Navigation & Folders */
    bool show_drives;
    bool show_network;
    bool show_hidden;
    bool show_other_files;
    bool use_thumbnails_for_other_files;
    bool show_folders_in_gallery;
    DmSortKey sort_by;
    bool sort_asc;
    bool folders_first;
    bool watch_current_folder;
    bool restore_selection_refresh;
    bool ctrl_click_reveals_explorer;
    int32_t history_limit;

    /* Gallery, Quality Presets & Playback */
    bool animate_eligible;
    int32_t gallery_preview_seconds; /* Fixed contract = 5 */
    bool gallery_preview_muted;      /* Fixed contract = true (video only) */
    DmQualityPreset quality_preset;
    int32_t target_fps;              /* 8..30 (presets: 12, 15, 24) */
    int32_t concurrent_jobs;         /* 1..4 (hard cap; Balanced=2) */
    int32_t max_preview_dim;         /* 192..480 */
    int32_t preview_memory_mb;       /* 32..256 (Balanced=96) */
    int32_t selected_still_max_dim;  /* 512..2048 (Default=1280) */
    DmPreviewLoopMode loop_mode;
    bool blend_loop_boundary;
    bool loop_animated_images;       /* Legacy mirror kept in sync for compatibility */
    bool pause_offscreen;
    bool pause_inactive;
    bool show_muted_badge;
    bool restart_on_reenter;

    /* Compressed Folder Video Preview Cache Bake (independent from live viewport decode) */
    bool video_cache_enabled;
    DmVideoCachePreset video_cache_preset;
    int32_t video_cache_fps;             /* 1..30 (Default=8) */
    int32_t video_cache_max_dim_px;      /* 128..1920 (Default=240) */
    char video_cache_codec[32];          /* "auto" or codec id */
    int32_t video_cache_concurrent_jobs; /* 1..4 (Default=1) */

    /* Audio Hover Preview (DM_MEDIA_AUDIO only) */
    bool audio_hover_preview_enabled;
    bool audio_preview_loop;          /* Repeat hovered/manual audio until stopped */
    int32_t audio_preview_volume_pct;  /* 0..100 (Default=30) */
    int32_t audio_hover_delay_ms;      /* 100..2000 (Default=300) */
    int32_t audio_stop_fade_ms;        /* 0..300 (Default=100) */

    /* QuickLook & External Tools */
    bool quicklook_enabled;
    char quicklook_exe_path[DM_MAX_PATH];
    char quicklook_bridge_path[DM_MAX_PATH];
    DmQuickLookMethod quicklook_method;
    char djv_exe_path[DM_MAX_PATH];
    int32_t djv_sequence_fps;          /* 1..120 (Default=24) */
    char everything_exe_path[DM_MAX_PATH];

    /* 3D Models & Explorer Thumbnail Provider */
    bool models_generate_thumbnails;
    int32_t models_thumb_size_px;      /* 128..1024 (Default=512) */
    DmModelBgStyle models_bg_style;
    DmModelRendererMode models_default_renderer;
    bool models_prefer_shell_thumbnail;
    bool models_blender_fallback_enabled;
    char models_blender_exe_path[DM_MAX_PATH];
    bool shell_register_3d_thumbnail_provider;

    /* Toolbar */
    DmCommandId toolbar_items[DM_MAX_TOOLBAR_ITEMS];
    size_t toolbar_count;

    /* Cache */
    DmCacheMode cache_mode;
    int32_t thumb_max_dim;
    int32_t max_cache_size_mb;
    bool auto_clean_obsolete;
    bool retain_posters;
    bool show_cache_telemetry;

    /* Internal legacy migration flags */
    bool saw_loop_mode_key;
    bool saw_theme_preset_key;
    bool saw_audio_delay_v2;
} DmSettings;

typedef bool (*DmSettingGetFn)(void *ctx, const char *key, char *out_val, size_t out_cap);
typedef bool (*DmSettingSetFn)(void *ctx, const char *key, const char *val);

void dm_settings_init_defaults(DmSettings *s);
void dm_settings_reset_category(DmSettings *s, DmSettingsCategory cat);
void dm_settings_reset_all(DmSettings *s);
void dm_settings_validate(DmSettings *s);
void dm_settings_apply_quality_preset(DmSettings *s, DmQualityPreset preset);
void dm_settings_apply_video_cache_preset(DmSettings *s, DmVideoCachePreset preset);

bool dm_settings_load_ini_file(DmSettings *s, const char *ini_path);
bool dm_settings_apply_kv(DmSettings *s, const char *key, const char *value);
bool dm_settings_load_store(DmSettings *s, DmSettingGetFn get_fn, void *ctx);
bool dm_settings_save_store(const DmSettings *s, DmSettingSetFn set_fn, void *ctx);

bool dm_settings_load_all(
    DmSettings *s,
    const char *ini_path,
    DmSettingGetFn get_fn,
    void *ctx
);

/* Command Registry & Toolbar Serialization */
size_t dm_toolbar_command_count(void);
const DmCommandMeta *dm_toolbar_command_at(size_t index);
const DmCommandMeta *dm_toolbar_find_command(DmCommandId id);
DmCommandId dm_toolbar_token_to_id(const char *token);
const char *dm_toolbar_id_to_token(DmCommandId id);

void dm_toolbar_reset_default(DmCommandId *out_items, size_t *out_count, size_t cap);
void dm_toolbar_validate_list(DmCommandId *items, size_t *in_out_count, size_t cap);
bool dm_toolbar_parse_layout(const char *csv, DmCommandId *out_items, size_t *out_count, size_t cap);
bool dm_toolbar_serialize_layout(const DmCommandId *items, size_t count, char *out_csv, size_t out_cap);
bool dm_toolbar_list_contains(const DmCommandId *items, size_t count, DmCommandId id);

uint32_t dm_settings_accent_rgb(const DmSettings *s);

#endif /* DM_SETTINGS_H */
