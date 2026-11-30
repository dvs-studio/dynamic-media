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
    bool show_folders_in_gallery;
    DmSortKey sort_by;
    bool sort_asc;
    bool folders_first;
    bool watch_current_folder;
    bool restore_selection_refresh;
    int32_t history_limit;

    /* Gallery & Playback */
    bool animate_eligible;
    int32_t gallery_preview_seconds; /* Fixed contract = 5 */
    bool gallery_preview_muted;      /* Fixed contract = true */
    int32_t target_fps;              /* 12, 15, 24 */
    int32_t concurrent_jobs;         /* 1, 2, 4, 6 */
    int32_t max_preview_dim;         /* 240, 320, 480 */
    bool loop_animated_images;
    bool pause_offscreen;
    bool pause_inactive;
    bool show_muted_badge;
    bool restart_on_reenter;

    /* QuickLook & External Tools */
    bool quicklook_enabled;
    char quicklook_exe_path[DM_MAX_PATH];
    char quicklook_bridge_path[DM_MAX_PATH];
    DmQuickLookMethod quicklook_method;
    char djv_exe_path[DM_MAX_PATH];
    char everything_exe_path[DM_MAX_PATH];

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
} DmSettings;

typedef bool (*DmSettingGetFn)(void *ctx, const char *key, char *out_val, size_t out_cap);
typedef bool (*DmSettingSetFn)(void *ctx, const char *key, const char *val);

void dm_settings_init_defaults(DmSettings *s);
void dm_settings_reset_category(DmSettings *s, DmSettingsCategory cat);
void dm_settings_reset_all(DmSettings *s);
void dm_settings_validate(DmSettings *s);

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
