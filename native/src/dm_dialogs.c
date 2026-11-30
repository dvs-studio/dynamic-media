#include "dm_dialogs.h"
#include "dm_decoder.h"
#include "dm_integrations.h"
#include "dm_paths.h"
#include "dm_quicklook.h"
#include "dm_shell.h"

#ifdef _WIN32
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define DM_SETTINGS_CLASS L"DynamicMediaSettingsWindowClass"
#define DM_TOOLBAR_CLASS  L"DynamicMediaToolbarDialogClass"

enum {
    IDC_SET_CAT_LIST = 3001,
    IDC_SET_BTN_APPLY = 3002,
    IDC_SET_BTN_SAVE = 3003,
    IDC_SET_BTN_CANCEL = 3004,
    IDC_SET_BTN_RESET_CAT = 3005,
    IDC_SET_BTN_RESET_ALL = 3006,

    /* General */
    IDC_GEN_STARTUP = 3101,
    IDC_GEN_REMEMBER_LAST = 3102,
    IDC_GEN_RESTORE_GEOM = 3103,
    IDC_GEN_START_MAX = 3104,
    IDC_GEN_CONFIRM_CACHE = 3105,
    IDC_GEN_CONFIRM_BOOKMARK = 3106,
    IDC_GEN_SINGLE_CLICK = 3107,
    IDC_GEN_STATUS_BAR = 3108,

    /* Appearance */
    IDC_APP_THEME = 3201,
    IDC_APP_ACCENT = 3202,
    IDC_APP_SCALE = 3203,
    IDC_APP_DENSITY = 3204,
    IDC_APP_TILE_SIZE = 3205,
    IDC_APP_NAV_PANE = 3206,
    IDC_APP_INSP_PANE = 3207,
    IDC_APP_FILENAME = 3208,
    IDC_APP_MEDIA_BADGE = 3209,
    IDC_APP_PREVIEW_META = 3210,
    IDC_APP_TOOLBAR_LABELS = 3211,

    /* Navigation */
    IDC_NAV_SHOW_DRIVES = 3301,
    IDC_NAV_SHOW_NET = 3302,
    IDC_NAV_SHOW_HIDDEN = 3303,
    IDC_NAV_SHOW_FOLDERS = 3304,
    IDC_NAV_SORT_BY = 3305,
    IDC_NAV_SORT_ASC = 3306,
    IDC_NAV_FOLDERS_FIRST = 3307,
    IDC_NAV_WATCH = 3308,
    IDC_NAV_RESTORE_SEL = 3309,
    IDC_NAV_HIST_LIMIT = 3310,

    /* Gallery */
    IDC_GAL_ANIMATE = 3401,
    IDC_GAL_FPS = 3402,
    IDC_GAL_JOBS = 3403,
    IDC_GAL_MAX_DIM = 3404,
    IDC_GAL_LOOP_IMG = 3405,
    IDC_GAL_PAUSE_OFF = 3406,
    IDC_GAL_PAUSE_INACT = 3407,
    IDC_GAL_MUTED_BADGE = 3408,
    IDC_GAL_RESTART = 3409,

    /* QuickLook & External Tools */
    IDC_QL_ENABLED = 3501,
    IDC_QL_EXE_EDIT = 3502,
    IDC_QL_EXE_BROWSE = 3503,
    IDC_QL_BRIDGE_EDIT = 3504,
    IDC_QL_BRIDGE_BROWSE = 3505,
    IDC_QL_METHOD = 3506,
    IDC_QL_AUTODETECT = 3507,
    IDC_QL_TEST = 3508,
    IDC_QL_STATUS = 3509,
    IDC_QL_DJV_EDIT = 3510,
    IDC_QL_DJV_BROWSE = 3511,
    IDC_QL_EVERYTHING_EDIT = 3512,
    IDC_QL_EVERYTHING_BROWSE = 3513,

    /* Toolbar */
    IDC_TB_SUMMARY = 3601,
    IDC_TB_OPEN_DLG = 3602,
    IDC_TB_RESTORE = 3603,

    /* Cache */
    IDC_CAC_MODE = 3701,
    IDC_CAC_MAX_MB = 3702,
    IDC_CAC_AUTOCLEAN = 3703,
    IDC_CAC_RETAIN = 3704,
    IDC_CAC_TELEMETRY = 3705,
    IDC_CAC_STATS = 3706,
    IDC_CAC_CLEAR_BTN = 3707,
    IDC_CAC_OPEN_BTN = 3708,

    /* Explorer */
    IDC_EXP_ENABLE = 3801,
    IDC_EXP_STATUS = 3802,
    IDC_EXP_REPAIR = 3803,

    /* Shortcuts */
    IDC_KEY_SEARCH = 3901,
    IDC_KEY_LIST = 3902,

    /* Diagnostics */
    IDC_DIAG_TEXT = 4001,
    IDC_DIAG_COPY = 4002,
    IDC_DIAG_RESET_LAYOUT = 4003,
    IDC_DIAG_RESTORE_PREFS = 4004,

    /* About */
    IDC_ABOUT_TEXT = 4101
};

enum {
    IDC_TBD_VISIBLE = 4501,
    IDC_TBD_HIDDEN = 4502,
    IDC_TBD_UP = 4503,
    IDC_TBD_DOWN = 4504,
    IDC_TBD_SHOW = 4505,
    IDC_TBD_HIDE = 4506,
    IDC_TBD_ADD_SEP = 4507,
    IDC_TBD_REM_SEP = 4508,
    IDC_TBD_RESET = 4509,
    IDC_TBD_PREVIEW = 4510,
    IDC_TBD_APPLY = 4511,
    IDC_TBD_SAVE = 4512,
    IDC_TBD_CANCEL = 4513
};

static const wchar_t *kCatNames[11] = {
    L"General",
    L"Appearance & Layout",
    L"Navigation & Folders",
    L"Gallery & Playback",
    L"QuickLook & Tools",
    L"Toolbar Customization",
    L"Cache & Storage",
    L"Explorer Integration",
    L"Keyboard Shortcuts",
    L"Advanced & Diagnostics",
    L"About"
};

static const wchar_t *kCatSubtitles[11] = {
    L"Startup view, window restoration, confirmations, and status bar.",
    L"Dark/light surface options, accent color, UI scaling, tile size, and pane visibility.",
    L"Drives, network locations, hidden items, sorting, folder watching, and history limits.",
    L"First 5-second silent inline gallery playback, bounded jobs, and frame-rate target.",
    L"Optional external QuickLook.exe, Bridge.exe, DJV player, and Everything Search paths.",
    L"Configure toolbar button order, visibility, separators, and overflow behavior.",
    L".Xcache folder-local database, app fallback cache, poster retention, and safe cleanup.",
    L"User-scoped HKCU Windows Explorer right-click 'Bookmark in Dynamic Media' menu.",
    L"Read-only reference of focus-aware Dynamic Media navigation and preview shortcuts.",
    L"Decoder versions, live worker queue, cache state, diagnostic summary, and resets.",
    L"Dynamic Media native ISO C17 architecture, license credits, and optional integrations."
};

typedef struct DmShortcutRow {
    const wchar_t *keys;
    const wchar_t *action;
} DmShortcutRow;

static const DmShortcutRow kShortcuts[] = {
    { L"Space",      L"QuickLook/Bridge full preview for selected file (gallery focused)" },
    { L"Esc",        L"Close dialog, cancel address editing, or clear search focus" },
    { L"Alt+Left",   L"Navigate Back in folder history" },
    { L"Alt+Right",  L"Navigate Forward in folder history" },
    { L"Alt+Up",     L"Open parent folder" },
    { L"Alt+Home",   L"Open Quick Access / Bookmarks homepage" },
    { L"Ctrl+L",     L"Focus editable address bar and select current path" },
    { L"Ctrl+F",     L"Focus current-folder search box" },
    { L"F5",         L"Refresh current folder and preserve selected path" },
    { L"Ctrl+,",     L"Open Settings window" },
    { L"Arrows",     L"Move selection across gallery grid cards" },
    { L"Enter",      L"Open selected folder, or trigger default preview on selected file" }
};

typedef struct DmSettingsDlgState {
    DmDialogsHost host;
    HWND hwnd;
    HWND cat_list;
    HFONT font_ui;
    HFONT font_title;
    HFONT font_mono;
    HBRUSH brush_bg;
    HBRUSH brush_panel;
    HBRUSH brush_ctrl;

    DmSettings draft;
    DmSettings revert_snapshot;
    DmSettingsCategory active_cat;
    bool applied_unpersisted;
    bool saving_done;

    HWND page_controls[48];
    int page_control_count;
} DmSettingsDlgState;

static void dlg_u8_to_w(const char *s, wchar_t *out, int cap) {
    if (!out || cap <= 0) return;
    out[0] = L'\0';
    if (!s || !*s) return;
    MultiByteToWideChar(CP_UTF8, 0, s, -1, out, cap);
}

static void dlg_w_to_u8(const wchar_t *w, char *out, int cap) {
    if (!out || cap <= 0) return;
    out[0] = '\0';
    if (!w || !*w) return;
    WideCharToMultiByte(CP_UTF8, 0, w, -1, out, cap, NULL, NULL);
}

static int s_px(HWND hwnd, int dip) {
    UINT dpi = GetDpiForWindow(hwnd);
    if (dpi == 0) dpi = 96;
    return MulDiv(dip, (int)dpi, 96);
}

static void destroy_page_controls(DmSettingsDlgState *st) {
    for (int i = 0; i < st->page_control_count; ++i) {
        if (st->page_controls[i] && IsWindow(st->page_controls[i])) {
            DestroyWindow(st->page_controls[i]);
        }
    }
    st->page_control_count = 0;
}

static HWND add_ctrl(
    DmSettingsDlgState *st,
    const wchar_t *cls,
    const wchar_t *text,
    DWORD style,
    int x,
    int y,
    int w,
    int h,
    int id,
    bool mono
) {
    HWND c = CreateWindowExW(
        0,
        cls,
        text,
        WS_CHILD | WS_VISIBLE | style,
        x, y, w, h,
        st->hwnd,
        (HMENU)(INT_PTR)id,
        st->host.hinstance,
        NULL
    );
    if (c) {
        SendMessageW(c, WM_SETFONT, (WPARAM)(mono ? st->font_mono : st->font_ui), TRUE);
        if (st->page_control_count < 48) {
            st->page_controls[st->page_control_count++] = c;
        }
    }
    return c;
}

static HWND add_checkbox(DmSettingsDlgState *st, int id, const wchar_t *label, int x, int y, int w, int h, bool checked) {
    HWND cb = add_ctrl(st, L"BUTTON", label, BS_AUTOCHECKBOX | WS_TABSTOP, x, y, w, h, id, false);
    if (cb) {
        SendMessageW(cb, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    return cb;
}

static HWND add_combo(DmSettingsDlgState *st, int id, int x, int y, int w, int h, const wchar_t *const *items, int count, int sel_idx) {
    HWND cb = add_ctrl(st, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, x, y, w, h, id, false);
    if (cb) {
        for (int i = 0; i < count; ++i) {
            SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)items[i]);
        }
        SendMessageW(cb, CB_SETCURSEL, (WPARAM)(sel_idx >= 0 && sel_idx < count ? sel_idx : 0), 0);
    }
    return cb;
}

static void populate_shortcuts_list(DmSettingsDlgState *st, const wchar_t *filter) {
    HWND lb = GetDlgItem(st->hwnd, IDC_KEY_LIST);
    if (!lb) return;
    SendMessageW(lb, LB_RESETCONTENT, 0, 0);
    char f_u8[128] = "";
    if (filter && *filter) dlg_w_to_u8(filter, f_u8, sizeof(f_u8));
    for (size_t i = 0; i < sizeof(kShortcuts) / sizeof(kShortcuts[0]); ++i) {
        wchar_t line[256];
        _snwprintf(line, 256, L"%-12ls  —  %ls", kShortcuts[i].keys, kShortcuts[i].action);
        if (f_u8[0]) {
            char line_u8[256];
            dlg_w_to_u8(line, line_u8, sizeof(line_u8));
            if (!dm_str_contains_ci(line_u8, f_u8)) continue;
        }
        SendMessageW(lb, LB_ADDSTRING, 0, (LPARAM)line);
    }
}

static void refresh_cache_stats_label(DmSettingsDlgState *st) {
    HWND lbl = GetDlgItem(st->hwnd, IDC_CAC_STATS);
    if (!lbl || !st->host.db) return;
    DmCacheStats stats;
    dm_db_get_cache_stats(st->host.db, &stats);
    wchar_t wroot[DM_MAX_PATH];
    dlg_u8_to_w(dm_db_xcache_root(st->host.db), wroot, DM_MAX_PATH);
    wchar_t msg[512];
    double mb = (double)stats.total_bytes / (1024.0 * 1024.0);
    _snwprintf(
        msg,
        512,
        L"Path: %ls  |  Thumbs: %lld  |  Size: %.2f MB  |  Bookmarks: %lld",
        wroot,
        (long long)stats.entry_count,
        mb,
        (long long)stats.bookmark_count
    );
    SetWindowTextW(lbl, msg);
}

static void build_category_page(DmSettingsDlgState *st) {
    destroy_page_controls(st);
    RECT rc;
    GetClientRect(st->hwnd, &rc);
    int left = s_px(st->hwnd, 232);
    int top = s_px(st->hwnd, 76);
    int col_w = rc.right - left - s_px(st->hwnd, 20);
    if (col_w < s_px(st->hwnd, 260)) col_w = s_px(st->hwnd, 260);
    int row_h = s_px(st->hwnd, 28);
    int gap = s_px(st->hwnd, 6);
    int lbl_w = s_px(st->hwnd, 190);
    int ctrl_x = left + lbl_w + s_px(st->hwnd, 10);
    int ctrl_w = col_w - lbl_w - s_px(st->hwnd, 12);
    int y = top;
    const DmSettings *d = &st->draft;

    switch (st->active_cat) {
        case DM_SCAT_GENERAL: {
            static const wchar_t *kStartup[] = { L"Quick Access (Bookmarks)", L"Last opened folder" };
            add_ctrl(st, L"STATIC", L"Startup page:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_GEN_STARTUP, ctrl_x, y, ctrl_w, s_px(st->hwnd, 120), kStartup, 2,
                      d->startup_page == DM_STARTUP_LAST_FOLDER ? 1 : 0);
            y += row_h + gap;
            add_checkbox(st, IDC_GEN_REMEMBER_LAST, L"Remember last opened folder on startup", left, y, col_w, row_h, d->remember_last_folder); y += row_h + 4;
            add_checkbox(st, IDC_GEN_RESTORE_GEOM, L"Restore window size and position", left, y, col_w, row_h, d->restore_window_geometry); y += row_h + 4;
            add_checkbox(st, IDC_GEN_START_MAX, L"Start maximized (preserve normal bounds)", left, y, col_w, row_h, d->start_maximized); y += row_h + 4;
            add_checkbox(st, IDC_GEN_CONFIRM_CACHE, L"Confirm before clearing .xcache thumbnail cache", left, y, col_w, row_h, d->confirm_clear_cache); y += row_h + 4;
            add_checkbox(st, IDC_GEN_CONFIRM_BOOKMARK, L"Confirm before removing bookmark", left, y, col_w, row_h, d->confirm_remove_bookmark); y += row_h + 4;
            add_checkbox(st, IDC_GEN_SINGLE_CLICK, L"Single-click to open folders (default: double-click)", left, y, col_w, row_h, d->single_click_folder); y += row_h + 4;
            add_checkbox(st, IDC_GEN_STATUS_BAR, L"Show bottom status bar", left, y, col_w, row_h, d->show_status_bar);
            break;
        }
        case DM_SCAT_APPEARANCE: {
            static const wchar_t *kThemes[] = { L"Dark", L"System", L"Light" };
            static const wchar_t *kAccents[] = { L"Blue (#3B82F6)", L"Emerald (#34D399)", L"Amber (#F5BB24)", L"Violet (#8B5CF6)", L"Rose (#F43F5E)" };
            static const wchar_t *kScales[] = { L"System DPI", L"100%", L"125%", L"150%", L"200%" };
            static const wchar_t *kDensity[] = { L"Comfortable", L"Compact" };
            static const wchar_t *kTiles[] = { L"Small", L"Medium", L"Large", L"Auto" };
            static const wchar_t *kLabels[] = { L"Automatic", L"Icons only", L"Icons and text" };

            int acc_idx = 0;
            if (dm_strcasecmp_ascii(d->accent_color, "emerald") == 0) acc_idx = 1;
            else if (dm_strcasecmp_ascii(d->accent_color, "amber") == 0) acc_idx = 2;
            else if (dm_strcasecmp_ascii(d->accent_color, "violet") == 0) acc_idx = 3;
            else if (dm_strcasecmp_ascii(d->accent_color, "rose") == 0) acc_idx = 4;

            int sc_idx = 0;
            if (d->ui_scale_pct == 100) sc_idx = 1;
            else if (d->ui_scale_pct == 125) sc_idx = 2;
            else if (d->ui_scale_pct == 150) sc_idx = 3;
            else if (d->ui_scale_pct == 200) sc_idx = 4;

            add_ctrl(st, L"STATIC", L"Theme:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_APP_THEME, ctrl_x, y, ctrl_w, s_px(st->hwnd, 120), kThemes, 3, (int)d->theme); y += row_h + 4;
            add_ctrl(st, L"STATIC", L"Accent color:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_APP_ACCENT, ctrl_x, y, ctrl_w, s_px(st->hwnd, 140), kAccents, 5, acc_idx); y += row_h + 4;
            add_ctrl(st, L"STATIC", L"UI scale:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_APP_SCALE, ctrl_x, y, ctrl_w, s_px(st->hwnd, 140), kScales, 5, sc_idx); y += row_h + 4;
            add_ctrl(st, L"STATIC", L"Layout density:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_APP_DENSITY, ctrl_x, y, ctrl_w, s_px(st->hwnd, 120), kDensity, 2, (int)d->density); y += row_h + 4;
            add_ctrl(st, L"STATIC", L"Gallery tile size:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_APP_TILE_SIZE, ctrl_x, y, ctrl_w, s_px(st->hwnd, 140), kTiles, 4, (int)d->tile_size); y += row_h + 4;
            add_ctrl(st, L"STATIC", L"Toolbar labels:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_APP_TOOLBAR_LABELS, ctrl_x, y, ctrl_w, s_px(st->hwnd, 120), kLabels, 3, (int)d->toolbar_labels); y += row_h + 6;

            int half = col_w / 2 - 4;
            add_checkbox(st, IDC_APP_NAV_PANE, L"Show navigation pane", left, y, half, row_h, d->show_nav_pane);
            add_checkbox(st, IDC_APP_INSP_PANE, L"Show inspector pane", left + half + 8, y, half, row_h, d->show_inspector_pane); y += row_h + 2;
            add_checkbox(st, IDC_APP_FILENAME, L"Show card filename", left, y, half, row_h, d->show_filename);
            add_checkbox(st, IDC_APP_MEDIA_BADGE, L"Show media-type badge", left + half + 8, y, half, row_h, d->show_media_badge); y += row_h + 2;
            add_checkbox(st, IDC_APP_PREVIEW_META, L"Show preview metadata", left, y, col_w, row_h, d->show_preview_meta);
            break;
        }
        case DM_SCAT_NAVIGATION: {
            static const wchar_t *kSortKeys[] = { L"Name", L"Type", L"Date modified", L"Size" };
            static const wchar_t *kSortDirs[] = { L"Ascending", L"Descending" };
            add_checkbox(st, IDC_NAV_SHOW_DRIVES, L"Show drive roots in navigation tree", left, y, col_w, row_h, d->show_drives); y += row_h + 2;
            add_checkbox(st, IDC_NAV_SHOW_NET, L"Include network locations in navigation", left, y, col_w, row_h, d->show_network); y += row_h + 2;
            add_checkbox(st, IDC_NAV_SHOW_HIDDEN, L"Show hidden and system files/folders", left, y, col_w, row_h, d->show_hidden); y += row_h + 2;
            add_checkbox(st, IDC_NAV_SHOW_FOLDERS, L"Show subfolders inside central gallery", left, y, col_w, row_h, d->show_folders_in_gallery); y += row_h + 2;
            add_checkbox(st, IDC_NAV_FOLDERS_FIRST, L"Keep folders sorted before media files", left, y, col_w, row_h, d->folders_first); y += row_h + 2;
            add_checkbox(st, IDC_NAV_WATCH, L"Watch active folder live (ReadDirectoryChangesW)", left, y, col_w, row_h, d->watch_current_folder); y += row_h + 2;
            add_checkbox(st, IDC_NAV_RESTORE_SEL, L"Restore selected item after Refresh", left, y, col_w, row_h, d->restore_selection_refresh); y += row_h + 6;

            add_ctrl(st, L"STATIC", L"Sort by:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_NAV_SORT_BY, ctrl_x, y, ctrl_w, s_px(st->hwnd, 140), kSortKeys, 4, (int)d->sort_by); y += row_h + 4;
            add_ctrl(st, L"STATIC", L"Sort direction:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_NAV_SORT_ASC, ctrl_x, y, ctrl_w, s_px(st->hwnd, 120), kSortDirs, 2, d->sort_asc ? 0 : 1); y += row_h + 4;

            wchar_t hbuf[32];
            _snwprintf(hbuf, 32, L"%d", d->history_limit);
            add_ctrl(st, L"STATIC", L"History limit (5-100):", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_ctrl(st, L"EDIT", hbuf, WS_BORDER | ES_NUMBER | WS_TABSTOP, ctrl_x, y + 2, s_px(st->hwnd, 100), row_h - 4, IDC_NAV_HIST_LIMIT, true);
            break;
        }
        case DM_SCAT_GALLERY: {
            static const wchar_t *kFps[] = { L"12 fps", L"15 fps (Recommended)", L"24 fps" };
            static const wchar_t *kJobs[] = { L"1 job", L"2 jobs", L"4 jobs (Default)", L"6 jobs" };
            static const wchar_t *kDim[] = { L"240 px", L"320 px (Default)", L"480 px" };
            int fps_i = (d->target_fps == 12) ? 0 : (d->target_fps == 24 ? 2 : 1);
            int job_i = (d->concurrent_jobs == 1) ? 0 : (d->concurrent_jobs == 2 ? 1 : (d->concurrent_jobs == 6 ? 3 : 2));
            int dim_i = (d->max_preview_dim == 240) ? 0 : (d->max_preview_dim == 480 ? 2 : 1);

            add_checkbox(st, IDC_GAL_ANIMATE, L"Animate eligible gallery items in viewport", left, y, col_w, row_h, d->animate_eligible); y += row_h + 4;
            add_ctrl(st, L"STATIC", L"Preview segment duration:  5 seconds (Fixed product contract)", SS_LEFT | SS_CENTERIMAGE, left, y, col_w, row_h, 0, true); y += row_h + 2;
            add_ctrl(st, L"STATIC", L"Gallery preview audio:     Always muted (No audio stream decoded)", SS_LEFT | SS_CENTERIMAGE, left, y, col_w, row_h, 0, true); y += row_h + 6;

            add_ctrl(st, L"STATIC", L"Target preview rate:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_GAL_FPS, ctrl_x, y, ctrl_w, s_px(st->hwnd, 120), kFps, 3, fps_i); y += row_h + 4;
            add_ctrl(st, L"STATIC", L"Concurrent preview jobs:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_GAL_JOBS, ctrl_x, y, ctrl_w, s_px(st->hwnd, 140), kJobs, 4, job_i); y += row_h + 4;
            add_ctrl(st, L"STATIC", L"Maximum preview edge:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_GAL_MAX_DIM, ctrl_x, y, ctrl_w, s_px(st->hwnd, 120), kDim, 3, dim_i); y += row_h + 6;

            add_checkbox(st, IDC_GAL_LOOP_IMG, L"Loop animated images (GIF/WebP/APNG; videos never loop)", left, y, col_w, row_h, d->loop_animated_images); y += row_h + 2;
            add_checkbox(st, IDC_GAL_PAUSE_OFF, L"Pause and release off-screen cards", left, y, col_w, row_h, d->pause_offscreen); y += row_h + 2;
            add_checkbox(st, IDC_GAL_PAUSE_INACT, L"Pause gallery playback when window is inactive/minimized", left, y, col_w, row_h, d->pause_inactive); y += row_h + 2;
            add_checkbox(st, IDC_GAL_MUTED_BADGE, L"Show muted badge on video cards", left, y, col_w, row_h, d->show_muted_badge); y += row_h + 2;
            add_checkbox(st, IDC_GAL_RESTART, L"Restart 5s segment from 0 when card re-enters view", left, y, col_w, row_h, d->restart_on_reenter);
            break;
        }
        case DM_SCAT_QUICKLOOK: {
            static const wchar_t *kMethods[] = { L"Automatic (Prefer Bridge)", L"Bridge.exe helper", L"QuickLook.exe direct" };
            wchar_t wql[DM_MAX_PATH], wbr[DM_MAX_PATH], wdjv[DM_MAX_PATH], wev[DM_MAX_PATH];
            dlg_u8_to_w(d->quicklook_exe_path, wql, DM_MAX_PATH);
            dlg_u8_to_w(d->quicklook_bridge_path, wbr, DM_MAX_PATH);
            dlg_u8_to_w(d->djv_exe_path, wdjv, DM_MAX_PATH);
            dlg_u8_to_w(d->everything_exe_path, wev, DM_MAX_PATH);

            add_checkbox(st, IDC_QL_ENABLED, L"Enable Spacebar full preview handoff to QuickLook", left, y, col_w, row_h, d->quicklook_enabled); y += row_h + 6;

            int btn_w = s_px(st->hwnd, 84);
            int edit_w = col_w - lbl_w - btn_w - s_px(st->hwnd, 18);
            add_ctrl(st, L"STATIC", L"QuickLook.exe:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_ctrl(st, L"EDIT", wql, WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, ctrl_x, y + 2, edit_w, row_h - 4, IDC_QL_EXE_EDIT, true);
            add_ctrl(st, L"BUTTON", L"Browse...", BS_PUSHBUTTON | WS_TABSTOP, ctrl_x + edit_w + 6, y + 1, btn_w, row_h - 2, IDC_QL_EXE_BROWSE, false);
            y += row_h + 6;

            add_ctrl(st, L"STATIC", L"Bridge.exe:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_ctrl(st, L"EDIT", wbr, WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, ctrl_x, y + 2, edit_w, row_h - 4, IDC_QL_BRIDGE_EDIT, true);
            add_ctrl(st, L"BUTTON", L"Browse...", BS_PUSHBUTTON | WS_TABSTOP, ctrl_x + edit_w + 6, y + 1, btn_w, row_h - 2, IDC_QL_BRIDGE_BROWSE, false);
            y += row_h + 6;

            add_ctrl(st, L"STATIC", L"Preferred method:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_QL_METHOD, ctrl_x, y, ctrl_w, s_px(st->hwnd, 120), kMethods, 3, (int)d->quicklook_method);
            y += row_h + 8;

            add_ctrl(st, L"STATIC", L"DJV Player (djv.exe):", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_ctrl(st, L"EDIT", wdjv, WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, ctrl_x, y + 2, edit_w, row_h - 4, IDC_QL_DJV_EDIT, true);
            add_ctrl(st, L"BUTTON", L"Browse...", BS_PUSHBUTTON | WS_TABSTOP, ctrl_x + edit_w + 6, y + 1, btn_w, row_h - 2, IDC_QL_DJV_BROWSE, false);
            y += row_h + 6;

            add_ctrl(st, L"STATIC", L"Everything Search:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_ctrl(st, L"EDIT", wev, WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, ctrl_x, y + 2, edit_w, row_h - 4, IDC_QL_EVERYTHING_EDIT, true);
            add_ctrl(st, L"BUTTON", L"Browse...", BS_PUSHBUTTON | WS_TABSTOP, ctrl_x + edit_w + 6, y + 1, btn_w, row_h - 2, IDC_QL_EVERYTHING_BROWSE, false);
            y += row_h + 10;

            int act_w = s_px(st->hwnd, 160);
            add_ctrl(st, L"BUTTON", L"Auto-detect All Tools", BS_PUSHBUTTON | WS_TABSTOP, left, y, act_w, row_h, IDC_QL_AUTODETECT, false);
            add_ctrl(st, L"BUTTON", L"Test QuickLook", BS_PUSHBUTTON | WS_TABSTOP, left + act_w + 10, y, act_w, row_h, IDC_QL_TEST, false);
            y += row_h + 8;

            add_ctrl(st, L"STATIC", L"Spacebar triggers QuickLook. DJV & Everything appear in the Inspector & card context menu.", SS_LEFT, left, y, col_w, row_h * 2, IDC_QL_STATUS, false);
            break;
        }
        case DM_SCAT_TOOLBAR: {
            char csv[512] = "";
            dm_toolbar_serialize_layout(d->toolbar_items, d->toolbar_count, csv, sizeof(csv));
            wchar_t wmsg[700];
            wchar_t wcsv[512];
            dlg_u8_to_w(csv, wcsv, 512);
            _snwprintf(wmsg, 700, L"Active visible items (%zu):\r\n%ls", d->toolbar_count, wcsv);
            add_ctrl(st, L"STATIC", wmsg, SS_LEFT, left, y, col_w, row_h * 3, IDC_TB_SUMMARY, true);
            y += row_h * 3 + 12;
            add_ctrl(st, L"BUTTON", L"Customize Toolbar...", BS_PUSHBUTTON | WS_TABSTOP, left, y, s_px(st->hwnd, 180), s_px(st->hwnd, 32), IDC_TB_OPEN_DLG, false);
            add_ctrl(st, L"BUTTON", L"Restore Default Order", BS_PUSHBUTTON | WS_TABSTOP, left + s_px(st->hwnd, 194), y, s_px(st->hwnd, 180), s_px(st->hwnd, 32), IDC_TB_RESTORE, false);
            break;
        }
        case DM_SCAT_CACHE: {
            static const wchar_t *kModes[] = { L"Automatic (Folder .Xcache w/ app fallback)", L"Portable (./.xcache beside EXE)" };
            add_ctrl(st, L"STATIC", L"Cache mode:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_CAC_MODE, ctrl_x, y, ctrl_w, s_px(st->hwnd, 100), kModes, 2, d->cache_mode == DM_CACHE_PORTABLE ? 1 : 0); y += row_h + 6;

            wchar_t mbuf[32];
            _snwprintf(mbuf, 32, L"%d", d->max_cache_size_mb);
            add_ctrl(st, L"STATIC", L"Max cache size (MB):", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_ctrl(st, L"EDIT", mbuf, WS_BORDER | ES_NUMBER | WS_TABSTOP, ctrl_x, y + 2, s_px(st->hwnd, 120), row_h - 4, IDC_CAC_MAX_MB, true); y += row_h + 6;

            add_checkbox(st, IDC_CAC_AUTOCLEAN, L"Automatically clean obsolete thumbnail cache entries", left, y, col_w, row_h, d->auto_clean_obsolete); y += row_h + 2;
            add_checkbox(st, IDC_CAC_RETAIN, L"Retain persistent .dmthumb poster cache", left, y, col_w, row_h, d->retain_posters); y += row_h + 2;
            add_checkbox(st, IDC_CAC_TELEMETRY, L"Show .xcache count and size in status bar", left, y, col_w, row_h, d->show_cache_telemetry); y += row_h + 10;

            add_ctrl(st, L"STATIC", L"Loading .xcache stats...", SS_LEFT, left, y, col_w, row_h * 2, IDC_CAC_STATS, true); y += row_h * 2 + 8;
            add_ctrl(st, L"BUTTON", L"Clear Thumbnail Cache", BS_PUSHBUTTON | WS_TABSTOP, left, y, s_px(st->hwnd, 170), s_px(st->hwnd, 32), IDC_CAC_CLEAR_BTN, false);
            add_ctrl(st, L"BUTTON", L"Open Cache Folder", BS_PUSHBUTTON | WS_TABSTOP, left + s_px(st->hwnd, 184), y, s_px(st->hwnd, 160), s_px(st->hwnd, 32), IDC_CAC_OPEN_BTN, false);
            refresh_cache_stats_label(st);
            break;
        }
        case DM_SCAT_EXPLORER: {
            bool installed = dm_shell_is_context_menu_installed();
            add_ctrl(st, L"STATIC",
                     installed ? L"Status: INSTALLED in HKEY_CURRENT_USER (HKCU)" : L"Status: NOT INSTALLED in HKEY_CURRENT_USER",
                     SS_LEFT | SS_CENTERIMAGE, left, y, col_w, row_h, IDC_EXP_STATUS, true);
            y += row_h + 8;
            add_checkbox(st, IDC_EXP_ENABLE, L"Enable Windows Explorer right-click menu ('Bookmark in Dynamic Media')", left, y, col_w, row_h, installed);
            y += row_h + 8;
            add_ctrl(st, L"STATIC", L"Context menu label (read-only):  Bookmark in Dynamic Media", SS_LEFT | SS_CENTERIMAGE, left, y, col_w, row_h, 0, true);
            y += row_h + 10;
            add_ctrl(st, L"BUTTON", L"Repair HKCU Integration", BS_PUSHBUTTON | WS_TABSTOP, left, y, s_px(st->hwnd, 190), s_px(st->hwnd, 32), IDC_EXP_REPAIR, false);
            break;
        }
        case DM_SCAT_SHORTCUTS: {
            add_ctrl(st, L"STATIC", L"Filter shortcuts:", SS_LEFT | SS_CENTERIMAGE, left, y, s_px(st->hwnd, 120), row_h, 0, false);
            add_ctrl(st, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, left + s_px(st->hwnd, 126), y + 2, col_w - s_px(st->hwnd, 130), row_h - 4, IDC_KEY_SEARCH, false);
            y += row_h + 8;
            int list_h = rc.bottom - y - s_px(st->hwnd, 64);
            if (list_h < s_px(st->hwnd, 180)) list_h = s_px(st->hwnd, 180);
            add_ctrl(st, L"LISTBOX", L"", WS_BORDER | WS_VSCROLL | LBS_NOINTEGRALHEIGHT, left, y, col_w, list_h, IDC_KEY_LIST, true);
            populate_shortcuts_list(st, L"");
            break;
        }
        case DM_SCAT_DIAGNOSTICS: {
            char diag[2048] = "";
            if (st->host.on_build_diagnostics) {
                st->host.on_build_diagnostics(diag, sizeof(diag), st->host.user_data);
            } else {
                dm_decoder_format_versions(diag, sizeof(diag));
            }
            wchar_t wdiag[2048];
            dlg_u8_to_w(diag, wdiag, 2048);
            int box_h = rc.bottom - y - s_px(st->hwnd, 110);
            if (box_h < s_px(st->hwnd, 160)) box_h = s_px(st->hwnd, 160);
            add_ctrl(st, L"EDIT", wdiag, WS_BORDER | ES_MULTILINE | ES_READONLY | WS_VSCROLL, left, y, col_w, box_h, IDC_DIAG_TEXT, true);
            y += box_h + 10;
            int bw = s_px(st->hwnd, 170);
            add_ctrl(st, L"BUTTON", L"Copy Summary", BS_PUSHBUTTON | WS_TABSTOP, left, y, bw - 20, s_px(st->hwnd, 30), IDC_DIAG_COPY, false);
            add_ctrl(st, L"BUTTON", L"Reset App Layout", BS_PUSHBUTTON | WS_TABSTOP, left + bw - 10, y, bw - 10, s_px(st->hwnd, 30), IDC_DIAG_RESET_LAYOUT, false);
            add_ctrl(st, L"BUTTON", L"Restore Preferences", BS_PUSHBUTTON | WS_TABSTOP, left + bw * 2 - 10, y, bw, s_px(st->hwnd, 30), IDC_DIAG_RESTORE_PREFS, false);
            break;
        }
        case DM_SCAT_ABOUT: {
            char vers[512];
            dm_decoder_format_versions(vers, sizeof(vers));
            wchar_t wvers[512];
            dlg_u8_to_w(vers, wvers, 512);
            wchar_t about[2048];
            _snwprintf(
                about,
                2048,
                L"Dynamic Media %hs (Windows x64 Native ISO C17)\r\n\r\n"
                L"A responsive native Win32 media browser with SQLite .xcache poster caching, "
                L"ReadDirectoryChangesW live in-place updates, bounded 5-second silent gallery previews, "
                L"and optional external QuickLook Spacebar handoff.\r\n\r\n"
                L"Linked Libraries:\r\n%ls\r\n\r\n"
                L"QuickLook Notice:\r\n"
                L"QuickLook and Bridge are optional independent external applications (QL-Win/QuickLook) "
                L"licensed separately and never bundled inside Dynamic Media.\r\n\r\n"
                L"Repository: https://github.com/dvs-studio/dynamic-media",
                DM_APP_VERSION,
                wvers
            );
            add_ctrl(st, L"EDIT", about, WS_BORDER | ES_MULTILINE | ES_READONLY | WS_VSCROLL, left, y, col_w, rc.bottom - y - s_px(st->hwnd, 64), IDC_ABOUT_TEXT, false);
            break;
        }
        default: break;
    }
}

static bool is_checked(HWND hwnd, int id) {
    HWND c = GetDlgItem(hwnd, id);
    return c ? (SendMessageW(c, BM_GETCHECK, 0, 0) == BST_CHECKED) : false;
}

static int combo_sel(HWND hwnd, int id) {
    HWND c = GetDlgItem(hwnd, id);
    return c ? (int)SendMessageW(c, CB_GETCURSEL, 0, 0) : 0;
}

static void read_current_page_into_draft(DmSettingsDlgState *st) {
    HWND h = st->hwnd;
    DmSettings *d = &st->draft;
    switch (st->active_cat) {
        case DM_SCAT_GENERAL:
            d->startup_page = (combo_sel(h, IDC_GEN_STARTUP) == 1) ? DM_STARTUP_LAST_FOLDER : DM_STARTUP_QUICK_ACCESS;
            d->remember_last_folder = is_checked(h, IDC_GEN_REMEMBER_LAST);
            d->restore_window_geometry = is_checked(h, IDC_GEN_RESTORE_GEOM);
            d->start_maximized = is_checked(h, IDC_GEN_START_MAX);
            d->confirm_clear_cache = is_checked(h, IDC_GEN_CONFIRM_CACHE);
            d->confirm_remove_bookmark = is_checked(h, IDC_GEN_CONFIRM_BOOKMARK);
            d->single_click_folder = is_checked(h, IDC_GEN_SINGLE_CLICK);
            d->show_status_bar = is_checked(h, IDC_GEN_STATUS_BAR);
            break;
        case DM_SCAT_APPEARANCE: {
            d->theme = (DmThemeMode)combo_sel(h, IDC_APP_THEME);
            int acc = combo_sel(h, IDC_APP_ACCENT);
            const char *acc_names[] = { "blue", "emerald", "amber", "violet", "rose" };
            dm_copy_str(d->accent_color, sizeof(d->accent_color), acc >= 0 && acc < 5 ? acc_names[acc] : "blue");
            const int scales[] = { 0, 100, 125, 150, 200 };
            int sc = combo_sel(h, IDC_APP_SCALE);
            d->ui_scale_pct = (sc >= 0 && sc < 5) ? scales[sc] : 0;
            d->density = (DmDensityMode)combo_sel(h, IDC_APP_DENSITY);
            d->tile_size = (DmTileSize)combo_sel(h, IDC_APP_TILE_SIZE);
            d->toolbar_labels = (DmToolbarLabelMode)combo_sel(h, IDC_APP_TOOLBAR_LABELS);
            d->show_nav_pane = is_checked(h, IDC_APP_NAV_PANE);
            d->show_inspector_pane = is_checked(h, IDC_APP_INSP_PANE);
            d->show_filename = is_checked(h, IDC_APP_FILENAME);
            d->show_media_badge = is_checked(h, IDC_APP_MEDIA_BADGE);
            d->show_preview_meta = is_checked(h, IDC_APP_PREVIEW_META);
            break;
        }
        case DM_SCAT_NAVIGATION: {
            d->show_drives = is_checked(h, IDC_NAV_SHOW_DRIVES);
            d->show_network = is_checked(h, IDC_NAV_SHOW_NET);
            d->show_hidden = is_checked(h, IDC_NAV_SHOW_HIDDEN);
            d->show_folders_in_gallery = is_checked(h, IDC_NAV_SHOW_FOLDERS);
            d->folders_first = is_checked(h, IDC_NAV_FOLDERS_FIRST);
            d->watch_current_folder = is_checked(h, IDC_NAV_WATCH);
            d->restore_selection_refresh = is_checked(h, IDC_NAV_RESTORE_SEL);
            d->sort_by = (DmSortKey)combo_sel(h, IDC_NAV_SORT_BY);
            d->sort_asc = (combo_sel(h, IDC_NAV_SORT_ASC) == 0);
            wchar_t wnum[32];
            GetDlgItemTextW(h, IDC_NAV_HIST_LIMIT, wnum, 32);
            d->history_limit = _wtoi(wnum);
            break;
        }
        case DM_SCAT_GALLERY: {
            const int fps_vals[] = { 12, 15, 24 };
            const int job_vals[] = { 1, 2, 4, 6 };
            const int dim_vals[] = { 240, 320, 480 };
            d->animate_eligible = is_checked(h, IDC_GAL_ANIMATE);
            int fi = combo_sel(h, IDC_GAL_FPS);
            int ji = combo_sel(h, IDC_GAL_JOBS);
            int di = combo_sel(h, IDC_GAL_MAX_DIM);
            d->target_fps = (fi >= 0 && fi < 3) ? fps_vals[fi] : 15;
            d->concurrent_jobs = (ji >= 0 && ji < 4) ? job_vals[ji] : 4;
            d->max_preview_dim = (di >= 0 && di < 3) ? dim_vals[di] : 320;
            d->loop_animated_images = is_checked(h, IDC_GAL_LOOP_IMG);
            d->pause_offscreen = is_checked(h, IDC_GAL_PAUSE_OFF);
            d->pause_inactive = is_checked(h, IDC_GAL_PAUSE_INACT);
            d->show_muted_badge = is_checked(h, IDC_GAL_MUTED_BADGE);
            d->restart_on_reenter = is_checked(h, IDC_GAL_RESTART);
            break;
        }
        case DM_SCAT_QUICKLOOK: {
            wchar_t wbuf[DM_MAX_PATH];
            d->quicklook_enabled = is_checked(h, IDC_QL_ENABLED);
            GetDlgItemTextW(h, IDC_QL_EXE_EDIT, wbuf, DM_MAX_PATH);
            dlg_w_to_u8(wbuf, d->quicklook_exe_path, sizeof(d->quicklook_exe_path));
            GetDlgItemTextW(h, IDC_QL_BRIDGE_EDIT, wbuf, DM_MAX_PATH);
            dlg_w_to_u8(wbuf, d->quicklook_bridge_path, sizeof(d->quicklook_bridge_path));
            GetDlgItemTextW(h, IDC_QL_DJV_EDIT, wbuf, DM_MAX_PATH);
            dlg_w_to_u8(wbuf, d->djv_exe_path, sizeof(d->djv_exe_path));
            GetDlgItemTextW(h, IDC_QL_EVERYTHING_EDIT, wbuf, DM_MAX_PATH);
            dlg_w_to_u8(wbuf, d->everything_exe_path, sizeof(d->everything_exe_path));
            d->quicklook_method = (DmQuickLookMethod)combo_sel(h, IDC_QL_METHOD);
            break;
        }
        case DM_SCAT_CACHE: {
            d->cache_mode = (combo_sel(h, IDC_CAC_MODE) == 1) ? DM_CACHE_PORTABLE : DM_CACHE_AUTO;
            wchar_t wbuf[32];
            GetDlgItemTextW(h, IDC_CAC_MAX_MB, wbuf, 32);
            d->max_cache_size_mb = _wtoi(wbuf);
            d->auto_clean_obsolete = is_checked(h, IDC_CAC_AUTOCLEAN);
            d->retain_posters = is_checked(h, IDC_CAC_RETAIN);
            d->show_cache_telemetry = is_checked(h, IDC_CAC_TELEMETRY);
            break;
        }
        default: break;
    }
    dm_settings_validate(d);
}

static bool browse_exe_dialog(HWND owner, wchar_t *out_w, DWORD cap) {
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = L"Executables (*.exe)\0*.exe\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = out_w;
    ofn.nMaxFile = cap;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    return GetOpenFileNameW(&ofn) != FALSE;
}

static void layout_settings_frame(DmSettingsDlgState *st) {
    RECT rc;
    GetClientRect(st->hwnd, &rc);
    int pad = s_px(st->hwnd, 14);
    int left_w = s_px(st->hwnd, 200);
    int bot_h = s_px(st->hwnd, 52);

    MoveWindow(st->cat_list, pad, pad, left_w, rc.bottom - pad * 2 - bot_h, TRUE);

    int bw = s_px(st->hwnd, 108);
    int bh = s_px(st->hwnd, 32);
    int by = rc.bottom - bh - pad;
    int rx = rc.right - pad;
    MoveWindow(GetDlgItem(st->hwnd, IDC_SET_BTN_CANCEL), rx - bw, by, bw, bh, TRUE);
    MoveWindow(GetDlgItem(st->hwnd, IDC_SET_BTN_SAVE), rx - bw * 2 - 8, by, bw + 12, bh, TRUE);
    MoveWindow(GetDlgItem(st->hwnd, IDC_SET_BTN_APPLY), rx - bw * 3 - 26, by, bw - 12, bh, TRUE);
    MoveWindow(GetDlgItem(st->hwnd, IDC_SET_BTN_RESET_CAT), pad, by, s_px(st->hwnd, 134), bh, TRUE);
    MoveWindow(GetDlgItem(st->hwnd, IDC_SET_BTN_RESET_ALL), pad + s_px(st->hwnd, 144), by, s_px(st->hwnd, 128), bh, TRUE);

    build_category_page(st);
}

static LRESULT CALLBACK settings_wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    DmSettingsDlgState *st = (DmSettingsDlgState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
        case WM_CREATE: {
            CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
            st = (DmSettingsDlgState *)cs->lpCreateParams;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);
            st->hwnd = hwnd;

            st->cat_list = CreateWindowExW(
                0, L"LISTBOX", L"",
                WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_TABSTOP,
                10, 10, 200, 400, hwnd, (HMENU)(INT_PTR)IDC_SET_CAT_LIST, st->host.hinstance, NULL
            );
            SendMessageW(st->cat_list, WM_SETFONT, (WPARAM)st->font_ui, TRUE);
            for (int i = 0; i < 11; ++i) {
                SendMessageW(st->cat_list, LB_ADDSTRING, 0, (LPARAM)kCatNames[i]);
            }
            SendMessageW(st->cat_list, LB_SETCURSEL, (WPARAM)st->active_cat, 0);

            const struct { int id; const wchar_t *txt; } btns[] = {
                { IDC_SET_BTN_RESET_CAT, L"Reset Category" },
                { IDC_SET_BTN_RESET_ALL, L"Reset All..." },
                { IDC_SET_BTN_APPLY,     L"Apply" },
                { IDC_SET_BTN_SAVE,      L"Save && Close" },
                { IDC_SET_BTN_CANCEL,    L"Cancel" }
            };
            for (size_t i = 0; i < sizeof(btns) / sizeof(btns[0]); ++i) {
                HWND b = CreateWindowExW(0, L"BUTTON", btns[i].txt, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP,
                                         0, 0, 100, 30, hwnd, (HMENU)(INT_PTR)btns[i].id, st->host.hinstance, NULL);
                SendMessageW(b, WM_SETFONT, (WPARAM)st->font_ui, TRUE);
            }
            layout_settings_frame(st);
            return 0;
        }

        case WM_SIZE:
            if (st) {
                read_current_page_into_draft(st);
                layout_settings_frame(st);
                InvalidateRect(hwnd, NULL, TRUE);
            }
            return 0;

        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN: {
            if (!st) break;
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, RGB(226, 232, 240));
            SetBkColor(hdc, RGB(17, 19, 24));
            return (LRESULT)st->brush_bg;
        }

        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLOREDIT: {
            if (!st) break;
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, RGB(241, 245, 249));
            SetBkColor(hdc, RGB(25, 28, 36));
            return (LRESULT)st->brush_ctrl;
        }

        case WM_PAINT: {
            if (!st) break;
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            FillRect(hdc, &rc, st->brush_bg);

            int left = s_px(hwnd, 232);
            SetBkMode(hdc, TRANSPARENT);
            SelectObject(hdc, st->font_title);
            SetTextColor(hdc, RGB(248, 250, 252));
            RECT tr = { left, s_px(hwnd, 14), rc.right - s_px(hwnd, 16), s_px(hwnd, 42) };
            DrawTextW(hdc, kCatNames[st->active_cat], -1, &tr, DT_LEFT | DT_SINGLELINE);

            SelectObject(hdc, st->font_ui);
            SetTextColor(hdc, RGB(148, 163, 184));
            RECT sr = { left, s_px(hwnd, 42), rc.right - s_px(hwnd, 16), s_px(hwnd, 68) };
            DrawTextW(hdc, kCatSubtitles[st->active_cat], -1, &sr, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);

            HPEN pen = CreatePen(PS_SOLID, 1, RGB(42, 48, 60));
            HPEN old = (HPEN)SelectObject(hdc, pen);
            MoveToEx(hdc, left, s_px(hwnd, 68), NULL);
            LineTo(hdc, rc.right - s_px(hwnd, 14), s_px(hwnd, 68));
            MoveToEx(hdc, s_px(hwnd, 14), rc.bottom - s_px(hwnd, 56), NULL);
            LineTo(hdc, rc.right - s_px(hwnd, 14), rc.bottom - s_px(hwnd, 56));
            SelectObject(hdc, old);
            DeleteObject(pen);

            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_COMMAND: {
            if (!st) break;
            int id = LOWORD(wParam);
            int code = HIWORD(wParam);

            if (id == IDC_SET_CAT_LIST && code == LBN_SELCHANGE) {
                int sel = (int)SendMessageW(st->cat_list, LB_GETCURSEL, 0, 0);
                if (sel >= 0 && sel < 11 && sel != (int)st->active_cat) {
                    read_current_page_into_draft(st);
                    st->active_cat = (DmSettingsCategory)sel;
                    build_category_page(st);
                    InvalidateRect(hwnd, NULL, TRUE);
                }
                return 0;
            }
            if (id == IDC_KEY_SEARCH && code == EN_CHANGE) {
                wchar_t f[128] = L"";
                GetDlgItemTextW(hwnd, IDC_KEY_SEARCH, f, 128);
                populate_shortcuts_list(st, f);
                return 0;
            }
            if (id == IDC_QL_EXE_BROWSE) {
                wchar_t path[DM_MAX_PATH] = L"";
                GetDlgItemTextW(hwnd, IDC_QL_EXE_EDIT, path, DM_MAX_PATH);
                if (browse_exe_dialog(hwnd, path, DM_MAX_PATH)) {
                    SetDlgItemTextW(hwnd, IDC_QL_EXE_EDIT, path);
                }
                return 0;
            }
            if (id == IDC_QL_BRIDGE_BROWSE) {
                wchar_t path[DM_MAX_PATH] = L"";
                GetDlgItemTextW(hwnd, IDC_QL_BRIDGE_EDIT, path, DM_MAX_PATH);
                if (browse_exe_dialog(hwnd, path, DM_MAX_PATH)) {
                    SetDlgItemTextW(hwnd, IDC_QL_BRIDGE_EDIT, path);
                }
                return 0;
            }
            if (id == IDC_QL_DJV_BROWSE) {
                wchar_t path[DM_MAX_PATH] = L"";
                GetDlgItemTextW(hwnd, IDC_QL_DJV_EDIT, path, DM_MAX_PATH);
                if (browse_exe_dialog(hwnd, path, DM_MAX_PATH)) {
                    SetDlgItemTextW(hwnd, IDC_QL_DJV_EDIT, path);
                }
                return 0;
            }
            if (id == IDC_QL_EVERYTHING_BROWSE) {
                wchar_t path[DM_MAX_PATH] = L"";
                GetDlgItemTextW(hwnd, IDC_QL_EVERYTHING_EDIT, path, DM_MAX_PATH);
                if (browse_exe_dialog(hwnd, path, DM_MAX_PATH)) {
                    SetDlgItemTextW(hwnd, IDC_QL_EVERYTHING_EDIT, path);
                }
                return 0;
            }
            if (id == IDC_QL_AUTODETECT) {
                char ql[DM_MAX_PATH] = "", br[DM_MAX_PATH] = "", djv[DM_MAX_PATH] = "", ev[DM_MAX_PATH] = "";
                bool any_ql = dm_quicklook_auto_detect(ql, sizeof(ql), br, sizeof(br));
                bool any_djv = dm_djv_auto_detect(djv, sizeof(djv));
                bool any_ev = dm_everything_auto_detect(ev, sizeof(ev));
                if (ql[0]) {
                    wchar_t wql[DM_MAX_PATH];
                    dlg_u8_to_w(ql, wql, DM_MAX_PATH);
                    SetDlgItemTextW(hwnd, IDC_QL_EXE_EDIT, wql);
                }
                if (br[0]) {
                    wchar_t wbr[DM_MAX_PATH];
                    dlg_u8_to_w(br, wbr, DM_MAX_PATH);
                    SetDlgItemTextW(hwnd, IDC_QL_BRIDGE_EDIT, wbr);
                }
                if (djv[0]) {
                    wchar_t wdjv[DM_MAX_PATH];
                    dlg_u8_to_w(djv, wdjv, DM_MAX_PATH);
                    SetDlgItemTextW(hwnd, IDC_QL_DJV_EDIT, wdjv);
                }
                if (ev[0]) {
                    wchar_t wev[DM_MAX_PATH];
                    dlg_u8_to_w(ev, wev, DM_MAX_PATH);
                    SetDlgItemTextW(hwnd, IDC_QL_EVERYTHING_EDIT, wev);
                }
                SetDlgItemTextW(hwnd, IDC_QL_STATUS,
                                (any_ql || any_djv || any_ev)
                                    ? L"Auto-detect populated detected tool path(s)."
                                    : L"No optional external tools detected automatically; browse manually.");
                return 0;
            }
            if (id == IDC_QL_TEST) {
                read_current_page_into_draft(st);
                char msg[256] = "No active test callback.";
                if (st->host.on_test_quicklook) {
                    st->host.on_test_quicklook(&st->draft, msg, sizeof(msg), st->host.user_data);
                }
                wchar_t wmsg[256];
                dlg_u8_to_w(msg, wmsg, 256);
                SetDlgItemTextW(hwnd, IDC_QL_STATUS, wmsg);
                return 0;
            }
            if (id == IDC_TB_OPEN_DLG) {
                dm_dialogs_open_toolbar_customizer(&st->host);
                if (st->host.current_settings) {
                    memcpy(st->draft.toolbar_items, st->host.current_settings->toolbar_items, sizeof(st->draft.toolbar_items));
                    st->draft.toolbar_count = st->host.current_settings->toolbar_count;
                    build_category_page(st);
                }
                return 0;
            }
            if (id == IDC_TB_RESTORE) {
                dm_settings_reset_category(&st->draft, DM_SCAT_TOOLBAR);
                build_category_page(st);
                return 0;
            }
            if (id == IDC_CAC_CLEAR_BTN) {
                if (st->host.on_clear_cache) {
                    st->host.on_clear_cache(st->host.user_data);
                    refresh_cache_stats_label(st);
                }
                return 0;
            }
            if (id == IDC_CAC_OPEN_BTN && st->host.db) {
                wchar_t wdir[DM_MAX_PATH];
                dlg_u8_to_w(dm_db_xcache_root(st->host.db), wdir, DM_MAX_PATH);
                ShellExecuteW(hwnd, L"open", wdir, NULL, NULL, SW_SHOWNORMAL);
                return 0;
            }
            if (id == IDC_EXP_ENABLE) {
                if (is_checked(hwnd, IDC_EXP_ENABLE)) {
                    dm_shell_install_context_menu(NULL);
                } else {
                    dm_shell_uninstall_context_menu();
                }
                if (st->host.on_refresh_shell_state) {
                    st->host.on_refresh_shell_state(st->host.user_data);
                }
                build_category_page(st);
                return 0;
            }
            if (id == IDC_EXP_REPAIR) {
                dm_shell_install_context_menu(NULL);
                if (st->host.on_refresh_shell_state) {
                    st->host.on_refresh_shell_state(st->host.user_data);
                }
                build_category_page(st);
                return 0;
            }
            if (id == IDC_DIAG_COPY) {
                wchar_t buf[2048] = L"";
                GetDlgItemTextW(hwnd, IDC_DIAG_TEXT, buf, 2048);
                if (OpenClipboard(hwnd)) {
                    EmptyClipboard();
                    size_t bytes = (wcslen(buf) + 1) * sizeof(wchar_t);
                    HGLOBAL hmem = GlobalAlloc(GMEM_MOVEABLE, bytes);
                    if (hmem) {
                        void *ptr = GlobalLock(hmem);
                        if (ptr) {
                            memcpy(ptr, buf, bytes);
                            GlobalUnlock(hmem);
                            SetClipboardData(CF_UNICODETEXT, hmem);
                        }
                    }
                    CloseClipboard();
                }
                return 0;
            }
            if (id == IDC_DIAG_RESET_LAYOUT) {
                if (st->host.on_reset_layout) {
                    st->host.on_reset_layout(st->host.user_data);
                }
                dm_settings_reset_category(&st->draft, DM_SCAT_TOOLBAR);
                st->draft.show_nav_pane = true;
                st->draft.show_inspector_pane = true;
                st->draft.nav_width = 240;
                st->draft.inspector_width = 340;
                return 0;
            }
            if (id == IDC_DIAG_RESTORE_PREFS || id == IDC_SET_BTN_RESET_ALL) {
                int ans = MessageBoxW(
                    hwnd,
                    L"Reset all application preferences to shipped defaults?\n\n"
                    L"Your bookmarks, .xcache thumbnails, media files, and Explorer integration will NOT be deleted.",
                    L"Reset All Preferences",
                    MB_YESNO | MB_ICONQUESTION
                );
                if (ans == IDYES) {
                    dm_settings_reset_all(&st->draft);
                    build_category_page(st);
                }
                return 0;
            }
            if (id == IDC_SET_BTN_RESET_CAT) {
                dm_settings_reset_category(&st->draft, st->active_cat);
                build_category_page(st);
                return 0;
            }
            if (id == IDC_SET_BTN_APPLY) {
                read_current_page_into_draft(st);
                st->applied_unpersisted = true;
                if (st->host.on_apply) {
                    st->host.on_apply(&st->draft, false, st->host.user_data);
                }
                return 0;
            }
            if (id == IDC_SET_BTN_SAVE) {
                read_current_page_into_draft(st);
                st->saving_done = true;
                if (st->host.on_apply) {
                    st->host.on_apply(&st->draft, true, st->host.user_data);
                }
                DestroyWindow(hwnd);
                return 0;
            }
            if (id == IDC_SET_BTN_CANCEL) {
                if (st->applied_unpersisted && st->host.on_apply) {
                    st->host.on_apply(&st->revert_snapshot, false, st->host.user_data);
                }
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        }

        case WM_CLOSE:
            if (st && !st->saving_done && st->applied_unpersisted && st->host.on_apply) {
                st->host.on_apply(&st->revert_snapshot, false, st->host.user_data);
            }
            DestroyWindow(hwnd);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void dm_dialogs_open_settings(const DmDialogsHost *host, DmSettingsCategory initial_cat) {
    if (!host || !host->current_settings) return;

    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = settings_wnd_proc;
    wc.hInstance = host->hinstance;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = DM_SETTINGS_CLASS;
    RegisterClassExW(&wc);

    DmSettingsDlgState st;
    memset(&st, 0, sizeof(st));
    st.host = *host;
    st.draft = *host->current_settings;
    st.revert_snapshot = host->saved_settings ? *host->saved_settings : *host->current_settings;
    st.active_cat = initial_cat;

    UINT dpi = host->owner_hwnd ? GetDpiForWindow(host->owner_hwnd) : 96;
    if (dpi == 0) dpi = 96;
    st.font_ui = CreateFontW(-MulDiv(14, (int)dpi, 96), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    st.font_title = CreateFontW(-MulDiv(18, (int)dpi, 96), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    st.font_mono = CreateFontW(-MulDiv(12, (int)dpi, 96), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");
    st.brush_bg = CreateSolidBrush(RGB(17, 19, 24));
    st.brush_panel = CreateSolidBrush(RGB(25, 28, 36));
    st.brush_ctrl = CreateSolidBrush(RGB(25, 28, 36));

    int w = MulDiv(820, (int)dpi, 96);
    int h = MulDiv(580, (int)dpi, 96);

    HWND dlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME,
        DM_SETTINGS_CLASS,
        L"Dynamic Media — Settings",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, w, h,
        host->owner_hwnd, NULL, host->hinstance, &st
    );
    if (dlg) {
        if (host->owner_hwnd) EnableWindow(host->owner_hwnd, FALSE);
        MSG msg;
        while (IsWindow(dlg) && GetMessageW(&msg, NULL, 0, 0) > 0) {
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
                PostMessageW(dlg, WM_CLOSE, 0, 0);
                continue;
            }
            if (!IsDialogMessageW(dlg, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        if (host->owner_hwnd) {
            EnableWindow(host->owner_hwnd, TRUE);
            SetForegroundWindow(host->owner_hwnd);
        }
    }

    DeleteObject(st.font_ui);
    DeleteObject(st.font_title);
    DeleteObject(st.font_mono);
    DeleteObject(st.brush_bg);
    DeleteObject(st.brush_panel);
    DeleteObject(st.brush_ctrl);
}

/* ============================================================================
 * Dedicated Toolbar Customization Dialog with Drag Reorder + Insertion Marker
 * ========================================================================== */

typedef struct DmToolbarDlgState {
    DmDialogsHost host;
    HWND hwnd;
    HWND lb_vis;
    HWND lb_hid;
    HFONT font_ui;
    HBRUSH brush_bg;
    HBRUSH brush_ctrl;

    DmCommandId vis[DM_MAX_TOOLBAR_ITEMS];
    size_t vis_count;
    DmCommandId hid[DM_MAX_TOOLBAR_ITEMS];
    size_t hid_count;

    DmSettings snapshot;
    bool previewed;
    bool saved;

    int drag_src_idx;
    int drag_drop_idx;
    bool dragging;
    WNDPROC orig_lb_proc;
} DmToolbarDlgState;

static void rebuild_hidden_from_visible(DmToolbarDlgState *st) {
    st->hid_count = 0;
    size_t total = dm_toolbar_command_count();
    for (size_t i = 0; i < total; ++i) {
        const DmCommandMeta *m = dm_toolbar_command_at(i);
        if (!m) continue;
        if (!dm_toolbar_list_contains(st->vis, st->vis_count, m->id)) {
            st->hid[st->hid_count++] = m->id;
        }
    }
}

static void sync_toolbar_listboxes(DmToolbarDlgState *st, int sel_vis, int sel_hid) {
    dm_toolbar_validate_list(st->vis, &st->vis_count, DM_MAX_TOOLBAR_ITEMS);
    rebuild_hidden_from_visible(st);

    SendMessageW(st->lb_vis, LB_RESETCONTENT, 0, 0);
    for (size_t i = 0; i < st->vis_count; ++i) {
        if (st->vis[i] == DM_CMD_SEPARATOR) {
            SendMessageW(st->lb_vis, LB_ADDSTRING, 0, (LPARAM)L"--- Separator ---");
        } else {
            const DmCommandMeta *m = dm_toolbar_find_command(st->vis[i]);
            wchar_t wlbl[128] = L"Command";
            if (m) dlg_u8_to_w(m->label, wlbl, 128);
            SendMessageW(st->lb_vis, LB_ADDSTRING, 0, (LPARAM)wlbl);
        }
    }
    if (st->vis_count > 0) {
        if (sel_vis < 0) sel_vis = 0;
        if (sel_vis >= (int)st->vis_count) sel_vis = (int)st->vis_count - 1;
        SendMessageW(st->lb_vis, LB_SETCURSEL, (WPARAM)sel_vis, 0);
    }

    SendMessageW(st->lb_hid, LB_RESETCONTENT, 0, 0);
    for (size_t i = 0; i < st->hid_count; ++i) {
        const DmCommandMeta *m = dm_toolbar_find_command(st->hid[i]);
        wchar_t wlbl[128] = L"Command";
        if (m) dlg_u8_to_w(m->label, wlbl, 128);
        SendMessageW(st->lb_hid, LB_ADDSTRING, 0, (LPARAM)wlbl);
    }
    if (st->hid_count > 0) {
        if (sel_hid < 0) sel_hid = 0;
        if (sel_hid >= (int)st->hid_count) sel_hid = (int)st->hid_count - 1;
        SendMessageW(st->lb_hid, LB_SETCURSEL, (WPARAM)sel_hid, 0);
    }
}

static LRESULT CALLBACK vis_listbox_subclass_proc(HWND lb, UINT msg, WPARAM wParam, LPARAM lParam) {
    DmToolbarDlgState *st = (DmToolbarDlgState *)GetWindowLongPtrW(lb, GWLP_USERDATA);
    if (!st) return DefWindowProcW(lb, msg, wParam, lParam);

    switch (msg) {
        case WM_LBUTTONDOWN: {
            POINT pt = { (int)(short)LOWORD(lParam), (int)(short)HIWORD(lParam) };
            LRESULT hit = SendMessageW(lb, LB_ITEMFROMPOINT, 0, MAKELPARAM(pt.x, pt.y));
            if (HIWORD(hit) == 0) {
                int idx = LOWORD(hit);
                if (idx >= 0 && idx < (int)st->vis_count) {
                    st->dragging = true;
                    st->drag_src_idx = idx;
                    st->drag_drop_idx = idx;
                    SetCapture(lb);
                }
            }
            break;
        }
        case WM_MOUSEMOVE: {
            if (st->dragging) {
                POINT pt = { (int)(short)LOWORD(lParam), (int)(short)HIWORD(lParam) };
                LRESULT hit = SendMessageW(lb, LB_ITEMFROMPOINT, 0, MAKELPARAM(pt.x, pt.y));
                int drop = LOWORD(hit);
                if (drop < 0) drop = 0;
                if (drop > (int)st->vis_count) drop = (int)st->vis_count;
                if (drop != st->drag_drop_idx) {
                    st->drag_drop_idx = drop;
                    InvalidateRect(lb, NULL, TRUE);
                }
                return 0;
            }
            break;
        }
        case WM_LBUTTONUP: {
            if (st->dragging) {
                ReleaseCapture();
                st->dragging = false;
                int src = st->drag_src_idx;
                int dst = st->drag_drop_idx;
                if (src >= 0 && src < (int)st->vis_count && dst >= 0 && dst <= (int)st->vis_count && src != dst) {
                    DmCommandId moving = st->vis[src];
                    if (src < dst) {
                        for (int i = src; i < dst - 1 && i + 1 < (int)st->vis_count; ++i) {
                            st->vis[i] = st->vis[i + 1];
                        }
                        int target = dst - 1;
                        if (target >= (int)st->vis_count) target = (int)st->vis_count - 1;
                        st->vis[target] = moving;
                        sync_toolbar_listboxes(st, target, 0);
                    } else {
                        for (int i = src; i > dst; --i) {
                            st->vis[i] = st->vis[i - 1];
                        }
                        st->vis[dst] = moving;
                        sync_toolbar_listboxes(st, dst, 0);
                    }
                }
                InvalidateRect(lb, NULL, TRUE);
                return 0;
            }
            break;
        }
        case WM_PAINT: {
            LRESULT res = CallWindowProcW(st->orig_lb_proc, lb, msg, wParam, lParam);
            if (st->dragging && st->drag_drop_idx >= 0) {
                HDC hdc = GetDC(lb);
                if (hdc) {
                    RECT rc = { 0 };
                    int count = (int)SendMessageW(lb, LB_GETCOUNT, 0, 0);
                    int y = 2;
                    if (st->drag_drop_idx < count) {
                        SendMessageW(lb, LB_GETITEMRECT, (WPARAM)st->drag_drop_idx, (LPARAM)&rc);
                        y = rc.top;
                    } else if (count > 0) {
                        SendMessageW(lb, LB_GETITEMRECT, (WPARAM)(count - 1), (LPARAM)&rc);
                        y = rc.bottom - 2;
                    }
                    RECT cr;
                    GetClientRect(lb, &cr);
                    HPEN p = CreatePen(PS_SOLID, 2, RGB(59, 130, 246));
                    HPEN old = (HPEN)SelectObject(hdc, p);
                    MoveToEx(hdc, 2, y, NULL);
                    LineTo(hdc, cr.right - 2, y);
                    SelectObject(hdc, old);
                    DeleteObject(p);
                    ReleaseDC(lb, hdc);
                }
            }
            return res;
        }
    }
    return CallWindowProcW(st->orig_lb_proc, lb, msg, wParam, lParam);
}

static void apply_toolbar_draft(DmToolbarDlgState *st, bool persist) {
    DmSettings s = st->host.current_settings ? *st->host.current_settings : st->snapshot;
    dm_toolbar_validate_list(st->vis, &st->vis_count, DM_MAX_TOOLBAR_ITEMS);
    memcpy(s.toolbar_items, st->vis, st->vis_count * sizeof(DmCommandId));
    s.toolbar_count = st->vis_count;
    if (st->host.on_apply) {
        st->host.on_apply(&s, persist, st->host.user_data);
    }
}

static LRESULT CALLBACK toolbar_wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    DmToolbarDlgState *st = (DmToolbarDlgState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
        case WM_CREATE: {
            CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
            st = (DmToolbarDlgState *)cs->lpCreateParams;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);
            st->hwnd = hwnd;

            int p = s_px(hwnd, 14);
            int lw = s_px(hwnd, 220);
            int lh = s_px(hwnd, 320);

            HWND l1 = CreateWindowExW(0, L"STATIC", L"Visible Toolbar (drag or Move Up/Down):", WS_CHILD | WS_VISIBLE, p, p, lw + 40, s_px(hwnd, 22), hwnd, NULL, st->host.hinstance, NULL);
            HWND l2 = CreateWindowExW(0, L"STATIC", L"Hidden / Overflow Commands:", WS_CHILD | WS_VISIBLE, p + lw + s_px(hwnd, 128), p, lw, s_px(hwnd, 22), hwnd, NULL, st->host.hinstance, NULL);
            SendMessageW(l1, WM_SETFONT, (WPARAM)st->font_ui, TRUE);
            SendMessageW(l2, WM_SETFONT, (WPARAM)st->font_ui, TRUE);

            st->lb_vis = CreateWindowExW(0, L"LISTBOX", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_TABSTOP,
                                         p, p + s_px(hwnd, 26), lw, lh, hwnd, (HMENU)(INT_PTR)IDC_TBD_VISIBLE, st->host.hinstance, NULL);
            st->lb_hid = CreateWindowExW(0, L"LISTBOX", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_TABSTOP,
                                         p + lw + s_px(hwnd, 128), p + s_px(hwnd, 26), lw, lh, hwnd, (HMENU)(INT_PTR)IDC_TBD_HIDDEN, st->host.hinstance, NULL);
            SendMessageW(st->lb_vis, WM_SETFONT, (WPARAM)st->font_ui, TRUE);
            SendMessageW(st->lb_hid, WM_SETFONT, (WPARAM)st->font_ui, TRUE);

            SetWindowLongPtrW(st->lb_vis, GWLP_USERDATA, (LONG_PTR)st);
            st->orig_lb_proc = (WNDPROC)SetWindowLongPtrW(st->lb_vis, GWLP_WNDPROC, (LONG_PTR)vis_listbox_subclass_proc);

            int mx = p + lw + s_px(hwnd, 12);
            int mw = s_px(hwnd, 104);
            int mh = s_px(hwnd, 28);
            int my = p + s_px(hwnd, 30);
            const struct { int id; const wchar_t *t; } mid_btns[] = {
                { IDC_TBD_UP, L"Move Up" },
                { IDC_TBD_DOWN, L"Move Down" },
                { IDC_TBD_SHOW, L"<- Show" },
                { IDC_TBD_HIDE, L"Hide ->" },
                { IDC_TBD_ADD_SEP, L"+ Separator" },
                { IDC_TBD_REM_SEP, L"- Separator" },
                { IDC_TBD_RESET, L"Restore Def" }
            };
            for (size_t i = 0; i < sizeof(mid_btns) / sizeof(mid_btns[0]); ++i) {
                HWND b = CreateWindowExW(0, L"BUTTON", mid_btns[i].t, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP,
                                         mx, my + (int)i * (mh + s_px(hwnd, 8)), mw, mh, hwnd, (HMENU)(INT_PTR)mid_btns[i].id, st->host.hinstance, NULL);
                SendMessageW(b, WM_SETFONT, (WPARAM)st->font_ui, TRUE);
            }

            int by = p + s_px(hwnd, 26) + lh + s_px(hwnd, 14);
            int bw = s_px(hwnd, 100);
            const struct { int id; const wchar_t *t; int x; } bot_btns[] = {
                { IDC_TBD_PREVIEW, L"Preview", p },
                { IDC_TBD_APPLY,   L"Apply",   p + bw + 8 },
                { IDC_TBD_SAVE,    L"Save",    p + (bw + 8) * 2 },
                { IDC_TBD_CANCEL,  L"Cancel",  p + (bw + 8) * 3 }
            };
            for (size_t i = 0; i < 4; ++i) {
                HWND b = CreateWindowExW(0, L"BUTTON", bot_btns[i].t, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP,
                                         bot_btns[i].x, by, bw, s_px(hwnd, 30), hwnd, (HMENU)(INT_PTR)bot_btns[i].id, st->host.hinstance, NULL);
                SendMessageW(b, WM_SETFONT, (WPARAM)st->font_ui, TRUE);
            }

            sync_toolbar_listboxes(st, 0, 0);
            return 0;
        }

        case WM_CTLCOLORSTATIC: {
            if (!st) break;
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, RGB(226, 232, 240));
            SetBkColor(hdc, RGB(17, 19, 24));
            return (LRESULT)st->brush_bg;
        }
        case WM_CTLCOLORLISTBOX: {
            if (!st) break;
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, RGB(241, 245, 249));
            SetBkColor(hdc, RGB(25, 28, 36));
            return (LRESULT)st->brush_ctrl;
        }
        case WM_PAINT: {
            if (!st) break;
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            FillRect(hdc, &rc, st->brush_bg);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_COMMAND: {
            if (!st) break;
            int id = LOWORD(wParam);
            int sv = (int)SendMessageW(st->lb_vis, LB_GETCURSEL, 0, 0);
            int sh = (int)SendMessageW(st->lb_hid, LB_GETCURSEL, 0, 0);

            if (id == IDC_TBD_UP && sv > 0 && sv < (int)st->vis_count) {
                DmCommandId tmp = st->vis[sv - 1];
                st->vis[sv - 1] = st->vis[sv];
                st->vis[sv] = tmp;
                sync_toolbar_listboxes(st, sv - 1, sh);
            } else if (id == IDC_TBD_DOWN && sv >= 0 && sv + 1 < (int)st->vis_count) {
                DmCommandId tmp = st->vis[sv + 1];
                st->vis[sv + 1] = st->vis[sv];
                st->vis[sv] = tmp;
                sync_toolbar_listboxes(st, sv + 1, sh);
            } else if (id == IDC_TBD_SHOW && sh >= 0 && sh < (int)st->hid_count && st->vis_count < DM_MAX_TOOLBAR_ITEMS) {
                int insert_at = (sv >= 0 && sv < (int)st->vis_count) ? sv + 1 : (int)st->vis_count;
                for (int i = (int)st->vis_count; i > insert_at; --i) st->vis[i] = st->vis[i - 1];
                st->vis[insert_at] = st->hid[sh];
                ++st->vis_count;
                sync_toolbar_listboxes(st, insert_at, sh);
            } else if (id == IDC_TBD_HIDE && sv >= 0 && sv < (int)st->vis_count && st->vis_count > 1) {
                if (st->vis[sv] == DM_CMD_SETTINGS && st->vis_count <= 2) {
                    /* Keep at least one useful command visible */
                }
                for (size_t i = (size_t)sv; i + 1 < st->vis_count; ++i) st->vis[i] = st->vis[i + 1];
                --st->vis_count;
                sync_toolbar_listboxes(st, sv, sh);
            } else if (id == IDC_TBD_ADD_SEP && st->vis_count < DM_MAX_TOOLBAR_ITEMS) {
                int insert_at = (sv >= 0 && sv < (int)st->vis_count) ? sv + 1 : (int)st->vis_count;
                for (int i = (int)st->vis_count; i > insert_at; --i) st->vis[i] = st->vis[i - 1];
                st->vis[insert_at] = DM_CMD_SEPARATOR;
                ++st->vis_count;
                sync_toolbar_listboxes(st, insert_at, sh);
            } else if (id == IDC_TBD_REM_SEP && sv >= 0 && sv < (int)st->vis_count && st->vis[sv] == DM_CMD_SEPARATOR) {
                for (size_t i = (size_t)sv; i + 1 < st->vis_count; ++i) st->vis[i] = st->vis[i + 1];
                --st->vis_count;
                sync_toolbar_listboxes(st, sv, sh);
            } else if (id == IDC_TBD_RESET) {
                dm_toolbar_reset_default(st->vis, &st->vis_count, DM_MAX_TOOLBAR_ITEMS);
                sync_toolbar_listboxes(st, 0, 0);
            } else if (id == IDC_TBD_PREVIEW || id == IDC_TBD_APPLY) {
                st->previewed = true;
                apply_toolbar_draft(st, false);
            } else if (id == IDC_TBD_SAVE) {
                st->saved = true;
                apply_toolbar_draft(st, true);
                DestroyWindow(hwnd);
            } else if (id == IDC_TBD_CANCEL) {
                if (st->previewed && st->host.on_apply) {
                    st->host.on_apply(&st->snapshot, false, st->host.user_data);
                }
                DestroyWindow(hwnd);
            }
            return 0;
        }
        case WM_CLOSE:
            if (st && !st->saved && st->previewed && st->host.on_apply) {
                st->host.on_apply(&st->snapshot, false, st->host.user_data);
            }
            DestroyWindow(hwnd);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void dm_dialogs_open_toolbar_customizer(const DmDialogsHost *host) {
    if (!host || !host->current_settings) return;

    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = toolbar_wnd_proc;
    wc.hInstance = host->hinstance;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = DM_TOOLBAR_CLASS;
    RegisterClassExW(&wc);

    DmToolbarDlgState st;
    memset(&st, 0, sizeof(st));
    st.host = *host;
    st.snapshot = *host->current_settings;
    memcpy(st.vis, host->current_settings->toolbar_items, sizeof(st.vis));
    st.vis_count = host->current_settings->toolbar_count;

    UINT dpi = host->owner_hwnd ? GetDpiForWindow(host->owner_hwnd) : 96;
    if (dpi == 0) dpi = 96;
    st.font_ui = CreateFontW(-MulDiv(14, (int)dpi, 96), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    st.brush_bg = CreateSolidBrush(RGB(17, 19, 24));
    st.brush_ctrl = CreateSolidBrush(RGB(25, 28, 36));

    int w = MulDiv(616, (int)dpi, 96);
    int h = MulDiv(450, (int)dpi, 96);

    HWND dlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME,
        DM_TOOLBAR_CLASS,
        L"Customize Toolbar",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, w, h,
        host->owner_hwnd, NULL, host->hinstance, &st
    );
    if (dlg) {
        if (host->owner_hwnd) EnableWindow(host->owner_hwnd, FALSE);
        MSG msg;
        while (IsWindow(dlg) && GetMessageW(&msg, NULL, 0, 0) > 0) {
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
                PostMessageW(dlg, WM_CLOSE, 0, 0);
                continue;
            }
            if (!IsDialogMessageW(dlg, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        if (host->owner_hwnd) {
            EnableWindow(host->owner_hwnd, TRUE);
            SetForegroundWindow(host->owner_hwnd);
        }
    }
    DeleteObject(st.font_ui);
    DeleteObject(st.brush_bg);
    DeleteObject(st.brush_ctrl);
}

#endif /* _WIN32 */
