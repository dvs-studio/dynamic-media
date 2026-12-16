#ifndef COBJMACROS
#define COBJMACROS
#endif

#include "dm_audio_preview.h"
#include "dm_db.h"
#include "dm_decoder.h"
#include "dm_dialogs.h"
#include "dm_drag_source.h"
#include "dm_dragdrop.h"
#include "dm_bone_presenter.h"
#include "dm_gallery_input.h"
#include "dm_icons.h"
#include "dm_integrations.h"
#include "dm_model_anim.h"
#include "dm_model_thumb.h"
#include "dm_navigation.h"
#include "dm_paths.h"
#include "dm_preview_scheduler.h"
#include "dm_quicklook.h"
#include "dm_resampler.h"
#include "dm_seq_export.h"
#include "dm_settings.h"
#include "dm_shell.h"
#include "dm_shell_actions.h"
#include "dm_shell_thumbs.h"
#include "dm_splash.h"
#include "dm_still_preview.h"
#include "dm_theme.h"
#include "dm_types.h"
#include "dm_ui_layout.h"
#include "dm_video_cache.h"
#include "dm_watcher.h"

#include <gif_lib.h>
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <png.h>
#include <sqlite3.h>
#include <webp/decode.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#ifdef _WIN32
#include <windows.h>
#include <commctrl.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>
#include <KnownFolders.h>
#include <windowsx.h>

#define IDI_APP_ICON 101

#define WM_DM_THUMB_READY       (WM_APP + 1)
#define WM_DM_FILE_CHANGED      (WM_APP + 2)
#define WM_DM_PREVIEW_READY     (WM_APP + 3)
#define WM_DM_STILL_READY          (WM_APP + 4)
#define WM_DM_TRANSFER_PROGRESS    (WM_APP + 11)
#define WM_DM_TRANSFER_CONFLICT    (WM_APP + 12)
#define WM_DM_TRANSFER_DONE        (WM_APP + 13)
#define WM_DM_VIDEO_BAKE_PROGRESS  (WM_APP + 14)
#define WM_DM_VIDEO_BAKE_DONE      (WM_APP + 15)

#define ID_TIMER_GALLERY     2002
#define ID_TIMER_AUDIO_DWELL 2003
#define IDC_ADDR_EDIT        2101
#define IDC_SEARCH_EDIT      2102

/* Popup Menu IDs */
enum {
    IDM_SORT_NAME = 5001,
    IDM_SORT_TYPE = 5002,
    IDM_SORT_DATE = 5003,
    IDM_SORT_SIZE = 5004,
    IDM_SORT_ASC  = 5005,
    IDM_SORT_DESC = 5006,
    IDM_SORT_FOLDERS_FIRST = 5007,

    IDM_FILTER_ALL    = 5100,
    IDM_FILTER_VIDEO  = 5101,
    IDM_FILTER_GIF    = 5102,
    IDM_FILTER_WEBP   = 5103,
    IDM_FILTER_PNG    = 5104,
    IDM_FILTER_APNG   = 5105,
    IDM_FILTER_JPEG   = 5106,
    IDM_FILTER_BMP    = 5107,
    IDM_FILTER_TIFF   = 5108,
    IDM_FILTER_AUDIO  = 5109,
    IDM_FILTER_MODEL  = 5110,
    IDM_FILTER_OTHER  = 5111,
    IDM_FILTER_FOLDER = 5112,

    IDM_TILE_SMALL  = 5200,
    IDM_TILE_MEDIUM = 5201,
    IDM_TILE_LARGE  = 5202,
    IDM_TILE_AUTO   = 5203,

    IDM_CUSTOMIZE_TOOLBAR = 5300,
    IDM_OVERFLOW_BASE     = 5400,

    IDM_CTX_QUICKLOOK    = 5500,
    IDM_CTX_REVEAL_EXP   = 5501,
    IDM_CTX_DJV          = 5502,
    IDM_CTX_EVERYTHING   = 5503,
    IDM_CTX_BOOKMARK_DIR = 5504,
    IDM_CTX_TOGGLE_PAUSE    = 5505,
    IDM_CTX_CYCLE_LOOP      = 5506,
    IDM_CTX_DJV_SEQUENCE    = 5507,
    IDM_CTX_MODEL_CUSTOM    = 5508,
    IDM_CTX_MODEL_RESET     = 5509,
    IDM_CTX_RENDER_SEQUENCE = 5510,
    IDM_CTX_OPEN_WITH       = 5511
};

#define DM_WND_CLASS L"DynamicMediaMainWindowClass"
#define DM_COPYDATA_BOOKMARK 0x444D424BUL

typedef enum DmViewMode {
    DM_VIEW_HOME = 0,
    DM_VIEW_FOLDER = 1
} DmViewMode;

typedef struct DmTreeRow {
    int depth;
    bool is_section;
    bool is_expandable;
    bool is_expanded;
    bool is_bookmark;
    char label[DM_MAX_NAME];
    char full_path[DM_MAX_PATH];
} DmTreeRow;

typedef struct DmAppState {
    HINSTANCE hinstance;
    HWND hwnd;
    HWND addr_edit;
    HWND search_edit;
    WNDPROC orig_addr_proc;
    WNDPROC orig_search_proc;
    bool editing_address;

    /* GDI, Theme & Backbuffer (UI Thread Only) */
    UINT dpi;
    HFONT font_ui;
    HFONT font_title;
    HFONT font_small;
    HFONT font_mono;
    HDC back_dc;
    HBITMAP back_bmp;
    int back_w;
    int back_h;
    HBRUSH edit_brush;
    DmThemePalette theme_pal;
    DmThemeGdiCache theme_gdi;
    uint32_t theme_generation;
    bool material_applied;

    /* Persistence & Settings */
    DmDatabase *db;
    DmDatabase *folder_db;
    bool using_folder_xcache;
    DmSettings settings;
    DmSettings saved_settings;
    bool shell_installed;

    /* Navigation & Bookmarks */
    DmViewMode view_mode;
    DmNavHistory nav_history;
    DmBookmark *bookmarks;
    size_t bookmark_count;

    char active_folder[DM_MAX_PATH];
    char cancel_return_folder[DM_MAX_PATH];
    DmBreadcrumb breadcrumbs[DM_NAV_MAX_BREADCRUMBS];
    size_t breadcrumb_count;
    DmRect breadcrumb_rects[DM_NAV_MAX_BREADCRUMBS];

    /* Folder Entries & Filter */
    DmMediaEntry *entries;
    size_t entry_count;
    size_t *visible_indices;
    size_t visible_count;
    int selected_vis_index;
    int selection_anchor_vis;
    DmMediaKind filter_kind;
    char search_query[128];
    int32_t scroll_y;

    /* Navigation Tree */
    DmTreeRow *tree_rows;
    size_t tree_count;
    int32_t tree_scroll_y;
    char expanded_paths[64][DM_MAX_PATH];
    size_t expanded_count;

    /* Computed Shared Layout */
    DmUiLayout layout;
    DmCommandId hover_cmd;
    DmCommandId pressed_cmd;
    int hover_card;
    bool dragging_nav_split;
    bool dragging_insp_split;
    DmRect prep_cancel_rect;
    DmRect insp_btn_quicklook;
    DmRect insp_btn_browse;
    DmRect insp_btn_djv;
    DmRect insp_btn_everything;
    DmRect insp_audio_delay_track_rect;
    DmRect insp_audio_loop_rect;
    DmRect insp_audio_play_rect;
    bool dragging_audio_delay;
    DmRect insp_mdl_builtin_rect;
    DmRect insp_mdl_blender_rect;
    DmRect insp_mdl_full_preview_rect;
    DmRect insp_mdl_anim_chk_rect;
    DmRect insp_mdl_clip_rect;
    DmRect insp_mdl_bake_pose_rect;
    DmRect insp_mdl_presenter_rect;

    /* Gallery Drag/Click State */
    bool card_mouse_down;
    int card_down_vis;
    int card_down_x;
    int card_down_y;
    bool card_down_ctrl;
    bool card_down_shift;
    bool card_down_was_selected;

    /* OLE Drop Target, Transfer Worker & Audio Hover */
    DmDropTargetHandle *drop_target;
    DmDropTargetZone active_drop_zone;
    DmDropPlan active_drop_plan;
    bool active_drop_valid;
    DmTransferSession *transfer_session;
    bool transfer_active;
    DmTransferProgress transfer_progress;
    DmRect transfer_cancel_rect;

    DmAudioPreviewService *audio_svc;
    char pending_audio_path[DM_MAX_PATH];
    char playing_audio_path[DM_MAX_PATH];
    float audio_l_rms;
    float audio_r_rms;
    DmAudioSpeakerStatus audio_status;
    bool tracking_mouse_leave;

    /* High-Res Selected Still Cache */
    DmStillPreviewCache still_cache;
    volatile LONG still_request_seq;

    /* Workers, Watcher & Preview Scheduler */
    DmWatcher *watcher;
    CRITICAL_SECTION media_lock;
    volatile LONG folder_generation;
    volatile LONG active_workers;
    DmPreviewScheduler scheduler;
    bool window_active;
    uint64_t last_anim_tick_ms;
    uint64_t last_quicklook_ms;
    size_t prep_total;
    size_t prep_done;

    /* Folder-wide Compressed Video Preview Cache Baker (independent of viewport scroll) */
    volatile LONG vp_generation;
    volatile LONG vp_cancel_flag;
    size_t vp_total;
    size_t vp_done;
    size_t vp_hits;
    size_t vp_failed;
    char vp_current_file[DM_MAX_NAME];
    char vp_active_encoder[64];
    DmRect vp_cancel_rect;
    bool vp_running;

    DmCacheStats cache_stats;
    char status_text[512];
    bool quicklook_prompt_banner;
} DmAppState;

typedef struct DmThumbTaskArgs {
    DmAppState *app;
    LONG generation;
    int32_t thumb_max_dim;
    bool retain_posters;
    bool use_folder_xcache;
    bool use_shell_other_thumbs;
    DmSettings settings;
    char xcache_root[DM_MAX_PATH];
} DmThumbTaskArgs;

typedef struct DmPreviewTaskArgs {
    DmAppState *app;
    DmPreviewJob job;
    char decode_source_path[DM_MAX_PATH];
    bool using_baked_clip;
} DmPreviewTaskArgs;

typedef struct DmVideoBakeItem {
    size_t entry_index;
    char file_path[DM_MAX_PATH];
    char file_name[DM_MAX_NAME];
    int64_t mtime;
    int64_t file_size;
    bool is_selected;
} DmVideoBakeItem;

typedef struct DmVideoBakeTaskArgs {
    DmAppState *app;
    LONG vp_gen;
    DmSettings settings;
    char xcache_root[DM_MAX_PATH];
    DmVideoBakeItem *items;
    size_t item_count;
} DmVideoBakeTaskArgs;

typedef struct DmVideoBakeMsg {
    LONG vp_gen;
    size_t entry_index;
    size_t total;
    size_t done;
    size_t hits;
    size_t failed;
    bool encoded_ok;
    bool cancelled;
    char source_path[DM_MAX_PATH];
    char cache_full_path[DM_MAX_PATH];
    char current_file[DM_MAX_NAME];
    char active_encoder[64];
} DmVideoBakeMsg;

typedef struct DmPreviewResultMsg {
    uint64_t folder_generation;
    uint64_t request_id;
    size_t entry_index;
    size_t reserved_bytes;
    char file_path[DM_MAX_PATH];
    bool success;
    DmDecodedMedia media;
} DmPreviewResultMsg;

typedef struct DmStillTaskArgs {
    DmAppState *app;
    LONG generation;
    LONG still_seq;
    int32_t target_dim;
    int64_t mtime;
    int64_t file_size;
    char file_path[DM_MAX_PATH];
} DmStillTaskArgs;

typedef struct DmStillResultMsg {
    LONG generation;
    LONG still_seq;
    int32_t target_dim;
    int64_t mtime;
    int64_t file_size;
    int32_t source_w;
    int32_t source_h;
    char file_path[DM_MAX_PATH];
    bool success;
    uint8_t *bgra;
    int32_t width;
    int32_t height;
} DmStillResultMsg;

/* Forward declarations */
static void recompute_layout(DmAppState *app);
static void pump_visible_previews(DmAppState *app);
static void open_folder(DmAppState *app, const char *folder_path, bool record_history);
static void go_home(DmAppState *app);
static void rebuild_tree(DmAppState *app);
static void request_selected_still_decode(DmAppState *app);
static void ensure_selected_model_info_loaded(DmAppState *app);

static DmDatabase *active_cache_db(DmAppState *app) {
    if (app && app->view_mode == DM_VIEW_FOLDER && app->using_folder_xcache && app->folder_db) {
        return app->folder_db;
    }
    return app ? app->db : NULL;
}

static void utf8_to_wide(const char *utf8, wchar_t *out, int out_chars) {
    if (!out || out_chars <= 0) return;
    out[0] = L'\0';
    if (!utf8 || !*utf8) return;
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, out, out_chars);
}

static void wide_to_utf8(const wchar_t *w, char *out, int out_bytes) {
    if (!out || out_bytes <= 0) return;
    out[0] = '\0';
    if (!w || !*w) return;
    WideCharToMultiByte(CP_UTF8, 0, w, -1, out, out_bytes, NULL, NULL);
}

static RECT to_win_rect(DmRect r) {
    RECT wr = { r.left, r.top, r.right, r.bottom };
    return wr;
}

static void invalidate_dm_rect(HWND hwnd, DmRect r) {
    RECT wr = to_win_rect(r);
    InvalidateRect(hwnd, &wr, FALSE);
}

static size_t active_mem_budget_bytes(const DmAppState *app) {
    int mb = app->settings.preview_memory_mb;
    if (mb < 32) mb = 32;
    if (mb > 512) mb = 512;
    return (size_t)mb * 1024ULL * 1024ULL;
}

static void destroy_fonts(DmAppState *app) {
    if (app->font_ui) { DeleteObject(app->font_ui); app->font_ui = NULL; }
    if (app->font_title) { DeleteObject(app->font_title); app->font_title = NULL; }
    if (app->font_small) { DeleteObject(app->font_small); app->font_small = NULL; }
    if (app->font_mono) { DeleteObject(app->font_mono); app->font_mono = NULL; }
}

static void create_fonts_for_dpi(DmAppState *app, UINT dpi) {
    destroy_fonts(app);
    int eff = (int)(dpi > 0 ? dpi : 96);
    if (app->settings.ui_scale_pct >= 100 && app->settings.ui_scale_pct <= 200) {
        eff = (96 * app->settings.ui_scale_pct) / 100;
    }
    int fsc = app->settings.font_size_pct;
    if (fsc < 90) fsc = 90;
    if (fsc > 130) fsc = 130;
    eff = (eff * fsc) / 100;

    wchar_t wui[64], wdisp[64], wmono[64];
    utf8_to_wide(app->theme_pal.ui_font[0] ? app->theme_pal.ui_font : "Segoe UI", wui, 64);
    utf8_to_wide(app->theme_pal.heading_font[0] ? app->theme_pal.heading_font : "Segoe UI Semibold", wdisp, 64);
    utf8_to_wide(app->theme_pal.mono_font[0] ? app->theme_pal.mono_font : "Consolas", wmono, 64);

    int ui_weight = app->settings.font_bold_ui ? FW_SEMIBOLD : FW_NORMAL;
    app->font_ui = CreateFontW(-MulDiv(13, eff, 96), 0, 0, 0, ui_weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, wui);
    app->font_title = CreateFontW(-MulDiv(15, eff, 96), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, wdisp);
    app->font_small = CreateFontW(-MulDiv(11, eff, 96), 0, 0, 0, ui_weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, wui);
    app->font_mono = CreateFontW(-MulDiv(11, eff, 96), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH, wmono);
    if (app->addr_edit) SendMessageW(app->addr_edit, WM_SETFONT, (WPARAM)app->font_ui, TRUE);
    if (app->search_edit) SendMessageW(app->search_edit, WM_SETFONT, (WPARAM)app->font_ui, TRUE);
}

static BOOL CALLBACK broadcast_theme_child_proc(HWND hwnd, LPARAM lParam) {
    HWND main_hwnd = (HWND)lParam;
    if (hwnd && hwnd != main_hwnd && GetParent(hwnd) == main_hwnd) {
        PostMessageW(hwnd, WM_DM_THEME_CHANGED, 0, 0);
    }
    return TRUE;
}

static void refresh_theme_and_fonts(DmAppState *app, bool recreate_fonts) {
    dm_theme_resolve_palette(&app->settings, &app->theme_pal);
    dm_theme_gdi_rebuild(&app->theme_gdi, &app->theme_pal, (int32_t)(app->dpi > 0 ? app->dpi : 96));
    ++app->theme_generation;
    if (app->edit_brush) {
        DeleteObject(app->edit_brush);
        app->edit_brush = NULL;
    }
    app->edit_brush = CreateSolidBrush((COLORREF)dm_rgb_to_colorref(app->theme_pal.surface_2));
    if (app->hwnd) {
        DmThemeChromeStatus chrome_st;
        dm_theme_apply_window_chrome(app->hwnd, &app->settings, &app->theme_pal, false, app->window_active, &chrome_st);
        app->material_applied = chrome_st.material.active;
    }
    if (recreate_fonts) {
        create_fonts_for_dpi(app, app->dpi);
    }
    if (app->addr_edit) InvalidateRect(app->addr_edit, NULL, TRUE);
    if (app->search_edit) InvalidateRect(app->search_edit, NULL, TRUE);
    if (app->hwnd) {
        EnumThreadWindows(GetCurrentThreadId(), broadcast_theme_child_proc, (LPARAM)app->hwnd);
        RedrawWindow(app->hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_NOERASE);
    }
}

static void ensure_backbuffer(DmAppState *app, int w, int h) {
    if (w <= 0) w = 1;
    if (h <= 0) h = 1;
    if (app->back_dc && app->back_w == w && app->back_h == h) {
        return;
    }
    if (app->back_bmp) {
        DeleteObject(app->back_bmp);
        app->back_bmp = NULL;
    }
    if (!app->back_dc) {
        HDC wdc = GetDC(app->hwnd);
        app->back_dc = CreateCompatibleDC(wdc);
        ReleaseDC(app->hwnd, wdc);
    }
    HDC wdc = GetDC(app->hwnd);
    app->back_bmp = CreateCompatibleBitmap(wdc, w, h);
    ReleaseDC(app->hwnd, wdc);
    if (app->back_dc && app->back_bmp) {
        SelectObject(app->back_dc, app->back_bmp);
        app->back_w = w;
        app->back_h = h;
    }
}

static bool db_get_cb(void *ctx, const char *key, char *out_val, size_t out_cap) {
    return dm_db_get_setting((DmDatabase *)ctx, key, out_val, out_cap);
}

static bool db_set_cb(void *ctx, const char *key, const char *val) {
    return dm_db_set_setting((DmDatabase *)ctx, key, val);
}

static int run_self_check(void) {
    char xcache_root[DM_MAX_PATH];
    if (!dm_resolve_xcache_root(xcache_root, sizeof(xcache_root))) {
        return 1;
    }
    DmDatabase *db = NULL;
    if (!dm_db_open(xcache_root, &db)) {
        return 2;
    }
    DmCacheStats stats;
    bool stats_ok = dm_db_get_cache_stats(db, &stats);

    DmSettings s;
    char ini_path[DM_MAX_PATH] = "";
    dm_resolve_defaults_ini_path(ini_path, sizeof(ini_path));
    bool settings_ok = dm_settings_load_all(&s, ini_path, db_get_cb, db);

    dm_db_close(db);

    unsigned av_ver = avcodec_version();
    int webp_ver = WebPGetDecoderVersion();
    png_uint_32 png_ver = png_access_version_number();
    const char *sq_ver = sqlite3_libversion();

    if (!stats_ok || !settings_ok || !dm_icon_registry_is_complete() ||
        s.gallery_preview_seconds != 5 || !s.gallery_preview_muted ||
        av_ver == 0 || webp_ver == 0 || png_ver == 0 || !sq_ver) {
        return 3;
    }
    return 0;
}

static void free_entries(DmAppState *app) {
    EnterCriticalSection(&app->media_lock);
    if (app->entries) {
        for (size_t i = 0; i < app->entry_count; ++i) {
            free(app->entries[i].thumb_bgra);
            dm_scheduler_release_card_preview(&app->scheduler, &app->entries[i].preview);
        }
        free(app->entries);
    }
    free(app->visible_indices);
    app->entries = NULL;
    app->visible_indices = NULL;
    app->entry_count = 0;
    app->visible_count = 0;
    app->selected_vis_index = -1;
    app->selection_anchor_vis = -1;
    LeaveCriticalSection(&app->media_lock);
}

static void reload_bookmarks(DmAppState *app) {
    dm_db_free_bookmarks(app->bookmarks);
    app->bookmarks = NULL;
    app->bookmark_count = 0;
    dm_db_list_bookmarks(app->db, &app->bookmarks, &app->bookmark_count);
    DmDatabase *cdb = active_cache_db(app);
    if (cdb) {
        dm_db_get_cache_stats(cdb, &app->cache_stats);
    }
}

static bool is_folder_bookmarked(const DmAppState *app, const char *path) {
    if (!app || !path || !*path) return false;
    for (size_t i = 0; i < app->bookmark_count; ++i) {
        if (dm_strcasecmp_ascii(app->bookmarks[i].folder_path, path) == 0) {
            return true;
        }
    }
    return false;
}

static void apply_filter_and_sort(DmAppState *app, const char *preserve_path) {
    if (app->view_mode != DM_VIEW_FOLDER) return;
    EnterCriticalSection(&app->media_lock);
    dm_sort_media_entries(
        app->entries,
        app->entry_count,
        app->settings.sort_by,
        app->settings.sort_asc,
        app->settings.folders_first
    );
    if (!app->visible_indices && app->entry_count > 0) {
        app->visible_indices = (size_t *)calloc(app->entry_count, sizeof(size_t));
    }
    if (app->visible_indices && app->entry_count > 0) {
        app->visible_count = dm_filter_media_entries(
            app->entries,
            app->entry_count,
            app->search_query,
            app->filter_kind,
            app->settings.show_folders_in_gallery,
            app->visible_indices,
            app->entry_count
        );
    } else {
        app->visible_count = 0;
    }

    int next_sel = app->visible_count > 0 ? 0 : -1;
    if (preserve_path && *preserve_path) {
        int found = dm_find_entry_index_by_path(app->entries, app->visible_indices, app->visible_count, preserve_path);
        if (found >= 0) next_sel = found;
    }
    for (size_t i = 0; i < app->entry_count; ++i) {
        app->entries[i].selected = false;
    }
    app->selected_vis_index = next_sel;
    app->selection_anchor_vis = next_sel;
    if (next_sel >= 0 && (size_t)next_sel < app->visible_count) {
        app->entries[app->visible_indices[next_sel]].selected = true;
    }
    LeaveCriticalSection(&app->media_lock);
    recompute_layout(app);
    request_selected_still_decode(app);
    ensure_selected_model_info_loaded(app);
}

static void select_paths_after_open(DmAppState *app, const char paths[][DM_MAX_PATH], size_t count) {
    if (!app || count == 0 || app->visible_count == 0) return;
    int first_vis = -1;
    EnterCriticalSection(&app->media_lock);
    for (size_t i = 0; i < app->entry_count; ++i) {
        app->entries[i].selected = false;
    }
    for (size_t vi = 0; vi < app->visible_count; ++vi) {
        size_t idx = app->visible_indices[vi];
        for (size_t p = 0; p < count; ++p) {
            if (dm_strcasecmp_ascii(app->entries[idx].file_path, paths[p]) == 0) {
                app->entries[idx].selected = true;
                if (first_vis < 0) first_vis = (int)vi;
                break;
            }
        }
    }
    if (first_vis >= 0) {
        app->selected_vis_index = first_vis;
        app->selection_anchor_vis = first_vis;
    }
    LeaveCriticalSection(&app->media_lock);
    if (first_vis >= 0) {
        DmRect cr;
        if (dm_ui_card_rect(&app->layout, (size_t)first_vis, &cr)) {
            if (cr.top < app->layout.gallery_rect.top) {
                app->scroll_y -= (app->layout.gallery_rect.top - cr.top + app->layout.pad);
            } else if (cr.bottom > app->layout.gallery_rect.bottom) {
                app->scroll_y += (cr.bottom - app->layout.gallery_rect.bottom + app->layout.pad);
            }
            if (app->scroll_y < 0) app->scroll_y = 0;
            recompute_layout(app);
        }
        request_selected_still_decode(app);
        ensure_selected_model_info_loaded(app);
        InvalidateRect(app->hwnd, NULL, FALSE);
    }
}

static bool is_path_expanded(const DmAppState *app, const char *path) {
    for (size_t i = 0; i < app->expanded_count; ++i) {
        if (dm_strcasecmp_ascii(app->expanded_paths[i], path) == 0) return true;
    }
    return false;
}

static void toggle_path_expanded(DmAppState *app, const char *path) {
    for (size_t i = 0; i < app->expanded_count; ++i) {
        if (dm_strcasecmp_ascii(app->expanded_paths[i], path) == 0) {
            if (i + 1 < app->expanded_count) {
                memmove(&app->expanded_paths[i], &app->expanded_paths[i + 1], (app->expanded_count - i - 1) * sizeof(app->expanded_paths[0]));
            }
            --app->expanded_count;
            return;
        }
    }
    if (app->expanded_count < 64) {
        dm_copy_str(app->expanded_paths[app->expanded_count++], DM_MAX_PATH, path);
    }
}

static void append_tree_row(
    DmAppState *app,
    int depth,
    bool is_section,
    bool is_expandable,
    bool is_expanded,
    bool is_bookmark,
    const char *label,
    const char *full_path
) {
    if (app->tree_count >= 256) return;
    DmTreeRow *r = &app->tree_rows[app->tree_count++];
    memset(r, 0, sizeof(*r));
    r->depth = depth;
    r->is_section = is_section;
    r->is_expandable = is_expandable;
    r->is_expanded = is_expanded;
    r->is_bookmark = is_bookmark;
    dm_copy_str(r->label, sizeof(r->label), label);
    if (full_path) dm_copy_str(r->full_path, sizeof(r->full_path), full_path);
}

static void append_child_folders_tree(DmAppState *app, const char *parent_path, int depth) {
    if (depth > 4) return;
    char pat[DM_MAX_PATH];
    if (!dm_path_join(parent_path, "*", pat, sizeof(pat))) return;
    wchar_t wpat[DM_MAX_PATH];
    utf8_to_wide(pat, wpat, DM_MAX_PATH);

    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(wpat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;

    int added = 0;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) continue;
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        if (!app->settings.show_hidden && (fd.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) != 0) {
            continue;
        }
        char sub_name[DM_MAX_NAME];
        char sub_path[DM_MAX_PATH];
        wide_to_utf8(fd.cFileName, sub_name, sizeof(sub_name));
        if (dm_is_xcache_dir_name(sub_name)) continue;
        if (!dm_path_join(parent_path, sub_name, sub_path, sizeof(sub_path))) continue;
        bool exp = is_path_expanded(app, sub_path);
        append_tree_row(app, depth, false, true, exp, false, sub_name, sub_path);
        if (exp) {
            append_child_folders_tree(app, sub_path, depth + 1);
        }
        if (++added >= 48) break;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}


static bool dir_exists_utf8(const char *path);

static void append_known_folder_tree_row(
    DmAppState *app,
    REFKNOWNFOLDERID folder_id,
    const char *label
) {
    if (!app || !folder_id || !label) return;
    PWSTR known_path = NULL;
    HRESULT hr = SHGetKnownFolderPath(folder_id, KF_FLAG_DEFAULT, NULL, &known_path);
    if (SUCCEEDED(hr) && known_path) {
        char path[DM_MAX_PATH] = "";
        wide_to_utf8(known_path, path, (int)sizeof(path));
        if (path[0] && dir_exists_utf8(path)) {
            append_tree_row(app, 2, false, false, false, false, label, path);
        }
    }
    if (known_path) CoTaskMemFree(known_path);
}

static void rebuild_tree(DmAppState *app) {
    if (!app->tree_rows) {
        app->tree_rows = (DmTreeRow *)calloc(256, sizeof(DmTreeRow));
    }
    if (!app->tree_rows) return;
    app->tree_count = 0;

    append_tree_row(app, 0, true, false, false, false, "Quick Access", NULL);
    append_tree_row(app, 1, false, false, false, false, "Windows Quick Access", "__WINDOWS_QUICK_ACCESS__");

    /* Mirror Windows Known Folders inside the app rather than merely opening Explorer. */
    bool places_expanded = is_path_expanded(app, "__WINDOWS_PLACES__");
    append_tree_row(app, 1, false, true, places_expanded, false, "Windows Places", "__WINDOWS_PLACES__");
    if (places_expanded) {
        append_known_folder_tree_row(app, &FOLDERID_Desktop, "Desktop");
        append_known_folder_tree_row(app, &FOLDERID_Documents, "Documents");
        append_known_folder_tree_row(app, &FOLDERID_Downloads, "Downloads");
        append_known_folder_tree_row(app, &FOLDERID_Pictures, "Pictures");
        append_known_folder_tree_row(app, &FOLDERID_Music, "Music");
        append_known_folder_tree_row(app, &FOLDERID_Videos, "Videos");
    }

    append_tree_row(app, 1, false, false, false, true, "Bookmarks Homepage", "__HOME__");
    if (app->bookmark_count > 0) {
        bool pins_expanded = is_path_expanded(app, "__PINNED_FOLDERS__");
        char pins_label[64];
        snprintf(pins_label, sizeof(pins_label), "Pinned Folders (%zu)", app->bookmark_count);
        append_tree_row(app, 1, false, true, pins_expanded, false, pins_label, "__PINNED_FOLDERS__");
        if (pins_expanded) {
            for (size_t i = 0; i < app->bookmark_count && i < 24; ++i) {
                append_tree_row(
                    app, 2, false, false, false, true,
                    app->bookmarks[i].display_name, app->bookmarks[i].folder_path
                );
            }
        }
    }

    if (app->settings.show_drives) {
        append_tree_row(app, 0, true, false, false, false, "This PC", NULL);
        DWORD drives = GetLogicalDrives();
        for (int d = 0; d < 26; ++d) {
            if ((drives & (1u << d)) == 0) continue;
            char root[8];
            snprintf(root, sizeof(root), "%c:\\", 'A' + d);
            wchar_t wroot[8];
            utf8_to_wide(root, wroot, 8);
            UINT dtype = GetDriveTypeW(wroot);
            if (!app->settings.show_network && dtype == DRIVE_REMOTE) continue;

            char label[32];
            snprintf(label, sizeof(label), "Drive (%c:)", 'A' + d);
            bool exp = is_path_expanded(app, root);
            append_tree_row(app, 1, false, true, exp, false, label, root);
            if (exp) {
                append_child_folders_tree(app, root, 2);
            }
        }
    }
}

/* ============================================================================
 * Bounded Worker Pool for Posters, Stills & 5-Second Silent Previews
 * ========================================================================== */

static DWORD WINAPI still_worker_proc(LPVOID param) {
    DmStillTaskArgs *args = (DmStillTaskArgs *)param;
    DmAppState *app = args->app;

    DmStillResultMsg *msg = (DmStillResultMsg *)calloc(1, sizeof(DmStillResultMsg));
    if (msg) {
        msg->generation = args->generation;
        msg->still_seq = args->still_seq;
        msg->target_dim = args->target_dim;
        msg->mtime = args->mtime;
        msg->file_size = args->file_size;
        dm_copy_str(msg->file_path, sizeof(msg->file_path), args->file_path);

        if (InterlockedCompareExchange(&app->folder_generation, 0, 0) == args->generation &&
            InterlockedCompareExchange(&app->still_request_seq, 0, 0) == args->still_seq) {
            DmDecodedMedia media;
            memset(&media, 0, sizeof(media));
            if (dm_decode_still_preview(args->file_path, args->target_dim, &media) &&
                media.frame_count > 0 && media.frames && media.frames[0].bgra) {
                msg->bgra = media.frames[0].bgra;
                media.frames[0].bgra = NULL;
                msg->width = media.frames[0].width;
                msg->height = media.frames[0].height;
                msg->source_w = media.source_width;
                msg->source_h = media.source_height;
                msg->success = true;
            }
            dm_decoded_media_free(&media);
        }

        if (!PostMessageW(app->hwnd, WM_DM_STILL_READY, 0, (LPARAM)msg)) {
            free(msg->bgra);
            free(msg);
        }
    }

    free(args);
    InterlockedDecrement(&app->active_workers);
    return 0;
}

static void request_selected_still_decode(DmAppState *app) {
    if (!app || app->view_mode != DM_VIEW_FOLDER || !app->layout.inspector_visible) return;
    if (app->selected_vis_index < 0) return;

    char target[DM_MAX_PATH] = "";
    int64_t fmtime = 0;
    int64_t fsize = 0;
    EnterCriticalSection(&app->media_lock);
    if ((size_t)app->selected_vis_index < app->visible_count) {
        size_t idx = app->visible_indices[app->selected_vis_index];
        DmMediaKind kind = app->entries[idx].kind;
        if (dm_is_still_image_kind(kind)) {
            dm_copy_str(target, sizeof(target), app->entries[idx].file_path);
            fmtime = app->entries[idx].mtime;
            fsize = app->entries[idx].file_size;
        }
    }
    LeaveCriticalSection(&app->media_lock);

    if (!target[0]) return;
    int32_t stage_w = app->layout.inspector_stage_rect.right - app->layout.inspector_stage_rect.left;
    int32_t stage_h = app->layout.inspector_stage_rect.bottom - app->layout.inspector_stage_rect.top;
    int32_t target_dim = dm_still_preview_target_dim(stage_w, stage_h, app->settings.selected_still_max_dim);
    if (dm_still_cache_find(&app->still_cache, target, fmtime, fsize, target_dim)) {
        return; /* Already cached */
    }

    LONG seq = InterlockedIncrement(&app->still_request_seq);
    DmStillTaskArgs *args = (DmStillTaskArgs *)calloc(1, sizeof(DmStillTaskArgs));
    if (!args) return;
    args->app = app;
    args->generation = InterlockedCompareExchange(&app->folder_generation, 0, 0);
    args->still_seq = seq;
    args->target_dim = target_dim;
    args->mtime = fmtime;
    args->file_size = fsize;
    dm_copy_str(args->file_path, sizeof(args->file_path), target);

    InterlockedIncrement(&app->active_workers);
    HANDLE th = CreateThread(NULL, 0, still_worker_proc, args, 0, NULL);
    if (th) {
        CloseHandle(th);
    } else {
        InterlockedDecrement(&app->active_workers);
        free(args);
    }
}

static DWORD WINAPI preview_worker_proc(LPVOID param) {
    DmPreviewTaskArgs *args = (DmPreviewTaskArgs *)param;
    DmAppState *app = args->app;
    DmPreviewJob job = args->job;
    char decode_path[DM_MAX_PATH];
    dm_copy_str(decode_path, sizeof(decode_path),
                args->decode_source_path[0] ? args->decode_source_path : job.file_path);
    bool used_baked = args->using_baked_clip;
    free(args);

    DmPreviewResultMsg *res = (DmPreviewResultMsg *)calloc(1, sizeof(DmPreviewResultMsg));
    if (res) {
        res->folder_generation = job.folder_generation;
        res->request_id = job.request_id;
        res->entry_index = job.entry_index;
        res->reserved_bytes = job.reserved_bytes;
        dm_copy_str(res->file_path, sizeof(res->file_path), job.file_path);

        if ((uint64_t)InterlockedCompareExchange(&app->folder_generation, 0, 0) == job.folder_generation) {
            if (used_baked) {
                res->success = dm_decode_gallery_preview(
                    decode_path,
                    job.max_dim,
                    job.target_fps,
                    DM_GALLERY_PREVIEW_MAX_MS,
                    &res->media
                );
                if (!res->success) {
                    res->success = dm_decode_gallery_preview(
                        job.file_path,
                        job.max_dim,
                        job.target_fps,
                        DM_GALLERY_PREVIEW_MAX_MS,
                        &res->media
                    );
                }
            } else {
                res->success = dm_decode_gallery_preview(
                    decode_path,
                    job.max_dim,
                    job.target_fps,
                    DM_GALLERY_PREVIEW_MAX_MS,
                    &res->media
                );
            }
        }

        if (!PostMessageW(app->hwnd, WM_DM_PREVIEW_READY, 0, (LPARAM)res)) {
            dm_decoded_media_free(&res->media);
            free(res);
        }
    }

    InterlockedDecrement(&app->active_workers);
    return 0;
}

typedef struct DmBakedSpawnItem {
    DmPreviewJob job;
    char decode_path[DM_MAX_PATH];
    bool using_baked;
} DmBakedSpawnItem;

typedef struct DmBakeCancelCtx {
    DmAppState *app;
    LONG vp_gen;
} DmBakeCancelCtx;

static bool video_bake_should_cancel(void *user) {
    DmBakeCancelCtx *ctx = (DmBakeCancelCtx *)user;
    if (!ctx || !ctx->app) return true;
    if (InterlockedCompareExchange(&ctx->app->vp_cancel_flag, 0, 0) != 0) return true;
    if (InterlockedCompareExchange(&ctx->app->vp_generation, 0, 0) != ctx->vp_gen) return true;
    return false;
}

static DWORD WINAPI video_bake_worker_proc(LPVOID param) {
    DmVideoBakeTaskArgs *args = (DmVideoBakeTaskArgs *)param;
    DmAppState *app = args->app;
    LONG gen = args->vp_gen;

    DmDatabase *vdb = NULL;
    bool opened = dm_db_open(args->xcache_root, &vdb);

    DmBakeCancelCtx cctx = { app, gen };
    size_t done = 0, hits = 0, failed = 0;

    for (size_t i = 0; i < args->item_count; ++i) {
        if (!opened || video_bake_should_cancel(&cctx)) {
            break;
        }
        const DmVideoBakeItem *it = &args->items[i];
        char cached_path[DM_MAX_PATH] = "";
        DmVideoPreviewRecord rec;
        memset(&rec, 0, sizeof(rec));
        bool encoded_ok = false;

        if (dm_video_cache_lookup_fresh(vdb, it->file_path, it->mtime, it->file_size,
                                        &args->settings, cached_path, sizeof(cached_path), &rec)) {
            ++hits;
            encoded_ok = true;
        } else {
            char err_buf[128] = "";
            if (dm_video_cache_bake_single(
                    vdb,
                    it->file_path,
                    it->mtime,
                    it->file_size,
                    &args->settings,
                    video_bake_should_cancel,
                    &cctx,
                    &rec,
                    err_buf,
                    sizeof(err_buf))) {
                dm_path_join(dm_db_video_previews_dir(vdb), rec.cache_file, cached_path, sizeof(cached_path));
                encoded_ok = true;
            } else {
                ++failed;
            }
        }
        ++done;

        DmVideoBakeMsg *msg = (DmVideoBakeMsg *)calloc(1, sizeof(DmVideoBakeMsg));
        if (msg) {
            msg->vp_gen = gen;
            msg->entry_index = it->entry_index;
            msg->total = args->item_count;
            msg->done = done;
            msg->hits = hits;
            msg->failed = failed;
            msg->encoded_ok = encoded_ok;
            msg->cancelled = video_bake_should_cancel(&cctx);
            dm_copy_str(msg->source_path, sizeof(msg->source_path), it->file_path);
            dm_copy_str(msg->cache_full_path, sizeof(msg->cache_full_path), cached_path);
            dm_copy_str(msg->current_file, sizeof(msg->current_file), it->file_name);
            dm_copy_str(msg->active_encoder, sizeof(msg->active_encoder), rec.encoder);
            if (!PostMessageW(app->hwnd, WM_DM_VIDEO_BAKE_PROGRESS, 0, (LPARAM)msg)) {
                free(msg);
            }
        }
    }

    if (vdb) dm_db_close(vdb);

    DmVideoBakeMsg *done_msg = (DmVideoBakeMsg *)calloc(1, sizeof(DmVideoBakeMsg));
    if (done_msg) {
        done_msg->vp_gen = gen;
        done_msg->total = args->item_count;
        done_msg->done = done;
        done_msg->hits = hits;
        done_msg->failed = failed;
        done_msg->cancelled = video_bake_should_cancel(&cctx);
        if (!PostMessageW(app->hwnd, WM_DM_VIDEO_BAKE_DONE, 0, (LPARAM)done_msg)) {
            free(done_msg);
        }
    }

    free(args->items);
    free(args);
    InterlockedDecrement(&app->active_workers);
    return 0;
}

static void start_video_bake_worker(DmAppState *app) {
    if (!app || !app->settings.video_cache_enabled || app->entry_count == 0) return;

    LONG next_vp = InterlockedIncrement(&app->vp_generation);
    InterlockedExchange(&app->vp_cancel_flag, 0);

    size_t vcount = 0;
    EnterCriticalSection(&app->media_lock);
    for (size_t i = 0; i < app->entry_count; ++i) {
        if (app->entries[i].kind == DM_MEDIA_VIDEO) ++vcount;
    }
    if (vcount == 0) {
        LeaveCriticalSection(&app->media_lock);
        app->vp_total = 0;
        app->vp_done = 0;
        app->vp_running = false;
        return;
    }

    DmVideoBakeItem *items = (DmVideoBakeItem *)calloc(vcount, sizeof(DmVideoBakeItem));
    if (!items) {
        LeaveCriticalSection(&app->media_lock);
        return;
    }

    size_t out_i = 0;
    /* Queue selected video first, then remaining videos in folder order */
    for (int pass = 0; pass < 2; ++pass) {
        for (size_t i = 0; i < app->entry_count; ++i) {
            const DmMediaEntry *ent = &app->entries[i];
            if (ent->kind != DM_MEDIA_VIDEO) continue;
            bool sel = ent->selected;
            if ((pass == 0 && !sel) || (pass == 1 && sel)) continue;
            items[out_i].entry_index = i;
            dm_copy_str(items[out_i].file_path, sizeof(items[out_i].file_path), ent->file_path);
            dm_copy_str(items[out_i].file_name, sizeof(items[out_i].file_name), ent->file_name);
            items[out_i].mtime = ent->mtime;
            items[out_i].file_size = ent->file_size;
            items[out_i].is_selected = sel;
            ++out_i;
        }
    }
    LeaveCriticalSection(&app->media_lock);

    DmVideoBakeTaskArgs *args = (DmVideoBakeTaskArgs *)calloc(1, sizeof(DmVideoBakeTaskArgs));
    if (!args) {
        free(items);
        return;
    }
    args->app = app;
    args->vp_gen = next_vp;
    args->settings = app->settings;
    args->items = items;
    args->item_count = out_i;
    DmDatabase *cdb = active_cache_db(app);
    dm_copy_str(args->xcache_root, sizeof(args->xcache_root),
                cdb ? dm_db_xcache_root(cdb) : dm_db_xcache_root(app->db));

    app->vp_total = out_i;
    app->vp_done = 0;
    app->vp_hits = 0;
    app->vp_failed = 0;
    app->vp_current_file[0] = '\0';
    app->vp_running = true;

    InterlockedIncrement(&app->active_workers);
    HANDLE th = CreateThread(NULL, 0, video_bake_worker_proc, args, 0, NULL);
    if (th) {
        CloseHandle(th);
    } else {
        InterlockedDecrement(&app->active_workers);
        app->vp_running = false;
        free(args->items);
        free(args);
    }
}

static void pump_visible_previews(DmAppState *app) {
    if (!app || app->view_mode != DM_VIEW_FOLDER) return;
    if (!app->settings.animate_eligible) return;
    if (app->settings.pause_inactive && (!app->window_active || IsIconic(app->hwnd))) return;

    dm_scheduler_set_limits(
        &app->scheduler,
        app->settings.concurrent_jobs,
        active_mem_budget_bytes(app)
    );

    size_t hot_cnt = 0;
    size_t warm_cnt = 0;
    size_t cold_cnt = 0;
    size_t deferred_cnt = 0;
    size_t playing_cnt = 0;

    EnterCriticalSection(&app->media_lock);
    for (size_t vi = 0; vi < app->visible_count; ++vi) {
        size_t idx = app->visible_indices[vi];
        DmMediaEntry *ent = &app->entries[idx];
        DmFocusTier tier = dm_ui_card_focus_tier(&app->layout, vi);
        ent->preview.focus_tier = tier;

        if (tier == DM_FOCUS_HOT) ++hot_cnt;
        else if (tier == DM_FOCUS_WARM) ++warm_cnt;
        else ++cold_cnt;

        if (tier == DM_FOCUS_COLD) {
            dm_scheduler_cancel_entry(&app->scheduler, idx);
            if (ent->preview.loading) {
                ent->preview.loading = false;
            }
            if (app->settings.pause_offscreen && ent->preview.ready) {
                if (dm_scheduler_over_budget(&app->scheduler) ||
                    app->scheduler.current_memory_bytes > (app->scheduler.memory_budget_bytes / 2u)) {
                    dm_scheduler_release_card_preview(&app->scheduler, &ent->preview);
                } else if (app->settings.restart_on_reenter) {
                    dm_scheduler_restart_card_segment(&ent->preview);
                }
            }
            continue;
        }

        if (!dm_is_animatable_kind(ent->kind)) {
            continue;
        }
        if (ent->preview.ready) {
            ++playing_cnt;
            continue;
        }
        if (ent->preview.loading || ent->preview.failed) {
            continue;
        }

        ent->preview.deferred = false;
        uint64_t req_id = 0;
        if (dm_scheduler_enqueue_tiered(
                &app->scheduler,
                idx,
                ent->file_path,
                ((int)vi == app->selected_vis_index || ent->selected),
                tier,
                app->settings.max_preview_dim,
                app->settings.target_fps,
                &req_id)) {
            ent->preview.active_request_id = req_id;
            ent->preview.loading = true;
        } else {
            ent->preview.deferred = true;
            ++deferred_cnt;
        }
    }

    dm_scheduler_update_focus_stats(
        &app->scheduler,
        hot_cnt,
        warm_cnt,
        cold_cnt,
        deferred_cnt,
        playing_cnt,
        app->settings.target_fps
    );

    DmBakedSpawnItem spawn_list[8];
    size_t spawn_count = 0;
    while (spawn_count < 8) {
        DmPreviewJob job;
        if (!dm_scheduler_pop_next(&app->scheduler, &job)) {
            break;
        }
        spawn_list[spawn_count].job = job;
        spawn_list[spawn_count].using_baked = false;
        dm_copy_str(spawn_list[spawn_count].decode_path, sizeof(spawn_list[spawn_count].decode_path), job.file_path);
        if (job.entry_index < app->entry_count) {
            const DmMediaEntry *ent = &app->entries[job.entry_index];
            if (ent->video_cache_ready && ent->video_cache_path[0]) {
                dm_copy_str(spawn_list[spawn_count].decode_path, sizeof(spawn_list[spawn_count].decode_path), ent->video_cache_path);
                spawn_list[spawn_count].using_baked = true;
                ++app->scheduler.cache_hits;
            }
        }
        ++spawn_count;
    }
    LeaveCriticalSection(&app->media_lock);

    for (size_t s = 0; s < spawn_count; ++s) {
        DmPreviewTaskArgs *targs = (DmPreviewTaskArgs *)calloc(1, sizeof(DmPreviewTaskArgs));
        if (!targs) {
            dm_scheduler_release_reservation(&app->scheduler, spawn_list[s].job.reserved_bytes);
            dm_scheduler_job_finished(&app->scheduler);
            continue;
        }
        targs->app = app;
        targs->job = spawn_list[s].job;
        dm_copy_str(targs->decode_source_path, sizeof(targs->decode_source_path), spawn_list[s].decode_path);
        targs->using_baked_clip = spawn_list[s].using_baked;
        InterlockedIncrement(&app->active_workers);
        HANDLE th = CreateThread(NULL, 0, preview_worker_proc, targs, 0, NULL);
        if (th) {
            CloseHandle(th);
        } else {
            InterlockedDecrement(&app->active_workers);
            dm_scheduler_release_reservation(&app->scheduler, spawn_list[s].job.reserved_bytes);
            dm_scheduler_job_finished(&app->scheduler);
            free(targs);
        }
    }
}

static DWORD WINAPI thumb_worker_proc(LPVOID param) {
    DmThumbTaskArgs *args = (DmThumbTaskArgs *)param;
    DmAppState *app = args->app;
    LONG gen = args->generation;
    int32_t thumb_max = args->thumb_max_dim;
    bool retain_posters = args->retain_posters;
    bool use_folder_xcache = args->use_folder_xcache;
    bool use_shell_other_thumbs = args->use_shell_other_thumbs;
    DmSettings worker_settings = args->settings;
    char xcache_root[DM_MAX_PATH];
    dm_copy_str(xcache_root, sizeof(xcache_root), args->xcache_root);
    free(args);

    DmDatabase *worker_db = NULL;
    if (use_folder_xcache && xcache_root[0]) {
        dm_db_open(xcache_root, &worker_db);
    }
    DmDatabase *cdb = worker_db ? worker_db : app->db;

    for (size_t i = 0; ; ++i) {
        if (InterlockedCompareExchange(&app->folder_generation, 0, 0) != gen) {
            break;
        }
        char file_path[DM_MAX_PATH];
        int64_t fsize = 0;
        int64_t fmtime = 0;
        DmMediaKind kind = DM_MEDIA_UNKNOWN;
        bool has_item = false;
        bool skip_item = false;
        bool has_mdl_ovr = false;
        DmModelRendererMode mdl_ovr = DM_MODEL_RENDERER_BUILTIN;
        bool mdl_info_loaded = false;

        EnterCriticalSection(&app->media_lock);
        if (i < app->entry_count) {
            has_item = true;
            kind = app->entries[i].kind;
            skip_item = (kind == DM_MEDIA_FOLDER) || app->entries[i].thumb_ready || app->entries[i].thumb_failed;
            dm_copy_str(file_path, sizeof(file_path), app->entries[i].file_path);
            fsize = app->entries[i].file_size;
            fmtime = app->entries[i].mtime;
            has_mdl_ovr = app->entries[i].model_has_renderer_override;
            mdl_ovr = app->entries[i].model_renderer_override;
            mdl_info_loaded = app->entries[i].model_info_loaded;
        }
        LeaveCriticalSection(&app->media_lock);

        if (!has_item) break;
        if (skip_item) continue;

        if (kind == DM_MEDIA_AUDIO) {
            DmAudioWaveform wave;
            bool ok = dm_decode_audio_waveform(file_path, &wave);
            EnterCriticalSection(&app->media_lock);
            if (InterlockedCompareExchange(&app->folder_generation, 0, 0) == gen &&
                i < app->entry_count &&
                strcmp(app->entries[i].file_path, file_path) == 0) {
                app->entries[i].audio_wave = wave;
                app->entries[i].thumb_ready = ok;
                app->entries[i].thumb_failed = !ok;
            }
            LeaveCriticalSection(&app->media_lock);
            PostMessageW(app->hwnd, WM_DM_THUMB_READY, (WPARAM)gen, (LPARAM)i);
            continue;
        }

        if (kind == DM_MEDIA_OTHER) {
            DmShellThumbResult sres;
            bool ok = dm_shell_thumbs_extract(file_path, thumb_max, use_shell_other_thumbs, &sres);
            EnterCriticalSection(&app->media_lock);
            if (InterlockedCompareExchange(&app->folder_generation, 0, 0) == gen &&
                i < app->entry_count &&
                strcmp(app->entries[i].file_path, file_path) == 0) {
                if (ok && sres.bgra) {
                    free(app->entries[i].thumb_bgra);
                    app->entries[i].thumb_bgra = sres.bgra;
                    sres.bgra = NULL;
                    app->entries[i].thumb_width = sres.width;
                    app->entries[i].thumb_height = sres.height;
                    app->entries[i].thumb_source = sres.source;
                } else {
                    app->entries[i].thumb_source = DM_THUMB_NONE;
                }
                dm_copy_str(app->entries[i].extension_label, sizeof(app->entries[i].extension_label), sres.extension_label);
                app->entries[i].thumb_ready = true;
                app->entries[i].thumb_failed = false;
            }
            LeaveCriticalSection(&app->media_lock);
            dm_shell_thumb_result_free(&sres);
            PostMessageW(app->hwnd, WM_DM_THUMB_READY, (WPARAM)gen, (LPARAM)i);
            continue;
        }

        if (kind == DM_MEDIA_MODEL) {
            char ext_lbl[16];
            dm_shell_extract_extension_label(file_path, ext_lbl, sizeof(ext_lbl));
            uint8_t *mbgra = NULL;
            int32_t mw = 0, mh = 0;
            bool is_ovr = false;
            bool mok = false;
            DmModelDiagInfo mdiag;
            memset(&mdiag, 0, sizeof(mdiag));
            DmModelRendererMode eff_renderer = has_mdl_ovr ? mdl_ovr : worker_settings.models_default_renderer;
            if (worker_settings.models_generate_thumbnails) {
                mok = dm_model_thumb_load_or_generate_ex(
                    cdb, &worker_settings, file_path, fmtime, fsize,
                    eff_renderer, DM_MODEL_THUMB_MESH_STUDIO, 0, 0,
                    &mbgra, &mw, &mh, &mdiag, &is_ovr);
            }
            DmModelSkeletonInfo sinfo;
            memset(&sinfo, 0, sizeof(sinfo));
            bool s_inspected = false;
            if (!mdl_info_loaded) {
                s_inspected = dm_model_anim_inspect(file_path, &sinfo);
            }
            EnterCriticalSection(&app->media_lock);
            if (InterlockedCompareExchange(&app->folder_generation, 0, 0) == gen &&
                i < app->entry_count &&
                strcmp(app->entries[i].file_path, file_path) == 0) {
                dm_copy_str(app->entries[i].extension_label, sizeof(app->entries[i].extension_label), ext_lbl);
                if (mok && mbgra) {
                    free(app->entries[i].thumb_bgra);
                    app->entries[i].thumb_bgra = mbgra;
                    mbgra = NULL;
                    app->entries[i].thumb_width = mw;
                    app->entries[i].thumb_height = mh;
                    app->entries[i].thumb_source = is_ovr ? DM_THUMB_SRC_MODEL_CUSTOM : DM_THUMB_SRC_MODEL_AUTO;
                    app->entries[i].custom_thumb_override = is_ovr;
                } else {
                    app->entries[i].thumb_source = DM_THUMB_NONE;
                }
                if (s_inspected && sinfo.valid) {
                    app->entries[i].model_info_loaded = true;
                    app->entries[i].model_has_mesh = sinfo.has_mesh || mdiag.has_mesh;
                    app->entries[i].model_has_skeleton = sinfo.has_skeleton || mdiag.has_skeleton;
                    app->entries[i].model_bone_count = sinfo.bone_count > 0 ? sinfo.bone_count : mdiag.bone_count;
                    app->entries[i].model_clip_count = sinfo.clip_count;
                } else if (!app->entries[i].model_info_loaded) {
                    app->entries[i].model_has_mesh = mdiag.has_mesh;
                    app->entries[i].model_has_skeleton = mdiag.has_skeleton;
                    app->entries[i].model_bone_count = mdiag.bone_count;
                    app->entries[i].model_clip_count = mdiag.clip_count;
                }
                if (mdiag.failure_reason[0]) {
                    dm_copy_str(app->entries[i].model_diag_msg, sizeof(app->entries[i].model_diag_msg), mdiag.failure_reason);
                } else if (mdiag.approximate) {
                    dm_copy_str(app->entries[i].model_diag_msg, sizeof(app->entries[i].model_diag_msg),
                                "Approximate procedural mesh preview");
                } else {
                    app->entries[i].model_diag_msg[0] = '\0';
                }
                app->entries[i].thumb_ready = true;
                app->entries[i].thumb_failed = false;
            }
            LeaveCriticalSection(&app->media_lock);
            free(mbgra);
            PostMessageW(app->hwnd, WM_DM_THUMB_READY, (WPARAM)gen, (LPARAM)i);
            continue;
        }

        DmMediaKind refined_kind = kind;
        bool probe_failed = false;
        if (kind == DM_MEDIA_PNG && dm_probe_png_is_apng(file_path)) {
            refined_kind = DM_MEDIA_APNG;
        } else if (kind == DM_MEDIA_VIDEO) {
            DmVideoProbeInfo vinfo;
            if (!dm_probe_video_file(file_path, &vinfo)) {
                probe_failed = true;
            }
        }

        uint8_t *bgra = NULL;
        int32_t tw = 0, th = 0;
        bool loaded_from_cache = false;

        if (!probe_failed && retain_posters && cdb) {
            DmThumbnailRecord rec;
            bool found = false;
            if (dm_db_get_thumbnail(cdb, file_path, &rec, &found) && found &&
                dm_db_is_thumbnail_fresh(&rec, fmtime, fsize, thumb_max)) {
                char full_cache[DM_MAX_PATH];
                if (dm_path_join(dm_db_thumbs_dir(cdb), rec.cache_file, full_cache, sizeof(full_cache))) {
                    loaded_from_cache = dm_load_thumb_cache_file(full_cache, &bgra, &tw, &th);
                }
            }
        }

        if (!probe_failed && !loaded_from_cache) {
            if (dm_decode_thumbnail(file_path, thumb_max, &bgra, &tw, &th) && retain_posters && cdb) {
                char cache_name[DM_MAX_NAME];
                char full_cache[DM_MAX_PATH];
                if (dm_make_thumb_filename(file_path, cache_name, sizeof(cache_name)) &&
                    dm_path_join(dm_db_thumbs_dir(cdb), cache_name, full_cache, sizeof(full_cache))) {
                    int64_t written = 0;
                    if (dm_save_thumb_cache_file(full_cache, bgra, tw, th, &written)) {
                        DmThumbnailRecord new_rec;
                        memset(&new_rec, 0, sizeof(new_rec));
                        dm_copy_str(new_rec.source_path, sizeof(new_rec.source_path), file_path);
                        new_rec.source_mtime = fmtime;
                        new_rec.source_size = fsize;
                        dm_copy_str(new_rec.cache_file, sizeof(new_rec.cache_file), cache_name);
                        new_rec.width = tw;
                        new_rec.height = th;
                        new_rec.thumb_max_dim = thumb_max;
                        new_rec.cache_bytes = written;
                        new_rec.resampler_ver = DM_THUMB_RESAMPLER_VERSION;
                        dm_db_upsert_thumbnail(cdb, &new_rec);
                    }
                }
            }
        }

        EnterCriticalSection(&app->media_lock);
        if (InterlockedCompareExchange(&app->folder_generation, 0, 0) == gen &&
            i < app->entry_count &&
            strcmp(app->entries[i].file_path, file_path) == 0) {
            app->entries[i].kind = refined_kind;
            if (bgra) {
                free(app->entries[i].thumb_bgra);
                app->entries[i].thumb_bgra = bgra;
                app->entries[i].thumb_width = tw;
                app->entries[i].thumb_height = th;
                app->entries[i].thumb_source = DM_THUMB_DECODED;
                app->entries[i].thumb_ready = true;
                app->entries[i].thumb_failed = false;
                bgra = NULL;
            } else {
                app->entries[i].thumb_failed = true;
            }
        }
        LeaveCriticalSection(&app->media_lock);
        free(bgra);
        PostMessageW(app->hwnd, WM_DM_THUMB_READY, (WPARAM)gen, (LPARAM)i);
    }

    if (worker_db) {
        dm_db_close(worker_db);
    }
    InterlockedDecrement(&app->active_workers);
    return 0;
}

static void start_thumb_worker(DmAppState *app) {
    DmThumbTaskArgs *targs = (DmThumbTaskArgs *)calloc(1, sizeof(DmThumbTaskArgs));
    if (!targs) return;
    targs->app = app;
    targs->generation = InterlockedCompareExchange(&app->folder_generation, 0, 0);
    targs->thumb_max_dim = app->settings.thumb_max_dim;
    targs->retain_posters = app->settings.retain_posters;
    targs->use_shell_other_thumbs = app->settings.use_thumbnails_for_other_files;
    targs->settings = app->settings;
    if (app->view_mode == DM_VIEW_FOLDER && app->using_folder_xcache && app->folder_db) {
        targs->use_folder_xcache = true;
        dm_copy_str(targs->xcache_root, sizeof(targs->xcache_root), dm_db_xcache_root(app->folder_db));
    }
    InterlockedIncrement(&app->active_workers);
    HANDLE th = CreateThread(NULL, 0, thumb_worker_proc, targs, 0, NULL);
    if (th) {
        CloseHandle(th);
    } else {
        InterlockedDecrement(&app->active_workers);
        free(targs);
    }
}

static void on_folder_file_changed(const char *changed_path, bool is_removal, void *user_data) {
    DmAppState *app = (DmAppState *)user_data;
    if (!app || !app->hwnd) return;
    char *copy = _strdup(changed_path);
    if (!copy) return;
    if (!PostMessageW(app->hwnd, WM_DM_FILE_CHANGED, (WPARAM)(is_removal ? 1 : 0), (LPARAM)copy)) {
        free(copy);
    }
}

/* ============================================================================
 * Navigation Actions
 * ========================================================================== */

static bool dir_exists_utf8(const char *path) {
    if (!path || !*path) return false;
    wchar_t w[DM_MAX_PATH];
    utf8_to_wide(path, w, DM_MAX_PATH);
    DWORD attr = GetFileAttributesW(w);
    return (attr != INVALID_FILE_ATTRIBUTES) && ((attr & FILE_ATTRIBUTE_DIRECTORY) != 0);
}

static void stop_hover_audio(DmAppState *app, bool fade) {
    if (!app || !app->hwnd) return;
    KillTimer(app->hwnd, ID_TIMER_AUDIO_DWELL);
    app->pending_audio_path[0] = '\0';
    if (app->audio_svc) {
        dm_audio_preview_stop(app->audio_svc, fade);
    }
}

static void recompute_layout(DmAppState *app) {
    RECT client;
    GetClientRect(app->hwnd, &client);
    size_t count = (app->view_mode == DM_VIEW_HOME) ? app->bookmark_count : app->visible_count;

    DmUiLayoutParams p;
    memset(&p, 0, sizeof(p));
    p.client_w = client.right;
    p.client_h = client.bottom;
    p.dpi = (int32_t)(app->dpi > 0 ? app->dpi : 96);
    p.ui_scale_pct = app->settings.ui_scale_pct;
    p.density = app->settings.density;
    p.tile_size = app->settings.tile_size;
    p.toolbar_labels = app->settings.toolbar_labels;
    p.is_home_view = (app->view_mode == DM_VIEW_HOME);
    p.show_nav_pane = app->settings.show_nav_pane;
    p.show_inspector_pane = app->settings.show_inspector_pane;
    p.show_status_bar = app->settings.show_status_bar;
    p.nav_width_dip = app->settings.nav_width;
    p.inspector_width_dip = app->settings.inspector_width;
    p.item_count = count;
    p.scroll_y = app->scroll_y;
    p.toolbar_items = app->settings.toolbar_items;
    p.toolbar_count = app->settings.toolbar_count;
    p.show_prep_banner = (app->view_mode == DM_VIEW_FOLDER && app->prep_total > 0 && app->prep_done < app->prep_total);

    dm_ui_compute_layout(&p, &app->layout);
    app->scroll_y = app->layout.clamped_scroll_y;

    if (app->search_edit) {
        DmRect sr = app->layout.search_rect;
        MoveWindow(app->search_edit, sr.left, sr.top, sr.right - sr.left, sr.bottom - sr.top, TRUE);
    }
    if (app->addr_edit && app->editing_address) {
        DmRect br = app->layout.breadcrumb_rect;
        MoveWindow(app->addr_edit, br.left, br.top, br.right - br.left, br.bottom - br.top, TRUE);
    }
}

static void close_folder_db(DmAppState *app) {
    if (app->folder_db) {
        dm_db_close(app->folder_db);
        app->folder_db = NULL;
    }
    app->using_folder_xcache = false;
}

static void go_home(DmAppState *app) {
    stop_hover_audio(app, false);
    dm_watcher_stop(app->watcher);
    app->watcher = NULL;
    KillTimer(app->hwnd, ID_TIMER_GALLERY);

    LONG next_gen = InterlockedIncrement(&app->folder_generation);
    InterlockedIncrement(&app->still_request_seq);
    dm_scheduler_reset_folder(&app->scheduler, (uint64_t)next_gen);
    free_entries(app);
    close_folder_db(app);

    app->view_mode = DM_VIEW_HOME;
    app->active_folder[0] = '\0';
    app->cancel_return_folder[0] = '\0';
    app->breadcrumb_count = 0;
    app->scroll_y = 0;
    app->prep_total = 0;
    app->prep_done = 0;
    app->prep_cancel_rect = (DmRect){ 0, 0, 0, 0 };
    app->quicklook_prompt_banner = false;

    reload_bookmarks(app);
    rebuild_tree(app);
    recompute_layout(app);
    snprintf(app->status_text, sizeof(app->status_text), "Quick Access  |  %zu bookmarks  |  .xcache: %lld thumbs",
             app->bookmark_count, (long long)app->cache_stats.entry_count);
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static void cancel_preparation(DmAppState *app) {
    LONG next_gen = InterlockedIncrement(&app->folder_generation);
    InterlockedIncrement(&app->vp_generation);
    InterlockedExchange(&app->vp_cancel_flag, 1);
    dm_scheduler_reset_folder(&app->scheduler, (uint64_t)next_gen);
    app->prep_total = 0;
    app->prep_done = 0;
    app->prep_cancel_rect = (DmRect){ 0, 0, 0, 0 };
    app->vp_total = 0;
    app->vp_done = 0;
    app->vp_running = false;
    app->vp_cancel_rect = (DmRect){ 0, 0, 0, 0 };
    if (app->cancel_return_folder[0] && dir_exists_utf8(app->cancel_return_folder)) {
        char back_target[DM_MAX_PATH];
        dm_copy_str(back_target, sizeof(back_target), app->cancel_return_folder);
        app->cancel_return_folder[0] = '\0';
        open_folder(app, back_target, false);
    } else {
        go_home(app);
    }
}

static void open_folder(DmAppState *app, const char *folder_path, bool record_history) {
    bool from_home = app && app->view_mode == DM_VIEW_HOME;
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(folder_path, norm, sizeof(norm))) {
        return;
    }
    if (!dir_exists_utf8(norm)) {
        snprintf(app->status_text, sizeof(app->status_text), "Folder unavailable or access denied: %s", norm);
        InvalidateRect(app->hwnd, NULL, FALSE);
        return;
    }

    char prev_sel_path[DM_MAX_PATH] = "";
    if (app->settings.restore_selection_refresh &&
        dm_strcasecmp_ascii(app->active_folder, norm) == 0 &&
        app->selected_vis_index >= 0 &&
        (size_t)app->selected_vis_index < app->visible_count) {
        size_t idx = app->visible_indices[app->selected_vis_index];
        dm_copy_str(prev_sel_path, sizeof(prev_sel_path), app->entries[idx].file_path);
    }

    if (app->view_mode == DM_VIEW_FOLDER &&
        app->active_folder[0] &&
        dm_strcasecmp_ascii(app->active_folder, norm) != 0) {
        dm_copy_str(app->cancel_return_folder, sizeof(app->cancel_return_folder), app->active_folder);
    } else if (app->view_mode == DM_VIEW_HOME) {
        app->cancel_return_folder[0] = '\0';
    }

    stop_hover_audio(app, false);
    dm_watcher_stop(app->watcher);
    app->watcher = NULL;
    KillTimer(app->hwnd, ID_TIMER_GALLERY);

    LONG next_gen = InterlockedIncrement(&app->folder_generation);
    InterlockedIncrement(&app->vp_generation);
    InterlockedExchange(&app->vp_cancel_flag, 1);
    InterlockedIncrement(&app->still_request_seq);
    dm_scheduler_reset_folder(&app->scheduler, (uint64_t)next_gen);
    free_entries(app);
    close_folder_db(app);

    dm_copy_str(app->active_folder, sizeof(app->active_folder), norm);
    dm_copy_str(app->settings.last_folder, sizeof(app->settings.last_folder), norm);
    app->view_mode = DM_VIEW_FOLDER;
    app->scroll_y = 0;
    app->hover_card = -1;
    app->prep_total = 0;
    app->prep_done = 0;
    app->prep_cancel_rect = (DmRect){ 0, 0, 0, 0 };
    app->vp_total = 0;
    app->vp_done = 0;
    app->vp_running = false;
    app->vp_cancel_rect = (DmRect){ 0, 0, 0, 0 };
    app->quicklook_prompt_banner = false;

    if (app->settings.cache_mode == DM_CACHE_AUTO) {
        char folder_xcache[DM_MAX_PATH];
        if (dm_resolve_folder_xcache_root(norm, folder_xcache, sizeof(folder_xcache))) {
            DmDatabase *fdb = NULL;
            if (dm_db_open(folder_xcache, &fdb) &&
                dm_db_set_setting(fdb, "xcache_scope", "folder")) {
                app->folder_db = fdb;
                app->using_folder_xcache = true;
            } else if (fdb) {
                dm_db_close(fdb);
            }
        }
    }

    if (record_history) {
        dm_nav_history_set_limit(&app->nav_history, (size_t)app->settings.history_limit);
        if (from_home) dm_nav_history_push(&app->nav_history, "__HOME__");
        dm_nav_history_push(&app->nav_history, norm);
    }
    dm_nav_split_breadcrumbs(norm, app->breadcrumbs, DM_NAV_MAX_BREADCRUMBS, &app->breadcrumb_count);

    char pattern[DM_MAX_PATH];
    dm_path_join(norm, "*", pattern, sizeof(pattern));
    wchar_t wpattern[DM_MAX_PATH];
    utf8_to_wide(pattern, wpattern, DM_MAX_PATH);

    size_t cap = 64;
    size_t count = 0;
    size_t folder_count = 0;
    size_t media_count = 0;
    DmMediaEntry *list = (DmMediaEntry *)calloc(cap, sizeof(DmMediaEntry));

    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW(wpattern, &fd);
    if (hFind != INVALID_HANDLE_VALUE && list) {
        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) {
                continue;
            }
            bool is_dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            char fname[DM_MAX_NAME];
            wide_to_utf8(fd.cFileName, fname, sizeof(fname));
            if (is_dir && dm_is_xcache_dir_name(fname)) {
                continue;
            }
            if (!app->settings.show_hidden &&
                (fd.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) != 0) {
                continue;
            }

            DmMediaKind kind = is_dir ? DM_MEDIA_FOLDER : dm_classify_file_kind(fname, app->settings.show_other_files);
            if (kind == DM_MEDIA_UNKNOWN) {
                continue;
            }

            if (count == cap) {
                cap *= 2;
                DmMediaEntry *grown = (DmMediaEntry *)realloc(list, cap * sizeof(DmMediaEntry));
                if (!grown) break;
                list = grown;
            }
            DmMediaEntry *ent = &list[count++];
            memset(ent, 0, sizeof(*ent));
            dm_path_join(norm, fname, ent->file_path, sizeof(ent->file_path));
            dm_copy_str(ent->file_name, sizeof(ent->file_name), fname);
            ent->kind = kind;
            dm_shell_extract_extension_label(ent->file_path, ent->extension_label, sizeof(ent->extension_label));

            ULARGE_INTEGER sz = { .LowPart = fd.nFileSizeLow, .HighPart = fd.nFileSizeHigh };
            ent->file_size = (int64_t)sz.QuadPart;
            ULARGE_INTEGER mt = { .LowPart = fd.ftLastWriteTime.dwLowDateTime, .HighPart = fd.ftLastWriteTime.dwHighDateTime };
            ent->mtime = (int64_t)mt.QuadPart;

            if (is_dir) {
                ent->thumb_ready = true;
                ++folder_count;
            } else {
                ++media_count;
            }
        } while (FindNextFileW(hFind, &fd));
        FindClose(hFind);
    }

    DmDatabase *cdb = active_cache_db(app);
    size_t pending_work = 0;
    for (size_t i = 0; i < count; ++i) {
        DmMediaEntry *ent = &list[i];
        if (ent->kind == DM_MEDIA_FOLDER) continue;
        if (ent->kind == DM_MEDIA_AUDIO || ent->kind == DM_MEDIA_OTHER) {
            ++pending_work;
            continue;
        }
        if (ent->kind == DM_MEDIA_MODEL) {
            bool mhit = false;
            if (app->settings.models_generate_thumbnails && cdb) {
                DmModelThumbRecord mrec;
                bool mfound = false;
                int32_t exp_src = (app->settings.models_default_renderer == DM_MODEL_RENDERER_BLENDER)
                    ? (int32_t)DM_MODEL_RENDER_BLENDER
                    : (int32_t)DM_MODEL_RENDER_BUILTIN;
                if (dm_db_get_model_thumb(cdb, ent->file_path, &mrec, &mfound) && mfound &&
                    dm_db_is_model_thumb_fresh_ex(&mrec, ent->mtime, ent->file_size,
                                                  app->settings.models_thumb_size_px,
                                                  (int32_t)app->settings.models_bg_style,
                                                  exp_src,
                                                  DM_MODEL_THUMB_MESH_STUDIO,
                                                  0,
                                                  0)) {
                    char full_xpng[DM_MAX_PATH];
                    uint8_t *mbgra = NULL;
                    int32_t mw = 0, mh = 0;
                    if (dm_path_join(dm_db_model_thumbs_dir(cdb), mrec.cache_file, full_xpng, sizeof(full_xpng)) &&
                        dm_model_read_png_bgra(full_xpng, 0, &mbgra, &mw, &mh)) {
                        ent->thumb_bgra = mbgra;
                        ent->thumb_width = mw;
                        ent->thumb_height = mh;
                        ent->thumb_source = mrec.user_override ? DM_THUMB_SRC_MODEL_CUSTOM : DM_THUMB_SRC_MODEL_AUTO;
                        ent->custom_thumb_override = mrec.user_override;
                        dm_copy_str(ent->model_diag_msg, sizeof(ent->model_diag_msg), mrec.diag_summary);
                        ent->thumb_ready = true;
                        mhit = true;
                    }
                }
            }
            if (!mhit) ++pending_work;
            continue;
        }
        bool hit = false;
        if (app->settings.retain_posters && cdb) {
            DmThumbnailRecord rec;
            bool found = false;
            if (dm_db_get_thumbnail(cdb, ent->file_path, &rec, &found) && found &&
                dm_db_is_thumbnail_fresh(&rec, ent->mtime, ent->file_size, app->settings.thumb_max_dim)) {
                char full_cache[DM_MAX_PATH];
                uint8_t *bgra = NULL;
                int32_t tw = 0, th = 0;
                if (dm_path_join(dm_db_thumbs_dir(cdb), rec.cache_file, full_cache, sizeof(full_cache)) &&
                    dm_load_thumb_cache_file(full_cache, &bgra, &tw, &th)) {
                    if (ent->kind == DM_MEDIA_PNG && dm_probe_png_is_apng(ent->file_path)) {
                        ent->kind = DM_MEDIA_APNG;
                    }
                    ent->thumb_bgra = bgra;
                    ent->thumb_width = tw;
                    ent->thumb_height = th;
                    ent->thumb_ready = true;
                    hit = true;
                }
            }
        }
        if (!hit) {
            ++pending_work;
        }
    }
    app->prep_total = pending_work;
    app->prep_done = 0;

    EnterCriticalSection(&app->media_lock);
    app->entries = list;
    app->entry_count = count;
    LeaveCriticalSection(&app->media_lock);

    apply_filter_and_sort(app, prev_sel_path);

    if (is_folder_bookmarked(app, norm)) {
        dm_db_touch_bookmark(app->db, norm, (int32_t)media_count);
    }
    reload_bookmarks(app);
    rebuild_tree(app);

    if (app->settings.watch_current_folder) {
        dm_watcher_start(norm, on_folder_file_changed, app, &app->watcher);
    }

    if (app->prep_total > 0) {
        start_thumb_worker(app);
    }
    if (app->settings.video_cache_enabled) {
        start_video_bake_worker(app);
    }

    app->last_anim_tick_ms = GetTickCount64();
    SetTimer(app->hwnd, ID_TIMER_GALLERY, 16, NULL);
    pump_visible_previews(app);

    snprintf(
        app->status_text,
        sizeof(app->status_text),
        "%s  |  %zu folders, %zu media  |  %s  |  5s muted video preview",
        norm,
        folder_count,
        media_count,
        app->using_folder_xcache ? "Folder .Xcache" : "App Cache Fallback"
    );
    InvalidateRect(app->hwnd, NULL, FALSE);
}

/* ============================================================================
 * Settings / QuickLook / Toolbar / Explorer / Drag-Drop Callbacks
 * ========================================================================== */

static void host_apply_settings(const DmSettings *new_s, bool persist, void *user) {
    DmAppState *app = (DmAppState *)user;
    bool old_show_hidden = app->settings.show_hidden;
    bool old_show_other = app->settings.show_other_files;
    bool old_models_gen = app->settings.models_generate_thumbnails;
    DmModelRendererMode old_models_renderer = app->settings.models_default_renderer;
    bool old_models_shell = app->settings.models_prefer_shell_thumbnail;
    DmModelBgStyle old_models_bg = app->settings.models_bg_style;
    int32_t old_models_dim = app->settings.models_thumb_size_px;
    bool sort_changed = (app->settings.sort_by != new_s->sort_by ||
                         app->settings.sort_asc != new_s->sort_asc ||
                         app->settings.folders_first != new_s->folders_first ||
                         app->settings.show_folders_in_gallery != new_s->show_folders_in_gallery ||
                         old_show_hidden != new_s->show_hidden ||
                         old_show_other != new_s->show_other_files ||
                         old_models_gen != new_s->models_generate_thumbnails);
    bool models_changed = (old_models_renderer != new_s->models_default_renderer ||
                           old_models_shell != new_s->models_prefer_shell_thumbnail ||
                           old_models_bg != new_s->models_bg_style ||
                           old_models_dim != new_s->models_thumb_size_px);
    bool font_changed = (app->settings.ui_scale_pct != new_s->ui_scale_pct ||
                         app->settings.theme_preset != new_s->theme_preset ||
                         app->settings.density != new_s->density ||
                         app->settings.font_profile != new_s->font_profile ||
                         app->settings.font_size_pct != new_s->font_size_pct ||
                         app->settings.font_bold_ui != new_s->font_bold_ui ||
                         strcmp(app->settings.font_ui_custom, new_s->font_ui_custom) != 0 ||
                         strcmp(app->settings.font_heading_custom, new_s->font_heading_custom) != 0 ||
                         strcmp(app->settings.font_mono_custom, new_s->font_mono_custom) != 0);

    int old_audio_hover_delay = app->settings.audio_hover_delay_ms;
    bool old_vcache_enabled = app->settings.video_cache_enabled;
    int32_t old_vcache_fps = app->settings.video_cache_fps;
    int32_t old_vcache_dim = app->settings.video_cache_max_dim_px;
    char old_vcache_codec[32];
    dm_copy_str(old_vcache_codec, sizeof(old_vcache_codec), app->settings.video_cache_codec);

    app->settings = *new_s;
    dm_settings_validate(&app->settings);
    if (persist) {
        dm_settings_save_store(&app->settings, db_set_cb, app->db);
        app->saved_settings = app->settings;
    }
    refresh_theme_and_fonts(app, font_changed);
    if (app->audio_svc) {
        dm_audio_preview_set_volume(app->audio_svc, app->settings.audio_preview_volume_pct);
        dm_audio_preview_set_loop(app->audio_svc, app->settings.audio_preview_loop);
    }
    if (old_audio_hover_delay != app->settings.audio_hover_delay_ms && app->pending_audio_path[0]) {
        KillTimer(app->hwnd, ID_TIMER_AUDIO_DWELL);
        SetTimer(app->hwnd, ID_TIMER_AUDIO_DWELL, (UINT)app->settings.audio_hover_delay_ms, NULL);
    }
    dm_nav_history_set_limit(&app->nav_history, (size_t)app->settings.history_limit);
    dm_scheduler_set_limits(&app->scheduler, app->settings.concurrent_jobs, active_mem_budget_bytes(app));

    if (app->view_mode == DM_VIEW_FOLDER) {
        bool reload_needed = (old_show_hidden != app->settings.show_hidden ||
                              old_show_other != app->settings.show_other_files ||
                              old_models_gen != app->settings.models_generate_thumbnails);
        bool vbake_changed = (old_vcache_enabled != app->settings.video_cache_enabled ||
                              old_vcache_fps != app->settings.video_cache_fps ||
                              old_vcache_dim != app->settings.video_cache_max_dim_px ||
                              dm_strcasecmp_ascii(old_vcache_codec, app->settings.video_cache_codec) != 0);
        if (reload_needed) {
            open_folder(app, app->active_folder, false);
        } else {
            if (sort_changed) {
                apply_filter_and_sort(app, NULL);
            }
            if (models_changed) {
                EnterCriticalSection(&app->media_lock);
                for (size_t i = 0; i < app->entry_count; ++i) {
                    if (app->entries[i].kind == DM_MEDIA_MODEL && !app->entries[i].custom_thumb_override) {
                        app->entries[i].thumb_ready = false;
                        app->entries[i].thumb_failed = false;
                    }
                }
                LeaveCriticalSection(&app->media_lock);
                start_thumb_worker(app);
            }
            if (vbake_changed && app->settings.video_cache_enabled) {
                EnterCriticalSection(&app->media_lock);
                for (size_t i = 0; i < app->entry_count; ++i) {
                    app->entries[i].video_cache_ready = false;
                    app->entries[i].video_cache_failed = false;
                    app->entries[i].video_cache_path[0] = '\0';
                }
                LeaveCriticalSection(&app->media_lock);
                start_video_bake_worker(app);
            }
        }
        pump_visible_previews(app);
        request_selected_still_decode(app);
    }
    rebuild_tree(app);
    recompute_layout(app);
    if (app->hwnd) {
        RedrawWindow(app->hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_NOERASE | RDW_UPDATENOW);
    }
}

static void host_clear_cache(void *user) {
    DmAppState *app = (DmAppState *)user;
    DmDatabase *cdb = active_cache_db(app);
    if (!cdb) return;
    if (app->settings.confirm_clear_cache) {
        int ans = MessageBoxW(
            app->hwnd,
            L"Delete all cached .dmthumb thumbnails from the active .Xcache?\n\nBookmarks, preferences, audio files, and original media files will be preserved.",
            L"Clear .xcache Thumbnails",
            MB_YESNO | MB_ICONQUESTION
        );
        if (ans != IDYES) return;
    }
    int64_t removed = 0;
    int64_t vp_removed = 0;
    int64_t mdl_removed = 0;
    dm_db_clear_all_thumbnails(cdb, &removed);
    dm_db_clear_all_video_previews(cdb, &vp_removed);
    dm_db_clear_model_thumbs_non_override(cdb, &mdl_removed);
    dm_still_cache_clear(&app->still_cache);
    EnterCriticalSection(&app->media_lock);
    for (size_t i = 0; i < app->entry_count; ++i) {
        if (app->entries[i].kind != DM_MEDIA_FOLDER && app->entries[i].kind != DM_MEDIA_AUDIO) {
            if (app->entries[i].kind == DM_MEDIA_MODEL && app->entries[i].custom_thumb_override) {
                continue;
            }
            free(app->entries[i].thumb_bgra);
            app->entries[i].thumb_bgra = NULL;
            app->entries[i].thumb_ready = false;
            app->entries[i].thumb_failed = false;
            app->entries[i].video_cache_ready = false;
            app->entries[i].video_cache_failed = false;
            app->entries[i].video_cache_path[0] = '\0';
        }
    }
    LeaveCriticalSection(&app->media_lock);
    reload_bookmarks(app);
    snprintf(app->status_text, sizeof(app->status_text), "Cleared %s (%lld thumbs, %lld video previews, %lld model thumbs removed; custom overrides kept)",
             app->using_folder_xcache ? "folder .Xcache" : "app .xcache",
             (long long)removed, (long long)vp_removed, (long long)mdl_removed);
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static void host_reset_layout(void *user) {
    DmAppState *app = (DmAppState *)user;
    app->settings.nav_width = 240;
    app->settings.inspector_width = 340;
    app->settings.show_nav_pane = true;
    app->settings.show_inspector_pane = true;
    dm_settings_reset_category(&app->settings, DM_SCAT_TOOLBAR);
    dm_settings_save_store(&app->settings, db_set_cb, app->db);
    recompute_layout(app);
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static void host_refresh_shell(void *user) {
    DmAppState *app = (DmAppState *)user;
    app->shell_installed = dm_shell_is_context_menu_installed();
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static void host_build_diag(char *out_buf, size_t out_cap, void *user) {
    DmAppState *app = (DmAppState *)user;
    char vers[512] = "";
    dm_decoder_format_versions(vers, sizeof(vers));
    DmDatabase *cdb = active_cache_db(app);
    DmCacheStats cs;
    memset(&cs, 0, sizeof(cs));
    if (cdb) dm_db_get_cache_stats(cdb, &cs);
    DmCacheStats app_cs;
    memset(&app_cs, 0, sizeof(app_cs));
    dm_db_get_cache_stats(app->db, &app_cs);

    float lrms = 0.0f, rrms = 0.0f;
    int64_t ael = 0;
    uint64_t atok = 0;
    char apath[DM_MAX_PATH] = "";
    DmAudioSpeakerStatus ast = dm_audio_preview_get_status(app->audio_svc, apath, sizeof(apath), &atok, &lrms, &rrms, &ael);

    size_t still_slots = 0;
    for (size_t i = 0; i < DM_STILL_LRU_CAP; ++i) {
        if (app->still_cache.slots[i].valid) ++still_slots;
    }

    int64_t vp_cnt = 0, vp_bytes = 0;
    if (cdb) dm_db_get_video_cache_stats(cdb, &vp_cnt, &vp_bytes);

    snprintf(
        out_buf,
        out_cap,
        "Dynamic Media %s (ISO C17 / Win32 x64)\r\n"
        "Decoders: %s\r\n"
        "Resampler Engine: v%d | Icons Registry: %s (%d icons)\r\n"
        "Theme Preset: %s (gen=%u) | DWM Material: %s (%s)\r\n"
        "Focus Zones: HOT=%zu, WARM=%zu, COLD=%zu, playing=%zu, deferred=%zu, eff_fps=%d%s\r\n"
        "Preview Scheduler: queue=%zu, active=%ld/%d, active_mem=%zu KB, reserved=%zu KB, budget=%zu MB, cache_hits=%llu\r\n"
        "Video Bake Cache: %lld clips (%.2f MB) | Config: %dx @ %d fps (%s)\r\n"
        "Still Preview LRU: %zu/%d slots (%zu KB)\r\n"
        "Audio Hover Service: status=%d, L=%.2f R=%.2f\r\n"
        "Active Cache Scope: %s (%s)\r\n"
        "Active Cache Stats: %lld thumbs, %.2f MB\r\n"
        "App Cache / Bookmarks: %s (%lld thumbs, %lld bookmarks)\r\n"
        "Folder Watcher: %s | Explorer HKCU: %s\r\n",
        DM_APP_VERSION,
        vers,
        DM_THUMB_RESAMPLER_VERSION,
        dm_icon_registry_is_complete() ? "Complete" : "Incomplete",
        (int)DM_ICON_COUNT,
        dm_theme_preset_label(app->settings.theme_preset),
        app->theme_generation,
        dm_theme_probe_dwm_backdrop_support() ? "Supported (Win11+)" : "Solid Fallback",
        app->material_applied ? "Applied" : "Standard Chrome",
        app->scheduler.hot_count,
        app->scheduler.warm_count,
        app->scheduler.cold_count,
        app->scheduler.active_playing_count,
        app->scheduler.deferred_count,
        app->scheduler.effective_fps,
        app->scheduler.degraded_under_load ? " [Preview quality reduced under load]" : "",
        app->scheduler.queue_count,
        (long)app->scheduler.active_jobs,
        app->scheduler.max_concurrent_jobs,
        app->scheduler.current_memory_bytes / 1024u,
        app->scheduler.reserved_memory_bytes / 1024u,
        (size_t)(app->scheduler.memory_budget_bytes / (1024ULL * 1024ULL)),
        (unsigned long long)app->scheduler.cache_hits,
        (long long)vp_cnt,
        (double)vp_bytes / (1024.0 * 1024.0),
        app->settings.video_cache_max_dim_px,
        app->settings.video_cache_fps,
        app->vp_active_encoder[0] ? app->vp_active_encoder : app->settings.video_cache_codec,
        still_slots,
        DM_STILL_LRU_CAP,
        app->still_cache.total_bytes / 1024u,
        (int)ast,
        lrms,
        rrms,
        app->using_folder_xcache ? "Folder-local .Xcache" : "App-level fallback .xcache",
        cdb ? dm_db_xcache_root(cdb) : "none",
        (long long)cs.entry_count,
        (double)cs.total_bytes / (1024.0 * 1024.0),
        dm_db_xcache_root(app->db),
        (long long)app_cs.entry_count,
        (long long)app_cs.bookmark_count,
        app->watcher ? "Active (ReadDirectoryChangesW)" : "Inactive",
        dm_shell_is_context_menu_installed() ? "Installed" : "Not Installed"
    );
}

static bool get_selected_file_path(DmAppState *app, char *out_path, size_t out_cap, DmMediaKind *out_kind) {
    if (out_kind) *out_kind = DM_MEDIA_UNKNOWN;
    if (out_path && out_cap > 0) out_path[0] = '\0';
    if (app->view_mode != DM_VIEW_FOLDER || app->selected_vis_index < 0) return false;
    bool ok = false;
    EnterCriticalSection(&app->media_lock);
    if ((size_t)app->selected_vis_index < app->visible_count) {
        size_t idx = app->visible_indices[app->selected_vis_index];
        dm_copy_str(out_path, out_cap, app->entries[idx].file_path);
        if (out_kind) *out_kind = app->entries[idx].kind;
        ok = true;
    }
    LeaveCriticalSection(&app->media_lock);
    return ok;
}

static bool host_test_quicklook(const DmSettings *cand, char *out_msg, size_t msg_cap, void *user) {
    DmAppState *app = (DmAppState *)user;
    char sel_path[DM_MAX_PATH] = "";
    DmMediaKind k = DM_MEDIA_UNKNOWN;
    if (!get_selected_file_path(app, sel_path, sizeof(sel_path), &k) || k == DM_MEDIA_FOLDER) {
        DmQuickLookMethod m = DM_QL_METHOD_AUTO;
        char exe[DM_MAX_PATH] = "";
        if (!dm_quicklook_resolve_method(cand, &m, exe, sizeof(exe))) {
            dm_copy_str(out_msg, msg_cap, "No QuickLook/Bridge executable configured and no file selected.");
            return false;
        }
        snprintf(out_msg, msg_cap, "Resolved %s (%s). Select a media file in gallery to launch test.",
                 m == DM_QL_METHOD_BRIDGE ? "Bridge" : "QuickLook.exe", exe);
        return true;
    }
    uint64_t dummy_ts = 0;
    return dm_quicklook_launch_file(cand, sel_path, GetTickCount64(), &dummy_ts, out_msg, msg_cap);
}

static DmDialogsHost build_dialogs_host(DmAppState *app) {
    DmDialogsHost h;
    memset(&h, 0, sizeof(h));
    h.owner_hwnd = app->hwnd;
    h.hinstance = app->hinstance;
    h.db = app->db;
    h.current_settings = &app->settings;
    h.saved_settings = &app->saved_settings;
    h.on_apply = host_apply_settings;
    h.on_clear_cache = host_clear_cache;
    h.on_reset_layout = host_reset_layout;
    h.on_refresh_shell_state = host_refresh_shell;
    h.on_build_diagnostics = host_build_diag;
    h.on_test_quicklook = host_test_quicklook;
    h.user_data = app;
    return h;
}

static void trigger_quicklook_selected(DmAppState *app) {
    char sel_path[DM_MAX_PATH] = "";
    DmMediaKind k = DM_MEDIA_UNKNOWN;
    if (!get_selected_file_path(app, sel_path, sizeof(sel_path), &k)) {
        snprintf(app->status_text, sizeof(app->status_text), "Select a file first to preview with QuickLook.");
        invalidate_dm_rect(app->hwnd, app->layout.status_bar_rect);
        return;
    }
    if (k == DM_MEDIA_FOLDER) {
        open_folder(app, sel_path, true);
        return;
    }
    char msg[256] = "";
    bool ok = dm_quicklook_launch_file(
        &app->settings,
        sel_path,
        GetTickCount64(),
        &app->last_quicklook_ms,
        msg,
        sizeof(msg)
    );
    app->quicklook_prompt_banner = !ok;
    dm_copy_str(app->status_text, sizeof(app->status_text), msg);
    invalidate_dm_rect(app->hwnd, app->layout.status_bar_rect);
}

static void trigger_open_default_selected(DmAppState *app) {
    char path[DM_MAX_PATH] = "";
    DmMediaKind kind = DM_MEDIA_UNKNOWN;
    if (!get_selected_file_path(app, path, sizeof(path), &kind)) {
        snprintf(app->status_text, sizeof(app->status_text), "Select a file to open with its Windows default application.");
        invalidate_dm_rect(app->hwnd, app->layout.status_bar_rect);
        return;
    }
    if (kind == DM_MEDIA_FOLDER) {
        open_folder(app, path, true);
        return;
    }
    char message[256] = "";
    dm_shell_open_path_default(path, message, sizeof(message));
    dm_copy_str(app->status_text, sizeof(app->status_text), message);
    invalidate_dm_rect(app->hwnd, app->layout.status_bar_rect);
}

static void open_windows_quick_access(DmAppState *app) {
    HINSTANCE result = ShellExecuteW(app->hwnd, L"open", L"explorer.exe",
                                     L"shell:QuickAccess", NULL, SW_SHOWNORMAL);
    if ((INT_PTR)result <= 32) {
        result = ShellExecuteW(app->hwnd, L"open", L"explorer.exe",
                               L"shell:Home", NULL, SW_SHOWNORMAL);
    }
    snprintf(app->status_text, sizeof(app->status_text), "%s",
             (INT_PTR)result > 32 ? "Opened Windows Quick Access in File Explorer."
                                  : "Windows Quick Access could not be opened.");
    invalidate_dm_rect(app->hwnd, app->layout.status_bar_rect);
}

static void navigate_home(DmAppState *app, bool record_history) {
    if (!app) return;
    if (record_history && app->view_mode == DM_VIEW_FOLDER && app->active_folder[0]) {
        dm_nav_history_set_limit(&app->nav_history, (size_t)app->settings.history_limit);
        dm_nav_history_push(&app->nav_history, "__HOME__");
    }
    go_home(app);
}

static void trigger_browse_location(DmAppState *app) {
    char target[DM_MAX_PATH] = "";
    DmMediaKind k = DM_MEDIA_UNKNOWN;
    if (!get_selected_file_path(app, target, sizeof(target), &k)) {
        if (app->view_mode == DM_VIEW_FOLDER && app->active_folder[0]) {
            dm_copy_str(target, sizeof(target), app->active_folder);
        }
    }
    if (!target[0]) {
        snprintf(app->status_text, sizeof(app->status_text), "Open a folder or select an item to reveal in Explorer.");
        invalidate_dm_rect(app->hwnd, app->layout.status_bar_rect);
        return;
    }
    char msg[256] = "";
    dm_shell_reveal_path_in_explorer(target, msg, sizeof(msg));
    dm_copy_str(app->status_text, sizeof(app->status_text), msg);
    invalidate_dm_rect(app->hwnd, app->layout.status_bar_rect);
}

static void trigger_djv_selected(DmAppState *app) {
    char target[DM_MAX_PATH] = "";
    DmMediaKind k = DM_MEDIA_UNKNOWN;
    if (!get_selected_file_path(app, target, sizeof(target), &k) || !target[0]) {
        snprintf(app->status_text, sizeof(app->status_text), "Select an image or media file to open in DJV.");
        invalidate_dm_rect(app->hwnd, app->layout.status_bar_rect);
        return;
    }
    char msg[256] = "";
    dm_djv_launch(&app->settings, target, msg, sizeof(msg));
    dm_copy_str(app->status_text, sizeof(app->status_text), msg);
    invalidate_dm_rect(app->hwnd, app->layout.status_bar_rect);
}

static void trigger_djv_sequence_selected(DmAppState *app) {
    if (app->view_mode != DM_VIEW_FOLDER || app->selected_vis_index < 0) {
        snprintf(app->status_text, sizeof(app->status_text), "Select an image frame to open its sequence in DJV.");
        invalidate_dm_rect(app->hwnd, app->layout.status_bar_rect);
        return;
    }
    char target[DM_MAX_PATH] = "";
    DmImageSequenceInfo seq;
    memset(&seq, 0, sizeof(seq));

    EnterCriticalSection(&app->media_lock);
    if ((size_t)app->selected_vis_index < app->visible_count) {
        size_t idx = app->visible_indices[app->selected_vis_index];
        dm_copy_str(target, sizeof(target), app->entries[idx].file_path);
        dm_djv_detect_image_sequence(app->entries, app->entry_count, idx, &seq);
    }
    LeaveCriticalSection(&app->media_lock);

    if (!target[0]) return;
    int32_t seq_fps = app->settings.djv_sequence_fps > 0 ? app->settings.djv_sequence_fps : 24;
    if (!seq.is_sequence) {
        char msg[256] = "";
        dm_djv_launch(&app->settings, target, msg, sizeof(msg));
        dm_copy_str(app->status_text, sizeof(app->status_text), msg);
        invalidate_dm_rect(app->hwnd, app->layout.status_bar_rect);
        return;
    }

    wchar_t prompt[512];
    wchar_t wpat[DM_MAX_PATH];
    utf8_to_wide(seq.pattern_path, wpat, DM_MAX_PATH);
    _snwprintf(
        prompt,
        512,
        L"Open detected image sequence in DJV (%zu frames, %d..%d at %d fps)?\n\nPattern: %ls",
        seq.frame_count,
        seq.first_frame,
        seq.last_frame,
        (int)seq_fps,
        wpat
    );
    int ans = MessageBoxW(app->hwnd, prompt, L"Open Image Sequence in DJV", MB_OKCANCEL | MB_ICONQUESTION);
    if (ans != IDOK) return;

    char msg[256] = "";
    dm_djv_launch_sequence(&app->settings, seq.pattern_path, seq_fps, msg, sizeof(msg));
    dm_copy_str(app->status_text, sizeof(app->status_text), msg);
    invalidate_dm_rect(app->hwnd, app->layout.status_bar_rect);
}

static void trigger_everything_search(DmAppState *app) {
    char msg[256] = "";
    dm_everything_launch(&app->settings, app->active_folder, app->search_query, msg, sizeof(msg));
    dm_copy_str(app->status_text, sizeof(app->status_text), msg);
    invalidate_dm_rect(app->hwnd, app->layout.status_bar_rect);
}

static void trigger_model_custom_thumb(DmAppState *app) {
    if (!app || app->view_mode != DM_VIEW_FOLDER || app->selected_vis_index < 0) return;
    char sel_path[DM_MAX_PATH] = "";
    int64_t mtime = 0, fsize = 0;
    size_t ent_idx = 0;
    DmMediaKind k = DM_MEDIA_UNKNOWN;
    EnterCriticalSection(&app->media_lock);
    if ((size_t)app->selected_vis_index < app->visible_count) {
        ent_idx = app->visible_indices[app->selected_vis_index];
        k = app->entries[ent_idx].kind;
        dm_copy_str(sel_path, sizeof(sel_path), app->entries[ent_idx].file_path);
        mtime = app->entries[ent_idx].mtime;
        fsize = app->entries[ent_idx].file_size;
    }
    LeaveCriticalSection(&app->media_lock);
    if (k != DM_MEDIA_MODEL || !sel_path[0]) return;

    wchar_t wpng[DM_MAX_PATH] = L"";
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = app->hwnd;
    ofn.lpstrFilter = L"PNG Images (*.png)\0*.png\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = wpng;
    ofn.nMaxFile = DM_MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&ofn)) return;

    char custom_png[DM_MAX_PATH] = "";
    wide_to_utf8(wpng, custom_png, sizeof(custom_png));
    DmDatabase *cdb = active_cache_db(app);
    char err[256] = "";
    if (!cdb || !dm_model_thumb_set_custom_png(cdb, sel_path, mtime, fsize, custom_png,
                                              app->settings.models_thumb_size_px, err, sizeof(err))) {
        snprintf(app->status_text, sizeof(app->status_text), "Custom 3D thumbnail error: %s",
                 err[0] ? err : "Cannot save .xpng override");
        invalidate_dm_rect(app->hwnd, app->layout.status_bar_rect);
        return;
    }

    uint8_t *bgra = NULL;
    int32_t mw = 0, mh = 0;
    bool is_ovr = false;
    if (dm_model_thumb_load_or_generate(cdb, &app->settings, sel_path, mtime, fsize, &bgra, &mw, &mh, &is_ovr) && bgra) {
        EnterCriticalSection(&app->media_lock);
        if (ent_idx < app->entry_count && strcmp(app->entries[ent_idx].file_path, sel_path) == 0) {
            free(app->entries[ent_idx].thumb_bgra);
            app->entries[ent_idx].thumb_bgra = bgra;
            bgra = NULL;
            app->entries[ent_idx].thumb_width = mw;
            app->entries[ent_idx].thumb_height = mh;
            app->entries[ent_idx].thumb_source = DM_THUMB_SRC_MODEL_CUSTOM;
            app->entries[ent_idx].custom_thumb_override = true;
            app->entries[ent_idx].thumb_ready = true;
        }
        LeaveCriticalSection(&app->media_lock);
        free(bgra);
    }
    snprintf(app->status_text, sizeof(app->status_text), "Saved custom .xpng thumbnail override.");
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static void trigger_model_reset_thumb(DmAppState *app) {
    if (!app || app->view_mode != DM_VIEW_FOLDER || app->selected_vis_index < 0) return;
    char sel_path[DM_MAX_PATH] = "";
    int64_t mtime = 0, fsize = 0;
    size_t ent_idx = 0;
    DmMediaKind k = DM_MEDIA_UNKNOWN;
    EnterCriticalSection(&app->media_lock);
    if ((size_t)app->selected_vis_index < app->visible_count) {
        ent_idx = app->visible_indices[app->selected_vis_index];
        k = app->entries[ent_idx].kind;
        dm_copy_str(sel_path, sizeof(sel_path), app->entries[ent_idx].file_path);
        mtime = app->entries[ent_idx].mtime;
        fsize = app->entries[ent_idx].file_size;
    }
    LeaveCriticalSection(&app->media_lock);
    if (k != DM_MEDIA_MODEL || !sel_path[0]) return;

    DmDatabase *cdb = active_cache_db(app);
    if (cdb) dm_model_thumb_reset_custom(cdb, sel_path);

    EnterCriticalSection(&app->media_lock);
    if (ent_idx < app->entry_count && strcmp(app->entries[ent_idx].file_path, sel_path) == 0) {
        free(app->entries[ent_idx].thumb_bgra);
        app->entries[ent_idx].thumb_bgra = NULL;
        app->entries[ent_idx].thumb_width = 0;
        app->entries[ent_idx].thumb_height = 0;
        app->entries[ent_idx].custom_thumb_override = false;
        app->entries[ent_idx].thumb_source = DM_THUMB_NONE;
        app->entries[ent_idx].thumb_ready = false;
        app->entries[ent_idx].thumb_failed = false;
    }
    LeaveCriticalSection(&app->media_lock);
    (void)mtime;
    (void)fsize;
    start_thumb_worker(app);
    snprintf(app->status_text, sizeof(app->status_text), "Reset 3D thumbnail override; regenerating...");
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static void ensure_selected_model_info_loaded(DmAppState *app) {
    if (!app || app->view_mode != DM_VIEW_FOLDER || app->selected_vis_index < 0) return;
    char sel_path[DM_MAX_PATH] = "";
    bool need_inspect = false;
    size_t ent_idx = 0;
    EnterCriticalSection(&app->media_lock);
    if ((size_t)app->selected_vis_index < app->visible_count) {
        ent_idx = app->visible_indices[app->selected_vis_index];
        if (app->entries[ent_idx].kind == DM_MEDIA_MODEL && !app->entries[ent_idx].model_info_loaded) {
            dm_copy_str(sel_path, sizeof(sel_path), app->entries[ent_idx].file_path);
            need_inspect = true;
        }
    }
    LeaveCriticalSection(&app->media_lock);
    if (!need_inspect || !sel_path[0]) return;

    DmModelSkeletonInfo sinfo;
    memset(&sinfo, 0, sizeof(sinfo));
    bool ok = dm_model_anim_inspect(sel_path, &sinfo);
    EnterCriticalSection(&app->media_lock);
    if (ent_idx < app->entry_count && strcmp(app->entries[ent_idx].file_path, sel_path) == 0) {
        app->entries[ent_idx].model_info_loaded = true;
        if (ok && sinfo.valid) {
            app->entries[ent_idx].model_has_mesh = sinfo.has_mesh || app->entries[ent_idx].model_has_mesh;
            app->entries[ent_idx].model_has_skeleton = sinfo.has_skeleton;
            app->entries[ent_idx].model_bone_count = sinfo.bone_count;
            app->entries[ent_idx].model_clip_count = sinfo.clip_count;
            if (!sinfo.has_mesh && !sinfo.has_skeleton && sinfo.error_reason[0] &&
                !app->entries[ent_idx].model_diag_msg[0]) {
                dm_copy_str(app->entries[ent_idx].model_diag_msg, sizeof(app->entries[ent_idx].model_diag_msg), sinfo.error_reason);
            }
        }
    }
    LeaveCriticalSection(&app->media_lock);
}

static void bake_model_action_pose_now(DmAppState *app, const char *path, int32_t clip_idx, int64_t time_ms) {
    if (!app || !path || !path[0]) return;
    int64_t mtime = 0, fsize = 0;
    size_t ent_idx = 0;
    bool found_ent = false;
    EnterCriticalSection(&app->media_lock);
    for (size_t i = 0; i < app->entry_count; ++i) {
        if (strcmp(app->entries[i].file_path, path) == 0) {
            ent_idx = i;
            mtime = app->entries[i].mtime;
            fsize = app->entries[i].file_size;
            found_ent = true;
            break;
        }
    }
    LeaveCriticalSection(&app->media_lock);
    if (!found_ent) return;

    DmDatabase *cdb = active_cache_db(app);
    uint8_t *bgra = NULL;
    int32_t mw = 0, mh = 0;
    bool is_ovr = false;
    DmModelDiagInfo diag;
    memset(&diag, 0, sizeof(diag));
    if (dm_model_thumb_load_or_generate_ex(
            cdb, &app->settings, path, mtime, fsize,
            DM_MODEL_RENDERER_BUILTIN,
            clip_idx >= 0 ? DM_MODEL_THUMB_ACTION_POSE : DM_MODEL_THUMB_SKELETON_REST,
            clip_idx >= 0 ? clip_idx : 0,
            time_ms,
            &bgra, &mw, &mh, &diag, &is_ovr) && bgra) {
        EnterCriticalSection(&app->media_lock);
        if (ent_idx < app->entry_count && strcmp(app->entries[ent_idx].file_path, path) == 0) {
            free(app->entries[ent_idx].thumb_bgra);
            app->entries[ent_idx].thumb_bgra = bgra;
            bgra = NULL;
            app->entries[ent_idx].thumb_width = mw;
            app->entries[ent_idx].thumb_height = mh;
            app->entries[ent_idx].thumb_source = is_ovr ? DM_THUMB_SRC_MODEL_CUSTOM : DM_THUMB_SRC_MODEL_AUTO;
            app->entries[ent_idx].thumb_ready = true;
            app->entries[ent_idx].thumb_failed = false;
        }
        LeaveCriticalSection(&app->media_lock);
        free(bgra);
        snprintf(app->status_text, sizeof(app->status_text),
                 "Baked static 3D pose thumbnail (.xpng) at %lld ms.", (long long)time_ms);
    } else {
        snprintf(app->status_text, sizeof(app->status_text),
                 "Pose bake failed: %s", diag.failure_reason[0] ? diag.failure_reason : "cannot evaluate pose");
    }
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static void bone_presenter_bake_cb(const char *path, int32_t clip_idx, int64_t time_ms, void *user_data) {
    bake_model_action_pose_now((DmAppState *)user_data, path, clip_idx, time_ms);
}

static void set_selected_model_renderer(DmAppState *app, DmModelRendererMode mode) {
    if (!app || app->view_mode != DM_VIEW_FOLDER || app->selected_vis_index < 0) return;
    bool changed = false;
    EnterCriticalSection(&app->media_lock);
    if ((size_t)app->selected_vis_index < app->visible_count) {
        DmMediaEntry *ent = &app->entries[app->visible_indices[app->selected_vis_index]];
        if (ent->kind == DM_MEDIA_MODEL) {
            ent->model_has_renderer_override = true;
            ent->model_renderer_override = mode;
            ent->custom_thumb_override = false;
            ent->thumb_ready = false;
            ent->thumb_failed = false;
            changed = true;
        }
    }
    LeaveCriticalSection(&app->media_lock);
    if (changed) {
        start_thumb_worker(app);
        snprintf(app->status_text, sizeof(app->status_text),
                 "3D renderer set to %s; regenerating thumbnail...",
                 mode == DM_MODEL_RENDERER_BLENDER ? "Blender" : "Built-in");
        InvalidateRect(app->hwnd, NULL, FALSE);
    }
}

static void toggle_selected_model_animation(DmAppState *app) {
    if (!app || app->view_mode != DM_VIEW_FOLDER || app->selected_vis_index < 0) return;
    EnterCriticalSection(&app->media_lock);
    if ((size_t)app->selected_vis_index < app->visible_count) {
        DmMediaEntry *ent = &app->entries[app->visible_indices[app->selected_vis_index]];
        if (ent->kind == DM_MEDIA_MODEL) {
            ent->model_animation_enabled = !ent->model_animation_enabled;
        }
    }
    LeaveCriticalSection(&app->media_lock);
    invalidate_dm_rect(app->hwnd, app->layout.inspector_rect);
}

static void pick_selected_model_clip(DmAppState *app) {
    if (!app || app->view_mode != DM_VIEW_FOLDER || app->selected_vis_index < 0) return;
    char sel_path[DM_MAX_PATH] = "";
    int32_t cur_clip = 0;
    size_t ent_idx = 0;
    EnterCriticalSection(&app->media_lock);
    if ((size_t)app->selected_vis_index < app->visible_count) {
        ent_idx = app->visible_indices[app->selected_vis_index];
        dm_copy_str(sel_path, sizeof(sel_path), app->entries[ent_idx].file_path);
        cur_clip = app->entries[ent_idx].model_active_clip;
    }
    LeaveCriticalSection(&app->media_lock);
    if (!sel_path[0]) return;

    DmModelSkeletonInfo sinfo;
    memset(&sinfo, 0, sizeof(sinfo));
    if (!dm_model_anim_inspect(sel_path, &sinfo) || sinfo.clip_count == 0) return;

    HMENU m = CreatePopupMenu();
    for (uint32_t ci = 0; ci < sinfo.clip_count && ci < 64u; ++ci) {
        wchar_t lbl[128], wcn[96];
        utf8_to_wide(sinfo.clips[ci].name, wcn, 96);
        _snwprintf(lbl, 128, L"%u. %ls (%lld ms)", ci + 1, wcn, (long long)sinfo.clips[ci].duration_ms);
        AppendMenuW(m, MF_STRING | ((int32_t)ci == cur_clip ? MF_CHECKED : 0), 9200u + ci, lbl);
    }
    POINT pt = { app->insp_mdl_clip_rect.left, app->insp_mdl_clip_rect.top };
    ClientToScreen(app->hwnd, &pt);
    UINT picked = (UINT)TrackPopupMenu(m, TPM_LEFTALIGN | TPM_BOTTOMALIGN | TPM_RETURNCMD, pt.x, pt.y, 0, app->hwnd, NULL);
    DestroyMenu(m);
    if (picked >= 9200u && (picked - 9200u) < sinfo.clip_count) {
        EnterCriticalSection(&app->media_lock);
        if (ent_idx < app->entry_count && strcmp(app->entries[ent_idx].file_path, sel_path) == 0) {
            app->entries[ent_idx].model_active_clip = (int32_t)(picked - 9200u);
        }
        LeaveCriticalSection(&app->media_lock);
        invalidate_dm_rect(app->hwnd, app->layout.inspector_rect);
    }
}

static void trigger_selected_model_bake_pose(DmAppState *app) {
    if (!app || app->view_mode != DM_VIEW_FOLDER || app->selected_vis_index < 0) return;
    char sel_path[DM_MAX_PATH] = "";
    int32_t clip_idx = 0;
    EnterCriticalSection(&app->media_lock);
    if ((size_t)app->selected_vis_index < app->visible_count) {
        const DmMediaEntry *ent = &app->entries[app->visible_indices[app->selected_vis_index]];
        dm_copy_str(sel_path, sizeof(sel_path), ent->file_path);
        clip_idx = ent->model_active_clip;
    }
    LeaveCriticalSection(&app->media_lock);
    if (!sel_path[0]) return;
    DmModelSkeletonInfo sinfo;
    memset(&sinfo, 0, sizeof(sinfo));
    int64_t mid_ms = 0;
    if (dm_model_anim_inspect(sel_path, &sinfo) && sinfo.clip_count > 0) {
        if (clip_idx < 0 || (uint32_t)clip_idx >= sinfo.clip_count) clip_idx = 0;
        mid_ms = sinfo.clips[clip_idx].duration_ms / 2;
    } else {
        clip_idx = -1;
    }
    bake_model_action_pose_now(app, sel_path, clip_idx, mid_ms);
}

static void open_selected_model_bone_presenter(DmAppState *app) {
    if (!app || app->view_mode != DM_VIEW_FOLDER || app->selected_vis_index < 0) return;
    char sel_path[DM_MAX_PATH] = "";
    int32_t clip_idx = 0;
    EnterCriticalSection(&app->media_lock);
    if ((size_t)app->selected_vis_index < app->visible_count) {
        const DmMediaEntry *ent = &app->entries[app->visible_indices[app->selected_vis_index]];
        if (ent->kind == DM_MEDIA_MODEL) {
            dm_copy_str(sel_path, sizeof(sel_path), ent->file_path);
            clip_idx = ent->model_active_clip;
        }
    }
    LeaveCriticalSection(&app->media_lock);
    if (!sel_path[0]) return;

    DmBonePresenterHost bh;
    memset(&bh, 0, sizeof(bh));
    bh.owner = app->hwnd;
    bh.hinstance = GetModuleHandleW(NULL);
    bh.settings = &app->settings;
    bh.model_path = sel_path;
    bh.initial_clip_index = clip_idx;
    bh.on_bake_pose = bone_presenter_bake_cb;
    bh.user_data = app;
    dm_bone_presenter_open_modal(&bh);
}

static void open_selected_model_full_preview(DmAppState *app) {
    if (!app || app->view_mode != DM_VIEW_FOLDER || app->selected_vis_index < 0) return;
    char sel_path[DM_MAX_PATH] = "";
    int32_t clip_idx = 0;
    EnterCriticalSection(&app->media_lock);
    if ((size_t)app->selected_vis_index < app->visible_count) {
        const DmMediaEntry *ent = &app->entries[app->visible_indices[app->selected_vis_index]];
        if (ent->kind == DM_MEDIA_MODEL) {
            dm_copy_str(sel_path, sizeof(sel_path), ent->file_path);
            clip_idx = ent->model_active_clip;
        }
    }
    LeaveCriticalSection(&app->media_lock);
    if (!sel_path[0]) return;

    DmBonePresenterHost bh;
    memset(&bh, 0, sizeof(bh));
    bh.owner = app->hwnd;
    bh.hinstance = GetModuleHandleW(NULL);
    bh.settings = &app->settings;
    bh.model_path = sel_path;
    bh.initial_clip_index = clip_idx;
    bh.on_bake_pose = bone_presenter_bake_cb;
    bh.user_data = app;
    char msg[256] = "";
    dm_launch_full_model_preview(&bh, msg, sizeof(msg));
    if (msg[0]) {
        dm_copy_str(app->status_text, sizeof(app->status_text), msg);
        invalidate_dm_rect(app->hwnd, app->layout.status_bar_rect);
    }
}

static bool build_sequence_plan_from_gallery(DmAppState *app, DmSeqPlan *out_plan) {
    if (!app || !out_plan || app->view_mode != DM_VIEW_FOLDER) return false;
    bool ok = false;
    EnterCriticalSection(&app->media_lock);
    size_t *sel = (size_t *)calloc(app->visible_count > 0 ? app->visible_count : 1, sizeof(size_t));
    size_t n = 0;
    if (sel) {
        for (size_t v = 0; v < app->visible_count; ++v) {
            size_t eidx = app->visible_indices[v];
            if (app->entries[eidx].selected && dm_is_still_image_kind(app->entries[eidx].kind)) {
                sel[n++] = eidx;
            }
        }
        if (n >= 2) {
            ok = dm_seq_build_plan_from_selection(app->entries, app->entry_count, sel, n, false, out_plan);
        } else if (app->selected_vis_index >= 0 && (size_t)app->selected_vis_index < app->visible_count) {
            size_t sidx = app->visible_indices[app->selected_vis_index];
            ok = dm_seq_build_plan_from_selection(app->entries, app->entry_count, &sidx, 1, false, out_plan);
        }
        free(sel);
    }
    LeaveCriticalSection(&app->media_lock);
    return ok;
}

static void trigger_render_sequence(DmAppState *app) {
    DmSeqPlan plan;
    if (!build_sequence_plan_from_gallery(app, &plan)) {
        snprintf(app->status_text, sizeof(app->status_text), "Select a numbered image sequence or 2+ still images to render a video.");
        invalidate_dm_rect(app->hwnd, app->layout.status_bar_rect);
        return;
    }
    DmDatabase *cdb = active_cache_db(app);
    dm_seq_export_open_dialog(app->hwnd, app->hinstance, cdb ? cdb : app->db, &app->settings, &plan);
    dm_seq_plan_free(&plan);
}

/* OLE Inbound Drop Target & File Transfer Conflict UI */
typedef struct DmConflictDlgState {
    DmTransferConflictPrompt *prompt;
    DmSettings settings;
    DmThemePalette pal;
    HBRUSH brush_bg;
    HBRUSH brush_btn;
    HFONT font_ui;
    HWND chk_apply_all;
    bool done;
} DmConflictDlgState;

static LRESULT CALLBACK transfer_conflict_wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    DmConflictDlgState *st = (DmConflictDlgState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
        case WM_CREATE: {
            CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
            st = (DmConflictDlgState *)cs->lpCreateParams;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);
            dm_theme_apply_window_chrome(hwnd, &st->settings, &st->pal, true, true, NULL);

            wchar_t leaf[DM_MAX_PATH] = L"";
            char utf8_leaf[DM_MAX_PATH] = "";
            dm_path_basename(st->prompt->dst_path, utf8_leaf, sizeof(utf8_leaf));
            utf8_to_wide(utf8_leaf, leaf, DM_MAX_PATH);

            wchar_t body[768];
            _snwprintf_s(
                body, sizeof(body) / sizeof(body[0]), _TRUNCATE,
                L"Destination already contains %ls:\n\n%ls\n\nChoose how to resolve this conflict:",
                st->prompt->is_dir ? L"a folder named" : L"a file named",
                leaf);

            HWND lbl = CreateWindowExW(0, L"STATIC", body, WS_CHILD | WS_VISIBLE | SS_LEFT,
                                       16, 14, 400, 74, hwnd, NULL, cs->hInstance, NULL);
            st->chk_apply_all = CreateWindowExW(0, L"BUTTON", L"Apply choice to all remaining conflicts",
                                                WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | WS_TABSTOP,
                                                16, 94, 340, 22, hwnd, (HMENU)201, cs->hInstance, NULL);
            HWND b1 = CreateWindowExW(0, L"BUTTON", L"Overwrite", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP,
                                      16, 128, 92, 28, hwnd, (HMENU)101, cs->hInstance, NULL);
            HWND b2 = CreateWindowExW(0, L"BUTTON", L"Auto-Rename", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON | WS_TABSTOP,
                                      116, 128, 102, 28, hwnd, (HMENU)102, cs->hInstance, NULL);
            HWND b3 = CreateWindowExW(0, L"BUTTON", L"Skip", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP,
                                      226, 128, 90, 28, hwnd, (HMENU)103, cs->hInstance, NULL);
            HWND b4 = CreateWindowExW(0, L"BUTTON", L"Cancel", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP,
                                      324, 128, 92, 28, hwnd, (HMENU)104, cs->hInstance, NULL);
            HWND ctrls[] = { lbl, st->chk_apply_all, b1, b2, b3, b4 };
            for (size_t i = 0; i < sizeof(ctrls) / sizeof(ctrls[0]); ++i) {
                if (ctrls[i] && st->font_ui) {
                    SendMessageW(ctrls[i], WM_SETFONT, (WPARAM)st->font_ui, TRUE);
                }
            }
            return 0;
        }
        case WM_ACTIVATE:
            if (st) {
                dm_theme_apply_window_chrome(hwnd, &st->settings, &st->pal, true, (LOWORD(wParam) != WA_INACTIVE), NULL);
            }
            return 0;
        case WM_ERASEBKGND:
            if (st && st->brush_bg) {
                RECT rc;
                GetClientRect(hwnd, &rc);
                FillRect((HDC)wParam, &rc, st->brush_bg);
                return 1;
            }
            break;
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
            if (st && st->brush_bg) {
                HDC hdc = (HDC)wParam;
                SetTextColor(hdc, (COLORREF)dm_rgb_to_colorref(st->pal.text_primary));
                SetBkColor(hdc, (COLORREF)dm_rgb_to_colorref(st->pal.window_bg));
                SetBkMode(hdc, TRANSPARENT);
                return (LRESULT)st->brush_bg;
            }
            break;
        case WM_COMMAND: {
            if (!st) break;
            WORD id = LOWORD(wParam);
            bool all = (st->chk_apply_all && SendMessageW(st->chk_apply_all, BM_GETCHECK, 0, 0) == BST_CHECKED);
            if (id == 101) {
                st->prompt->choice = DM_CONFLICT_OVERWRITE;
                st->prompt->apply_all = all;
                st->done = true;
                DestroyWindow(hwnd);
                return 0;
            } else if (id == 102) {
                st->prompt->choice = DM_CONFLICT_RENAME;
                st->prompt->apply_all = all;
                st->done = true;
                DestroyWindow(hwnd);
                return 0;
            } else if (id == 103) {
                st->prompt->choice = DM_CONFLICT_SKIP;
                st->prompt->apply_all = all;
                st->done = true;
                DestroyWindow(hwnd);
                return 0;
            } else if (id == 104 || id == IDCANCEL) {
                st->prompt->choice = DM_CONFLICT_CANCEL;
                st->prompt->apply_all = false;
                st->done = true;
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            if (st) {
                st->prompt->choice = DM_CONFLICT_CANCEL;
                st->done = true;
            }
            DestroyWindow(hwnd);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void show_transfer_conflict_modal(DmAppState *app, DmTransferConflictPrompt *prompt) {
    if (!app || !prompt) return;
    static const wchar_t *kCls = L"DmTransferConflictModalCls";
    static bool reg = false;
    if (!reg) {
        WNDCLASSEXW wc;
        memset(&wc, 0, sizeof(wc));
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = transfer_conflict_wnd_proc;
        wc.hInstance = app->hinstance;
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = NULL;
        wc.lpszClassName = kCls;
        if (RegisterClassExW(&wc)) reg = true;
    }

    DmConflictDlgState st;
    memset(&st, 0, sizeof(st));
    st.prompt = prompt;
    st.settings = app->settings;
    st.pal = app->theme_pal;
    st.brush_bg = CreateSolidBrush((COLORREF)dm_rgb_to_colorref(st.pal.window_bg));
    st.brush_btn = CreateSolidBrush((COLORREF)dm_rgb_to_colorref(st.pal.surface_2));
    st.font_ui = app->font_ui;

    RECT wr;
    GetWindowRect(app->hwnd, &wr);
    int w = 448, h = 204;
    int x = wr.left + ((wr.right - wr.left) - w) / 2;
    int y = wr.top + ((wr.bottom - wr.top) - h) / 2;

    EnableWindow(app->hwnd, FALSE);
    HWND dlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME, kCls, L"File Transfer Conflict",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        x, y, w, h, app->hwnd, NULL, app->hinstance, &st);
    if (!dlg) {
        EnableWindow(app->hwnd, TRUE);
        if (st.brush_bg) DeleteObject(st.brush_bg);
        if (st.brush_btn) DeleteObject(st.brush_btn);
        prompt->choice = DM_CONFLICT_RENAME;
        return;
    }

    MSG m;
    while (!st.done && IsWindow(dlg) && GetMessageW(&m, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(dlg, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    if (st.brush_bg) DeleteObject(st.brush_bg);
    if (st.brush_btn) DeleteObject(st.brush_btn);
    EnableWindow(app->hwnd, TRUE);
    SetForegroundWindow(app->hwnd);
}

static void drop_context_resolve_cb(
    void *user_data,
    POINT client_pt,
    DWORD key_state,
    DWORD source_ok_effects,
    DmDropContext *out_ctx) {
    DmAppState *app = (DmAppState *)user_data;
    if (!app || !out_ctx) return;

    out_ctx->source_allows_copy = (source_ok_effects & DROPEFFECT_COPY) != 0 || source_ok_effects == 0;
    out_ctx->source_allows_move = (source_ok_effects & DROPEFFECT_MOVE) != 0;
    out_ctx->shift_move_requested = ((key_state & MK_SHIFT) != 0) && ((key_state & MK_CONTROL) == 0);
    out_ctx->nav_gesture = (key_state & MK_ALT) != 0;

    if (dm_ui_rect_contains(app->layout.location_bar, client_pt.x, client_pt.y)) {
        out_ctx->zone = DM_DROP_ZONE_LOCATION;
        out_ctx->nav_gesture = true;
        return;
    }
    if (app->layout.nav_visible && dm_ui_rect_contains(app->layout.nav_rect, client_pt.x, client_pt.y)) {
        int row_h = dm_ui_scale_px(26, (int32_t)app->dpi, app->settings.ui_scale_pct);
        int idx = (client_pt.y - (app->layout.nav_rect.top + 6) + app->tree_scroll_y) / row_h;
        if (idx >= 0 && (size_t)idx < app->tree_count) {
            const DmTreeRow *r = &app->tree_rows[idx];
            if (r->is_bookmark) {
                out_ctx->zone = DM_DROP_ZONE_BOOKMARKS;
                return;
            }
            if (!r->is_section && r->full_path[0] &&
                strcmp(r->full_path, "__HOME__") != 0 &&
                strcmp(r->full_path, "__WINDOWS_QUICK_ACCESS__") != 0 &&
                strcmp(r->full_path, "__WINDOWS_PLACES__") != 0 &&
                strcmp(r->full_path, "__PINNED_FOLDERS__") != 0) {
                out_ctx->zone = DM_DROP_ZONE_TREE;
                out_ctx->dest_is_folder = true;
                dm_copy_str(out_ctx->dest_folder, sizeof(out_ctx->dest_folder), r->full_path);
                return;
            }
        }
        out_ctx->zone = DM_DROP_ZONE_TREE;
        return;
    }
    if (app->view_mode == DM_VIEW_HOME && dm_ui_rect_contains(app->layout.gallery_rect, client_pt.x, client_pt.y)) {
        out_ctx->zone = DM_DROP_ZONE_BOOKMARKS;
        out_ctx->is_home_bookmarks_view = true;
        return;
    }
    if (app->layout.inspector_visible && dm_ui_rect_contains(app->layout.inspector_rect, client_pt.x, client_pt.y)) {
        out_ctx->zone = DM_DROP_ZONE_INSPECTOR;
        if (app->view_mode == DM_VIEW_FOLDER && app->selected_vis_index >= 0) {
            EnterCriticalSection(&app->media_lock);
            if ((size_t)app->selected_vis_index < app->visible_count) {
                const DmMediaEntry *ent = &app->entries[app->visible_indices[app->selected_vis_index]];
                if (ent->kind == DM_MEDIA_FOLDER) {
                    out_ctx->dest_is_folder = true;
                    dm_copy_str(out_ctx->dest_folder, sizeof(out_ctx->dest_folder), ent->file_path);
                }
            }
            LeaveCriticalSection(&app->media_lock);
        }
        return;
    }
    if (dm_ui_rect_contains(app->layout.gallery_rect, client_pt.x, client_pt.y)) {
        out_ctx->zone = DM_DROP_ZONE_GALLERY;
        if (app->view_mode == DM_VIEW_FOLDER && app->active_folder[0]) {
            out_ctx->dest_is_folder = true;
            dm_copy_str(out_ctx->dest_folder, sizeof(out_ctx->dest_folder), app->active_folder);
            int ci = dm_ui_hit_test_card(&app->layout, app->visible_count, client_pt.x, client_pt.y);
            if (ci >= 0 && (size_t)ci < app->visible_count) {
                EnterCriticalSection(&app->media_lock);
                const DmMediaEntry *ent = &app->entries[app->visible_indices[ci]];
                if (ent->kind == DM_MEDIA_FOLDER) {
                    dm_copy_str(out_ctx->dest_folder, sizeof(out_ctx->dest_folder), ent->file_path);
                }
                LeaveCriticalSection(&app->media_lock);
            }
        }
        return;
    }
    out_ctx->zone = DM_DROP_ZONE_NONE;
}

static void drop_feedback_cb(void *user_data, DmDropTargetZone zone, const DmDropPlan *opt_plan, bool active) {
    DmAppState *app = (DmAppState *)user_data;
    if (!app || !app->hwnd) return;
    bool next_valid = active && opt_plan && opt_plan->action != DM_DROP_ACTION_REJECTED && opt_plan->action != DM_DROP_ACTION_NONE;
    if (app->active_drop_zone == zone && app->active_drop_valid == next_valid) {
        return;
    }
    app->active_drop_zone = zone;
    app->active_drop_valid = next_valid;
    if (opt_plan) {
        dm_drop_plan_clone(&app->active_drop_plan, opt_plan);
        if (active && opt_plan->status_note[0]) {
            dm_copy_str(app->status_text, sizeof(app->status_text), opt_plan->status_note);
        }
    } else if (!active) {
        dm_drop_plan_free(&app->active_drop_plan);
    }
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static void drop_commit_cb(void *user_data, const DmDropPlan *plan) {
    DmAppState *app = (DmAppState *)user_data;
    if (!app || !plan) return;
    app->active_drop_zone = DM_DROP_ZONE_NONE;
    app->active_drop_valid = false;
    dm_drop_plan_free(&app->active_drop_plan);

    if (plan->action == DM_DROP_ACTION_ADD_BOOKMARKS) {
        for (size_t i = 0; i < plan->select_count; ++i) {
            dm_db_add_bookmark(app->db, plan->select_paths[i], NULL);
        }
        reload_bookmarks(app);
        rebuild_tree(app);
        recompute_layout(app);
        snprintf(app->status_text, sizeof(app->status_text), "Added %zu folder bookmark(s).", plan->select_count);
        InvalidateRect(app->hwnd, NULL, FALSE);
    } else if (plan->action == DM_DROP_ACTION_NAV_FOLDER && plan->target_folder[0]) {
        open_folder(app, plan->target_folder, true);
    } else if (plan->action == DM_DROP_ACTION_OPEN_FILE_AND_SELECT && plan->target_folder[0]) {
        open_folder(app, plan->target_folder, true);
        select_paths_after_open(app, plan->select_paths, plan->select_count);
    } else if ((plan->action == DM_DROP_ACTION_COPY_FILES || plan->action == DM_DROP_ACTION_MOVE_FILES) &&
               plan->select_count > 0 && plan->target_folder[0]) {
        if (app->transfer_active) {
            snprintf(app->status_text, sizeof(app->status_text), "Another file transfer is already in progress.");
            InvalidateRect(app->hwnd, NULL, FALSE);
            return;
        }
        if (app->transfer_session) {
            dm_transfer_session_free(app->transfer_session);
            app->transfer_session = NULL;
        }
        memset(&app->transfer_progress, 0, sizeof(app->transfer_progress));
        app->transfer_progress.items_total = plan->select_count;
        app->transfer_progress.is_move = (plan->action == DM_DROP_ACTION_MOVE_FILES);
        dm_copy_str(app->transfer_progress.dest_folder, sizeof(app->transfer_progress.dest_folder), plan->target_folder);
        if (dm_transfer_start_async(
                app->hwnd,
                WM_DM_TRANSFER_PROGRESS,
                WM_DM_TRANSFER_CONFLICT,
                WM_DM_TRANSFER_DONE,
                plan,
                &app->transfer_session)) {
            app->transfer_active = true;
            snprintf(app->status_text, sizeof(app->status_text), "%s %zu item(s)...",
                     app->transfer_progress.is_move ? "Moving" : "Copying", plan->select_count);
            InvalidateRect(app->hwnd, NULL, FALSE);
        }
    }
}

/* ============================================================================
 * Command Execution & Menus
 * ========================================================================== */

static void show_sort_menu(DmAppState *app, int x, int y) {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING | (app->settings.sort_by == DM_SORT_NAME ? MF_CHECKED : 0), IDM_SORT_NAME, L"Name");
    AppendMenuW(m, MF_STRING | (app->settings.sort_by == DM_SORT_TYPE ? MF_CHECKED : 0), IDM_SORT_TYPE, L"Type");
    AppendMenuW(m, MF_STRING | (app->settings.sort_by == DM_SORT_DATE ? MF_CHECKED : 0), IDM_SORT_DATE, L"Date Modified");
    AppendMenuW(m, MF_STRING | (app->settings.sort_by == DM_SORT_SIZE ? MF_CHECKED : 0), IDM_SORT_SIZE, L"Size");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING | (app->settings.sort_asc ? MF_CHECKED : 0), IDM_SORT_ASC, L"Ascending");
    AppendMenuW(m, MF_STRING | (!app->settings.sort_asc ? MF_CHECKED : 0), IDM_SORT_DESC, L"Descending");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING | (app->settings.folders_first ? MF_CHECKED : 0), IDM_SORT_FOLDERS_FIRST, L"Folders First");

    POINT pt = { x, y };
    ClientToScreen(app->hwnd, &pt);
    TrackPopupMenu(m, TPM_LEFTALIGN | TPM_TOPALIGN, pt.x, pt.y, 0, app->hwnd, NULL);
    DestroyMenu(m);
}

static void show_filter_menu(DmAppState *app, int x, int y) {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING | (app->filter_kind == DM_MEDIA_UNKNOWN ? MF_CHECKED : 0), IDM_FILTER_ALL, L"All Supported");
    AppendMenuW(m, MF_STRING | (app->filter_kind == DM_MEDIA_VIDEO ? MF_CHECKED : 0), IDM_FILTER_VIDEO, L"Video Only");
    AppendMenuW(m, MF_STRING | (app->filter_kind == DM_MEDIA_AUDIO ? MF_CHECKED : 0), IDM_FILTER_AUDIO, L"Audio Only");
    AppendMenuW(m, MF_STRING | (app->filter_kind == DM_MEDIA_GIF ? MF_CHECKED : 0), IDM_FILTER_GIF, L"GIF Only");
    AppendMenuW(m, MF_STRING | (app->filter_kind == DM_MEDIA_WEBP ? MF_CHECKED : 0), IDM_FILTER_WEBP, L"WebP Only");
    AppendMenuW(m, MF_STRING | (app->filter_kind == DM_MEDIA_APNG ? MF_CHECKED : 0), IDM_FILTER_APNG, L"APNG Only");
    AppendMenuW(m, MF_STRING | (app->filter_kind == DM_MEDIA_PNG ? MF_CHECKED : 0), IDM_FILTER_PNG, L"Still PNG Only");
    AppendMenuW(m, MF_STRING | (app->filter_kind == DM_MEDIA_JPEG ? MF_CHECKED : 0), IDM_FILTER_JPEG, L"JPEG Only");
    AppendMenuW(m, MF_STRING | (app->filter_kind == DM_MEDIA_BMP ? MF_CHECKED : 0), IDM_FILTER_BMP, L"BMP Only");
    AppendMenuW(m, MF_STRING | (app->filter_kind == DM_MEDIA_TIFF ? MF_CHECKED : 0), IDM_FILTER_TIFF, L"TIFF Only");
    AppendMenuW(m, MF_STRING | (app->filter_kind == DM_MEDIA_MODEL ? MF_CHECKED : 0), IDM_FILTER_MODEL, L"3D Models Only");
    AppendMenuW(m, MF_STRING | (app->filter_kind == DM_MEDIA_OTHER ? MF_CHECKED : 0), IDM_FILTER_OTHER, L"Other Files Only");
    AppendMenuW(m, MF_STRING | (app->filter_kind == DM_MEDIA_FOLDER ? MF_CHECKED : 0), IDM_FILTER_FOLDER, L"Folders Only");

    POINT pt = { x, y };
    ClientToScreen(app->hwnd, &pt);
    TrackPopupMenu(m, TPM_LEFTALIGN | TPM_TOPALIGN, pt.x, pt.y, 0, app->hwnd, NULL);
    DestroyMenu(m);
}

static void show_tile_menu(DmAppState *app, int x, int y) {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING | (app->settings.tile_size == DM_TILE_SMALL ? MF_CHECKED : 0), IDM_TILE_SMALL, L"Small Tiles");
    AppendMenuW(m, MF_STRING | (app->settings.tile_size == DM_TILE_MEDIUM ? MF_CHECKED : 0), IDM_TILE_MEDIUM, L"Medium Tiles");
    AppendMenuW(m, MF_STRING | (app->settings.tile_size == DM_TILE_LARGE ? MF_CHECKED : 0), IDM_TILE_LARGE, L"Large Tiles");
    AppendMenuW(m, MF_STRING | (app->settings.tile_size == DM_TILE_AUTO ? MF_CHECKED : 0), IDM_TILE_AUTO, L"Auto Tiles");

    POINT pt = { x, y };
    ClientToScreen(app->hwnd, &pt);
    TrackPopupMenu(m, TPM_LEFTALIGN | TPM_TOPALIGN, pt.x, pt.y, 0, app->hwnd, NULL);
    DestroyMenu(m);
}

static bool pick_folder_dialog(HWND owner, char *out_path, size_t out_cap) {
    BROWSEINFOW bi;
    memset(&bi, 0, sizeof(bi));
    bi.hwndOwner = owner;
    bi.lpszTitle = L"Select project folder to bookmark in Dynamic Media";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_USENEWUI;
    LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return false;
    wchar_t wpath[DM_MAX_PATH];
    BOOL ok = SHGetPathFromIDListW(pidl, wpath);
    CoTaskMemFree(pidl);
    if (!ok) return false;
    wide_to_utf8(wpath, out_path, (int)out_cap);
    return out_path[0] != '\0';
}

static void execute_command(DmAppState *app, DmCommandId cmd, int anchor_x, int anchor_y) {
    switch (cmd) {
        case DM_CMD_BACK: {
            char target[DM_MAX_PATH];
            if (dm_nav_history_back(&app->nav_history, target, sizeof(target))) {
                if (strcmp(target, "__HOME__") == 0) go_home(app);
                else open_folder(app, target, false);
            }
            break;
        }
        case DM_CMD_FORWARD: {
            char target[DM_MAX_PATH];
            if (dm_nav_history_forward(&app->nav_history, target, sizeof(target))) {
                if (strcmp(target, "__HOME__") == 0) go_home(app);
                else open_folder(app, target, false);
            }
            break;
        }
        case DM_CMD_UP: {
            if (app->view_mode == DM_VIEW_FOLDER && app->active_folder[0]) {
                char parent[DM_MAX_PATH];
                if (dm_path_parent(app->active_folder, parent, sizeof(parent))) {
                    open_folder(app, parent, true);
                } else {
                    navigate_home(app, true);
                }
            }
            break;
        }
        case DM_CMD_HOME:
            navigate_home(app, true);
            break;
        case DM_CMD_BOOKMARK: {
            if (app->view_mode == DM_VIEW_FOLDER && app->active_folder[0]) {
                if (is_folder_bookmarked(app, app->active_folder)) {
                    if (!app->settings.confirm_remove_bookmark ||
                        MessageBoxW(app->hwnd, L"Remove current folder from bookmarks?", L"Remove Bookmark", MB_YESNO | MB_ICONQUESTION) == IDYES) {
                        dm_db_remove_bookmark(app->db, app->active_folder);
                        reload_bookmarks(app);
                        rebuild_tree(app);
                    }
                } else {
                    dm_db_add_bookmark(app->db, app->active_folder, NULL);
                    reload_bookmarks(app);
                    rebuild_tree(app);
                }
                InvalidateRect(app->hwnd, NULL, FALSE);
            } else {
                char picked[DM_MAX_PATH];
                if (pick_folder_dialog(app->hwnd, picked, sizeof(picked))) {
                    dm_db_add_bookmark(app->db, picked, NULL);
                    reload_bookmarks(app);
                    open_folder(app, picked, true);
                }
            }
            break;
        }
        case DM_CMD_REFRESH:
            if (app->view_mode == DM_VIEW_FOLDER && app->active_folder[0]) {
                open_folder(app, app->active_folder, false);
            } else {
                reload_bookmarks(app);
                rebuild_tree(app);
                InvalidateRect(app->hwnd, NULL, FALSE);
            }
            break;
        case DM_CMD_SORT:
            show_sort_menu(app, anchor_x, anchor_y);
            break;
        case DM_CMD_FILTER:
            show_filter_menu(app, anchor_x, anchor_y);
            break;
        case DM_CMD_TILE_SIZE:
            show_tile_menu(app, anchor_x, anchor_y);
            break;
        case DM_CMD_TOGGLE_NAV:
            app->settings.show_nav_pane = !app->settings.show_nav_pane;
            dm_settings_save_store(&app->settings, db_set_cb, app->db);
            recompute_layout(app);
            pump_visible_previews(app);
            InvalidateRect(app->hwnd, NULL, FALSE);
            break;
        case DM_CMD_TOGGLE_INSPECTOR:
            app->settings.show_inspector_pane = !app->settings.show_inspector_pane;
            dm_settings_save_store(&app->settings, db_set_cb, app->db);
            recompute_layout(app);
            pump_visible_previews(app);
            request_selected_still_decode(app);
            InvalidateRect(app->hwnd, NULL, FALSE);
            break;
        case DM_CMD_QUICKLOOK:
            trigger_quicklook_selected(app);
            break;
        case DM_CMD_BROWSE_LOCATION:
            trigger_browse_location(app);
            break;
        case DM_CMD_DJV:
            trigger_djv_selected(app);
            break;
        case DM_CMD_EVERYTHING:
            trigger_everything_search(app);
            break;
        case DM_CMD_CUSTOMIZE_TOOLBAR: {
            DmDialogsHost h = build_dialogs_host(app);
            dm_dialogs_open_toolbar_customizer(&h);
            break;
        }
        case DM_CMD_SETTINGS: {
            DmDialogsHost h = build_dialogs_host(app);
            dm_dialogs_open_settings(&h, DM_SCAT_GENERAL);
            break;
        }
        default:
            break;
    }
}

/* ============================================================================
 * Back-Buffered GDI Painting using Semantic Theme Tokens & Vector Icons
 * ========================================================================== */

static void blit_bgra_fit(HDC hdc, const uint8_t *bgra, int32_t w, int32_t h, RECT box, uint32_t backdrop_rgb) {
    if (!bgra || w <= 0 || h <= 0) return;
    int bw = box.right - box.left;
    int bh = box.bottom - box.top;
    if (bw <= 2 || bh <= 2) return;

    double sx = (double)bw / (double)w;
    double sy = (double)bh / (double)h;
    double scale = sx < sy ? sx : sy;
    int dw = (int)(w * scale);
    int dh = (int)(h * scale);
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;
    int dx = box.left + (bw - dw) / 2;
    int dy = box.top + (bh - dh) / 2;

    uint8_t *comp = dm_composite_bgra_over_rgb(bgra, w, h, backdrop_rgb);
    const uint8_t *pixels = comp ? comp : bgra;

    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    SetStretchBltMode(hdc, HALFTONE);
    StretchDIBits(hdc, dx, dy, dw, dh, 0, 0, w, h, pixels, &bmi, DIB_RGB_COLORS, SRCCOPY);
    free(comp);
}

static void fill_solid(HDC hdc, DmRect r, COLORREF col) {
    RECT wr = to_win_rect(r);
    HBRUSH br = CreateSolidBrush(col);
    FillRect(hdc, &wr, br);
    DeleteObject(br);
}

static void fill_chrome_surface(HDC hdc, const DmAppState *app, DmRect r, HBRUSH solid_brush, uint32_t tint_rgb) {
    RECT wr = to_win_rect(r);
    if (app->material_applied && app->settings.material_enabled &&
        (app->settings.material_scope == DM_MAT_SCOPE_CHROME ||
         app->settings.material_scope == DM_MAT_SCOPE_PANELS ||
         r.top < app->layout.location_bar.bottom)) {
        FillRect(hdc, &wr, solid_brush);
        dm_theme_paint_tinted_rect(hdc, wr, tint_rgb, app->settings.material_tint_opacity_pct);
    } else {
        FillRect(hdc, &wr, solid_brush);
    }
}

static void draw_frame_rect(HDC hdc, DmRect r, COLORREF border, int thickness) {
    HPEN pen = CreatePen(PS_SOLID, thickness, border);
    HPEN old_p = (HPEN)SelectObject(hdc, pen);
    HBRUSH old_b = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, r.left, r.top, r.right, r.bottom);
    SelectObject(hdc, old_b);
    SelectObject(hdc, old_p);
    DeleteObject(pen);
}

static void draw_rounded_panel_button(HDC hdc, DmRect r, COLORREF fill, COLORREF border) {
    RECT rc = to_win_rect(r);
    InflateRect(&rc, -2, -2);
    if (rc.right <= rc.left || rc.bottom <= rc.top) return;
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HBRUSH brush = CreateSolidBrush(fill);
    HGDIOBJ old_pen = SelectObject(hdc, pen);
    HGDIOBJ old_brush = SelectObject(hdc, brush);
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, 10, 10);
    SelectObject(hdc, old_brush);
    SelectObject(hdc, old_pen);
    DeleteObject(brush);
    DeleteObject(pen);
}

static void draw_top_bars(HDC hdc, DmAppState *app) {
    const DmThemePalette *pal = &app->theme_pal;
    COLORREF border = (COLORREF)dm_rgb_to_colorref(pal->border);
    COLORREF accent = (COLORREF)dm_rgb_to_colorref(pal->accent);
    COLORREF text_pri = (COLORREF)dm_rgb_to_colorref(pal->text_primary);
    COLORREF text_mut = (COLORREF)dm_rgb_to_colorref(pal->text_muted);
    COLORREF icon_pri = (COLORREF)dm_rgb_to_colorref(pal->icon_primary);
    COLORREF icon_acc = (COLORREF)dm_rgb_to_colorref(pal->accent);

    fill_chrome_surface(hdc, app, app->layout.title_bar, app->theme_gdi.br_window_bg, pal->window_bg);
    fill_chrome_surface(hdc, app, app->layout.command_bar, app->theme_gdi.br_surface_1, pal->surface_1);
    fill_chrome_surface(hdc, app, app->layout.location_bar, app->theme_gdi.br_surface_3, pal->surface_3);

    /* Title row with branding vector mark */
    SetBkMode(hdc, TRANSPARENT);
    int mark_sz = dm_ui_scale_px(18, (int32_t)app->dpi, app->settings.ui_scale_pct);
    int my = (app->layout.title_bar.top + app->layout.title_bar.bottom - mark_sz) / 2;
    RECT mark_rc = { app->layout.pad, my, app->layout.pad + mark_sz, my + mark_sz };
    dm_icon_draw(hdc, DM_ICON_APP_MARK, mark_rc, accent, false);

    SelectObject(hdc, app->font_title);
    SetTextColor(hdc, text_pri);
    RECT tr = { mark_rc.right + 8, app->layout.title_bar.top, app->layout.client_w / 2, app->layout.title_bar.bottom };
    DrawTextW(hdc, L"Dynamic Media", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    if (app->settings.show_cache_telemetry) {
        SelectObject(hdc, app->font_mono);
        SetTextColor(hdc, text_mut);
        wchar_t stats_w[160];
        double mb = (double)app->cache_stats.total_bytes / (1024.0 * 1024.0);
        _snwprintf(stats_w, 160, L"%ls: %lld thumbs  |  %.2f MB  |  %lld bookmarks",
                   app->using_folder_xcache ? L".Xcache" : L".xcache",
                   (long long)app->cache_stats.entry_count, mb, (long long)app->cache_stats.bookmark_count);
        RECT sr = { app->layout.client_w / 2, app->layout.title_bar.top, app->layout.client_w - app->layout.pad, app->layout.title_bar.bottom };
        DrawTextW(hdc, stats_w, -1, &sr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    /* Command bar buttons with vector icons */
    bool compact_icons = (app->settings.toolbar_labels == DM_TOOLBAR_LABELS_ICONS) ||
                         (app->settings.toolbar_labels == DM_TOOLBAR_LABELS_AUTO &&
                          app->layout.client_w < dm_ui_scale_px(1080, (int32_t)app->dpi, app->settings.ui_scale_pct));

    int ico_sz = dm_ui_scale_px(15, (int32_t)app->dpi, app->settings.ui_scale_pct);
    for (size_t i = 0; i < app->layout.toolbar_visible_count; ++i) {
        const DmUiToolbarButtonRect *b = &app->layout.toolbar_buttons[i];
        if (b->is_separator) {
            HPEN sp = CreatePen(PS_SOLID, 1, border);
            HPEN old = (HPEN)SelectObject(hdc, sp);
            int mx = (b->rect.left + b->rect.right) / 2;
            MoveToEx(hdc, mx, b->rect.top + 4, NULL);
            LineTo(hdc, mx, b->rect.bottom - 4);
            SelectObject(hdc, old);
            DeleteObject(sp);
            continue;
        }
        bool enabled = true;
        if (b->id == DM_CMD_BACK) enabled = dm_nav_history_can_back(&app->nav_history);
        else if (b->id == DM_CMD_FORWARD) enabled = dm_nav_history_can_forward(&app->nav_history);
        else if (b->id == DM_CMD_UP) enabled = (app->view_mode == DM_VIEW_FOLDER);
        else if (b->id == DM_CMD_QUICKLOOK) enabled = (app->view_mode == DM_VIEW_FOLDER && app->selected_vis_index >= 0);

        bool bookmarked_cur = (b->id == DM_CMD_BOOKMARK && app->view_mode == DM_VIEW_FOLDER && is_folder_bookmarked(app, app->active_folder));
        bool active = (b->id == DM_CMD_TOGGLE_NAV && app->settings.show_nav_pane) ||
                      (b->id == DM_CMD_TOGGLE_INSPECTOR && app->settings.show_inspector_pane) ||
                      bookmarked_cur;

        COLORREF fill = (COLORREF)dm_rgb_to_colorref(dm_theme_blend_rgb(pal->surface_1, 0x000000u, pal->is_dark ? 10 : 7));
        COLORREF brd = (COLORREF)dm_rgb_to_colorref(dm_theme_blend_rgb(pal->surface_1, pal->border, 34));
        if (b->id == app->pressed_cmd && enabled) fill = (COLORREF)dm_rgb_to_colorref(pal->selection_bg);
        else if (b->id == app->hover_cmd && enabled) { fill = (COLORREF)dm_rgb_to_colorref(pal->surface_3); brd = accent; }
        else if (active) { fill = (COLORREF)dm_rgb_to_colorref(pal->selection_bg); brd = accent; }

        draw_rounded_panel_button(hdc, b->rect, fill, brd);

        DmIconId ic = dm_icon_for_command(b->id);
        if (bookmarked_cur) ic = DM_ICON_BOOKMARK_FILLED;

        COLORREF fg_col = enabled ? text_pri : text_mut;
        COLORREF ic_col = enabled ? (active ? icon_acc : icon_pri) : text_mut;
        int cy = (b->rect.top + b->rect.bottom) / 2;

        if (compact_icons) {
            int cx = (b->rect.left + b->rect.right) / 2;
            RECT irc = { cx - ico_sz / 2, cy - ico_sz / 2, cx + ico_sz / 2, cy + ico_sz / 2 };
            dm_icon_draw(hdc, ic, irc, ic_col, bookmarked_cur);
        } else {
            int pad_i = dm_ui_scale_px(6, (int32_t)app->dpi, app->settings.ui_scale_pct);
            RECT irc = { b->rect.left + pad_i, cy - ico_sz / 2, b->rect.left + pad_i + ico_sz, cy + ico_sz / 2 };
            dm_icon_draw(hdc, ic, irc, ic_col, bookmarked_cur);

            const DmCommandMeta *meta = dm_toolbar_find_command(b->id);
            wchar_t wlbl[64] = L"";
            if (meta) utf8_to_wide(meta->label, wlbl, 64);
            SelectObject(hdc, app->font_ui);
            SetTextColor(hdc, fg_col);
            RECT wr = { irc.right + 4, b->rect.top, b->rect.right - 4, b->rect.bottom };
            DrawTextW(hdc, wlbl, -1, &wr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
    }

    if (app->layout.has_overflow) {
        draw_rounded_panel_button(hdc, app->layout.overflow_btn_rect,
            (COLORREF)dm_rgb_to_colorref(dm_theme_blend_rgb(pal->surface_1, 0x000000u, pal->is_dark ? 10 : 7)),
            (COLORREF)dm_rgb_to_colorref(dm_theme_blend_rgb(pal->surface_1, pal->border, 34)));
        int cx = (app->layout.overflow_btn_rect.left + app->layout.overflow_btn_rect.right) / 2;
        int cy = (app->layout.overflow_btn_rect.top + app->layout.overflow_btn_rect.bottom) / 2;
        RECT irc = { cx - ico_sz / 2, cy - ico_sz / 2, cx + ico_sz / 2, cy + ico_sz / 2 };
        dm_icon_draw(hdc, DM_ICON_OVERFLOW, irc, icon_pri, false);
    }

    /* Location / Breadcrumbs bar */
    if (!app->editing_address) {
        fill_solid(hdc, app->layout.breadcrumb_rect, (COLORREF)dm_rgb_to_colorref(pal->surface_2));
        draw_frame_rect(hdc, app->layout.breadcrumb_rect, border, 1);

        int bx = app->layout.breadcrumb_rect.left + 8;
        int bt = app->layout.breadcrumb_rect.top + 2;
        int bb = app->layout.breadcrumb_rect.bottom - 2;
        SelectObject(hdc, app->font_ui);

        if (app->view_mode == DM_VIEW_HOME || app->breadcrumb_count == 0) {
            SetTextColor(hdc, dm_rgb_to_colorref(pal->text_secondary));
            RECT hrc = { bx, bt, app->layout.breadcrumb_rect.right - 8, bb };
            DrawTextW(hdc, L"Quick Access  (Click here or press Ctrl+L to enter a path)", -1, &hrc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        } else {
            for (size_t i = 0; i < app->breadcrumb_count; ++i) {
                wchar_t wseg[DM_MAX_NAME];
                utf8_to_wide(app->breadcrumbs[i].label, wseg, DM_MAX_NAME);
                RECT calc = { 0, 0, 0, bb - bt };
                DrawTextW(hdc, wseg, -1, &calc, DT_CALCRECT | DT_SINGLELINE);
                int sw = calc.right - calc.left + 14;
                if (bx + sw > app->layout.breadcrumb_rect.right - 12) {
                    app->breadcrumb_rects[i] = (DmRect){ 0, 0, 0, 0 };
                    continue;
                }
                DmRect seg_r = { bx, bt + 1, bx + sw, bb - 1 };
                app->breadcrumb_rects[i] = seg_r;
                fill_solid(hdc, seg_r, (COLORREF)dm_rgb_to_colorref(pal->surface_3));
                SetTextColor(hdc, (i + 1 == app->breadcrumb_count) ? text_pri : text_mut);
                RECT wseg_rc = to_win_rect(seg_r);
                DrawTextW(hdc, wseg, -1, &wseg_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                bx += sw + 4;
                if (i + 1 < app->breadcrumb_count && bx + 12 < app->layout.breadcrumb_rect.right) {
                    SetTextColor(hdc, text_mut);
                    RECT sep_rc = { bx, bt, bx + 10, bb };
                    DrawTextW(hdc, L">", -1, &sep_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                    bx += 12;
                }
            }
        }
    }

    HPEN div_pen = CreatePen(PS_SOLID, 1, border);
    HPEN old_p = (HPEN)SelectObject(hdc, div_pen);
    MoveToEx(hdc, 0, app->layout.command_bar.bottom - 1, NULL);
    LineTo(hdc, app->layout.client_w, app->layout.command_bar.bottom - 1);
    MoveToEx(hdc, 0, app->layout.location_bar.bottom - 1, NULL);
    LineTo(hdc, app->layout.client_w, app->layout.location_bar.bottom - 1);
    SelectObject(hdc, old_p);
    DeleteObject(div_pen);
}

static void draw_nav_pane(HDC hdc, DmAppState *app) {
    if (!app->layout.nav_visible) return;
    const DmThemePalette *pal = &app->theme_pal;
    fill_chrome_surface(hdc, app, app->layout.nav_rect, app->theme_gdi.br_surface_1, pal->surface_1);
    fill_solid(hdc, app->layout.nav_splitter_rect, (COLORREF)dm_rgb_to_colorref(pal->border));

    int row_h = dm_ui_scale_px(26, (int32_t)app->dpi, app->settings.ui_scale_pct);
    int top = app->layout.nav_rect.top + 6;
    int left = app->layout.nav_rect.left + 8;
    int right = app->layout.nav_rect.right - 8;
    int ico_sz = dm_ui_scale_px(14, (int32_t)app->dpi, app->settings.ui_scale_pct);

    HRGN clip = CreateRectRgn(app->layout.nav_rect.left, app->layout.nav_rect.top, app->layout.nav_rect.right, app->layout.nav_rect.bottom);
    SelectClipRgn(hdc, clip);
    SetBkMode(hdc, TRANSPARENT);

    for (size_t i = 0; i < app->tree_count; ++i) {
        int y = top + (int)i * row_h - app->tree_scroll_y;
        if (y + row_h < app->layout.nav_rect.top || y > app->layout.nav_rect.bottom) continue;
        const DmTreeRow *r = &app->tree_rows[i];

        if (r->is_section) {
            SelectObject(hdc, app->font_small);
            SetTextColor(hdc, dm_rgb_to_colorref(pal->text_muted));
            wchar_t wl[DM_MAX_NAME];
            utf8_to_wide(r->label, wl, DM_MAX_NAME);
            RECT tr = { left, y + 4, right, y + row_h };
            DrawTextW(hdc, wl, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            continue;
        }

        bool active = (app->view_mode == DM_VIEW_HOME && strcmp(r->full_path, "__HOME__") == 0) ||
                      (app->view_mode == DM_VIEW_FOLDER && dm_strcasecmp_ascii(app->active_folder, r->full_path) == 0);
        if (active) {
            DmRect hl = { left - 4, y + 1, right + 4, y + row_h - 1 };
            fill_solid(hdc, hl, (COLORREF)dm_rgb_to_colorref(pal->selection_bg));
        }

        int indent = r->depth * dm_ui_scale_px(14, (int32_t)app->dpi, app->settings.ui_scale_pct);
        DmIconId ic = DM_ICON_FOLDER;
        if (strcmp(r->full_path, "__HOME__") == 0) ic = DM_ICON_HOME;
        else if (r->is_bookmark) ic = DM_ICON_BOOKMARK_FILLED;
        else if (r->depth == 1 && strlen(r->full_path) <= 4) ic = DM_ICON_DRIVE;

        int cy = y + row_h / 2;
        int ix = left + indent;
        if (r->is_expandable) {
            SelectObject(hdc, app->font_mono);
            SetTextColor(hdc, dm_rgb_to_colorref(pal->text_muted));
            RECT ar = { ix, y, ix + 16, y + row_h };
            DrawTextW(hdc, r->is_expanded ? L"v" : L">", -1, &ar, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            ix += 18;
        }
        RECT irc = { ix, cy - ico_sz / 2, ix + ico_sz, cy + ico_sz / 2 };
        dm_icon_draw(hdc, ic, irc,
                     (COLORREF)dm_rgb_to_colorref((active || r->is_bookmark) ? pal->accent : pal->icon_primary),
                     r->is_bookmark);

        wchar_t raw_l[DM_MAX_NAME];
        utf8_to_wide(r->label, raw_l, DM_MAX_NAME);
        SelectObject(hdc, app->font_ui);
        SetTextColor(hdc, dm_rgb_to_colorref(active ? pal->text_primary : pal->text_secondary));
        RECT tr = { irc.right + 6, y, right, y + row_h };
        DrawTextW(hdc, raw_l, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    SelectClipRgn(hdc, NULL);
    DeleteObject(clip);
}

static void draw_audio_waveform_stage(
    HDC hdc,
    RECT box,
    const DmMediaEntry *ent,
    bool animate_vu,
    bool live_audio_playing,
    float live_l_rms,
    float live_r_rms,
    const DmAppState *app) {
    const DmThemePalette *pal = &app->theme_pal;
    DmRect br = { box.left, box.top, box.right, box.bottom };
    fill_solid(hdc, br, (COLORREF)dm_rgb_to_colorref(pal->surface_1));
    draw_frame_rect(hdc, br, (COLORREF)dm_rgb_to_colorref(pal->border), 1);

    int bw = box.right - box.left;
    int bh = box.bottom - box.top;
    if (bw < 28 || bh < 24) return;

    int vu_w = dm_ui_scale_px(16, (int32_t)app->dpi, app->settings.ui_scale_pct);
    int wave_left = box.left + 8;
    int wave_right = box.right - vu_w - 10;
    int wave_w = wave_right - wave_left;
    int wave_mid = box.top + (bh / 2) + 4;
    int wave_max_half = (bh - 28) / 2;
    if (wave_max_half < 6) wave_max_half = 6;

    COLORREF wave_active = dm_rgb_to_colorref(pal->success);
    COLORREF wave_idle = dm_rgb_to_colorref(pal->accent);

    if (wave_w >= 24) {
        int bars = 24;
        int step = wave_w / bars;
        if (step < 2) {
            bars = wave_w / 2;
            step = 2;
        }
        int bar_w = step > 3 ? step - 2 : 1;
        for (int b = 0; b < bars; ++b) {
            size_t bin = (size_t)((b * DM_AUDIO_WAVEFORM_BINS) / (bars > 0 ? bars : 1));
            uint8_t peak = ent->audio_wave.valid ? ent->audio_wave.peaks[bin] : (uint8_t)(28 + ((b * 37) % 80));
            if (animate_vu && ent->audio_wave.valid) {
                uint32_t ph = (ent->vu_phase + (uint32_t)b * 3u) % 16u;
                int boost = (ph < 8u) ? (int)(ph * 4u) : (int)((16u - ph) * 4u);
                int pval = (int)peak + boost - 12;
                if (pval < 10) pval = 10;
                if (pval > 255) pval = 255;
                peak = (uint8_t)pval;
            }
            int hh = (peak * wave_max_half) / 255;
            if (hh < 2) hh = 2;
            COLORREF col = (animate_vu || live_audio_playing) ? wave_active : wave_idle;
            DmRect bar_r = {
                wave_left + b * step,
                wave_mid - hh,
                wave_left + b * step + bar_w,
                wave_mid + hh
            };
            fill_solid(hdc, bar_r, col);
        }
    }

    int vu_top = box.top + 8;
    int vu_bot = box.bottom - 8;
    int vu_h = vu_bot - vu_top;
    if (vu_h >= 16) {
        int base_l = 0, base_r = 0;
        if (live_audio_playing) {
            base_l = (int)(live_l_rms * 255.0f);
            base_r = (int)(live_r_rms * 255.0f);
            if (base_l > 255) base_l = 255;
            if (base_r > 255) base_r = 255;
        } else {
            size_t p_idx = (size_t)(ent->vu_phase % DM_AUDIO_WAVEFORM_BINS);
            base_l = ent->audio_wave.valid ? (int)ent->audio_wave.peaks[p_idx] : 96;
            base_r = ent->audio_wave.valid ? (int)ent->audio_wave.peaks[(p_idx + 7) % DM_AUDIO_WAVEFORM_BINS] : 76;
            if (!animate_vu) {
                base_l = base_l / 2;
                base_r = base_r / 2;
            }
        }
        int segs = 8;
        int seg_gap = 2;
        int seg_h = (vu_h - (segs - 1) * seg_gap) / segs;
        if (seg_h < 2) seg_h = 2;
        int ch_w = (vu_w - 4) / 2;
        if (ch_w < 3) ch_w = 3;

        int lit_l = (base_l * segs + 127) / 255;
        int lit_r = (base_r * segs + 127) / 255;
        for (int s = 0; s < segs; ++s) {
            int sy = vu_bot - (s + 1) * (seg_h + seg_gap) + seg_gap;
            COLORREF on_col = (s >= 6) ? (COLORREF)dm_rgb_to_colorref(pal->error) : ((s >= 4) ? (COLORREF)dm_rgb_to_colorref(pal->warning) : wave_active);
            COLORREF off_col = (COLORREF)dm_rgb_to_colorref(pal->surface_3);
            DmRect rl = { box.right - vu_w - 4, sy, box.right - vu_w - 4 + ch_w, sy + seg_h };
            DmRect rr = { box.right - vu_w - 2 + ch_w, sy, box.right - vu_w - 2 + 2 * ch_w, sy + seg_h };
            fill_solid(hdc, rl, (s < lit_l) ? on_col : off_col);
            fill_solid(hdc, rr, (s < lit_r) ? on_col : off_col);
        }
    }

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, app->font_small);
    SetTextColor(hdc, dm_rgb_to_colorref(pal->text_muted));
    wchar_t badge[48];
    if (ent->audio_wave.valid && ent->audio_wave.duration_ms > 0) {
        int total_s = (int)(ent->audio_wave.duration_ms / 1000);
        _snwprintf(badge, 48, L"%d:%02d", total_s / 60, total_s % 60);
    } else {
        _snwprintf(badge, 48, L"AUDIO");
    }
    RECT tr = { box.left + 32, box.top + 6, box.right - vu_w - 10, box.top + 22 };
    DrawTextW(hdc, badge, -1, &tr, DT_LEFT | DT_SINGLELINE);
}

static DmIconId loop_icon_for_mode(DmPreviewLoopMode mode) {
    if (mode == DM_LOOP_OFF) return DM_ICON_LOOP_OFF;
    if (mode == DM_LOOP_INFINITE || mode == DM_LOOP_LOOP) return DM_ICON_LOOP_INFINITE;
    return DM_ICON_LOOP_SOURCE;
}

static void draw_overlay_button(HDC hdc, DmRect r, DmIconId ic, COLORREF bg, COLORREF border, COLORREF fg, bool active) {
    if (r.right <= r.left || r.bottom <= r.top) return;
    draw_rounded_panel_button(hdc, r, bg, border);
    int pad = 5;
    RECT irc = { r.left + pad, r.top + pad, r.right - pad, r.bottom - pad };
    dm_icon_draw(hdc, ic, irc, fg, active);
}

static void draw_single_card(HDC hdc, DmAppState *app, size_t vis_idx, DmRect r) {
    size_t idx = app->visible_indices[vis_idx];
    const DmMediaEntry *ent = &app->entries[idx];
    const DmThemePalette *pal = &app->theme_pal;

    bool is_sel = ent->selected || ((int)vis_idx == app->selected_vis_index);
    bool is_hov = ((int)vis_idx == app->hover_card);
    COLORREF accent = (COLORREF)dm_rgb_to_colorref(pal->accent);
    COLORREF card_bg = is_sel ? (COLORREF)dm_rgb_to_colorref(pal->selection_bg)
                              : (is_hov ? (COLORREF)dm_rgb_to_colorref(pal->surface_3) : (COLORREF)dm_rgb_to_colorref(pal->surface_2));
    COLORREF brd = is_sel ? accent : (is_hov ? accent : (COLORREF)dm_rgb_to_colorref(pal->border));

    fill_solid(hdc, r, card_bg);
    draw_frame_rect(hdc, r, brd, is_sel ? 2 : 1);

    int text_area_h = dm_ui_scale_px(42, (int32_t)app->dpi, app->settings.ui_scale_pct);
    RECT media_box = { r.left + 8, r.top + 8, r.right - 8, r.bottom - text_area_h };

    bool playing_this_audio = (ent->kind == DM_MEDIA_AUDIO &&
                               app->audio_status == DM_SPEAKER_PLAYING &&
                               dm_strcasecmp_ascii(app->playing_audio_path, ent->file_path) == 0);

    if (ent->kind == DM_MEDIA_FOLDER) {
        fill_solid(hdc, (DmRect){ media_box.left, media_box.top, media_box.right, media_box.bottom }, (COLORREF)dm_rgb_to_colorref(pal->surface_1));
        int fsz = dm_ui_scale_px(38, (int32_t)app->dpi, app->settings.ui_scale_pct);
        int cx = (media_box.left + media_box.right) / 2;
        int cy = (media_box.top + media_box.bottom) / 2;
        RECT irc = { cx - fsz / 2, cy - fsz / 2, cx + fsz / 2, cy + fsz / 2 };
        dm_icon_draw(hdc, DM_ICON_FOLDER, irc, accent, false);
    } else if (ent->kind == DM_MEDIA_AUDIO) {
        draw_audio_waveform_stage(hdc, media_box, ent, (is_sel || is_hov) && app->window_active,
                                  playing_this_audio, app->audio_l_rms, app->audio_r_rms, app);
    } else if (ent->preview.ready && ent->preview.media.frame_count > 0 &&
               ent->preview.current_frame_idx < ent->preview.media.frame_count) {
        const DmFrame *f = &ent->preview.media.frames[ent->preview.current_frame_idx];
        uint32_t card_rgb = is_sel ? pal->selection_bg : (is_hov ? pal->surface_3 : pal->surface_2);
        blit_bgra_fit(hdc, f->bgra, f->width, f->height, media_box, card_rgb);
    } else if (ent->thumb_ready && ent->thumb_bgra) {
        uint32_t card_rgb = is_sel ? pal->selection_bg : (is_hov ? pal->surface_3 : pal->surface_2);
        blit_bgra_fit(hdc, ent->thumb_bgra, ent->thumb_width, ent->thumb_height, media_box, card_rgb);
    } else if (ent->kind == DM_MEDIA_OTHER || ent->kind == DM_MEDIA_MODEL) {
        fill_solid(hdc, (DmRect){ media_box.left, media_box.top, media_box.right, media_box.bottom }, (COLORREF)dm_rgb_to_colorref(pal->surface_1));
        wchar_t wext[24];
        utf8_to_wide(ent->extension_label[0] ? ent->extension_label : (ent->kind == DM_MEDIA_MODEL ? "3D" : "FILE"), wext, 24);
        SelectObject(hdc, app->font_title);
        SetTextColor(hdc, (ent->kind == DM_MEDIA_MODEL) ? accent : (COLORREF)dm_rgb_to_colorref(pal->text_primary));
        DrawTextW(hdc, wext, -1, &media_box, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else if (ent->thumb_failed) {
        SelectObject(hdc, app->font_small);
        SetTextColor(hdc, dm_rgb_to_colorref(pal->error));
        DrawTextW(hdc, L"Unsupported", -1, &media_box, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else {
        SelectObject(hdc, app->font_mono);
        SetTextColor(hdc, dm_rgb_to_colorref(pal->text_muted));
        DrawTextW(hdc, L"Loading...", -1, &media_box, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    /* Overlay buttons & Video-only MUTED badge / Audio Speaker badge */
    bool animatable = dm_is_animatable_kind(ent->kind);
    DmCardOverlayRects ov;
    dm_ui_compute_card_overlay_rects(
        r,
        (int32_t)app->dpi,
        app->settings.ui_scale_pct,
        animatable && (is_hov || is_sel),
        (ent->kind == DM_MEDIA_VIDEO) && app->settings.show_muted_badge,
        (ent->kind == DM_MEDIA_AUDIO),
        &ov);

    COLORREF ov_bg = (COLORREF)dm_rgb_to_colorref(dm_theme_blend_rgb(pal->surface_1, 0x000000u, pal->is_dark ? 10 : 7));
    COLORREF ov_brd = (COLORREF)dm_rgb_to_colorref(dm_theme_blend_rgb(pal->surface_1, pal->border, 34));
    COLORREF ov_fg = (COLORREF)dm_rgb_to_colorref(pal->icon_primary);

    if (ent->kind == DM_MEDIA_VIDEO && app->settings.show_muted_badge && ov.speaker_or_muted_rect.right > 0) {
        fill_solid(hdc, ov.speaker_or_muted_rect, ov_bg);
        draw_frame_rect(hdc, ov.speaker_or_muted_rect, ov_brd, 1);
        SelectObject(hdc, app->font_small);
        SetTextColor(hdc, dm_rgb_to_colorref(pal->text_muted));
        RECT wmb = to_win_rect(ov.speaker_or_muted_rect);
        DrawTextW(hdc, L"MUTED", -1, &wmb, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else if (ent->kind == DM_MEDIA_AUDIO && ov.speaker_or_muted_rect.right > 0) {
        COLORREF spk_col = playing_this_audio ? (COLORREF)dm_rgb_to_colorref(pal->success)
                                              : (!app->settings.audio_hover_preview_enabled ? (COLORREF)dm_rgb_to_colorref(pal->text_muted) : ov_fg);
        DmIconId spk_ic = app->settings.audio_hover_preview_enabled ? DM_ICON_SPEAKER : DM_ICON_MUTED;
        draw_overlay_button(hdc, ov.speaker_or_muted_rect, spk_ic, ov_bg,
                            playing_this_audio ? spk_col : ov_brd, spk_col, playing_this_audio);
    }

    if ((is_hov || is_sel) && ent->kind != DM_MEDIA_FOLDER && ent->kind != DM_MEDIA_OTHER) {
        draw_overlay_button(hdc, ov.quicklook_rect, DM_ICON_QUICKLOOK, ov_bg, ov_brd, ov_fg, false);
        if (animatable) {
            DmIconId pp_ic = ent->preview.paused ? DM_ICON_PLAY : DM_ICON_PAUSE;
            DmPreviewLoopMode lm = ent->preview.has_loop_override ? ent->preview.loop_override : app->settings.loop_mode;
            draw_overlay_button(hdc, ov.play_pause_rect, pp_ic, ov_bg, ov_brd, ov_fg, false);
            draw_overlay_button(hdc, ov.loop_mode_rect, loop_icon_for_mode(lm), ov_bg,
                                (lm == DM_LOOP_INFINITE) ? accent : ov_brd,
                                (lm == DM_LOOP_INFINITE) ? accent : ov_fg, false);
        }
    }

    /* Filename + Metadata row */
    if (app->settings.show_filename) {
        wchar_t wname[DM_MAX_NAME];
        utf8_to_wide(ent->file_name, wname, DM_MAX_NAME);
        SelectObject(hdc, app->font_ui);
        SetTextColor(hdc, dm_rgb_to_colorref(pal->text_primary));
        RECT nr = { r.left + 8, r.bottom - text_area_h + 4, r.right - 8, r.bottom - text_area_h + 22 };
        DrawTextW(hdc, wname, -1, &nr, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    if (app->settings.show_media_badge || app->settings.show_preview_meta) {
        wchar_t meta[96] = L"";
        if (app->settings.show_media_badge) {
            if (ent->kind == DM_MEDIA_OTHER && ent->extension_label[0]) {
                utf8_to_wide(ent->extension_label, meta, 32);
            } else {
                utf8_to_wide(dm_media_kind_label(ent->kind), meta, 32);
            }
        }
        if (app->settings.show_preview_meta && ent->kind == DM_MEDIA_VIDEO && ent->preview.ready) {
            int el_s = (int)(ent->preview.elapsed_ms / 1000);
            if (el_s > 5) el_s = 5;
            wchar_t vbuf[32];
            DmPreviewLoopMode lm = ent->preview.has_loop_override ? ent->preview.loop_override : app->settings.loop_mode;
            if (lm == DM_LOOP_INFINITE) {
                _snwprintf(vbuf, 32, L" \u00B7 %ds/5s", el_s);
            } else {
                _snwprintf(vbuf, 32, ent->preview.finished_segment ? L" \u00B7 5s END" : L" \u00B7 5s");
            }
            wcsncat(meta, vbuf, 95 - wcslen(meta));
        } else if (app->settings.show_preview_meta && ent->kind == DM_MEDIA_AUDIO && ent->audio_wave.valid) {
            wchar_t abuf[32];
            _snwprintf(abuf, 32, L" \u00B7 %dkHz", ent->audio_wave.sample_rate / 1000);
            wcsncat(meta, abuf, 95 - wcslen(meta));
        } else if (app->settings.show_preview_meta && ent->kind == DM_MEDIA_OTHER) {
            const wchar_t *src_tag = (ent->thumb_source == DM_THUMB_SHELL_THUMBNAIL)
                ? L" \u00B7 Shell Thumb"
                : (ent->thumb_source == DM_THUMB_SHELL_ICON ? L" \u00B7 Shell Icon" : L" \u00B7 File");
            wcsncat(meta, src_tag, 95 - wcslen(meta));
        }
        if (ent->live_updated) {
            wcsncat(meta, L" \u00B7 LIVE", 95 - wcslen(meta));
            SetTextColor(hdc, dm_rgb_to_colorref(pal->success));
        } else {
            SetTextColor(hdc, dm_rgb_to_colorref(pal->text_muted));
        }
        SelectObject(hdc, app->font_mono);
        RECT kr = { r.left + 8, r.bottom - 20, r.right - 8, r.bottom - 4 };
        DrawTextW(hdc, meta, -1, &kr, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
}

static void draw_gallery_pane(HDC hdc, DmAppState *app) {
    const DmThemePalette *pal = &app->theme_pal;
    DmRect gr = app->layout.gallery_rect;
    fill_solid(hdc, gr, dm_rgb_to_colorref(pal->window_bg));

    HRGN clip = CreateRectRgn(gr.left, gr.top, gr.right, gr.bottom);
    SelectClipRgn(hdc, clip);
    SetBkMode(hdc, TRANSPARENT);

    if (app->view_mode == DM_VIEW_HOME) {
        SelectObject(hdc, app->font_title);
        SetTextColor(hdc, dm_rgb_to_colorref(pal->text_primary));
        RECT hrc = { gr.left + app->layout.pad, gr.top + app->layout.pad, gr.right - app->layout.pad, gr.top + app->layout.pad + 28 };
        DrawTextW(hdc, L"Bookmarks Homepage \u2014 Pinned Project Folders", -1, &hrc, DT_LEFT | DT_SINGLELINE);

        if (app->bookmark_count == 0) {
            SelectObject(hdc, app->font_ui);
            SetTextColor(hdc, dm_rgb_to_colorref(pal->text_muted));
            RECT erc = { gr.left + app->layout.pad, gr.top + app->layout.pad + 42, gr.right - app->layout.pad, gr.top + app->layout.pad + 120 };
            DrawTextW(
                hdc,
                L"No bookmarked folders yet. Drag folders here from File Explorer, click 'Bookmark' on the toolbar, or press Ctrl+L.",
                -1,
                &erc,
                DT_LEFT | DT_WORDBREAK
            );
        } else {
            for (size_t i = 0; i < app->bookmark_count; ++i) {
                DmRect cr;
                if (!dm_ui_card_rect(&app->layout, i, &cr)) continue;
                if (cr.bottom <= gr.top || cr.top >= gr.bottom) continue;

                fill_solid(hdc, cr, (COLORREF)dm_rgb_to_colorref(pal->surface_2));
                draw_frame_rect(hdc, cr, (COLORREF)dm_rgb_to_colorref(pal->border), 1);

                wchar_t wname[DM_MAX_NAME], wpath[DM_MAX_PATH];
                utf8_to_wide(app->bookmarks[i].display_name, wname, DM_MAX_NAME);
                utf8_to_wide(app->bookmarks[i].folder_path, wpath, DM_MAX_PATH);

                RECT bmk_ico = { cr.left + 12, cr.top + 12, cr.left + 30, cr.top + 30 };
                dm_icon_draw(hdc, DM_ICON_BOOKMARK_FILLED, bmk_ico, dm_rgb_to_colorref(pal->accent), true);

                SelectObject(hdc, app->font_title);
                SetTextColor(hdc, dm_rgb_to_colorref(pal->text_primary));
                RECT nr = { cr.left + 36, cr.top + 10, cr.right - 66, cr.top + 34 };
                DrawTextW(hdc, wname, -1, &nr, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);

                SelectObject(hdc, app->font_mono);
                SetTextColor(hdc, dm_rgb_to_colorref(pal->text_muted));
                RECT pr = { cr.left + 12, cr.top + 38, cr.right - 12, cr.top + 58 };
                DrawTextW(hdc, wpath, -1, &pr, DT_LEFT | DT_SINGLELINE | DT_PATH_ELLIPSIS);

                wchar_t meta[64];
                _snwprintf(meta, 64, L"%d media items  (click to open)", app->bookmarks[i].media_count);
                SetTextColor(hdc, dm_rgb_to_colorref(pal->accent));
                RECT mr = { cr.left + 12, cr.top + 64, cr.right - 72, cr.top + 84 };
                DrawTextW(hdc, meta, -1, &mr, DT_LEFT | DT_SINGLELINE);

                SelectObject(hdc, app->font_ui);
                SetTextColor(hdc, dm_rgb_to_colorref(pal->error));
                RECT ur = { cr.right - 64, cr.top + 10, cr.right - 10, cr.top + 30 };
                DrawTextW(hdc, L"Unpin", -1, &ur, DT_RIGHT | DT_SINGLELINE);
            }
        }
    } else {
        EnterCriticalSection(&app->media_lock);
        if (app->visible_count == 0) {
            SelectObject(hdc, app->font_ui);
            SetTextColor(hdc, dm_rgb_to_colorref(pal->text_muted));
            RECT erc = { gr.left + 20, gr.top + 42, gr.right - 20, gr.top + 120 };
            DrawTextW(hdc, L"No matching folders or supported media files in this directory.", -1, &erc, DT_LEFT | DT_WORDBREAK);
        } else {
            for (size_t vi = 0; vi < app->visible_count; ++vi) {
                DmRect cr;
                if (!dm_ui_card_rect(&app->layout, vi, &cr)) continue;
                if (cr.bottom <= gr.top || cr.top >= gr.bottom) continue;
                draw_single_card(hdc, app, vi, cr);
            }
        }
        LeaveCriticalSection(&app->media_lock);

        if (app->prep_total > 0 && app->prep_done < app->prep_total) {
            DmRect bar = { gr.left + app->layout.pad, gr.top + 6, gr.right - app->layout.pad, gr.top + 32 };
            fill_solid(hdc, bar, (COLORREF)dm_rgb_to_colorref(pal->surface_1));
            draw_frame_rect(hdc, bar, (COLORREF)dm_rgb_to_colorref(pal->accent), 1);

            int cancel_w = dm_ui_scale_px(72, (int32_t)app->dpi, app->settings.ui_scale_pct);
            DmRect cbtn = { bar.right - cancel_w - 4, bar.top + 3, bar.right - 4, bar.bottom - 3 };
            app->prep_cancel_rect = cbtn;
            fill_solid(hdc, cbtn, (COLORREF)dm_rgb_to_colorref(pal->surface_2));
            draw_frame_rect(hdc, cbtn, (COLORREF)dm_rgb_to_colorref(pal->error), 1);

            SelectObject(hdc, app->font_small);
            SetTextColor(hdc, dm_rgb_to_colorref(pal->error));
            RECT cw_rc = to_win_rect(cbtn);
            DrawTextW(hdc, L"Cancel", -1, &cw_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            wchar_t pmsg[160];
            _snwprintf(
                pmsg,
                160,
                L"Preparing %ls: %zu / %zu",
                app->using_folder_xcache ? L"folder .Xcache" : L".xcache fallback",
                app->prep_done,
                app->prep_total
            );
            SelectObject(hdc, app->font_mono);
            SetTextColor(hdc, dm_rgb_to_colorref(pal->text_primary));
            RECT pm_rc = { bar.left + 8, bar.top, cbtn.left - 8, bar.bottom };
            DrawTextW(hdc, pmsg, -1, &pm_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        } else {
            app->prep_cancel_rect = (DmRect){ 0, 0, 0, 0 };
        }

        if (app->transfer_active) {
            int top_off = (app->prep_cancel_rect.right > app->prep_cancel_rect.left) ? 36 : 6;
            DmRect tbar = { gr.left + app->layout.pad, gr.top + top_off, gr.right - app->layout.pad, gr.top + top_off + 26 };
            fill_solid(hdc, tbar, (COLORREF)dm_rgb_to_colorref(pal->surface_1));
            draw_frame_rect(hdc, tbar, (COLORREF)dm_rgb_to_colorref(pal->success), 1);

            int cancel_w = dm_ui_scale_px(76, (int32_t)app->dpi, app->settings.ui_scale_pct);
            DmRect tcbtn = { tbar.right - cancel_w - 4, tbar.top + 3, tbar.right - 4, tbar.bottom - 3 };
            app->transfer_cancel_rect = tcbtn;
            fill_solid(hdc, tcbtn, (COLORREF)dm_rgb_to_colorref(pal->surface_2));
            draw_frame_rect(hdc, tcbtn, (COLORREF)dm_rgb_to_colorref(pal->error), 1);

            SelectObject(hdc, app->font_small);
            SetTextColor(hdc, dm_rgb_to_colorref(pal->error));
            RECT tcw = to_win_rect(tcbtn);
            DrawTextW(hdc, L"Cancel", -1, &tcw, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            wchar_t wcur[DM_MAX_NAME] = L"";
            utf8_to_wide(app->transfer_progress.current_item, wcur, DM_MAX_NAME);
            wchar_t tmsg[220];
            _snwprintf_s(tmsg, 220, _TRUNCATE, L"%ls files: %zu / %zu  (%ls)",
                         app->transfer_progress.is_move ? L"Moving" : L"Copying",
                         app->transfer_progress.items_done,
                         app->transfer_progress.items_total,
                         wcur);
            SelectObject(hdc, app->font_mono);
            SetTextColor(hdc, dm_rgb_to_colorref(pal->text_primary));
            RECT tm_rc = { tbar.left + 8, tbar.top, tcbtn.left - 8, tbar.bottom };
            DrawTextW(hdc, tmsg, -1, &tm_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else {
            app->transfer_cancel_rect = (DmRect){ 0, 0, 0, 0 };
        }
        if (app->vp_running && app->vp_total > 0 && app->vp_done < app->vp_total) {
            int top_off = 6;
            if (app->prep_cancel_rect.right > app->prep_cancel_rect.left) top_off += 30;
            if (app->transfer_cancel_rect.right > app->transfer_cancel_rect.left) top_off += 30;
            DmRect vbar = { gr.left + app->layout.pad, gr.top + top_off, gr.right - app->layout.pad, gr.top + top_off + 26 };
            fill_solid(hdc, vbar, (COLORREF)dm_rgb_to_colorref(pal->surface_1));
            draw_frame_rect(hdc, vbar, (COLORREF)dm_rgb_to_colorref(pal->accent), 1);

            int cancel_w = dm_ui_scale_px(76, (int32_t)app->dpi, app->settings.ui_scale_pct);
            DmRect vcbtn = { vbar.right - cancel_w - 4, vbar.top + 3, vbar.right - 4, vbar.bottom - 3 };
            app->vp_cancel_rect = vcbtn;
            fill_solid(hdc, vcbtn, (COLORREF)dm_rgb_to_colorref(pal->surface_2));
            draw_frame_rect(hdc, vcbtn, (COLORREF)dm_rgb_to_colorref(pal->error), 1);

            SelectObject(hdc, app->font_small);
            SetTextColor(hdc, dm_rgb_to_colorref(pal->error));
            RECT vcw = to_win_rect(vcbtn);
            DrawTextW(hdc, L"Cancel", -1, &vcw, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            wchar_t wcur[DM_MAX_NAME] = L"";
            utf8_to_wide(app->vp_current_file, wcur, DM_MAX_NAME);
            wchar_t vmsg[240];
            _snwprintf_s(vmsg, 240, _TRUNCATE,
                         L"Baking video previews (%dpx @ %dfps): %zu / %zu  (%ls)",
                         app->settings.video_cache_max_dim_px,
                         app->settings.video_cache_fps,
                         app->vp_done,
                         app->vp_total,
                         wcur);
            SelectObject(hdc, app->font_mono);
            SetTextColor(hdc, dm_rgb_to_colorref(pal->text_primary));
            RECT vm_rc = { vbar.left + 8, vbar.top, vcbtn.left - 8, vbar.bottom };
            DrawTextW(hdc, vmsg, -1, &vm_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else {
            app->vp_cancel_rect = (DmRect){ 0, 0, 0, 0 };
        }
    }

    SelectClipRgn(hdc, NULL);
    DeleteObject(clip);
}


static void update_inspector_audio_delay(DmAppState *app, int mouse_x) {
    if (!app || app->insp_audio_delay_track_rect.right <= app->insp_audio_delay_track_rect.left) return;
    DmRect track = app->insp_audio_delay_track_rect;
    double t = (double)(mouse_x - track.left) / (double)(track.right - track.left);
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;
    int delay_ms = 100 + (int)(t * 1900.0 + 0.5);
    if (delay_ms == app->settings.audio_hover_delay_ms) return;
    app->settings.audio_hover_delay_ms = delay_ms;
    if (app->pending_audio_path[0]) {
        KillTimer(app->hwnd, ID_TIMER_AUDIO_DWELL);
        SetTimer(app->hwnd, ID_TIMER_AUDIO_DWELL, (UINT)delay_ms, NULL);
    }
    invalidate_dm_rect(app->hwnd, app->layout.inspector_rect);
}

static void toggle_inspector_audio_loop(DmAppState *app) {
    if (!app) return;
    app->settings.audio_preview_loop = !app->settings.audio_preview_loop;
    if (app->audio_svc) dm_audio_preview_set_loop(app->audio_svc, app->settings.audio_preview_loop);
    dm_settings_save_store(&app->settings, db_set_cb, app->db);
    app->saved_settings.audio_preview_loop = app->settings.audio_preview_loop;
    invalidate_dm_rect(app->hwnd, app->layout.inspector_rect);
}

static void toggle_inspector_audio_playback(DmAppState *app) {
    if (!app || !app->audio_svc) return;
    char path[DM_MAX_PATH] = "";
    DmMediaKind kind = DM_MEDIA_UNKNOWN;
    if (!get_selected_file_path(app, path, sizeof(path), &kind) || kind != DM_MEDIA_AUDIO) return;
    if (app->audio_status == DM_SPEAKER_PLAYING &&
        dm_strcasecmp_ascii(app->playing_audio_path, path) == 0) {
        stop_hover_audio(app, true);
        app->audio_status = DM_SPEAKER_IDLE;
        app->playing_audio_path[0] = '\0';
        snprintf(app->status_text, sizeof(app->status_text), "Audio preview stopped.");
    } else {
        stop_hover_audio(app, false);
        dm_audio_preview_set_volume(app->audio_svc, app->settings.audio_preview_volume_pct);
        dm_audio_preview_set_loop(app->audio_svc, app->settings.audio_preview_loop);
        dm_audio_preview_start(app->audio_svc, path, app->settings.audio_preview_volume_pct,
                               app->settings.audio_stop_fade_ms);
        snprintf(app->status_text, sizeof(app->status_text), "Playing audio preview%s.",
                 app->settings.audio_preview_loop ? " · loop enabled" : "");
    }
    invalidate_dm_rect(app->hwnd, app->layout.inspector_rect);
    invalidate_dm_rect(app->hwnd, app->layout.status_bar_rect);
}

static void draw_inspector_pane(HDC hdc, DmAppState *app) {
    if (!app->layout.inspector_visible) {
        app->insp_btn_quicklook = (DmRect){ 0, 0, 0, 0 };
        app->insp_btn_browse = (DmRect){ 0, 0, 0, 0 };
        app->insp_btn_djv = (DmRect){ 0, 0, 0, 0 };
        app->insp_btn_everything = (DmRect){ 0, 0, 0, 0 };
        app->insp_audio_delay_track_rect = (DmRect){ 0, 0, 0, 0 };
        app->insp_audio_loop_rect = (DmRect){ 0, 0, 0, 0 };
        app->insp_audio_play_rect = (DmRect){ 0, 0, 0, 0 };
        app->insp_mdl_builtin_rect = (DmRect){ 0, 0, 0, 0 };
        app->insp_mdl_blender_rect = (DmRect){ 0, 0, 0, 0 };
        app->insp_mdl_full_preview_rect = (DmRect){ 0, 0, 0, 0 };
        app->insp_mdl_anim_chk_rect = (DmRect){ 0, 0, 0, 0 };
        app->insp_mdl_clip_rect = (DmRect){ 0, 0, 0, 0 };
        app->insp_mdl_bake_pose_rect = (DmRect){ 0, 0, 0, 0 };
        app->insp_mdl_presenter_rect = (DmRect){ 0, 0, 0, 0 };
        return;
    }
    const DmThemePalette *pal = &app->theme_pal;
    fill_solid(hdc, app->layout.inspector_splitter_rect, (COLORREF)dm_rgb_to_colorref(pal->border));
    fill_chrome_surface(hdc, app, app->layout.inspector_rect, app->theme_gdi.br_surface_1, pal->surface_1);

    DmRect st_rc = app->layout.inspector_stage_rect;
    fill_solid(hdc, st_rc, (COLORREF)dm_rgb_to_colorref(pal->window_bg));
    draw_frame_rect(hdc, st_rc, (COLORREF)dm_rgb_to_colorref(pal->border), 1);

    SetBkMode(hdc, TRANSPARENT);
    RECT stage_win = to_win_rect(st_rc);

    int lx = app->layout.inspector_rect.left + 12;
    int rx = app->layout.inspector_rect.right - 12;
    int btn_h = dm_ui_scale_px(28, (int32_t)app->dpi, app->settings.ui_scale_pct);
    int btn_top = app->layout.inspector_rect.bottom - btn_h - 10;

    EnterCriticalSection(&app->media_lock);
    if (app->selected_vis_index >= 0 && (size_t)app->selected_vis_index < app->visible_count) {
        size_t idx = app->visible_indices[app->selected_vis_index];
        const DmMediaEntry *ent = &app->entries[idx];
        int32_t target_still_dim = dm_still_preview_target_dim(
            st_rc.right - st_rc.left,
            st_rc.bottom - st_rc.top,
            app->settings.selected_still_max_dim);
        const DmStillCacheSlot *still = NULL;
        if (dm_is_still_image_kind(ent->kind)) {
            still = dm_still_cache_find(&app->still_cache, ent->file_path, ent->mtime, ent->file_size, target_still_dim);
        }

        if (ent->kind == DM_MEDIA_FOLDER) {
            SelectObject(hdc, app->font_title);
            SetTextColor(hdc, dm_rgb_to_colorref(pal->accent));
            DrawTextW(hdc, L"Folder Entry\nPress Enter or Double-Click to Open", -1, &stage_win, DT_CENTER | DT_VCENTER | DT_WORDBREAK);
        } else if (ent->kind == DM_MEDIA_AUDIO) {
            bool playing_this = (app->audio_status == DM_SPEAKER_PLAYING &&
                                 dm_strcasecmp_ascii(app->playing_audio_path, ent->file_path) == 0);
            draw_audio_waveform_stage(hdc, stage_win, ent, app->window_active,
                                      playing_this, app->audio_l_rms, app->audio_r_rms, app);
        } else if (ent->preview.ready && ent->preview.media.frame_count > 0 &&
                   ent->preview.current_frame_idx < ent->preview.media.frame_count) {
            const DmFrame *f = &ent->preview.media.frames[ent->preview.current_frame_idx];
            blit_bgra_fit(hdc, f->bgra, f->width, f->height, stage_win, pal->window_bg);
        } else if (still && still->bgra) {
            blit_bgra_fit(hdc, still->bgra, still->width, still->height, stage_win, pal->window_bg);
        } else if (ent->thumb_ready && ent->thumb_bgra) {
            blit_bgra_fit(hdc, ent->thumb_bgra, ent->thumb_width, ent->thumb_height, stage_win, pal->window_bg);
        } else if (ent->kind == DM_MEDIA_OTHER || ent->kind == DM_MEDIA_MODEL) {
            wchar_t wext[24];
            utf8_to_wide(ent->extension_label[0] ? ent->extension_label : "FILE", wext, 24);
            SelectObject(hdc, app->font_title);
            SetTextColor(hdc, dm_rgb_to_colorref(ent->kind == DM_MEDIA_MODEL ? pal->accent : pal->text_primary));
            DrawTextW(hdc, wext, -1, &stage_win, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        } else {
            SelectObject(hdc, app->font_ui);
            SetTextColor(hdc, dm_rgb_to_colorref(pal->text_muted));
            DrawTextW(hdc, ent->thumb_failed ? L"Cannot decode media preview" : L"Preparing poster...", -1, &stage_win, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }

        int y = st_rc.bottom + 12;
        bool show_audio_controls = (ent->kind == DM_MEDIA_AUDIO &&
                                    (btn_top - y) >= dm_ui_scale_px(126, (int32_t)app->dpi, app->settings.ui_scale_pct));
        int audio_controls_top = show_audio_controls
            ? btn_top - dm_ui_scale_px(70, (int32_t)app->dpi, app->settings.ui_scale_pct) - 6
            : btn_top;
        if (show_audio_controls) {
            int sh = dm_ui_scale_px(9, (int32_t)app->dpi, app->settings.ui_scale_pct);
            int label_h = dm_ui_scale_px(18, (int32_t)app->dpi, app->settings.ui_scale_pct);
            app->insp_audio_delay_track_rect = (DmRect){ lx, audio_controls_top + label_h + 2, rx, audio_controls_top + label_h + sh + 4 };
            int control_top = audio_controls_top + dm_ui_scale_px(34, (int32_t)app->dpi, app->settings.ui_scale_pct);
            int half = (rx - lx - dm_ui_scale_px(6, (int32_t)app->dpi, app->settings.ui_scale_pct)) / 2;
            int control_h = dm_ui_scale_px(27, (int32_t)app->dpi, app->settings.ui_scale_pct);
            app->insp_audio_loop_rect = (DmRect){ lx, control_top, lx + half, control_top + control_h };
            app->insp_audio_play_rect = (DmRect){ lx + half + dm_ui_scale_px(6, (int32_t)app->dpi, app->settings.ui_scale_pct),
                                                  control_top, rx, control_top + control_h };

            wchar_t delay_label[96];
            _snwprintf(delay_label, 96, L"Hover preview delay: %d ms", app->settings.audio_hover_delay_ms);
            SelectObject(hdc, app->font_small);
            SetTextColor(hdc, dm_rgb_to_colorref(pal->text_secondary));
            RECT label_rc = { lx, audio_controls_top, rx, audio_controls_top + label_h };
            DrawTextW(hdc, delay_label, -1, &label_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

            DmRect track = app->insp_audio_delay_track_rect;
            fill_solid(hdc, track, (COLORREF)dm_rgb_to_colorref(pal->surface_3));
            int track_w = track.right - track.left;
            int fill_w = (int)((double)track_w * (app->settings.audio_hover_delay_ms - 100) / 1900.0);
            if (fill_w < 0) fill_w = 0;
            if (fill_w > track_w) fill_w = track_w;
            if (fill_w > 0) {
                DmRect fill = { track.left, track.top, track.left + fill_w, track.bottom };
                fill_solid(hdc, fill, (COLORREF)dm_rgb_to_colorref(pal->accent));
            }
            int knob_x = track.left + fill_w;
            DmRect knob = { knob_x - dm_ui_scale_px(5, (int32_t)app->dpi, app->settings.ui_scale_pct),
                            track.top - dm_ui_scale_px(3, (int32_t)app->dpi, app->settings.ui_scale_pct),
                            knob_x + dm_ui_scale_px(5, (int32_t)app->dpi, app->settings.ui_scale_pct),
                            track.bottom + dm_ui_scale_px(3, (int32_t)app->dpi, app->settings.ui_scale_pct) };
            RECT knob_rc = to_win_rect(knob);
            HBRUSH kb = CreateSolidBrush(dm_rgb_to_colorref(pal->accent));
            HGDIOBJ old_brush = SelectObject(hdc, kb);
            Ellipse(hdc, knob_rc.left, knob_rc.top, knob_rc.right, knob_rc.bottom);
            SelectObject(hdc, old_brush);
            DeleteObject(kb);

            DmRect audio_btns[2] = { app->insp_audio_loop_rect, app->insp_audio_play_rect };
            wchar_t audio_labels[2][40];
            _snwprintf(audio_labels[0], 40, L"Loop: %ls", app->settings.audio_preview_loop ? L"On" : L"Off");
            bool playing_this_audio = (app->audio_status == DM_SPEAKER_PLAYING &&
                                       dm_strcasecmp_ascii(app->playing_audio_path, ent->file_path) == 0);
            _snwprintf(audio_labels[1], 40, L"%ls", playing_this_audio ? L"Stop Preview" : L"Play Preview");
            for (int ai = 0; ai < 2; ++ai) {
                draw_rounded_panel_button(hdc, audio_btns[ai],
                    (COLORREF)dm_rgb_to_colorref(dm_theme_blend_rgb(pal->surface_1, pal->accent, ai == 0 && app->settings.audio_preview_loop ? 24 : 8)),
                    (COLORREF)dm_rgb_to_colorref(dm_theme_blend_rgb(pal->surface_1, pal->border, 34)));
                RECT wr = to_win_rect(audio_btns[ai]);
                SelectObject(hdc, app->font_small);
                SetTextColor(hdc, dm_rgb_to_colorref(pal->text_primary));
                DrawTextW(hdc, audio_labels[ai], -1, &wr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }
        } else {
            app->insp_audio_delay_track_rect = (DmRect){ 0, 0, 0, 0 };
            app->insp_audio_loop_rect = (DmRect){ 0, 0, 0, 0 };
            app->insp_audio_play_rect = (DmRect){ 0, 0, 0, 0 };
        }

        bool show_model_controls = (ent->kind == DM_MEDIA_MODEL &&
                                    (btn_top - y) >= dm_ui_scale_px(130, (int32_t)app->dpi, app->settings.ui_scale_pct));
        bool has_rig_caps = (ent->model_has_skeleton || ent->model_clip_count > 0);
        int model_block_h = 0;
        if (show_model_controls) {
            int row_h = dm_ui_scale_px(25, (int32_t)app->dpi, app->settings.ui_scale_pct);
            int gap_y = dm_ui_scale_px(5, (int32_t)app->dpi, app->settings.ui_scale_pct);
            model_block_h = row_h + gap_y;
            if (has_rig_caps) {
                model_block_h += row_h + gap_y;
                if (ent->model_animation_enabled) model_block_h += row_h + gap_y;
            }
        }
        int model_controls_top = show_model_controls ? (btn_top - model_block_h - 4) : btn_top;
        if (show_model_controls) {
            int row_h = dm_ui_scale_px(25, (int32_t)app->dpi, app->settings.ui_scale_pct);
            int gap_x = dm_ui_scale_px(5, (int32_t)app->dpi, app->settings.ui_scale_pct);
            int gap_y = dm_ui_scale_px(5, (int32_t)app->dpi, app->settings.ui_scale_pct);
            int tw = rx - lx;
            int w_bi = (tw - 2 * gap_x) * 28 / 100;
            int w_bl = (tw - 2 * gap_x) * 28 / 100;
            int cy = model_controls_top;

            DmModelRendererMode eff_r = ent->model_has_renderer_override
                ? ent->model_renderer_override
                : app->settings.models_default_renderer;
            app->insp_mdl_builtin_rect = (DmRect){ lx, cy, lx + w_bi, cy + row_h };
            app->insp_mdl_blender_rect = (DmRect){ lx + w_bi + gap_x, cy, lx + w_bi + gap_x + w_bl, cy + row_h };
            app->insp_mdl_full_preview_rect = (DmRect){ lx + w_bi + w_bl + 2 * gap_x, cy, rx, cy + row_h };

            char ext_chk[16] = "";
            dm_path_extension(ent->file_path, ext_chk, sizeof(ext_chk));
            bool is_gltf_ext = (dm_strcasecmp_ascii(ext_chk, ".glb") == 0 || dm_strcasecmp_ascii(ext_chk, ".gltf") == 0);
            DmRect rbtns[3] = { app->insp_mdl_builtin_rect, app->insp_mdl_blender_rect, app->insp_mdl_full_preview_rect };
            const wchar_t *rlbls[3] = { L"Built-in", L"Blender", is_gltf_ext ? L"Open With..." : L"Full Preview" };
            bool ract[3] = { eff_r == DM_MODEL_RENDERER_BUILTIN, eff_r == DM_MODEL_RENDERER_BLENDER, false };
            for (int ri = 0; ri < 3; ++ri) {
                draw_rounded_panel_button(hdc, rbtns[ri],
                    (COLORREF)dm_rgb_to_colorref(dm_theme_blend_rgb(pal->surface_1, pal->accent, ract[ri] ? 26 : 8)),
                    (COLORREF)dm_rgb_to_colorref(ract[ri] ? pal->accent : dm_theme_blend_rgb(pal->surface_1, pal->border, 34)));
                RECT wr = to_win_rect(rbtns[ri]);
                SelectObject(hdc, app->font_small);
                SetTextColor(hdc, dm_rgb_to_colorref(pal->text_primary));
                DrawTextW(hdc, rlbls[ri], -1, &wr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }
            cy += row_h + gap_y;

            if (has_rig_caps) {
                app->insp_mdl_anim_chk_rect = (DmRect){ lx, cy, rx, cy + row_h };
                draw_rounded_panel_button(hdc, app->insp_mdl_anim_chk_rect,
                    (COLORREF)dm_rgb_to_colorref(dm_theme_blend_rgb(pal->surface_1, pal->accent, ent->model_animation_enabled ? 22 : 6)),
                    (COLORREF)dm_rgb_to_colorref(dm_theme_blend_rgb(pal->surface_1, pal->border, 34)));
                wchar_t chk_lbl[96];
                _snwprintf(chk_lbl, 96, L"[%ls] Enable animation  (%u bones, %u clips)",
                           ent->model_animation_enabled ? L"x" : L" ",
                           ent->model_bone_count, ent->model_clip_count);
                RECT cwr = to_win_rect(app->insp_mdl_anim_chk_rect);
                cwr.left += 8;
                SelectObject(hdc, app->font_small);
                SetTextColor(hdc, dm_rgb_to_colorref(pal->text_primary));
                DrawTextW(hdc, chk_lbl, -1, &cwr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                cy += row_h + gap_y;

                if (ent->model_animation_enabled) {
                    if (ent->model_clip_count > 0) {
                        int w1 = (tw - 2 * gap_x) * 36 / 100;
                        int w2 = (tw - 2 * gap_x) * 28 / 100;
                        app->insp_mdl_clip_rect = (DmRect){ lx, cy, lx + w1, cy + row_h };
                        app->insp_mdl_bake_pose_rect = (DmRect){ lx + w1 + gap_x, cy, lx + w1 + gap_x + w2, cy + row_h };
                        app->insp_mdl_presenter_rect = (DmRect){ lx + w1 + w2 + 2 * gap_x, cy, rx, cy + row_h };
                        wchar_t clip_lbl[48];
                        _snwprintf(clip_lbl, 48, L"Clip %d/%u", ent->model_active_clip + 1, ent->model_clip_count);
                        DmRect cbtns[3] = { app->insp_mdl_clip_rect, app->insp_mdl_bake_pose_rect, app->insp_mdl_presenter_rect };
                        const wchar_t *clbls[3] = { clip_lbl, L"Bake Pose", L"Bone Presenter" };
                        for (int ci = 0; ci < 3; ++ci) {
                            draw_rounded_panel_button(hdc, cbtns[ci],
                                (COLORREF)dm_rgb_to_colorref(dm_theme_blend_rgb(pal->surface_1, pal->accent, ci == 2 ? 22 : 10)),
                                (COLORREF)dm_rgb_to_colorref(dm_theme_blend_rgb(pal->surface_1, pal->border, 34)));
                            RECT cbr = to_win_rect(cbtns[ci]);
                            SelectObject(hdc, app->font_small);
                            SetTextColor(hdc, dm_rgb_to_colorref(pal->text_primary));
                            DrawTextW(hdc, clbls[ci], -1, &cbr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                        }
                    } else {
                        app->insp_mdl_clip_rect = (DmRect){ 0, 0, 0, 0 };
                        app->insp_mdl_bake_pose_rect = (DmRect){ 0, 0, 0, 0 };
                        int w_pres = dm_ui_scale_px(116, (int32_t)app->dpi, app->settings.ui_scale_pct);
                        app->insp_mdl_presenter_rect = (DmRect){ rx - w_pres, cy, rx, cy + row_h };
                        RECT ncr = { lx, cy, rx - w_pres - gap_x, cy + row_h };
                        SelectObject(hdc, app->font_small);
                        SetTextColor(hdc, dm_rgb_to_colorref(pal->text_muted));
                        DrawTextW(hdc, L"No animation clips in file", -1, &ncr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                        draw_rounded_panel_button(hdc, app->insp_mdl_presenter_rect,
                            (COLORREF)dm_rgb_to_colorref(dm_theme_blend_rgb(pal->surface_1, pal->accent, 22)),
                            (COLORREF)dm_rgb_to_colorref(dm_theme_blend_rgb(pal->surface_1, pal->border, 34)));
                        RECT pbr = to_win_rect(app->insp_mdl_presenter_rect);
                        SetTextColor(hdc, dm_rgb_to_colorref(pal->text_primary));
                        DrawTextW(hdc, L"Bone Presenter", -1, &pbr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                    }
                } else {
                    app->insp_mdl_clip_rect = (DmRect){ 0, 0, 0, 0 };
                    app->insp_mdl_bake_pose_rect = (DmRect){ 0, 0, 0, 0 };
                    app->insp_mdl_presenter_rect = (DmRect){ 0, 0, 0, 0 };
                }
            } else {
                app->insp_mdl_anim_chk_rect = (DmRect){ 0, 0, 0, 0 };
                app->insp_mdl_clip_rect = (DmRect){ 0, 0, 0, 0 };
                app->insp_mdl_bake_pose_rect = (DmRect){ 0, 0, 0, 0 };
                app->insp_mdl_presenter_rect = (DmRect){ 0, 0, 0, 0 };
            }
        } else {
            app->insp_mdl_builtin_rect = (DmRect){ 0, 0, 0, 0 };
            app->insp_mdl_blender_rect = (DmRect){ 0, 0, 0, 0 };
            app->insp_mdl_full_preview_rect = (DmRect){ 0, 0, 0, 0 };
            app->insp_mdl_anim_chk_rect = (DmRect){ 0, 0, 0, 0 };
            app->insp_mdl_clip_rect = (DmRect){ 0, 0, 0, 0 };
            app->insp_mdl_bake_pose_rect = (DmRect){ 0, 0, 0, 0 };
            app->insp_mdl_presenter_rect = (DmRect){ 0, 0, 0, 0 };
        }

        wchar_t wname[DM_MAX_NAME], wpath[DM_MAX_PATH], wcodec[64];
        utf8_to_wide(ent->file_name, wname, DM_MAX_NAME);
        utf8_to_wide(ent->file_path, wpath, DM_MAX_PATH);
        if (ent->kind == DM_MEDIA_AUDIO) {
            utf8_to_wide(ent->audio_wave.valid ? ent->audio_wave.codec_label : "audio", wcodec, 64);
        } else if (ent->kind == DM_MEDIA_OTHER || ent->kind == DM_MEDIA_MODEL) {
            utf8_to_wide(dm_thumb_source_label(ent->thumb_source), wcodec, 64);
        } else {
            utf8_to_wide(ent->preview.ready ? ent->preview.media.codec_label : (still ? "high-res still" : "poster"), wcodec, 64);
        }

        SelectObject(hdc, app->font_title);
        SetTextColor(hdc, dm_rgb_to_colorref(pal->text_primary));
        RECT nrc = { lx, y, rx, y + 24 };
        DrawTextW(hdc, wname, -1, &nrc, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        y += 28;

        wchar_t det[640];
        double kb = (double)ent->file_size / 1024.0;
        if (ent->kind == DM_MEDIA_AUDIO) {
            _snwprintf(
                det,
                640,
                L"Type: AUDIO (Hover Audition %d%%)\nSample Rate: %d Hz  |  Channels: %d\nDuration: %lld ms\nSize: %.1f KB  |  Codec: %ls\nCache: In-memory waveform (Not baked)\nPath: %ls",
                app->settings.audio_preview_volume_pct,
                ent->audio_wave.sample_rate,
                ent->audio_wave.channels,
                (long long)ent->audio_wave.duration_ms,
                kb,
                wcodec,
                wpath
            );
        } else if (ent->kind == DM_MEDIA_MODEL) {
            char cap_str[128] = "";
            wchar_t wcap[128] = L"", wdiag[128] = L"";
            dm_model_format_capability_summary(
                ent->model_has_mesh, ent->model_has_skeleton,
                ent->model_bone_count, ent->model_clip_count,
                cap_str, sizeof(cap_str));
            utf8_to_wide(cap_str, wcap, 128);
            utf8_to_wide(ent->model_diag_msg, wdiag, 128);
            _snwprintf(
                det,
                640,
                L"Type: 3D MODEL (%ls)\nThumbnail: %d x %d  |  Size: %.1f KB\n%ls%ls%ls\nPath: %ls",
                wcodec,
                ent->thumb_width,
                ent->thumb_height,
                kb,
                wcap,
                wdiag[0] ? L"\nNote: " : L"",
                wdiag[0] ? wdiag : L"",
                wpath
            );
        } else {
            int32_t sw = ent->preview.ready ? ent->preview.media.source_width : (still ? still->width : ent->thumb_width);
            int32_t sh = ent->preview.ready ? ent->preview.media.source_height : (still ? still->height : ent->thumb_height);
            _snwprintf(
                det,
                640,
                L"Type: %hs%ls\nResolution: %d x %d\nSize: %.1f KB\nCodec: %ls\nPreview: 5s Muted (Space for QuickLook)\nPath: %ls",
                dm_media_kind_label(ent->kind),
                ent->kind == DM_MEDIA_VIDEO ? L" (Silent 5s)" : L"",
                sw,
                sh,
                kb,
                wcodec,
                wpath
            );
        }
        int det_bottom = show_audio_controls ? audio_controls_top : (show_model_controls ? model_controls_top : btn_top);
        SelectObject(hdc, app->font_mono);
        SetTextColor(hdc, dm_rgb_to_colorref(pal->text_muted));
        RECT drc = { lx, y, rx, det_bottom - 8 };
        DrawTextW(hdc, det, -1, &drc, DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS);

        int gap = 5;
        int total_w = rx - lx;
        int bw = (total_w - 3 * gap) / 4;
        if (bw >= 44 && btn_top > y + 20) {
            app->insp_btn_quicklook  = (DmRect){ lx, btn_top, lx + bw, btn_top + btn_h };
            app->insp_btn_browse     = (DmRect){ lx + bw + gap, btn_top, lx + 2 * bw + gap, btn_top + btn_h };
            app->insp_btn_djv        = (DmRect){ lx + 2 * (bw + gap), btn_top, lx + 3 * bw + 2 * gap, btn_top + btn_h };
            app->insp_btn_everything = (DmRect){ lx + 3 * (bw + gap), btn_top, rx, btn_top + btn_h };

            DmRect btns[4] = { app->insp_btn_quicklook, app->insp_btn_browse, app->insp_btn_djv, app->insp_btn_everything };
            const wchar_t *blbls[4] = { L"Look", L"Reveal", L"DJV", L"Find" };
            SelectObject(hdc, app->font_small);
            SetTextColor(hdc, dm_rgb_to_colorref(pal->text_primary));
            for (int bi = 0; bi < 4; ++bi) {
                draw_rounded_panel_button(hdc, btns[bi],
                    (COLORREF)dm_rgb_to_colorref(dm_theme_blend_rgb(pal->surface_1, 0x000000u, pal->is_dark ? 10 : 7)),
                    (COLORREF)dm_rgb_to_colorref(dm_theme_blend_rgb(pal->surface_1, pal->border, 34)));
                RECT wr = to_win_rect(btns[bi]);
                DrawTextW(hdc, blbls[bi], -1, &wr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }
        } else {
            app->insp_btn_quicklook = (DmRect){ 0, 0, 0, 0 };
            app->insp_btn_browse = (DmRect){ 0, 0, 0, 0 };
            app->insp_btn_djv = (DmRect){ 0, 0, 0, 0 };
            app->insp_btn_everything = (DmRect){ 0, 0, 0, 0 };
        }
    } else {
        app->insp_btn_quicklook = (DmRect){ 0, 0, 0, 0 };
        app->insp_btn_browse = (DmRect){ 0, 0, 0, 0 };
        app->insp_btn_djv = (DmRect){ 0, 0, 0, 0 };
        app->insp_btn_everything = (DmRect){ 0, 0, 0, 0 };
        app->insp_audio_delay_track_rect = (DmRect){ 0, 0, 0, 0 };
        app->insp_audio_loop_rect = (DmRect){ 0, 0, 0, 0 };
        app->insp_audio_play_rect = (DmRect){ 0, 0, 0, 0 };
        app->insp_mdl_builtin_rect = (DmRect){ 0, 0, 0, 0 };
        app->insp_mdl_blender_rect = (DmRect){ 0, 0, 0, 0 };
        app->insp_mdl_full_preview_rect = (DmRect){ 0, 0, 0, 0 };
        app->insp_mdl_anim_chk_rect = (DmRect){ 0, 0, 0, 0 };
        app->insp_mdl_clip_rect = (DmRect){ 0, 0, 0, 0 };
        app->insp_mdl_bake_pose_rect = (DmRect){ 0, 0, 0, 0 };
        app->insp_mdl_presenter_rect = (DmRect){ 0, 0, 0, 0 };
        SelectObject(hdc, app->font_ui);
        SetTextColor(hdc, dm_rgb_to_colorref(pal->text_muted));
        DrawTextW(hdc, L"Select a file or folder", -1, &stage_win, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    LeaveCriticalSection(&app->media_lock);
}

static void draw_drop_zone_highlight(HDC hdc, const DmAppState *app) {
    if (app->active_drop_zone == DM_DROP_ZONE_NONE) return;
    DmRect zr = { 0, 0, 0, 0 };
    if (app->active_drop_zone == DM_DROP_ZONE_LOCATION) {
        zr = app->layout.location_bar;
    } else if (app->active_drop_zone == DM_DROP_ZONE_TREE || app->active_drop_zone == DM_DROP_ZONE_BOOKMARKS) {
        zr = (app->view_mode == DM_VIEW_HOME && app->active_drop_zone == DM_DROP_ZONE_BOOKMARKS)
            ? app->layout.gallery_rect
            : app->layout.nav_rect;
    } else if (app->active_drop_zone == DM_DROP_ZONE_INSPECTOR) {
        zr = app->layout.inspector_rect;
    } else {
        zr = app->layout.gallery_rect;
    }
    if (zr.right > zr.left && zr.bottom > zr.top) {
        COLORREF c = app->active_drop_valid ? dm_rgb_to_colorref(app->theme_pal.accent)
                                            : dm_rgb_to_colorref(app->theme_pal.error);
        draw_frame_rect(hdc, zr, c, 3);
    }
}

static void draw_status_bar(HDC hdc, DmAppState *app) {
    if (!app->layout.status_visible) return;
    const DmThemePalette *pal = &app->theme_pal;
    fill_chrome_surface(hdc, app, app->layout.status_bar_rect, app->theme_gdi.br_surface_1, pal->surface_1);
    HPEN p = CreatePen(PS_SOLID, 1, (COLORREF)dm_rgb_to_colorref(pal->border));
    HPEN old = (HPEN)SelectObject(hdc, p);
    MoveToEx(hdc, 0, app->layout.status_bar_rect.top, NULL);
    LineTo(hdc, app->layout.client_w, app->layout.status_bar_rect.top);
    SelectObject(hdc, old);
    DeleteObject(p);

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, app->font_mono);
    SetTextColor(hdc, app->quicklook_prompt_banner ? dm_rgb_to_colorref(pal->warning)
                                                   : dm_rgb_to_colorref(pal->text_muted));

    wchar_t ws[512];
    utf8_to_wide(app->status_text, ws, 512);
    RECT sr = { 12, app->layout.status_bar_rect.top, app->layout.client_w - 160, app->layout.status_bar_rect.bottom };
    DrawTextW(hdc, ws, -1, &sr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    if (app->quicklook_prompt_banner) {
        SetTextColor(hdc, dm_rgb_to_colorref(pal->accent));
        RECT cr = { app->layout.client_w - 156, app->layout.status_bar_rect.top, app->layout.client_w - 10, app->layout.status_bar_rect.bottom };
        DrawTextW(hdc, L"[QuickLook Settings]", -1, &cr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
}

/* ============================================================================
 * Address & Search Subclassing for Keyboard Handling
 * ========================================================================== */

static void begin_address_edit(DmAppState *app) {
    if (!app->addr_edit) return;
    app->editing_address = true;
    wchar_t wpath[DM_MAX_PATH] = L"";
    utf8_to_wide(app->active_folder, wpath, DM_MAX_PATH);
    SetWindowTextW(app->addr_edit, wpath);
    DmRect br = app->layout.breadcrumb_rect;
    MoveWindow(app->addr_edit, br.left, br.top, br.right - br.left, br.bottom - br.top, TRUE);
    ShowWindow(app->addr_edit, SW_SHOW);
    SetFocus(app->addr_edit);
    SendMessageW(app->addr_edit, EM_SETSEL, 0, -1);
}

static void end_address_edit(DmAppState *app, bool commit) {
    if (!app->editing_address) return;
    app->editing_address = false;
    ShowWindow(app->addr_edit, SW_HIDE);
    if (commit) {
        wchar_t wbuf[DM_MAX_PATH] = L"";
        GetWindowTextW(app->addr_edit, wbuf, DM_MAX_PATH);
        char path[DM_MAX_PATH] = "";
        wide_to_utf8(wbuf, path, sizeof(path));
        if (path[0]) {
            open_folder(app, path, true);
        }
    }
    SetFocus(app->hwnd);
    invalidate_dm_rect(app->hwnd, app->layout.location_bar);
}

static LRESULT CALLBACK addr_edit_proc(HWND edit, UINT msg, WPARAM wParam, LPARAM lParam) {
    DmAppState *app = (DmAppState *)GetWindowLongPtrW(edit, GWLP_USERDATA);
    if (!app) return DefWindowProcW(edit, msg, wParam, lParam);
    if (msg == WM_KEYDOWN) {
        if (wParam == VK_RETURN) {
            end_address_edit(app, true);
            return 0;
        }
        if (wParam == VK_ESCAPE) {
            end_address_edit(app, false);
            return 0;
        }
    } else if (msg == WM_KILLFOCUS) {
        end_address_edit(app, false);
    }
    return CallWindowProcW(app->orig_addr_proc, edit, msg, wParam, lParam);
}

static LRESULT CALLBACK search_edit_proc(HWND edit, UINT msg, WPARAM wParam, LPARAM lParam) {
    DmAppState *app = (DmAppState *)GetWindowLongPtrW(edit, GWLP_USERDATA);
    if (!app) return DefWindowProcW(edit, msg, wParam, lParam);
    if (msg == WM_KEYDOWN && wParam == VK_ESCAPE) {
        SetFocus(app->hwnd);
        return 0;
    }
    return CallWindowProcW(app->orig_search_proc, edit, msg, wParam, lParam);
}

/* ============================================================================
 * Main Window Input & Message Handlers
 * ========================================================================== */

static void select_visible_index(DmAppState *app, int new_vi) {
    if (app->view_mode != DM_VIEW_FOLDER || app->visible_count == 0) return;
    if (new_vi < 0) new_vi = 0;
    if (new_vi >= (int)app->visible_count) new_vi = (int)app->visible_count - 1;
    int old_vi = app->selected_vis_index;

    EnterCriticalSection(&app->media_lock);
    for (size_t i = 0; i < app->entry_count; ++i) {
        app->entries[i].selected = false;
    }
    app->entries[app->visible_indices[new_vi]].selected = true;
    app->selected_vis_index = new_vi;
    app->selection_anchor_vis = new_vi;
    LeaveCriticalSection(&app->media_lock);

    DmRect cr;
    if (dm_ui_card_rect(&app->layout, (size_t)new_vi, &cr)) {
        if (cr.top < app->layout.gallery_rect.top) {
            app->scroll_y -= (app->layout.gallery_rect.top - cr.top + app->layout.pad);
        } else if (cr.bottom > app->layout.gallery_rect.bottom) {
            app->scroll_y += (cr.bottom - app->layout.gallery_rect.bottom + app->layout.pad);
        }
        if (app->scroll_y < 0) app->scroll_y = 0;
        recompute_layout(app);
    }

    if (old_vi != new_vi) {
        DmRect old_r, new_r;
        if (old_vi >= 0 && dm_ui_card_rect(&app->layout, (size_t)old_vi, &old_r)) {
            invalidate_dm_rect(app->hwnd, old_r);
        }
        if (dm_ui_card_rect(&app->layout, (size_t)new_vi, &new_r)) {
            invalidate_dm_rect(app->hwnd, new_r);
        }
        if (app->layout.inspector_visible) {
            invalidate_dm_rect(app->hwnd, app->layout.inspector_rect);
        }
    }
    pump_visible_previews(app);
    request_selected_still_decode(app);
    ensure_selected_model_info_loaded(app);
}

static void start_outbound_file_drag(DmAppState *app, int pressed_vis) {
    if (!app || pressed_vis < 0 || (size_t)pressed_vis >= app->visible_count) return;
    stop_hover_audio(app, false);

    size_t max_items = app->visible_count;
    if (max_items > DM_SAFE_MAX_DROP_ITEMS) max_items = DM_SAFE_MAX_DROP_ITEMS;
    size_t *idx_buf = (size_t *)calloc(max_items, sizeof(size_t));
    wchar_t **wpaths = (wchar_t **)calloc(max_items, sizeof(wchar_t *));
    if (!idx_buf || !wpaths) {
        free(idx_buf);
        free(wpaths);
        return;
    }
    size_t drag_n = 0;
    size_t wcount = 0;

    EnterCriticalSection(&app->media_lock);
    DmMediaEntry *vis_ordered = (DmMediaEntry *)calloc(app->visible_count, sizeof(DmMediaEntry));
    if (vis_ordered) {
        for (size_t vi = 0; vi < app->visible_count; ++vi) {
            vis_ordered[vi] = app->entries[app->visible_indices[vi]];
        }
        drag_n = dm_gallery_input_collect_drag_indices(
            vis_ordered, app->visible_count, (size_t)pressed_vis, idx_buf, max_items);
        for (size_t i = 0; i < drag_n; ++i) {
            size_t ent_idx = app->visible_indices[idx_buf[i]];
            const char *fp = app->entries[ent_idx].file_path;
            if (!dm_shell_is_cache_internal_path(fp)) {
                wchar_t *wp = (wchar_t *)calloc(DM_MAX_PATH, sizeof(wchar_t));
                if (wp) {
                    utf8_to_wide(fp, wp, DM_MAX_PATH);
                    wpaths[wcount++] = wp;
                }
            }
        }
        free(vis_ordered);
    }
    LeaveCriticalSection(&app->media_lock);

    if (wcount > 0) {
        DWORD perf = DROPEFFECT_NONE;
        DmDragResult res = dm_drag_source_begin_files_ex(
            app->hwnd,
            (const wchar_t *const *)wpaths,
            wcount,
            NULL,
            DROPEFFECT_COPY | DROPEFFECT_MOVE,
            &perf);
        if (res == DM_DRAG_RES_MOVED) {
            snprintf(app->status_text, sizeof(app->status_text), "Moved %zu file(s) to target application.", wcount);
            if (app->view_mode == DM_VIEW_FOLDER && app->active_folder[0]) {
                open_folder(app, app->active_folder, false);
            }
        } else if (res == DM_DRAG_RES_COPIED) {
            snprintf(app->status_text, sizeof(app->status_text), "Copied %zu file(s) into target application.", wcount);
        } else if (res == DM_DRAG_RES_CANCELLED) {
            snprintf(app->status_text, sizeof(app->status_text), "Drag cancelled.");
        }
        invalidate_dm_rect(app->hwnd, app->layout.status_bar_rect);
    }

    for (size_t i = 0; i < wcount; ++i) {
        free(wpaths[i]);
    }
    free(wpaths);
    free(idx_buf);
}

static void handle_keydown(DmAppState *app, WPARAM vk) {
    bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;

    if (ctrl && (vk == 'L' || vk == 'l')) {
        begin_address_edit(app);
        return;
    }
    if (ctrl && (vk == 'F' || vk == 'f')) {
        if (app->search_edit) {
            SetFocus(app->search_edit);
            SendMessageW(app->search_edit, EM_SETSEL, 0, -1);
        }
        return;
    }
    if (ctrl && vk == VK_OEM_COMMA) {
        execute_command(app, DM_CMD_SETTINGS, 0, 0);
        return;
    }
    if (vk == VK_F5) {
        execute_command(app, DM_CMD_REFRESH, 0, 0);
        return;
    }
    if (alt && vk == VK_LEFT) { execute_command(app, DM_CMD_BACK, 0, 0); return; }
    if (alt && vk == VK_RIGHT) { execute_command(app, DM_CMD_FORWARD, 0, 0); return; }
    if (alt && vk == VK_UP) { execute_command(app, DM_CMD_UP, 0, 0); return; }
    if (alt && vk == VK_HOME) { execute_command(app, DM_CMD_HOME, 0, 0); return; }

    if (shift && !alt && !ctrl && GetFocus() == app->hwnd) {
        if (vk == VK_LEFT) { execute_command(app, DM_CMD_BACK, 0, 0); return; }
        if (vk == VK_RIGHT) { execute_command(app, DM_CMD_FORWARD, 0, 0); return; }
        if (vk == VK_UP) { execute_command(app, DM_CMD_UP, 0, 0); return; }
    }

    HWND focused = GetFocus();
    bool focus_inside_app = focused == app->hwnd || (focused && IsChild(app->hwnd, focused));
    bool focus_is_text_entry = focused == app->addr_edit || focused == app->search_edit;
    if (vk == VK_SPACE && !ctrl && !alt && focus_inside_app && !focus_is_text_entry) {
        if (app->view_mode == DM_VIEW_FOLDER) {
            trigger_quicklook_selected(app);
        }
        return;
    }

    if (app->view_mode == DM_VIEW_FOLDER && app->visible_count > 0 && GetFocus() == app->hwnd) {
        int cur = app->selected_vis_index >= 0 ? app->selected_vis_index : 0;
        int cols = app->layout.cols > 0 ? app->layout.cols : 1;
        if (vk == VK_RIGHT) select_visible_index(app, cur + 1);
        else if (vk == VK_LEFT) select_visible_index(app, cur - 1);
        else if (vk == VK_DOWN) select_visible_index(app, cur + cols);
        else if (vk == VK_UP) select_visible_index(app, cur - cols);
        else if (vk == VK_HOME) select_visible_index(app, 0);
        else if (vk == VK_END) select_visible_index(app, (int)app->visible_count - 1);
        else if (vk == VK_RETURN) {
            char sel[DM_MAX_PATH] = "";
            DmMediaKind k = DM_MEDIA_UNKNOWN;
            if (get_selected_file_path(app, sel, sizeof(sel), &k)) {
                if (k == DM_MEDIA_FOLDER) open_folder(app, sel, true);
                else trigger_open_default_selected(app);
            }
        }
    }
}

static LRESULT CALLBACK main_wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    DmAppState *app = (DmAppState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    LRESULT shell_menu_result = 0;
    if (dm_shell_context_menu_handle_message(msg, wParam, lParam, &shell_menu_result)) {
        return shell_menu_result;
    }

    switch (msg) {
        case WM_CREATE: {
            CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
            app = (DmAppState *)cs->lpCreateParams;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)app);
            app->hwnd = hwnd;
            app->dpi = GetDpiForWindow(hwnd);
            if (app->dpi == 0) app->dpi = 96;
            app->window_active = true;

            app->addr_edit = CreateWindowExW(
                0, L"EDIT", L"",
                WS_CHILD | WS_BORDER | ES_AUTOHSCROLL,
                0, 0, 200, 24, hwnd, (HMENU)(INT_PTR)IDC_ADDR_EDIT, cs->hInstance, NULL
            );
            SetWindowLongPtrW(app->addr_edit, GWLP_USERDATA, (LONG_PTR)app);
            app->orig_addr_proc = (WNDPROC)SetWindowLongPtrW(app->addr_edit, GWLP_WNDPROC, (LONG_PTR)addr_edit_proc);

            app->search_edit = CreateWindowExW(
                0, L"EDIT", L"",
                WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
                0, 0, 180, 24, hwnd, (HMENU)(INT_PTR)IDC_SEARCH_EDIT, cs->hInstance, NULL
            );
            SetWindowLongPtrW(app->search_edit, GWLP_USERDATA, (LONG_PTR)app);
            app->orig_search_proc = (WNDPROC)SetWindowLongPtrW(app->search_edit, GWLP_WNDPROC, (LONG_PTR)search_edit_proc);
            SendMessageW(app->search_edit, EM_SETCUEBANNER, FALSE, (LPARAM)L"Search folder (Ctrl+F)...");

            refresh_theme_and_fonts(app, true);
            recompute_layout(app);
            app->drop_target = dm_dragdrop_register_ex(hwnd, app, drop_context_resolve_cb, drop_feedback_cb, drop_commit_cb);
            return 0;
        }

        case WM_CAPTURECHANGED:
            if (app) app->dragging_audio_delay = false;
            break;

        case WM_ERASEBKGND:
            return 1;

        case WM_THEMECHANGED:
        case WM_SYSCOLORCHANGE:
        case WM_SETTINGCHANGE:
            if (app) {
                refresh_theme_and_fonts(app, false);
            }
            return 0;

        case WM_SIZE:
            if (app) {
                recompute_layout(app);
                pump_visible_previews(app);
                request_selected_still_decode(app);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;

        case WM_DPICHANGED:
            if (app) {
                app->dpi = HIWORD(wParam);
                dm_theme_gdi_rebuild(&app->theme_gdi, &app->theme_pal, (int32_t)app->dpi);
                create_fonts_for_dpi(app, app->dpi);
                RECT *sug = (RECT *)lParam;
                SetWindowPos(hwnd, NULL, sug->left, sug->top, sug->right - sug->left, sug->bottom - sug->top,
                             SWP_NOZORDER | SWP_NOACTIVATE);
                recompute_layout(app);
                request_selected_still_decode(app);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;

        case WM_ACTIVATE:
            if (app) {
                app->window_active = (LOWORD(wParam) != WA_INACTIVE);
                dm_theme_apply_window_chrome(hwnd, &app->settings, &app->theme_pal, false, app->window_active, NULL);
                dm_scheduler_set_paused_inactive(&app->scheduler, app->settings.pause_inactive && !app->window_active);
                if (!app->window_active) {
                    stop_hover_audio(app, true);
                } else if (app->view_mode == DM_VIEW_FOLDER) {
                    app->last_anim_tick_ms = GetTickCount64();
                    pump_visible_previews(app);
                }
            }
            return 0;

        case WM_CTLCOLOREDIT:
            if (app) {
                HDC hdc = (HDC)wParam;
                SetTextColor(hdc, (COLORREF)dm_rgb_to_colorref(app->theme_pal.text_primary));
                SetBkColor(hdc, (COLORREF)dm_rgb_to_colorref(app->theme_pal.surface_2));
                return (LRESULT)(app->edit_brush ? app->edit_brush : GetStockObject(BLACK_BRUSH));
            }
            break;

        case WM_COMMAND: {
            if (!app) break;
            int id = LOWORD(wParam);
            int code = HIWORD(wParam);

            if (id == IDC_SEARCH_EDIT && code == EN_CHANGE) {
                wchar_t wq[128] = L"";
                GetWindowTextW(app->search_edit, wq, 128);
                wide_to_utf8(wq, app->search_query, sizeof(app->search_query));
                apply_filter_and_sort(app, NULL);
                pump_visible_previews(app);
                invalidate_dm_rect(hwnd, app->layout.gallery_rect);
                return 0;
            }
            if (id >= IDM_SORT_NAME && id <= IDM_SORT_FOLDERS_FIRST) {
                if (id == IDM_SORT_NAME) app->settings.sort_by = DM_SORT_NAME;
                else if (id == IDM_SORT_TYPE) app->settings.sort_by = DM_SORT_TYPE;
                else if (id == IDM_SORT_DATE) app->settings.sort_by = DM_SORT_DATE;
                else if (id == IDM_SORT_SIZE) app->settings.sort_by = DM_SORT_SIZE;
                else if (id == IDM_SORT_ASC) app->settings.sort_asc = true;
                else if (id == IDM_SORT_DESC) app->settings.sort_asc = false;
                else if (id == IDM_SORT_FOLDERS_FIRST) app->settings.folders_first = !app->settings.folders_first;
                dm_settings_save_store(&app->settings, db_set_cb, app->db);
                apply_filter_and_sort(app, NULL);
                pump_visible_previews(app);
                invalidate_dm_rect(hwnd, app->layout.gallery_rect);
                return 0;
            }
            if (id >= IDM_FILTER_ALL && id <= IDM_FILTER_FOLDER) {
                if (id == IDM_FILTER_ALL) app->filter_kind = DM_MEDIA_UNKNOWN;
                else if (id == IDM_FILTER_VIDEO) app->filter_kind = DM_MEDIA_VIDEO;
                else if (id == IDM_FILTER_GIF) app->filter_kind = DM_MEDIA_GIF;
                else if (id == IDM_FILTER_WEBP) app->filter_kind = DM_MEDIA_WEBP;
                else if (id == IDM_FILTER_PNG) app->filter_kind = DM_MEDIA_PNG;
                else if (id == IDM_FILTER_APNG) app->filter_kind = DM_MEDIA_APNG;
                else if (id == IDM_FILTER_JPEG) app->filter_kind = DM_MEDIA_JPEG;
                else if (id == IDM_FILTER_BMP) app->filter_kind = DM_MEDIA_BMP;
                else if (id == IDM_FILTER_TIFF) app->filter_kind = DM_MEDIA_TIFF;
                else if (id == IDM_FILTER_AUDIO) app->filter_kind = DM_MEDIA_AUDIO;
                else if (id == IDM_FILTER_MODEL) app->filter_kind = DM_MEDIA_MODEL;
                else if (id == IDM_FILTER_OTHER) app->filter_kind = DM_MEDIA_OTHER;
                else if (id == IDM_FILTER_FOLDER) app->filter_kind = DM_MEDIA_FOLDER;
                apply_filter_and_sort(app, NULL);
                pump_visible_previews(app);
                invalidate_dm_rect(hwnd, app->layout.gallery_rect);
                return 0;
            }
            if (id == IDM_CTX_OPEN_WITH) {
                char selected[DM_MAX_PATH] = "";
                DmMediaKind selected_kind = DM_MEDIA_UNKNOWN;
                if (get_selected_file_path(app, selected, sizeof(selected), &selected_kind) &&
                    selected_kind != DM_MEDIA_FOLDER) {
                    char message[256] = "";
                    dm_shell_open_with_dialog(hwnd, selected, message, sizeof(message));
                    dm_copy_str(app->status_text, sizeof(app->status_text), message);
                    invalidate_dm_rect(hwnd, app->layout.status_bar_rect);
                }
                return 0;
            }
            if (id == IDM_CTX_QUICKLOOK) {
                execute_command(app, DM_CMD_QUICKLOOK, 0, 0);
                return 0;
            }
            if (id == IDM_CTX_REVEAL_EXP) {
                execute_command(app, DM_CMD_BROWSE_LOCATION, 0, 0);
                return 0;
            }
            if (id == IDM_CTX_DJV) {
                execute_command(app, DM_CMD_DJV, 0, 0);
                return 0;
            }
            if (id == IDM_CTX_DJV_SEQUENCE) {
                trigger_djv_sequence_selected(app);
                return 0;
            }
            if (id == IDM_CTX_MODEL_CUSTOM) {
                trigger_model_custom_thumb(app);
                return 0;
            }
            if (id == IDM_CTX_MODEL_RESET) {
                trigger_model_reset_thumb(app);
                return 0;
            }
            if (id == IDM_CTX_RENDER_SEQUENCE) {
                trigger_render_sequence(app);
                return 0;
            }
            if (id == IDM_CTX_EVERYTHING) {
                execute_command(app, DM_CMD_EVERYTHING, 0, 0);
                return 0;
            }
            if (id == IDM_CTX_TOGGLE_PAUSE && app->selected_vis_index >= 0) {
                EnterCriticalSection(&app->media_lock);
                if ((size_t)app->selected_vis_index < app->visible_count) {
                    DmMediaEntry *ent = &app->entries[app->visible_indices[app->selected_vis_index]];
                    ent->preview.paused = !ent->preview.paused;
                }
                LeaveCriticalSection(&app->media_lock);
                invalidate_dm_rect(hwnd, app->layout.gallery_rect);
                return 0;
            }
            if (id == IDM_CTX_CYCLE_LOOP && app->selected_vis_index >= 0) {
                EnterCriticalSection(&app->media_lock);
                if ((size_t)app->selected_vis_index < app->visible_count) {
                    DmMediaEntry *ent = &app->entries[app->visible_indices[app->selected_vis_index]];
                    DmPreviewLoopMode cur = ent->preview.has_loop_override ? ent->preview.loop_override : app->settings.loop_mode;
                    DmPreviewLoopMode next = (cur == DM_LOOP_SOURCE) ? DM_LOOP_INFINITE : (cur == DM_LOOP_INFINITE ? DM_LOOP_OFF : DM_LOOP_SOURCE);
                    ent->preview.has_loop_override = true;
                    ent->preview.loop_override = next;
                    ent->preview.finished_segment = false;
                }
                LeaveCriticalSection(&app->media_lock);
                invalidate_dm_rect(hwnd, app->layout.gallery_rect);
                return 0;
            }
            if (id == IDM_CTX_BOOKMARK_DIR) {
                char sel_dir[DM_MAX_PATH] = "";
                DmMediaKind k = DM_MEDIA_UNKNOWN;
                if (get_selected_file_path(app, sel_dir, sizeof(sel_dir), &k) && k == DM_MEDIA_FOLDER) {
                    if (is_folder_bookmarked(app, sel_dir)) {
                        dm_db_remove_bookmark(app->db, sel_dir);
                    } else {
                        dm_db_add_bookmark(app->db, sel_dir, NULL);
                    }
                    reload_bookmarks(app);
                    rebuild_tree(app);
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }
            if (id >= IDM_TILE_SMALL && id <= IDM_TILE_AUTO) {
                app->settings.tile_size = (DmTileSize)(id - IDM_TILE_SMALL);
                dm_settings_save_store(&app->settings, db_set_cb, app->db);
                recompute_layout(app);
                pump_visible_previews(app);
                invalidate_dm_rect(hwnd, app->layout.gallery_rect);
                return 0;
            }
            if (id == IDM_CUSTOMIZE_TOOLBAR) {
                execute_command(app, DM_CMD_CUSTOMIZE_TOOLBAR, 0, 0);
                return 0;
            }
            if (id >= IDM_OVERFLOW_BASE && id < IDM_OVERFLOW_BASE + DM_MAX_TOOLBAR_ITEMS) {
                size_t oi = (size_t)(id - IDM_OVERFLOW_BASE);
                if (oi < app->layout.overflow_count) {
                    execute_command(app, app->layout.overflow_commands[oi],
                                    app->layout.overflow_btn_rect.left,
                                    app->layout.overflow_btn_rect.bottom);
                }
                return 0;
            }
            return 0;
        }

        case WM_COPYDATA: {
            COPYDATASTRUCT *cds = (COPYDATASTRUCT *)lParam;
            if (app && cds && cds->dwData == DM_COPYDATA_BOOKMARK && cds->lpData && cds->cbData > 0) {
                const char *folder = (const char *)cds->lpData;
                dm_db_add_bookmark(app->db, folder, NULL);
                reload_bookmarks(app);
                open_folder(app, folder, true);
                SetForegroundWindow(hwnd);
                return TRUE;
            }
            return FALSE;
        }

        case WM_DM_STILL_READY: {
            DmStillResultMsg *msg_res = (DmStillResultMsg *)lParam;
            if (app && msg_res) {
                if (msg_res->success && msg_res->bgra &&
                    msg_res->generation == InterlockedCompareExchange(&app->folder_generation, 0, 0)) {
                    dm_still_cache_insert(&app->still_cache, msg_res->file_path, msg_res->mtime,
                                          msg_res->file_size, msg_res->target_dim, msg_res->source_w,
                                          msg_res->source_h, msg_res->width, msg_res->height, msg_res->bgra);
                    if (app->layout.inspector_visible) {
                        invalidate_dm_rect(hwnd, app->layout.inspector_stage_rect);
                    }
                } else {
                    free(msg_res->bgra);
                }
                free(msg_res);
            }
            return 0;
        }

        case WM_DM_THUMB_READY: {
            if (!app) return 0;
            LONG gen = (LONG)wParam;
            size_t idx = (size_t)lParam;
            DmDatabase *cdb = active_cache_db(app);
            if (cdb) dm_db_get_cache_stats(cdb, &app->cache_stats);
            if (gen == InterlockedCompareExchange(&app->folder_generation, 0, 0) &&
                app->view_mode == DM_VIEW_FOLDER) {
                bool was_prepping = (app->prep_total > 0 && app->prep_done < app->prep_total);
                if (app->prep_done < app->prep_total) {
                    ++app->prep_done;
                }
                bool finished_now = (was_prepping && app->prep_done >= app->prep_total);
                if (finished_now) {
                    recompute_layout(app);
                    invalidate_dm_rect(hwnd, app->layout.gallery_rect);
                } else {
                    for (size_t vi = 0; vi < app->visible_count; ++vi) {
                        if (app->visible_indices[vi] == idx) {
                            DmRect cr;
                            if (dm_ui_card_rect(&app->layout, vi, &cr)) {
                                invalidate_dm_rect(hwnd, cr);
                            }
                            if ((int)vi == app->selected_vis_index && app->layout.inspector_visible) {
                                invalidate_dm_rect(hwnd, app->layout.inspector_rect);
                            }
                            break;
                        }
                    }
                    if (app->prep_total > 0) {
                        DmRect prep_strip = {
                            app->layout.gallery_rect.left,
                            app->layout.gallery_rect.top,
                            app->layout.gallery_rect.right,
                            app->layout.gallery_rect.top + 38
                        };
                        invalidate_dm_rect(hwnd, prep_strip);
                    }
                }
                invalidate_dm_rect(hwnd, app->layout.title_bar);
                pump_visible_previews(app);
            }
            return 0;
        }

        case WM_DM_PREVIEW_READY: {
            DmPreviewResultMsg *msg_res = (DmPreviewResultMsg *)lParam;
            if (app && msg_res) {
                dm_scheduler_release_reservation(&app->scheduler, msg_res->reserved_bytes);
                dm_scheduler_job_finished(&app->scheduler);
                bool accepted = false;
                size_t accepted_vi = (size_t)-1;

                EnterCriticalSection(&app->media_lock);
                size_t target_idx = msg_res->entry_index;
                if (target_idx >= app->entry_count ||
                    dm_strcasecmp_ascii(app->entries[target_idx].file_path, msg_res->file_path) != 0) {
                    target_idx = (size_t)-1;
                    for (size_t i = 0; i < app->entry_count; ++i) {
                        if (dm_strcasecmp_ascii(app->entries[i].file_path, msg_res->file_path) == 0) {
                            target_idx = i;
                            break;
                        }
                    }
                }
                if (target_idx < app->entry_count) {
                    DmMediaEntry *ent = &app->entries[target_idx];
                    if (dm_scheduler_should_accept_result(
                            &app->scheduler,
                            msg_res->folder_generation,
                            msg_res->request_id,
                            msg_res->file_path,
                            ent->preview.active_request_id,
                            ent->file_path)) {
                        ent->preview.loading = false;
                        if (msg_res->success && msg_res->media.frame_count > 0) {
                            dm_scheduler_release_card_preview(&app->scheduler, &ent->preview);
                            ent->preview.media = msg_res->media;
                            memset(&msg_res->media, 0, sizeof(msg_res->media));
                            ent->preview.ready = true;
                            ent->preview.failed = false;
                            ent->preview.current_frame_idx = 0;
                            ent->preview.elapsed_ms = 0;
                            ent->preview.loops_completed = 0;
                            ent->preview.finished_segment = false;
                            size_t real_bytes = dm_scheduler_estimate_media_bytes(&ent->preview.media);
                            ent->preview.accounted_bytes = real_bytes;
                            dm_scheduler_account_alloc(&app->scheduler, real_bytes);
                            accepted = true;
                        } else {
                            ent->preview.failed = true;
                        }
                    }
                }
                if (accepted) {
                    for (size_t vi = 0; vi < app->visible_count; ++vi) {
                        if (app->visible_indices[vi] == target_idx) {
                            accepted_vi = vi;
                            break;
                        }
                    }
                }
                LeaveCriticalSection(&app->media_lock);

                if (accepted && accepted_vi != (size_t)-1) {
                    DmRect cr;
                    if (dm_ui_card_rect(&app->layout, accepted_vi, &cr)) {
                        invalidate_dm_rect(hwnd, cr);
                    }
                    if ((int)accepted_vi == app->selected_vis_index && app->layout.inspector_visible) {
                        invalidate_dm_rect(hwnd, app->layout.inspector_rect);
                    }
                }
                dm_decoded_media_free(&msg_res->media);
                free(msg_res);
                pump_visible_previews(app);
            }
            return 0;
        }

        case WM_DM_FILE_CHANGED: {
            bool is_removal = (wParam != 0);
            char *changed_path = (char *)lParam;
            if (app && changed_path && app->view_mode == DM_VIEW_FOLDER) {
                DmDatabase *cdb = active_cache_db(app);
                if (cdb) dm_db_invalidate_thumbnail(cdb, changed_path);
                if (!is_removal) {
                    bool existed = false;
                    EnterCriticalSection(&app->media_lock);
                    for (size_t i = 0; i < app->entry_count; ++i) {
                        if (dm_strcasecmp_ascii(app->entries[i].file_path, changed_path) == 0) {
                            app->entries[i].thumb_ready = false;
                            app->entries[i].thumb_failed = false;
                            app->entries[i].live_updated = true;
                            dm_scheduler_release_card_preview(&app->scheduler, &app->entries[i].preview);
                            existed = true;
                            break;
                        }
                    }
                    LeaveCriticalSection(&app->media_lock);
                    if (existed) {
                        start_thumb_worker(app);
                        pump_visible_previews(app);
                        request_selected_still_decode(app);
                    } else {
                        open_folder(app, app->active_folder, false);
                    }
                } else {
                    open_folder(app, app->active_folder, false);
                }
            }
            free(changed_path);
            return 0;
        }

        case WM_DM_TRANSFER_PROGRESS: {
            DmTransferProgress *p = (DmTransferProgress *)lParam;
            if (app && p) {
                app->transfer_progress = *p;
                snprintf(app->status_text, sizeof(app->status_text), "%s files: %zu / %zu (%s)",
                         p->is_move ? "Moving" : "Copying",
                         p->items_done, p->items_total, p->current_item);
                invalidate_dm_rect(hwnd, app->layout.gallery_rect);
                invalidate_dm_rect(hwnd, app->layout.status_bar_rect);
            }
            free(p);
            return 0;
        }

        case WM_DM_TRANSFER_CONFLICT: {
            DmTransferConflictPrompt *prompt = (DmTransferConflictPrompt *)lParam;
            if (app && prompt) {
                show_transfer_conflict_modal(app, prompt);
            }
            return 0;
        }

        case WM_DM_TRANSFER_DONE: {
            DmTransferProgress *p = (DmTransferProgress *)lParam;
            if (app) {
                app->transfer_active = false;
                app->transfer_cancel_rect = (DmRect){ 0, 0, 0, 0 };
                if (app->transfer_session) {
                    dm_transfer_session_free(app->transfer_session);
                    app->transfer_session = NULL;
                }
                if (p) {
                    if (p->cancelled) {
                        snprintf(app->status_text, sizeof(app->status_text),
                                 "Transfer cancelled (%zu completed, %zu skipped).",
                                 p->items_copied_or_moved, p->items_skipped);
                    } else if (p->items_failed > 0) {
                        snprintf(app->status_text, sizeof(app->status_text),
                                 "%s finished: %zu ok, %zu skipped, %zu failed.",
                                 p->is_move ? "Move" : "Copy",
                                 p->items_copied_or_moved, p->items_skipped, p->items_failed);
                    } else {
                        snprintf(app->status_text, sizeof(app->status_text),
                                 "%s finished: %zu item(s)%s.",
                                 p->is_move ? "Move" : "Copy",
                                 p->items_copied_or_moved,
                                 p->items_skipped > 0 ? " (some skipped)" : "");
                    }
                    if (app->view_mode == DM_VIEW_FOLDER && app->active_folder[0] &&
                        (dm_strcasecmp_ascii(app->active_folder, p->dest_folder) == 0 || p->is_move)) {
                        open_folder(app, app->active_folder, false);
                    }
                }
                InvalidateRect(hwnd, NULL, FALSE);
            }
            free(p);
            return 0;
        }

        case WM_DM_VIDEO_BAKE_PROGRESS: {
            DmVideoBakeMsg *vm = (DmVideoBakeMsg *)lParam;
            if (app && vm && vm->vp_gen == InterlockedCompareExchange(&app->vp_generation, 0, 0)) {
                app->vp_total = vm->total;
                app->vp_done = vm->done;
                app->vp_hits = vm->hits;
                app->vp_failed = vm->failed;
                dm_copy_str(app->vp_current_file, sizeof(app->vp_current_file), vm->current_file);
                if (vm->active_encoder[0]) {
                    dm_copy_str(app->vp_active_encoder, sizeof(app->vp_active_encoder), vm->active_encoder);
                }
                EnterCriticalSection(&app->media_lock);
                size_t bake_idx = vm->entry_index;
                if (bake_idx >= app->entry_count ||
                    dm_strcasecmp_ascii(app->entries[bake_idx].file_path, vm->source_path) != 0) {
                    bake_idx = (size_t)-1;
                    for (size_t i = 0; i < app->entry_count; ++i) {
                        if (dm_strcasecmp_ascii(app->entries[i].file_path, vm->source_path) == 0) {
                            bake_idx = i;
                            break;
                        }
                    }
                }
                if (bake_idx < app->entry_count) {
                    DmMediaEntry *ent = &app->entries[bake_idx];
                    if (vm->encoded_ok && vm->cache_full_path[0]) {
                        ent->video_cache_ready = true;
                        ent->video_cache_failed = false;
                        dm_copy_str(ent->video_cache_path, sizeof(ent->video_cache_path), vm->cache_full_path);
                        if (ent->preview.failed) {
                            ent->preview.failed = false;
                        }
                    } else {
                        ent->video_cache_failed = true;
                    }
                }
                LeaveCriticalSection(&app->media_lock);
                invalidate_dm_rect(hwnd, app->layout.gallery_rect);
                pump_visible_previews(app);
            }
            free(vm);
            return 0;
        }

        case WM_DM_VIDEO_BAKE_DONE: {
            DmVideoBakeMsg *vm = (DmVideoBakeMsg *)lParam;
            if (app && vm && vm->vp_gen == InterlockedCompareExchange(&app->vp_generation, 0, 0)) {
                app->vp_running = false;
                app->vp_cancel_rect = (DmRect){ 0, 0, 0, 0 };
                app->vp_done = vm->done;
                app->vp_hits = vm->hits;
                app->vp_failed = vm->failed;
                if (vm->cancelled) {
                    snprintf(app->status_text, sizeof(app->status_text),
                             "Video preview bake cancelled (%zu / %zu cached).", vm->done, vm->total);
                } else {
                    snprintf(app->status_text, sizeof(app->status_text),
                             "Video preview cache ready: %zu videos (%zu hits, %zu failed).",
                             vm->total, vm->hits, vm->failed);
                }
                invalidate_dm_rect(hwnd, app->layout.gallery_rect);
                invalidate_dm_rect(hwnd, app->layout.status_bar_rect);
                pump_visible_previews(app);
            }
            free(vm);
            return 0;
        }

        case WM_TIMER: {
            if (!app) break;
            if (wParam == ID_TIMER_AUDIO_DWELL) {
                KillTimer(hwnd, ID_TIMER_AUDIO_DWELL);
                if (app->pending_audio_path[0] && app->settings.audio_hover_preview_enabled &&
                    app->window_active && !IsIconic(hwnd) && app->audio_svc) {
                    dm_audio_preview_start(
                        app->audio_svc,
                        app->pending_audio_path,
                        app->settings.audio_preview_volume_pct,
                        app->settings.audio_stop_fade_ms);
                }
                return 0;
            }
            if (wParam != ID_TIMER_GALLERY) break;
            if (app->view_mode != DM_VIEW_FOLDER) return 0;
            if (app->settings.pause_inactive && (!app->window_active || IsIconic(hwnd))) return 0;

            uint64_t now = GetTickCount64();
            int64_t delta = (app->last_anim_tick_ms > 0 && now >= app->last_anim_tick_ms)
                ? (int64_t)(now - app->last_anim_tick_ms)
                : 16;
            if (delta > 120) delta = 120;
            app->last_anim_tick_ms = now;

            if (app->audio_svc) {
                uint64_t tok = 0;
                int64_t ael = 0;
                app->audio_status = dm_audio_preview_get_status(
                    app->audio_svc,
                    app->playing_audio_path,
                    sizeof(app->playing_audio_path),
                    &tok,
                    &app->audio_l_rms,
                    &app->audio_r_rms,
                    &ael);
            }

            static uint32_t vu_tick_div = 0;
            bool step_vu = ((++vu_tick_div % 3u) == 0u);
            bool insp_dirty = false;
            EnterCriticalSection(&app->media_lock);
            for (size_t vi = 0; vi < app->visible_count; ++vi) {
                DmFocusTier tier = dm_ui_card_focus_tier(&app->layout, vi);
                if (tier == DM_FOCUS_COLD) continue;
                size_t idx = app->visible_indices[vi];
                DmMediaEntry *ent = &app->entries[idx];
                bool is_audio_playing = (ent->kind == DM_MEDIA_AUDIO &&
                                         app->audio_status == DM_SPEAKER_PLAYING &&
                                         dm_strcasecmp_ascii(app->playing_audio_path, ent->file_path) == 0);
                if (tier == DM_FOCUS_HOT && ent->kind == DM_MEDIA_AUDIO && (is_audio_playing ||
                    (step_vu && ((int)vi == app->selected_vis_index || (int)vi == app->hover_card)))) {
                    if (step_vu) ++ent->vu_phase;
                    DmRect cr;
                    if (dm_ui_card_rect(&app->layout, vi, &cr)) {
                        invalidate_dm_rect(hwnd, cr);
                    }
                    if ((int)vi == app->selected_vis_index && app->layout.inspector_visible) {
                        insp_dirty = true;
                    }
                    continue;
                }
                if (!ent->preview.ready) continue;
                DmPreviewLoopMode mode = ent->preview.has_loop_override ? ent->preview.loop_override : app->settings.loop_mode;
                if (dm_scheduler_step_card_playback_tiered(&ent->preview, delta, mode, tier)) {
                    if (tier == DM_FOCUS_HOT) {
                        DmRect cr;
                        if (dm_ui_card_rect(&app->layout, vi, &cr)) {
                            invalidate_dm_rect(hwnd, cr);
                        }
                        if ((int)vi == app->selected_vis_index && app->layout.inspector_visible) {
                            insp_dirty = true;
                        }
                    }
                }
            }
            LeaveCriticalSection(&app->media_lock);

            if (insp_dirty) {
                invalidate_dm_rect(hwnd, app->layout.inspector_stage_rect);
            }
            return 0;
        }

        case WM_MOUSEWHEEL: {
            if (!app) break;
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ScreenToClient(hwnd, &pt);
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            if (app->layout.nav_visible && dm_ui_rect_contains(app->layout.nav_rect, pt.x, pt.y)) {
                app->tree_scroll_y -= (delta / 3);
                if (app->tree_scroll_y < 0) app->tree_scroll_y = 0;
                invalidate_dm_rect(hwnd, app->layout.nav_rect);
            } else {
                app->scroll_y -= (delta / 2);
                if (app->scroll_y < 0) app->scroll_y = 0;
                recompute_layout(app);
                pump_visible_previews(app);
                invalidate_dm_rect(hwnd, app->layout.gallery_rect);
            }
            return 0;
        }

        case WM_MOUSEMOVE: {
            if (!app) break;
            if (!app->tracking_mouse_leave) {
                TRACKMOUSEEVENT tme;
                memset(&tme, 0, sizeof(tme));
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = hwnd;
                if (TrackMouseEvent(&tme)) {
                    app->tracking_mouse_leave = true;
                }
            }
            int mx = GET_X_LPARAM(lParam);
            int my = GET_Y_LPARAM(lParam);

            if (app->dragging_audio_delay) {
                update_inspector_audio_delay(app, mx);
                return 0;
            }
            if (app->card_mouse_down && app->view_mode == DM_VIEW_FOLDER) {
                int tx = GetSystemMetrics(SM_CXDRAG);
                int ty = GetSystemMetrics(SM_CYDRAG);
                if (dm_gallery_input_exceeds_drag_threshold(app->card_down_x, app->card_down_y, mx, my, tx, ty)) {
                    int drag_vis = app->card_down_vis;
                    app->card_mouse_down = false;
                    ReleaseCapture();
                    start_outbound_file_drag(app, drag_vis);
                    return 0;
                }
            }

            if (app->dragging_nav_split) {
                int new_dip = MulDiv(mx, 96, app->layout.effective_dpi > 0 ? app->layout.effective_dpi : 96);
                if (new_dip < 170) new_dip = 170;
                if (new_dip > 460) new_dip = 460;
                app->settings.nav_width = new_dip;
                recompute_layout(app);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (app->dragging_insp_split) {
                int new_dip = MulDiv(app->layout.client_w - mx, 96, app->layout.effective_dpi > 0 ? app->layout.effective_dpi : 96);
                if (new_dip < 240) new_dip = 240;
                if (new_dip > 560) new_dip = 560;
                app->settings.inspector_width = new_dip;
                recompute_layout(app);
                InvalidateRect(app->hwnd, NULL, FALSE);
                return 0;
            }

            if ((app->layout.nav_visible && dm_ui_rect_contains(app->layout.nav_splitter_rect, mx, my)) ||
                (app->layout.inspector_visible && dm_ui_rect_contains(app->layout.inspector_splitter_rect, mx, my))) {
                SetCursor(LoadCursorW(NULL, IDC_SIZEWE));
            }

            bool is_ov = false;
            DmCommandId hov_cmd = dm_ui_hit_test_toolbar(&app->layout, mx, my, &is_ov);
            if (hov_cmd != app->hover_cmd) {
                app->hover_cmd = hov_cmd;
                invalidate_dm_rect(hwnd, app->layout.command_bar);
            }
            if (app->view_mode == DM_VIEW_FOLDER) {
                int hc = dm_ui_hit_test_card(&app->layout, app->visible_count, mx, my);
                if (hc != app->hover_card) {
                    int prev = app->hover_card;
                    app->hover_card = hc;
                    DmRect r;
                    if (prev >= 0 && dm_ui_card_rect(&app->layout, (size_t)prev, &r)) {
                        invalidate_dm_rect(hwnd, r);
                    }
                    if (hc >= 0 && dm_ui_card_rect(&app->layout, (size_t)hc, &r)) {
                        invalidate_dm_rect(hwnd, r);
                    }

                    /* Hover audio dwell management (Audio files only) */
                    KillTimer(hwnd, ID_TIMER_AUDIO_DWELL);
                    app->pending_audio_path[0] = '\0';
                    bool next_is_audio = false;
                    char next_apath[DM_MAX_PATH] = "";
                    if (hc >= 0 && (size_t)hc < app->visible_count) {
                        EnterCriticalSection(&app->media_lock);
                        const DmMediaEntry *ent = &app->entries[app->visible_indices[hc]];
                        if (ent->kind == DM_MEDIA_AUDIO) {
                            next_is_audio = true;
                            dm_copy_str(next_apath, sizeof(next_apath), ent->file_path);
                        }
                        LeaveCriticalSection(&app->media_lock);
                    }
                    if (!next_is_audio || dm_strcasecmp_ascii(next_apath, app->playing_audio_path) != 0) {
                        if (app->audio_svc) {
                            dm_audio_preview_stop(app->audio_svc, true);
                        }
                    }
                    if (next_is_audio && app->settings.audio_hover_preview_enabled) {
                        dm_copy_str(app->pending_audio_path, sizeof(app->pending_audio_path), next_apath);
                        SetTimer(hwnd, ID_TIMER_AUDIO_DWELL, (UINT)app->settings.audio_hover_delay_ms, NULL);
                    }
                }
            }
            return 0;
        }

        case WM_MOUSELEAVE: {
            if (!app) break;
            app->tracking_mouse_leave = false;
            if (app->hover_cmd != DM_CMD_NONE) {
                app->hover_cmd = DM_CMD_NONE;
                invalidate_dm_rect(hwnd, app->layout.command_bar);
            }
            if (app->hover_card >= 0) {
                DmRect r;
                if (dm_ui_card_rect(&app->layout, (size_t)app->hover_card, &r)) {
                    invalidate_dm_rect(hwnd, r);
                }
                app->hover_card = -1;
            }
            stop_hover_audio(app, true);
            return 0;
        }

        case WM_LBUTTONUP: {
            if (!app) break;
            if (app->dragging_audio_delay) {
                app->dragging_audio_delay = false;
                ReleaseCapture();
                dm_settings_save_store(&app->settings, db_set_cb, app->db);
                app->saved_settings.audio_hover_delay_ms = app->settings.audio_hover_delay_ms;
                invalidate_dm_rect(hwnd, app->layout.inspector_rect);
                return 0;
            }
            if (app->dragging_nav_split || app->dragging_insp_split) {
                app->dragging_nav_split = false;
                app->dragging_insp_split = false;
                ReleaseCapture();
                dm_settings_save_store(&app->settings, db_set_cb, app->db);
                pump_visible_previews(app);
                request_selected_still_decode(app);
            }
            if (app->card_mouse_down) {
                int ci = app->card_down_vis;
                bool ctrl = app->card_down_ctrl;
                bool shift = app->card_down_shift;
                app->card_mouse_down = false;
                ReleaseCapture();

                DmGalleryClickAction act = dm_gallery_input_click_action(
                    false, ctrl, shift, app->settings.ctrl_click_reveals_explorer);

                if (act == DM_CLICK_REVEAL_EXPLORER && ci >= 0 && (size_t)ci < app->visible_count) {
                    char rev_path[DM_MAX_PATH] = "";
                    EnterCriticalSection(&app->media_lock);
                    size_t ent_idx = app->visible_indices[ci];
                    dm_copy_str(rev_path, sizeof(rev_path), app->entries[ent_idx].file_path);
                    for (size_t i = 0; i < app->entry_count; ++i) app->entries[i].selected = false;
                    app->entries[ent_idx].selected = true;
                    app->selected_vis_index = ci;
                    app->selection_anchor_vis = ci;
                    LeaveCriticalSection(&app->media_lock);
                    char reveal_msg[256] = "";
                    dm_shell_reveal_path_in_explorer(rev_path, reveal_msg, sizeof(reveal_msg));
                    dm_copy_str(app->status_text, sizeof(app->status_text), reveal_msg);
                    invalidate_dm_rect(hwnd, app->layout.status_bar_rect);
                    invalidate_dm_rect(hwnd, app->layout.gallery_rect);
                    invalidate_dm_rect(hwnd, app->layout.inspector_rect);
                    request_selected_still_decode(app);
                    ensure_selected_model_info_loaded(app);
                } else if (ci >= 0 && (size_t)ci < app->visible_count) {
                    EnterCriticalSection(&app->media_lock);
                    DmMediaEntry *vis_arr = (DmMediaEntry *)calloc(app->visible_count, sizeof(DmMediaEntry));
                    if (vis_arr) {
                        for (size_t vi = 0; vi < app->visible_count; ++vi) {
                            vis_arr[vi] = app->entries[app->visible_indices[vi]];
                        }
                        dm_gallery_input_apply_selection(vis_arr, app->visible_count, (size_t)ci, act, &app->selection_anchor_vis);
                        for (size_t vi = 0; vi < app->visible_count; ++vi) {
                            app->entries[app->visible_indices[vi]].selected = vis_arr[vi].selected;
                        }
                        free(vis_arr);
                    }
                    app->selected_vis_index = ci;
                    LeaveCriticalSection(&app->media_lock);

                    invalidate_dm_rect(hwnd, app->layout.gallery_rect);
                    invalidate_dm_rect(hwnd, app->layout.inspector_rect);
                    pump_visible_previews(app);
                    request_selected_still_decode(app);
                    ensure_selected_model_info_loaded(app);

                    if (act == DM_CLICK_SELECT_SINGLE && app->settings.single_click_folder) {
                        char sel[DM_MAX_PATH] = "";
                        DmMediaKind k = DM_MEDIA_UNKNOWN;
                        if (get_selected_file_path(app, sel, sizeof(sel), &k) && k == DM_MEDIA_FOLDER) {
                            open_folder(app, sel, true);
                        }
                    }
                }
            }
            if (app->pressed_cmd != DM_CMD_NONE) {
                app->pressed_cmd = DM_CMD_NONE;
                invalidate_dm_rect(hwnd, app->layout.command_bar);
            }
            return 0;
        }

        case WM_RBUTTONUP: {
            if (!app) break;
            int mx = GET_X_LPARAM(lParam);
            int my = GET_Y_LPARAM(lParam);
            if (dm_ui_rect_contains(app->layout.command_bar, mx, my)) {
                HMENU m = CreatePopupMenu();
                AppendMenuW(m, MF_STRING, IDM_CUSTOMIZE_TOOLBAR, L"Customize toolbar...");
                POINT pt = { mx, my };
                ClientToScreen(hwnd, &pt);
                TrackPopupMenu(m, TPM_LEFTALIGN | TPM_TOPALIGN, pt.x, pt.y, 0, hwnd, NULL);
                DestroyMenu(m);
                return 0;
            }
            if (app->view_mode == DM_VIEW_FOLDER && dm_ui_rect_contains(app->layout.gallery_rect, mx, my)) {
                int ci = dm_ui_hit_test_card(&app->layout, app->visible_count, mx, my);
                if (ci >= 0) {
                    bool already_sel = false;
                    EnterCriticalSection(&app->media_lock);
                    if ((size_t)ci < app->visible_count) {
                        already_sel = app->entries[app->visible_indices[ci]].selected;
                    }
                    LeaveCriticalSection(&app->media_lock);
                    if (!already_sel) select_visible_index(app, ci);
                }

                char selected_path[DM_MAX_PATH] = "";
                DmMediaKind selected_kind = DM_MEDIA_UNKNOWN;
                bool has_selection = get_selected_file_path(app, selected_path, sizeof(selected_path), &selected_kind);
                HMENU app_menu = CreatePopupMenu();
                if (!app_menu) return 0;

                if (has_selection && selected_kind != DM_MEDIA_FOLDER) {
                    AppendMenuW(app_menu, MF_STRING, IDM_CTX_QUICKLOOK, L"QuickLook Preview  (Space)");
                    AppendMenuW(app_menu, MF_STRING, IDM_CTX_OPEN_WITH, L"Open with\u2026");
                    if (dm_is_animatable_kind(selected_kind)) {
                        AppendMenuW(app_menu, MF_STRING, IDM_CTX_TOGGLE_PAUSE, L"Play / Pause Preview");
                        AppendMenuW(app_menu, MF_STRING, IDM_CTX_CYCLE_LOOP, L"Cycle Loop Mode");
                    }
                    AppendMenuW(app_menu, MF_STRING, IDM_CTX_DJV, L"Open in DJV");
                    DmImageSequenceInfo sequence_info;
                    memset(&sequence_info, 0, sizeof(sequence_info));
                    bool has_model_override = false;
                    EnterCriticalSection(&app->media_lock);
                    if (app->selected_vis_index >= 0 && (size_t)app->selected_vis_index < app->visible_count) {
                        size_t entry_index = app->visible_indices[app->selected_vis_index];
                        dm_djv_detect_image_sequence(app->entries, app->entry_count, entry_index, &sequence_info);
                        has_model_override = app->entries[entry_index].custom_thumb_override;
                    }
                    LeaveCriticalSection(&app->media_lock);
                    if (sequence_info.is_sequence) {
                        AppendMenuW(app_menu, MF_STRING, IDM_CTX_DJV_SEQUENCE, L"Open Image Sequence in DJV\u2026");
                    }
                    DmSeqPlan sequence_plan;
                    if (build_sequence_plan_from_gallery(app, &sequence_plan)) {
                        AppendMenuW(app_menu, MF_STRING, IDM_CTX_RENDER_SEQUENCE, L"Render Image Sequence to Video\u2026");
                        dm_seq_plan_free(&sequence_plan);
                    }
                    if (selected_kind == DM_MEDIA_MODEL) {
                        AppendMenuW(app_menu, MF_SEPARATOR, 0, NULL);
                        AppendMenuW(app_menu, MF_STRING, IDM_CTX_MODEL_CUSTOM, L"Set Custom Thumbnail\u2026");
                        if (has_model_override) {
                            AppendMenuW(app_menu, MF_STRING, IDM_CTX_MODEL_RESET, L"Reset to Generated Thumbnail");
                        }
                    }
                } else if (has_selection && selected_kind == DM_MEDIA_FOLDER) {
                    AppendMenuW(app_menu, MF_STRING, IDM_CTX_BOOKMARK_DIR,
                                is_folder_bookmarked(app, selected_path) ? L"Unpin Folder Bookmark" : L"Pin Folder to Bookmarks");
                }
                if (has_selection) {
                    AppendMenuW(app_menu, MF_SEPARATOR, 0, NULL);
                    AppendMenuW(app_menu, MF_STRING, IDM_CTX_REVEAL_EXP, L"Show in File Explorer");
                    AppendMenuW(app_menu, MF_STRING, IDM_CTX_EVERYTHING, L"Search Folder in Everything\u2026");
                }

                POINT screen_point = { mx, my };
                ClientToScreen(hwnd, &screen_point);
                UINT selected_command = 0;
                char menu_status[256] = "";
                bool shell_menu_shown = has_selection &&
                    dm_shell_show_native_context_menu(hwnd, selected_path, screen_point,
                                                      app_menu, &selected_command,
                                                      menu_status, sizeof(menu_status));
                if (shell_menu_shown) {
                    if (selected_command) {
                        SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(selected_command, 0), 0);
                    }
                } else {
                    TrackPopupMenu(app_menu, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON,
                                   screen_point.x, screen_point.y, 0, hwnd, NULL);
                    DestroyMenu(app_menu);
                }
                return 0;
            }
            break;
        }

        case WM_LBUTTONDOWN: {
            if (!app) break;
            SetFocus(hwnd);
            int mx = GET_X_LPARAM(lParam);
            int my = GET_Y_LPARAM(lParam);

            if (app->dragging_audio_delay) return 0;
            if (dm_ui_rect_contains(app->insp_audio_loop_rect, mx, my)) {
                toggle_inspector_audio_loop(app);
                return 0;
            }
            if (dm_ui_rect_contains(app->insp_audio_play_rect, mx, my)) {
                toggle_inspector_audio_playback(app);
                return 0;
            }
            if (dm_ui_rect_contains(app->insp_audio_delay_track_rect, mx, my)) {
                app->dragging_audio_delay = true;
                SetCapture(hwnd);
                update_inspector_audio_delay(app, mx);
                return 0;
            }
            if (dm_ui_rect_contains(app->insp_mdl_builtin_rect, mx, my)) {
                set_selected_model_renderer(app, DM_MODEL_RENDERER_BUILTIN);
                return 0;
            }
            if (dm_ui_rect_contains(app->insp_mdl_blender_rect, mx, my)) {
                set_selected_model_renderer(app, DM_MODEL_RENDERER_BLENDER);
                return 0;
            }
            if (dm_ui_rect_contains(app->insp_mdl_full_preview_rect, mx, my)) {
                open_selected_model_full_preview(app);
                return 0;
            }
            if (dm_ui_rect_contains(app->insp_mdl_anim_chk_rect, mx, my)) {
                toggle_selected_model_animation(app);
                return 0;
            }
            if (dm_ui_rect_contains(app->insp_mdl_clip_rect, mx, my)) {
                pick_selected_model_clip(app);
                return 0;
            }
            if (dm_ui_rect_contains(app->insp_mdl_bake_pose_rect, mx, my)) {
                trigger_selected_model_bake_pose(app);
                return 0;
            }
            if (dm_ui_rect_contains(app->insp_mdl_presenter_rect, mx, my)) {
                open_selected_model_bone_presenter(app);
                return 0;
            }

            if (app->quicklook_prompt_banner && dm_ui_rect_contains(app->layout.status_bar_rect, mx, my) &&
                mx >= app->layout.client_w - 170) {
                app->quicklook_prompt_banner = false;
                DmDialogsHost h = build_dialogs_host(app);
                dm_dialogs_open_settings(&h, DM_SCAT_QUICKLOOK);
                return 0;
            }

            if (app->view_mode == DM_VIEW_FOLDER &&
                app->prep_cancel_rect.right > app->prep_cancel_rect.left &&
                dm_ui_rect_contains(app->prep_cancel_rect, mx, my)) {
                cancel_preparation(app);
                return 0;
            }
            if (app->view_mode == DM_VIEW_FOLDER &&
                app->transfer_active &&
                app->transfer_cancel_rect.right > app->transfer_cancel_rect.left &&
                dm_ui_rect_contains(app->transfer_cancel_rect, mx, my)) {
                dm_transfer_request_cancel(app->transfer_session);
                snprintf(app->status_text, sizeof(app->status_text), "Cancelling file transfer...");
                invalidate_dm_rect(hwnd, app->layout.status_bar_rect);
                return 0;
            }
            if (app->view_mode == DM_VIEW_FOLDER &&
                app->vp_running &&
                app->vp_cancel_rect.right > app->vp_cancel_rect.left &&
                dm_ui_rect_contains(app->vp_cancel_rect, mx, my)) {
                InterlockedExchange(&app->vp_cancel_flag, 1);
                app->vp_running = false;
                app->vp_cancel_rect = (DmRect){ 0, 0, 0, 0 };
                snprintf(app->status_text, sizeof(app->status_text), "Cancelling folder video preview bake...");
                invalidate_dm_rect(hwnd, app->layout.gallery_rect);
                invalidate_dm_rect(hwnd, app->layout.status_bar_rect);
                return 0;
            }

            if (app->layout.inspector_visible) {
                if (dm_ui_rect_contains(app->insp_btn_quicklook, mx, my)) {
                    execute_command(app, DM_CMD_QUICKLOOK, mx, my);
                    return 0;
                }
                if (dm_ui_rect_contains(app->insp_btn_browse, mx, my)) {
                    execute_command(app, DM_CMD_BROWSE_LOCATION, mx, my);
                    return 0;
                }
                if (dm_ui_rect_contains(app->insp_btn_djv, mx, my)) {
                    execute_command(app, DM_CMD_DJV, mx, my);
                    return 0;
                }
                if (dm_ui_rect_contains(app->insp_btn_everything, mx, my)) {
                    execute_command(app, DM_CMD_EVERYTHING, mx, my);
                    return 0;
                }
            }

            if (app->layout.nav_visible && dm_ui_rect_contains(app->layout.nav_splitter_rect, mx, my)) {
                app->dragging_nav_split = true;
                SetCapture(hwnd);
                return 0;
            }
            if (app->layout.inspector_visible && dm_ui_rect_contains(app->layout.inspector_splitter_rect, mx, my)) {
                app->dragging_insp_split = true;
                SetCapture(hwnd);
                return 0;
            }

            bool is_ov = false;
            DmCommandId cmd = dm_ui_hit_test_toolbar(&app->layout, mx, my, &is_ov);
            if (is_ov) {
                HMENU m = CreatePopupMenu();
                for (size_t oi = 0; oi < app->layout.overflow_count; ++oi) {
                    const DmCommandMeta *meta = dm_toolbar_find_command(app->layout.overflow_commands[oi]);
                    if (meta) {
                        wchar_t wlbl[64];
                        utf8_to_wide(meta->label, wlbl, 64);
                        AppendMenuW(m, MF_STRING, IDM_OVERFLOW_BASE + (UINT)oi, wlbl);
                    }
                }
                POINT pt = { app->layout.overflow_btn_rect.left, app->layout.overflow_btn_rect.bottom };
                ClientToScreen(hwnd, &pt);
                TrackPopupMenu(m, TPM_LEFTALIGN | TPM_TOPALIGN, pt.x, pt.y, 0, hwnd, NULL);
                DestroyMenu(m);
                return 0;
            }
            if (cmd != DM_CMD_NONE) {
                DmRect br = { mx, my, mx, my };
                for (size_t i = 0; i < app->layout.toolbar_visible_count; ++i) {
                    if (app->layout.toolbar_buttons[i].id == cmd) {
                        br = app->layout.toolbar_buttons[i].rect;
                        break;
                    }
                }
                execute_command(app, cmd, br.left, br.bottom);
                return 0;
            }

            if (dm_ui_rect_contains(app->layout.breadcrumb_rect, mx, my)) {
                if (app->view_mode == DM_VIEW_FOLDER) {
                    for (size_t i = 0; i < app->breadcrumb_count; ++i) {
                        if (dm_ui_rect_contains(app->breadcrumb_rects[i], mx, my)) {
                            open_folder(app, app->breadcrumbs[i].full_path, true);
                            return 0;
                        }
                    }
                }
                begin_address_edit(app);
                return 0;
            }

            if (app->layout.nav_visible && dm_ui_rect_contains(app->layout.nav_rect, mx, my)) {
                int row_h = dm_ui_scale_px(26, (int32_t)app->dpi, app->settings.ui_scale_pct);
                int idx = (my - (app->layout.nav_rect.top + 6) + app->tree_scroll_y) / row_h;
                if (idx >= 0 && (size_t)idx < app->tree_count) {
                    DmTreeRow r = app->tree_rows[idx];
                    if (!r.is_section && r.full_path[0]) {
                        int indent = r.depth * dm_ui_scale_px(14, (int32_t)app->dpi, app->settings.ui_scale_pct);
                        int arrow_right = app->layout.nav_rect.left + 8 + indent + dm_ui_scale_px(20, (int32_t)app->dpi, app->settings.ui_scale_pct);
                        bool is_group_row =
                            strcmp(r.full_path, "__WINDOWS_PLACES__") == 0 ||
                            strcmp(r.full_path, "__PINNED_FOLDERS__") == 0;
                        if (r.is_expandable && (mx <= arrow_right || is_group_row)) {
                            toggle_path_expanded(app, r.full_path);
                            rebuild_tree(app);
                            invalidate_dm_rect(hwnd, app->layout.nav_rect);
                        } else if (strcmp(r.full_path, "__WINDOWS_QUICK_ACCESS__") == 0) {
                            open_windows_quick_access(app);
                        } else if (strcmp(r.full_path, "__HOME__") == 0) {
                            navigate_home(app, true);
                        } else {
                            open_folder(app, r.full_path, true);
                        }
                    }
                }
                return 0;
            }

            if (dm_ui_rect_contains(app->layout.gallery_rect, mx, my)) {
                if (app->view_mode == DM_VIEW_HOME) {
                    int ci = dm_ui_hit_test_card(&app->layout, app->bookmark_count, mx, my);
                    if (ci >= 0 && (size_t)ci < app->bookmark_count) {
                        DmRect cr;
                        dm_ui_card_rect(&app->layout, (size_t)ci, &cr);
                        if (mx >= cr.right - 72 && my <= cr.top + 36) {
                            if (!app->settings.confirm_remove_bookmark ||
                                MessageBoxW(hwnd, L"Unpin this folder bookmark?", L"Remove Bookmark", MB_YESNO | MB_ICONQUESTION) == IDYES) {
                                dm_db_remove_bookmark(app->db, app->bookmarks[ci].folder_path);
                                reload_bookmarks(app);
                                rebuild_tree(app);
                                recompute_layout(app);
                                InvalidateRect(hwnd, NULL, FALSE);
                            }
                        } else {
                            open_folder(app, app->bookmarks[ci].folder_path, true);
                        }
                    }
                } else {
                    int ci = dm_ui_hit_test_card(&app->layout, app->visible_count, mx, my);
                    if (ci >= 0 && (size_t)ci < app->visible_count) {
                        /* Check card overlay interactive hits first (no drag initiated) */
                        DmRect cr;
                        dm_ui_card_rect(&app->layout, (size_t)ci, &cr);
                        bool is_sel = ((int)ci == app->selected_vis_index);
                        bool is_hov = ((int)ci == app->hover_card);
                        DmCardOverlayHit ov_hit = DM_OVERLAY_NONE;

                        EnterCriticalSection(&app->media_lock);
                        DmMediaEntry *ent = &app->entries[app->visible_indices[ci]];
                        is_sel = is_sel || ent->selected;
                        bool animatable = dm_is_animatable_kind(ent->kind);
                        DmCardOverlayRects ov;
                        dm_ui_compute_card_overlay_rects(
                            cr, (int32_t)app->dpi, app->settings.ui_scale_pct,
                            animatable && (is_hov || is_sel),
                            (ent->kind == DM_MEDIA_VIDEO) && app->settings.show_muted_badge,
                            (ent->kind == DM_MEDIA_AUDIO),
                            &ov);
                        if ((is_hov || is_sel) || ent->kind == DM_MEDIA_AUDIO) {
                            ov_hit = dm_ui_hit_test_card_overlay(&ov, mx, my);
                        }
                        if (ov_hit == DM_OVERLAY_PLAY_PAUSE && animatable) {
                            ent->preview.paused = !ent->preview.paused;
                        } else if (ov_hit == DM_OVERLAY_LOOP_MODE && animatable) {
                            DmPreviewLoopMode cur = ent->preview.has_loop_override ? ent->preview.loop_override : app->settings.loop_mode;
                            DmPreviewLoopMode next = (cur == DM_LOOP_SOURCE) ? DM_LOOP_INFINITE : (cur == DM_LOOP_INFINITE ? DM_LOOP_OFF : DM_LOOP_SOURCE);
                            ent->preview.has_loop_override = true;
                            ent->preview.loop_override = next;
                            ent->preview.finished_segment = false;
                        }
                        char audio_click_path[DM_MAX_PATH] = "";
                        bool is_audio_card = (ent->kind == DM_MEDIA_AUDIO);
                        if (is_audio_card) dm_copy_str(audio_click_path, sizeof(audio_click_path), ent->file_path);
                        LeaveCriticalSection(&app->media_lock);

                        if (ov_hit == DM_OVERLAY_PLAY_PAUSE || ov_hit == DM_OVERLAY_LOOP_MODE) {
                            invalidate_dm_rect(hwnd, cr);
                            return 0;
                        }
                        if (ov_hit == DM_OVERLAY_QUICKLOOK) {
                            select_visible_index(app, ci);
                            trigger_quicklook_selected(app);
                            return 0;
                        }
                        if (ov_hit == DM_OVERLAY_SPEAKER && is_audio_card && app->audio_svc) {
                            if (app->audio_status == DM_SPEAKER_PLAYING &&
                                dm_strcasecmp_ascii(app->playing_audio_path, audio_click_path) == 0) {
                                stop_hover_audio(app, true);
                            } else {
                                dm_audio_preview_start(
                                    app->audio_svc,
                                    audio_click_path,
                                    app->settings.audio_preview_volume_pct,
                                    app->settings.audio_stop_fade_ms);
                            }
                            invalidate_dm_rect(hwnd, cr);
                            return 0;
                        }

                        /* Deferred click-or-drag tracking preserves multi-selection for drag */
                        app->card_mouse_down = true;
                        app->card_down_vis = ci;
                        app->card_down_x = mx;
                        app->card_down_y = my;
                        app->card_down_ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                        app->card_down_shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                        SetCapture(hwnd);
                    }
                }
                return 0;
            }
            return 0;
        }

        case WM_LBUTTONDBLCLK: {
            if (!app || app->view_mode != DM_VIEW_FOLDER) break;
            int mx = GET_X_LPARAM(lParam);
            int my = GET_Y_LPARAM(lParam);
            int ci = dm_ui_hit_test_card(&app->layout, app->visible_count, mx, my);
            if (ci >= 0 && (size_t)ci < app->visible_count) {
                DmRect cr;
                dm_ui_card_rect(&app->layout, (size_t)ci, &cr);
                bool is_sel = ((int)ci == app->selected_vis_index);
                bool is_hov = ((int)ci == app->hover_card);
                DmCardOverlayHit ov_hit = DM_OVERLAY_NONE;

                EnterCriticalSection(&app->media_lock);
                const DmMediaEntry *ent = &app->entries[app->visible_indices[ci]];
                is_sel = is_sel || ent->selected;
                bool animatable = dm_is_animatable_kind(ent->kind);
                DmCardOverlayRects ov;
                dm_ui_compute_card_overlay_rects(
                    cr, (int32_t)app->dpi, app->settings.ui_scale_pct,
                    animatable && (is_hov || is_sel),
                    (ent->kind == DM_MEDIA_VIDEO) && app->settings.show_muted_badge,
                    (ent->kind == DM_MEDIA_AUDIO),
                    &ov);
                if ((is_hov || is_sel) || ent->kind == DM_MEDIA_AUDIO) {
                    ov_hit = dm_ui_hit_test_card_overlay(&ov, mx, my);
                }
                LeaveCriticalSection(&app->media_lock);
                if (ov_hit != DM_OVERLAY_NONE) {
                    return 0;
                }

                select_visible_index(app, ci);
                char sel[DM_MAX_PATH] = "";
                DmMediaKind k = DM_MEDIA_UNKNOWN;
                if (get_selected_file_path(app, sel, sizeof(sel), &k)) {
                    if (k == DM_MEDIA_FOLDER) {
                        open_folder(app, sel, true);
                    } else {
                        trigger_open_default_selected(app);
                    }
                }
            }
            return 0;
        }

        case WM_SYSKEYDOWN:
            if (app && ((GetKeyState(VK_MENU) & 0x8000) != 0) &&
                (wParam == VK_LEFT || wParam == VK_RIGHT || wParam == VK_UP || wParam == VK_HOME)) {
                handle_keydown(app, wParam);
                return 0;
            }
            break;

        case WM_KEYDOWN:
            if (app) {
                handle_keydown(app, wParam);
                return 0;
            }
            break;

        case WM_PAINT: {
            if (!app) break;
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT client;
            GetClientRect(hwnd, &client);
            ensure_backbuffer(app, client.right, client.bottom);

            HDC bdc = app->back_dc ? app->back_dc : hdc;
            draw_top_bars(bdc, app);
            draw_nav_pane(bdc, app);
            draw_gallery_pane(bdc, app);
            draw_inspector_pane(bdc, app);
            draw_status_bar(bdc, app);
            draw_drop_zone_highlight(bdc, app);

            if (app->back_dc) {
                BitBlt(
                    hdc,
                    ps.rcPaint.left,
                    ps.rcPaint.top,
                    ps.rcPaint.right - ps.rcPaint.left,
                    ps.rcPaint.bottom - ps.rcPaint.top,
                    app->back_dc,
                    ps.rcPaint.left,
                    ps.rcPaint.top,
                    SRCCOPY
                );
            }
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_CLOSE:
            if (app && app->settings.restore_window_geometry) {
                WINDOWPLACEMENT wp;
                wp.length = sizeof(wp);
                if (GetWindowPlacement(hwnd, &wp)) {
                    app->settings.window_maximized = (wp.showCmd == SW_SHOWMAXIMIZED);
                    app->settings.window_x = wp.rcNormalPosition.left;
                    app->settings.window_y = wp.rcNormalPosition.top;
                    app->settings.window_w = wp.rcNormalPosition.right - wp.rcNormalPosition.left;
                    app->settings.window_h = wp.rcNormalPosition.bottom - wp.rcNormalPosition.top;
                }
            }
            if (app) {
                dm_settings_save_store(&app->settings, db_set_cb, app->db);
            }
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            if (app) {
                KillTimer(hwnd, ID_TIMER_GALLERY);
                KillTimer(hwnd, ID_TIMER_AUDIO_DWELL);
                stop_hover_audio(app, false);
                if (app->transfer_session) {
                    dm_transfer_session_free(app->transfer_session);
                    app->transfer_session = NULL;
                }
                dm_drop_plan_free(&app->active_drop_plan);
                if (app->drop_target) {
                    dm_dragdrop_revoke(app->drop_target);
                    app->drop_target = NULL;
                }
                dm_watcher_stop(app->watcher);
                app->watcher = NULL;
                InterlockedIncrement(&app->folder_generation);
                InterlockedIncrement(&app->vp_generation);
                InterlockedExchange(&app->vp_cancel_flag, 1);
                InterlockedIncrement(&app->still_request_seq);
            }
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR pCmdLine, int nCmdShow) {
    (void)hPrevInstance;
    (void)pCmdLine;

    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    const char *bookmark_arg = NULL;
    char bookmark_buf[DM_MAX_PATH] = "";
    bool self_check = false;
    bool clear_cache = false;

    if (argv) {
        for (int i = 1; i < argc; ++i) {
            if (wcscmp(argv[i], L"--self-check") == 0) {
                self_check = true;
            } else if (wcscmp(argv[i], L"--clear-cache") == 0) {
                clear_cache = true;
            } else if (wcscmp(argv[i], L"--bookmark") == 0 && i + 1 < argc) {
                wide_to_utf8(argv[++i], bookmark_buf, sizeof(bookmark_buf));
                bookmark_arg = bookmark_buf;
            }
        }
        LocalFree(argv);
    }

    if (self_check) {
        return run_self_check();
    }

    HRESULT ole_hr = OleInitialize(NULL);
    InitCommonControls();

    DmSplashState splash;
    dm_splash_init(&splash, NULL, DM_APP_VERSION);

    char xcache_root[DM_MAX_PATH];
    if (!dm_resolve_xcache_root(xcache_root, sizeof(xcache_root))) {
        if (SUCCEEDED(ole_hr)) OleUninitialize();
        return 1;
    }

    DmDatabase *db = NULL;
    if (!dm_db_open(xcache_root, &db)) {
        if (SUCCEEDED(ole_hr)) OleUninitialize();
        return 1;
    }

    if (clear_cache) {
        dm_db_clear_all_thumbnails(db, NULL);
        dm_db_close(db);
        if (SUCCEEDED(ole_hr)) OleUninitialize();
        return 0;
    }

    if (bookmark_arg && *bookmark_arg) {
        dm_db_add_bookmark(db, bookmark_arg, NULL);
        HWND existing = FindWindowW(DM_WND_CLASS, NULL);
        if (existing) {
            COPYDATASTRUCT cds;
            cds.dwData = DM_COPYDATA_BOOKMARK;
            cds.cbData = (DWORD)(strlen(bookmark_arg) + 1);
            cds.lpData = (PVOID)bookmark_arg;
            SendMessageW(existing, WM_COPYDATA, 0, (LPARAM)&cds);
            dm_db_close(db);
            if (SUCCEEDED(ole_hr)) OleUninitialize();
            return 0;
        }
    }

    DmAppState *app = (DmAppState *)calloc(1, sizeof(DmAppState));
    if (!app) {
        dm_db_close(db);
        if (SUCCEEDED(ole_hr)) OleUninitialize();
        return 1;
    }
    app->hinstance = hInstance;
    app->db = db;
    app->selected_vis_index = -1;
    app->selection_anchor_vis = -1;
    app->hover_card = -1;
    app->view_mode = DM_VIEW_HOME;
    app->shell_installed = dm_shell_is_context_menu_installed();
    InitializeCriticalSection(&app->media_lock);
    dm_theme_gdi_init(&app->theme_gdi);

    char ini_path[DM_MAX_PATH] = "";
    dm_resolve_defaults_ini_path(ini_path, sizeof(ini_path));
    dm_settings_load_all(&app->settings, ini_path, db_get_cb, db);
    app->saved_settings = app->settings;

    DmThemePalette init_pal;
    dm_theme_resolve_palette(&app->settings, &init_pal);
    dm_splash_init(&splash, &init_pal, DM_APP_VERSION);
    dm_splash_open(&splash, hInstance, GetTickCount64());
    dm_splash_set_stage(&splash, "Initializing media workspace...", 25, false);

    dm_still_cache_init(&app->still_cache);
    app->audio_svc = dm_audio_preview_create();
    dm_audio_preview_set_loop(app->audio_svc, app->settings.audio_preview_loop);
    dm_nav_history_init(&app->nav_history, (size_t)app->settings.history_limit);
    dm_scheduler_init(&app->scheduler, app->settings.concurrent_jobs, active_mem_budget_bytes(app));

    dm_splash_set_stage(&splash, "Loading bookmarks and navigation...", 60, false);
    reload_bookmarks(app);
    rebuild_tree(app);

    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = main_wnd_proc;
    wc.hInstance = hInstance;
    wc.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(IDI_APP_ICON));
    wc.hIconSm = LoadIconW(hInstance, MAKEINTRESOURCEW(IDI_APP_ICON));
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszClassName = DM_WND_CLASS;
    RegisterClassExW(&wc);

    int wx = (app->settings.restore_window_geometry && app->settings.window_x >= 0) ? app->settings.window_x : CW_USEDEFAULT;
    int wy = (app->settings.restore_window_geometry && app->settings.window_y >= 0) ? app->settings.window_y : CW_USEDEFAULT;
    int ww = app->settings.restore_window_geometry ? app->settings.window_w : 1320;
    int wh = app->settings.restore_window_geometry ? app->settings.window_h : 840;

    HWND hwnd = CreateWindowExW(
        0,
        DM_WND_CLASS,
        L"Dynamic Media",
        WS_OVERLAPPEDWINDOW,
        wx, wy, ww, wh,
        NULL, NULL, hInstance, app
    );

    if (!hwnd) {
        dm_splash_close(&splash, GetTickCount64());
        dm_audio_preview_destroy(app->audio_svc);
        dm_db_close(db);
        DeleteCriticalSection(&app->media_lock);
        free(app);
        if (SUCCEEDED(ole_hr)) OleUninitialize();
        return 1;
    }

    char startup_jobs[DM_MAX_PATH];
    if (dm_path_join(xcache_root, "jobs", startup_jobs, sizeof(startup_jobs))) {
        dm_seq_cleanup_abandoned_jobs(startup_jobs);
    }

    dm_splash_set_stage(&splash, "Opening initial media view...", 90, false);
    if (bookmark_arg && *bookmark_arg) {
        open_folder(app, bookmark_arg, true);
    } else if (app->settings.startup_page == DM_STARTUP_LAST_FOLDER &&
               app->settings.remember_last_folder &&
               app->settings.last_folder[0] &&
               dir_exists_utf8(app->settings.last_folder)) {
        open_folder(app, app->settings.last_folder, true);
    } else {
        go_home(app);
    }

    int show_cmd = (app->settings.start_maximized || (app->settings.restore_window_geometry && app->settings.window_maximized))
        ? SW_SHOWMAXIMIZED
        : nCmdShow;
    ShowWindow(hwnd, show_cmd);
    UpdateWindow(hwnd);
    dm_splash_set_stage(&splash, "Ready", 100, false);
    dm_splash_close(&splash, GetTickCount64());

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    InterlockedIncrement(&app->folder_generation);
    InterlockedIncrement(&app->vp_generation);
    InterlockedExchange(&app->vp_cancel_flag, 1);
    InterlockedIncrement(&app->still_request_seq);
    dm_audio_preview_destroy(app->audio_svc);
    app->audio_svc = NULL;

    for (int wait_step = 0; wait_step < 300; ++wait_step) {
        if (InterlockedCompareExchange(&app->active_workers, 0, 0) <= 0) {
            break;
        }
        Sleep(10);
    }

    dm_still_cache_clear(&app->still_cache);
    free_entries(app);
    close_folder_db(app);
    free(app->tree_rows);
    dm_db_free_bookmarks(app->bookmarks);
    dm_db_close(db);
    dm_theme_gdi_destroy(&app->theme_gdi);
    if (app->edit_brush) DeleteObject(app->edit_brush);
    if (app->back_bmp) DeleteObject(app->back_bmp);
    if (app->back_dc) DeleteDC(app->back_dc);
    destroy_fonts(app);
    DeleteCriticalSection(&app->media_lock);
    free(app);

    if (SUCCEEDED(ole_hr)) {
        OleUninitialize();
    }
    return (int)msg.wParam;
}

#else

int main(int argc, char **argv) {
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--self-check") == 0) {
            DmSettings s;
            dm_settings_load_all(&s, "resources/defaults.ini", NULL, NULL);
            if (!dm_icon_registry_is_complete() ||
                s.gallery_preview_seconds != 5 || !s.gallery_preview_muted) {
                return 1;
            }
            return 0;
        }
    }
    printf("Dynamic Media native GUI targets Windows x64.\n");
    return 0;
}

#endif
