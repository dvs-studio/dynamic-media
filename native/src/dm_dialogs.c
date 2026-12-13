#include "dm_dialogs.h"

#include "dm_decoder.h"
#include "dm_icons.h"
#include "dm_integrations.h"
#include "dm_paths.h"
#include "dm_quicklook.h"
#include "dm_shell.h"
#include "dm_theme.h"

#ifdef _WIN32
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <windowsx.h>
#include <uxtheme.h>

#define DM_SETTINGS_CLASS      L"DynamicMediaSettingsWindowClass"
#define DM_SETTINGS_PANE_CLASS L"DynamicMediaSettingsPaneClass"
#define DM_TOOLBAR_CLASS       L"DynamicMediaToolbarDialogClass"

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

    /* Appearance & Layout */
    IDC_APP_PRESET = 3200,
    IDC_APP_THEME = 3201,
    IDC_APP_ACCENT_HEX = 3202,
    IDC_APP_ACCENT_PICK = 3203,
    IDC_APP_WIN_HEX = 3204,
    IDC_APP_WIN_PICK = 3205,
    IDC_APP_PANEL_HEX = 3206,
    IDC_APP_PANEL_PICK = 3207,
    IDC_APP_CARD_HEX = 3208,
    IDC_APP_CARD_PICK = 3209,
    IDC_APP_TEXT_MODE = 3210,
    IDC_APP_TEXT_HEX = 3211,
    IDC_APP_TEXT_PICK = 3212,
    IDC_APP_ICON_MODE = 3213,
    IDC_APP_ICON_HEX = 3214,
    IDC_APP_ICON_PICK = 3215,
    IDC_APP_FONT_PROFILE = 3216,
    IDC_APP_FONT_SCALE = 3217,
    IDC_APP_FONT_BOLD = 3218,
    IDC_APP_MAT_ENABLE = 3219,
    IDC_APP_MAT_MODE = 3220,
    IDC_APP_MAT_SCOPE = 3221,
    IDC_APP_MAT_OPACITY = 3222,
    IDC_APP_SCALE = 3223,
    IDC_APP_DENSITY = 3224,
    IDC_APP_TILE_SIZE = 3225,
    IDC_APP_TOOLBAR_LABELS = 3226,
    IDC_APP_NAV_PANE = 3227,
    IDC_APP_INSP_PANE = 3228,
    IDC_APP_FILENAME = 3229,
    IDC_APP_MEDIA_BADGE = 3230,
    IDC_APP_PREVIEW_META = 3231,
    IDC_APP_CONTRAST_INFO = 3232,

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
    IDC_NAV_CTRL_REVEAL = 3311,
    IDC_NAV_SHOW_OTHER = 3312,
    IDC_NAV_SHELL_THUMBS = 3313,

    /* Gallery */
    IDC_GAL_QUALITY_PRESET = 3400,
    IDC_GAL_ANIMATE = 3401,
    IDC_GAL_FPS = 3402,
    IDC_GAL_JOBS = 3403,
    IDC_GAL_MAX_DIM = 3404,
    IDC_GAL_LOOP_MODE = 3405,
    IDC_GAL_LOOP_BLEND = 3406,
    IDC_GAL_MEM_MB = 3407,
    IDC_GAL_STILL_DIM = 3408,
    IDC_GAL_PAUSE_OFF = 3409,
    IDC_GAL_PAUSE_INACT = 3410,
    IDC_GAL_MUTED_BADGE = 3411,
    IDC_GAL_RESTART = 3412,
    IDC_GAL_AUDIO_HOVER = 3413,
    IDC_GAL_AUDIO_VOL = 3414,
    IDC_GAL_AUDIO_DWELL = 3415,
    IDC_GAL_AUDIO_FADE = 3416,
    IDC_GAL_AUDIO_LOOP = 3422,
    IDC_GAL_VCACHE_ENABLE = 3417,
    IDC_GAL_VCACHE_PRESET = 3418,
    IDC_GAL_VCACHE_DIM = 3419,
    IDC_GAL_VCACHE_FPS = 3420,
    IDC_GAL_VCACHE_JOBS = 3421,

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
    IDC_QL_DJV_SEQ_FPS = 3514,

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
    IDC_CAC_MODEL_THUMBS = 3709,
    IDC_CAC_MODEL_SIZE = 3710,
    IDC_CAC_MODEL_BG = 3711,
    IDC_CAC_BLENDER_FB = 3712,
    IDC_CAC_BLENDER_EDIT = 3713,
    IDC_CAC_BLENDER_BROWSE = 3714,
    IDC_CAC_MODEL_RENDERER = 3715,
    IDC_CAC_MODEL_SHELL = 3716,

    /* Explorer */
    IDC_EXP_ENABLE = 3801,
    IDC_EXP_STATUS = 3802,
    IDC_EXP_REPAIR = 3803,
    IDC_EXP_ENABLE_3D = 3804,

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

static const DmIconId kCatIcons[11] = {
    DM_ICON_HOME,
    DM_ICON_THEME,
    DM_ICON_FOLDER,
    DM_ICON_VIDEO,
    DM_ICON_QUICKLOOK,
    DM_ICON_CUSTOMIZE,
    DM_ICON_CACHE,
    DM_ICON_REVEAL,
    DM_ICON_INFO,
    DM_ICON_CONTRAST,
    DM_ICON_APP_MARK
};

static const wchar_t *kCatSubtitles[11] = {
    L"Startup view, window restoration, confirmations, and status bar.",
    L"Theme presets, editable semantic colours, WCAG contrast, fonts, and Mica/Acrylic material.",
    L"Drives, network locations, hidden items, sorting, folder watching, and Ctrl+click Explorer reveal.",
    L"Quality presets, infinite preview loop, bounded 5s muted playback, stills, and audio hover.",
    L"Optional external QuickLook.exe, Bridge.exe, DJV player, and Everything Search paths.",
    L"Configure toolbar button order, visibility, separators, and overflow behavior.",
    L".Xcache folder-local database, app fallback cache, poster retention, and safe cleanup.",
    L"User-scoped HKCU Windows Explorer right-click 'Bookmark in Dynamic Media' menu.",
    L"Read-only reference of focus-aware Dynamic Media navigation, drag-and-drop, and preview shortcuts.",
    L"Decoder versions, scheduler memory reservations, resampler version, DWM material, and resets.",
    L"Dynamic Media native ISO C17 architecture, license credits, and optional integrations."
};

typedef struct DmShortcutRow {
    const wchar_t *keys;
    const wchar_t *action;
} DmShortcutRow;

static const DmShortcutRow kShortcuts[] = {
    { L"Space",      L"QuickLook/Bridge full preview for selected file (gallery focused)" },
    { L"Esc",        L"Close dialog, cancel address editing, or clear search focus" },
    { L"Ctrl+Click", L"Reveal clicked card in Windows File Explorer (or toggle selection if disabled)" },
    { L"Shift+Click",L"Select contiguous range of cards in gallery" },
    { L"Drag Card",  L"Drag selected media file(s) out into external Windows apps (Copy/Reference)" },
    { L"Alt+Left / Shift+Left",   L"Navigate Back in folder history" },
    { L"Alt+Right / Shift+Right", L"Navigate Forward in folder history" },
    { L"Alt+Up / Shift+Up",       L"Open parent folder" },
    { L"Alt+Home",   L"Open Quick Access / Bookmarks homepage" },
    { L"Ctrl+L",     L"Focus editable address bar and select current path" },
    { L"Ctrl+F",     L"Focus current-folder search box" },
    { L"F5",         L"Refresh current folder and preserve selected path" },
    { L"Ctrl+,",     L"Open Settings window" },
    { L"Arrows",     L"Move selection across gallery grid cards" },
    { L"Enter",      L"Open selected folder, or trigger QuickLook on selected file" }
};

typedef struct DmSettingsDlgState {
    DmDialogsHost host;
    HWND hwnd;
    HWND cat_list;
    HWND content_pane;
    HFONT font_ui;
    HFONT font_title;
    HFONT font_mono;
    HBRUSH brush_bg;
    HBRUSH brush_panel;
    HBRUSH brush_ctrl;

    DmSettings draft;
    DmSettings revert_snapshot;
    DmThemePalette preview_palette;
    DmSettingsCategory active_cat;
    bool applied_unpersisted;
    bool saving_done;
    bool syncing_controls;
    bool dragging_scrollbar;
    int scrollbar_drag_offset;

    int content_scroll_y;
    int content_total_h;
    int preview_box_top;
    int swatch_top;
    RECT swatch_rects[5];

    HWND page_controls[160];
    bool page_control_mono[160];
    int page_control_count;
    bool window_active;
} DmSettingsDlgState;

static void dlg_u8_to_w(const char *s, wchar_t *out, int cap) {
    if (!out || cap <= 0) return;
    out[0] = L'\0';
    if (!s || !*s) return;
    MultiByteToWideChar(CP_UTF8, 0, s, -1, out, cap);
}

static void dlg_w_to_u8(const wchar_t *w, char *out, int cap) {
    if (!out || cap <= 0) return;
    out[0] = L'\0';
    if (!w || !*w) return;
    WideCharToMultiByte(CP_UTF8, 0, w, -1, out, cap, NULL, NULL);
}

static int s_px(HWND hwnd, int dip) {
    UINT dpi = hwnd ? GetDpiForWindow(hwnd) : 96;
    if (dpi == 0) dpi = 96;
    return MulDiv(dip, (int)dpi, 96);
}

static COLORREF cr_rgb(uint32_t rgb) {
    return RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
}

static BOOL CALLBACK invalidate_child_tree_cb(HWND child, LPARAM erase_param) {
    if (child && IsWindow(child)) {
        InvalidateRect(child, NULL, erase_param ? TRUE : FALSE);
    }
    return TRUE;
}

static void settings_invalidate_and_paint_tree(HWND root, bool erase_bg) {
    if (!root || !IsWindow(root)) return;
    EnumChildWindows(root, invalidate_child_tree_cb, (LPARAM)(erase_bg ? 1 : 0));
    UINT flags = RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW | (erase_bg ? RDW_ERASE : RDW_NOERASE);
    RedrawWindow(root, NULL, NULL, flags);
}

static HFONT create_dlg_font_scaled(const char *family_u8, int base_dip, UINT dpi, int pct, int weight, DWORD pitch_and_family) {
    int eff = (int)dpi;
    if (pct < 90) pct = 90;
    if (pct > 130) pct = 130;
    eff = (eff * pct) / 100;
    wchar_t wname[64] = L"Segoe UI";
    if (family_u8 && *family_u8) {
        dlg_u8_to_w(family_u8, wname, 64);
    }
    return CreateFontW(-MulDiv(base_dip, eff, 96), 0, 0, 0, weight, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, pitch_and_family, wname);
}

static void refresh_dlg_theme_resources(DmSettingsDlgState *st) {
    if (!st) return;
    dm_theme_resolve_palette(&st->draft, &st->preview_palette);
    if (st->brush_bg) DeleteObject(st->brush_bg);
    if (st->brush_panel) DeleteObject(st->brush_panel);
    if (st->brush_ctrl) DeleteObject(st->brush_ctrl);
    st->brush_bg = CreateSolidBrush(cr_rgb(st->preview_palette.window_bg));
    st->brush_panel = CreateSolidBrush(cr_rgb(st->preview_palette.surface_1));
    st->brush_ctrl = CreateSolidBrush(cr_rgb(st->preview_palette.surface_2));

    UINT dpi = st->hwnd ? GetDpiForWindow(st->hwnd) : (st->host.owner_hwnd ? GetDpiForWindow(st->host.owner_hwnd) : 96);
    if (dpi == 0) dpi = 96;
    int pct = st->preview_palette.font_size_pct;
    int ui_w = st->preview_palette.font_bold_ui ? FW_SEMIBOLD : FW_NORMAL;

    HFONT new_ui = create_dlg_font_scaled(st->preview_palette.ui_font, 13, dpi, pct, ui_w, 0);
    HFONT new_title = create_dlg_font_scaled(st->preview_palette.heading_font, 17, dpi, pct, FW_SEMIBOLD, 0);
    HFONT new_mono = create_dlg_font_scaled(st->preview_palette.mono_font, 12, dpi, pct, FW_NORMAL, FIXED_PITCH);

    HFONT old_ui = st->font_ui;
    HFONT old_title = st->font_title;
    HFONT old_mono = st->font_mono;
    if (new_ui) st->font_ui = new_ui;
    if (new_title) st->font_title = new_title;
    if (new_mono) st->font_mono = new_mono;

    if (st->hwnd) {
        if (st->cat_list && IsWindow(st->cat_list)) {
            SendMessageW(st->cat_list, WM_SETFONT, (WPARAM)st->font_ui, FALSE);
        }
        static const int kFrameBtns[] = {
            IDC_SET_BTN_RESET_CAT, IDC_SET_BTN_RESET_ALL,
            IDC_SET_BTN_APPLY, IDC_SET_BTN_SAVE, IDC_SET_BTN_CANCEL
        };
        for (size_t i = 0; i < sizeof(kFrameBtns) / sizeof(kFrameBtns[0]); ++i) {
            HWND b = GetDlgItem(st->hwnd, kFrameBtns[i]);
            if (b) SendMessageW(b, WM_SETFONT, (WPARAM)st->font_ui, FALSE);
        }
        for (int i = 0; i < st->page_control_count; ++i) {
            if (st->page_controls[i] && IsWindow(st->page_controls[i])) {
                SendMessageW(st->page_controls[i], WM_SETFONT,
                             (WPARAM)(st->page_control_mono[i] ? st->font_mono : st->font_ui), FALSE);
            }
        }
        dm_theme_apply_window_chrome(st->hwnd, &st->draft, &st->preview_palette, false, st->window_active, NULL);
    }

    if (old_ui && old_ui != st->font_ui) DeleteObject(old_ui);
    if (old_title && old_title != st->font_title) DeleteObject(old_title);
    if (old_mono && old_mono != st->font_mono) DeleteObject(old_mono);

    if (st->content_pane) {
        settings_invalidate_and_paint_tree(st->content_pane, true);
    }
    if (st->hwnd) {
        settings_invalidate_and_paint_tree(st->hwnd, true);
    }
}

static void sync_custom_hexes_from_palette(DmSettings *d, const DmThemePalette *pal) {
    if (!d || !pal) return;
    dm_theme_format_hex_rgb(pal->window_bg, d->custom_bg_hex, sizeof(d->custom_bg_hex));
    dm_theme_format_hex_rgb(pal->surface_1, d->custom_surface1_hex, sizeof(d->custom_surface1_hex));
    dm_theme_format_hex_rgb(pal->surface_2, d->custom_surface2_hex, sizeof(d->custom_surface2_hex));
    dm_theme_format_hex_rgb(pal->surface_3, d->custom_surface3_hex, sizeof(d->custom_surface3_hex));
    dm_theme_format_hex_rgb(pal->border, d->custom_border_hex, sizeof(d->custom_border_hex));
    dm_theme_format_hex_rgb(pal->accent, d->custom_accent_hex, sizeof(d->custom_accent_hex));
    dm_theme_format_hex_rgb(pal->accent, d->accent_color, sizeof(d->accent_color));
}

static void update_pane_scrollbar(DmSettingsDlgState *st) {
    if (!st || !st->content_pane) return;
    RECT rc; GetClientRect(st->content_pane, &rc);
    int view_h = rc.bottom - rc.top;
    if (view_h < 1) view_h = 1;
    int max_scroll = st->content_total_h > view_h ? st->content_total_h - view_h : 0;
    if (st->content_scroll_y < 0) st->content_scroll_y = 0;
    if (st->content_scroll_y > max_scroll) st->content_scroll_y = max_scroll;
}

static void scroll_content_to(DmSettingsDlgState *st, int new_pos) {
    if (!st || !st->content_pane) return;
    RECT rc; GetClientRect(st->content_pane, &rc);
    int view_h = rc.bottom - rc.top;
    int max_scroll = st->content_total_h > view_h ? st->content_total_h - view_h : 0;
    if (new_pos < 0) new_pos = 0;
    if (new_pos > max_scroll) new_pos = max_scroll;
    if (new_pos == st->content_scroll_y) return;
    int dy = st->content_scroll_y - new_pos;
    st->content_scroll_y = new_pos;
    ScrollWindowEx(st->content_pane, 0, dy, NULL, NULL, NULL, NULL, SW_SCROLLCHILDREN | SW_INVALIDATE);
    update_pane_scrollbar(st);
    InvalidateRect(st->content_pane, NULL, FALSE);
}

static void get_custom_scrollbar_rects(DmSettingsDlgState *st, RECT *track, RECT *thumb) {
    RECT rc; GetClientRect(st->content_pane, &rc);
    int pad = s_px(st->content_pane, 5);
    track->left = rc.right - s_px(st->content_pane, 11);
    track->right = rc.right - s_px(st->content_pane, 3);
    track->top = pad; track->bottom = rc.bottom - pad;
    int track_h = track->bottom - track->top;
    int view_h = rc.bottom - rc.top;
    int max_scroll = st->content_total_h > view_h ? st->content_total_h - view_h : 0;
    int thumb_h = st->content_total_h > 0 ? (track_h * view_h) / st->content_total_h : track_h;
    int min_thumb = s_px(st->content_pane, 24);
    if (thumb_h < min_thumb) thumb_h = min_thumb;
    if (thumb_h > track_h) thumb_h = track_h;
    int travel = track_h - thumb_h;
    int thumb_y = track->top + (max_scroll > 0 ? (travel * st->content_scroll_y) / max_scroll : 0);
    thumb->left = track->left; thumb->right = track->right;
    thumb->top = thumb_y; thumb->bottom = thumb_y + thumb_h;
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
    DWORD control_style = style;
    if (wcscmp(cls, L"BUTTON") == 0 && (style & BS_TYPEMASK) == BS_PUSHBUTTON)
        control_style = (style & ~BS_TYPEMASK) | BS_OWNERDRAW;
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | control_style,
        x, y - st->content_scroll_y, w, h, st->content_pane,
        (HMENU)(INT_PTR)id, st->host.hinstance, NULL);
    if (c) {
        SetWindowTheme(c, L"", L"");
        SendMessageW(c, WM_SETFONT, (WPARAM)(mono ? st->font_mono : st->font_ui), TRUE);
        if (st->page_control_count < 160) {
            st->page_control_mono[st->page_control_count] = mono;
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
    HWND lb = GetDlgItem(st->content_pane, IDC_KEY_LIST);
    if (!lb) return;
    SendMessageW(lb, LB_RESETCONTENT, 0, 0);
    char f_u8[128] = "";
    if (filter && *filter) dlg_w_to_u8(filter, f_u8, sizeof(f_u8));
    for (size_t i = 0; i < sizeof(kShortcuts) / sizeof(kShortcuts[0]); ++i) {
        wchar_t line[256];
        _snwprintf(line, 256, L"%-13ls  -  %ls", kShortcuts[i].keys, kShortcuts[i].action);
        if (f_u8[0]) {
            char line_u8[256];
            dlg_w_to_u8(line, line_u8, sizeof(line_u8));
            if (!dm_str_contains_ci(line_u8, f_u8)) continue;
        }
        SendMessageW(lb, LB_ADDSTRING, 0, (LPARAM)line);
    }
}

static void refresh_cache_stats_label(DmSettingsDlgState *st) {
    HWND lbl = GetDlgItem(st->content_pane, IDC_CAC_STATS);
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
        L"App DB: %ls  |  Thumbs: %lld  |  Size: %.2f MB  |  Bookmarks: %lld",
        wroot,
        (long long)stats.entry_count,
        mb,
        (long long)stats.bookmark_count
    );
    SetWindowTextW(lbl, msg);
}

static void update_contrast_status_label(DmSettingsDlgState *st) {
    HWND lbl = GetDlgItem(st->content_pane, IDC_APP_CONTRAST_INFO);
    if (!lbl) return;
    dm_theme_resolve_palette(&st->draft, &st->preview_palette);
    double ratio = dm_theme_contrast_ratio(st->preview_palette.text_primary, st->preview_palette.surface_2);
    bool low = (ratio < 4.5);
    wchar_t buf[192];
    _snwprintf(buf, 192,
               L"Contrast (Card Text / Card Bg): %.2f:1  %ls",
               ratio,
               low ? L"[LOW CONTRAST < 4.5:1 - Switch Text Mode to Auto recommended]" : L"[WCAG AA Pass]");
    SetWindowTextW(lbl, buf);
}

static void build_category_page(DmSettingsDlgState *st) {
    int prev_focus_id = 0;
    HWND focused = GetFocus();
    if (focused && st->content_pane && IsChild(st->content_pane, focused)) {
        prev_focus_id = GetDlgCtrlID(focused);
    }
    st->syncing_controls = true;
    destroy_page_controls(st);
    RECT rc;
    GetClientRect(st->content_pane, &rc);
    int left = s_px(st->hwnd, 12);
    int col_w = (rc.right - rc.left) - left * 2 - s_px(st->hwnd, 18);
    if (col_w < s_px(st->hwnd, 320)) col_w = s_px(st->hwnd, 320);
    int row_h = s_px(st->hwnd, 26);
    int gap = s_px(st->hwnd, 6);
    int lbl_w = s_px(st->hwnd, 195);
    int ctrl_x = left + lbl_w + s_px(st->hwnd, 10);
    int ctrl_w = col_w - lbl_w - s_px(st->hwnd, 10);
    int y = s_px(st->hwnd, 8);
    const DmSettings *d = &st->draft;

    st->preview_box_top = -1;
    st->swatch_top = -1;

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
            y += row_h + 12;
            break;
        }

        case DM_SCAT_APPEARANCE: {
            static const wchar_t *kPresets[] = {
                L"Graphite Studio (Neutral Dark)",
                L"Arctic Slate (Soft Light)",
                L"Carbon Cyan (Deep Studio Dark)",
                L"Forest Night (Botanical Dark)",
                L"Warm Sand (Editorial Light)",
                L"Custom Palette"
            };
            static const wchar_t *kTextModes[] = { L"Auto (Best Contrast)", L"Light Text", L"Dark Text", L"Custom Hex" };
            static const wchar_t *kIconModes[] = { L"Auto", L"Match Text", L"Custom Hex" };
            static const wchar_t *kFonts[] = {
                L"Windows Fluent (Segoe UI Variable)",
                L"Classic Windows (Segoe UI)",
                L"Compact Studio",
                L"Custom"
            };
            static const wchar_t *kMatModes[] = {
                L"Solid (Standard)",
                L"Mica (Win11 Chrome)",
                L"Acrylic (Translucent Chrome)",
                L"Tinted Solid"
            };
            static const wchar_t *kMatScopes[] = {
                L"Window Chrome",
                L"Toolbar & Location Chrome",
                L"Navigation & Inspector Panels",
                L"Transient Surfaces"
            };
            static const wchar_t *kScales[] = { L"System DPI", L"100%", L"125%", L"150%", L"200%" };
            static const wchar_t *kDensity[] = { L"Comfortable", L"Compact" };
            static const wchar_t *kTiles[] = { L"Small", L"Medium", L"Large", L"Auto" };
            static const wchar_t *kLabels[] = { L"Automatic", L"Icons only", L"Icons and text" };

            int sc_idx = 0;
            if (d->ui_scale_pct == 100) sc_idx = 1;
            else if (d->ui_scale_pct == 125) sc_idx = 2;
            else if (d->ui_scale_pct == 150) sc_idx = 3;
            else if (d->ui_scale_pct == 200) sc_idx = 4;

            add_ctrl(st, L"STATIC", L"Theme preset:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_APP_PRESET, ctrl_x, y, ctrl_w, s_px(st->hwnd, 160), kPresets, 6, (int)d->theme_preset);
            y += row_h + 6;

            /* Swatch click area painted in WM_PAINT */
            st->swatch_top = y;
            int sw_h = s_px(st->hwnd, 36);
            int sw_gap = s_px(st->hwnd, 6);
            int sw_w = (col_w - sw_gap * 4) / 5;
            for (int i = 0; i < 5; ++i) {
                st->swatch_rects[i].left = left + i * (sw_w + sw_gap);
                st->swatch_rects[i].top = y;
                st->swatch_rects[i].right = st->swatch_rects[i].left + sw_w;
                st->swatch_rects[i].bottom = y + sw_h;
            }
            y += sw_h + 8;

            /* Live preview card region painted in WM_PAINT */
            st->preview_box_top = y;
            y += s_px(st->hwnd, 76);

            add_ctrl(st, L"STATIC", L"Contrast check...", SS_LEFT | SS_CENTERIMAGE, left, y, col_w, row_h, IDC_APP_CONTRAST_INFO, true);
            y += row_h + 6;

            /* Editable semantic colours */
            int pick_w = s_px(st->hwnd, 76);
            int hex_w = ctrl_w - pick_w - s_px(st->hwnd, 8);
            struct { const wchar_t *lbl; uint32_t rgb; int eid; int bid; } col_rows[] = {
                { L"Window bg (#HEX):", st->preview_palette.window_bg, IDC_APP_WIN_HEX, IDC_APP_WIN_PICK },
                { L"Panel bg (#HEX):",  st->preview_palette.surface_1, IDC_APP_PANEL_HEX, IDC_APP_PANEL_PICK },
                { L"Card bg (#HEX):",   st->preview_palette.surface_2, IDC_APP_CARD_HEX, IDC_APP_CARD_PICK },
                { L"Accent (#HEX):",    st->preview_palette.accent,    IDC_APP_ACCENT_HEX, IDC_APP_ACCENT_PICK }
            };
            for (int i = 0; i < 4; ++i) {
                char hexbuf[16];
                dm_theme_format_hex_rgb(col_rows[i].rgb, hexbuf, sizeof(hexbuf));
                wchar_t whex[16];
                dlg_u8_to_w(hexbuf, whex, 16);
                add_ctrl(st, L"STATIC", col_rows[i].lbl, SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
                add_ctrl(st, L"EDIT", whex, WS_BORDER | ES_UPPERCASE | ES_AUTOHSCROLL | WS_TABSTOP, ctrl_x, y + 2, hex_w, row_h - 4, col_rows[i].eid, true);
                add_ctrl(st, L"BUTTON", L"Pick...", BS_PUSHBUTTON | WS_TABSTOP, ctrl_x + hex_w + 6, y + 1, pick_w, row_h - 2, col_rows[i].bid, false);
                y += row_h + 4;
            }

            add_ctrl(st, L"STATIC", L"Text colour mode:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_APP_TEXT_MODE, ctrl_x, y, ctrl_w, s_px(st->hwnd, 120), kTextModes, 4, (int)d->text_colour_mode);
            y += row_h + 4;
            {
                wchar_t whex[16];
                dlg_u8_to_w(d->text_primary_custom_hex, whex, 16);
                add_ctrl(st, L"STATIC", L"Custom text (#HEX):", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
                add_ctrl(st, L"EDIT", whex, WS_BORDER | ES_UPPERCASE | WS_TABSTOP, ctrl_x, y + 2, hex_w, row_h - 4, IDC_APP_TEXT_HEX, true);
                add_ctrl(st, L"BUTTON", L"Pick...", BS_PUSHBUTTON | WS_TABSTOP, ctrl_x + hex_w + 6, y + 1, pick_w, row_h - 2, IDC_APP_TEXT_PICK, false);
                y += row_h + 4;
            }

            add_ctrl(st, L"STATIC", L"Icon colour mode:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_APP_ICON_MODE, ctrl_x, y, ctrl_w, s_px(st->hwnd, 120), kIconModes, 3, (int)d->icon_colour_mode);
            y += row_h + 4;
            {
                wchar_t whex[16];
                dlg_u8_to_w(d->icon_custom_hex, whex, 16);
                add_ctrl(st, L"STATIC", L"Custom icon (#HEX):", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
                add_ctrl(st, L"EDIT", whex, WS_BORDER | ES_UPPERCASE | WS_TABSTOP, ctrl_x, y + 2, hex_w, row_h - 4, IDC_APP_ICON_HEX, true);
                add_ctrl(st, L"BUTTON", L"Pick...", BS_PUSHBUTTON | WS_TABSTOP, ctrl_x + hex_w + 6, y + 1, pick_w, row_h - 2, IDC_APP_ICON_PICK, false);
                y += row_h + 6;
            }

            /* Typography */
            add_ctrl(st, L"STATIC", L"Font profile:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_APP_FONT_PROFILE, ctrl_x, y, ctrl_w, s_px(st->hwnd, 120), kFonts, 4, (int)d->font_profile);
            y += row_h + 4;
            {
                wchar_t sbuf[16];
                _snwprintf(sbuf, 16, L"%d", d->font_size_pct);
                add_ctrl(st, L"STATIC", L"Font scale % (90-130):", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
                add_ctrl(st, L"EDIT", sbuf, WS_BORDER | ES_NUMBER | WS_TABSTOP, ctrl_x, y + 2, s_px(st->hwnd, 90), row_h - 4, IDC_APP_FONT_SCALE, true);
                add_checkbox(st, IDC_APP_FONT_BOLD, L"Bold UI & card labels", ctrl_x + s_px(st->hwnd, 102), y, ctrl_w - s_px(st->hwnd, 102), row_h, d->font_bold_ui);
                y += row_h + 6;
            }

            /* Surface Material */
            bool mat_ok = dm_theme_probe_dwm_backdrop_support();
            add_checkbox(st, IDC_APP_MAT_ENABLE,
                         mat_ok ? L"Enable Windows surface backdrop material (Mica/Acrylic supported)" : L"Enable surface backdrop material (Solid fallback on this Windows build)",
                         left, y, col_w, row_h, d->material_enabled);
            y += row_h + 4;
            add_ctrl(st, L"STATIC", L"Surface material:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_APP_MAT_MODE, ctrl_x, y, ctrl_w, s_px(st->hwnd, 120), kMatModes, 4, (int)d->material_mode);
            y += row_h + 4;
            add_ctrl(st, L"STATIC", L"Material scope:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_APP_MAT_SCOPE, ctrl_x, y, ctrl_w, s_px(st->hwnd, 120), kMatScopes, 4, (int)d->material_scope);
            y += row_h + 4;
            {
                wchar_t obuf[16];
                _snwprintf(obuf, 16, L"%d", d->material_tint_opacity_pct);
                add_ctrl(st, L"STATIC", L"Material tint opacity % (0-95):", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
                add_ctrl(st, L"EDIT", obuf, WS_BORDER | ES_NUMBER | WS_TABSTOP, ctrl_x, y + 2, s_px(st->hwnd, 90), row_h - 4, IDC_APP_MAT_OPACITY, true);
                y += row_h + 6;
            }

            /* Existing UI scale / density / tile / panes */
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
            y += row_h + 12;

            update_contrast_status_label(st);
            break;
        }

        case DM_SCAT_NAVIGATION: {
            static const wchar_t *kSortKeys[] = { L"Name", L"Type", L"Date modified", L"Size" };
            static const wchar_t *kSortDirs[] = { L"Ascending", L"Descending" };
            add_checkbox(st, IDC_NAV_SHOW_DRIVES, L"Show drive roots in navigation tree", left, y, col_w, row_h, d->show_drives); y += row_h + 2;
            add_checkbox(st, IDC_NAV_SHOW_NET, L"Include network locations in navigation", left, y, col_w, row_h, d->show_network); y += row_h + 2;
            add_checkbox(st, IDC_NAV_SHOW_HIDDEN, L"Show hidden and system files/folders", left, y, col_w, row_h, d->show_hidden); y += row_h + 2;
            add_checkbox(st, IDC_NAV_SHOW_OTHER, L"Show unsupported / other files inside folders", left, y, col_w, row_h, d->show_other_files); y += row_h + 2;
            add_checkbox(st, IDC_NAV_SHELL_THUMBS, L"Use Windows Shell thumbnails & icons for other files", left, y, col_w, row_h, d->use_thumbnails_for_other_files); y += row_h + 2;
            add_checkbox(st, IDC_NAV_SHOW_FOLDERS, L"Show subfolders inside central gallery", left, y, col_w, row_h, d->show_folders_in_gallery); y += row_h + 2;
            add_checkbox(st, IDC_NAV_FOLDERS_FIRST, L"Keep folders sorted before media files", left, y, col_w, row_h, d->folders_first); y += row_h + 2;
            add_checkbox(st, IDC_NAV_WATCH, L"Watch active folder live (ReadDirectoryChangesW)", left, y, col_w, row_h, d->watch_current_folder); y += row_h + 2;
            add_checkbox(st, IDC_NAV_RESTORE_SEL, L"Restore selected item after Refresh", left, y, col_w, row_h, d->restore_selection_refresh); y += row_h + 2;
            add_checkbox(st, IDC_NAV_CTRL_REVEAL, L"Ctrl+click card reveals original item in File Explorer", left, y, col_w, row_h, d->ctrl_click_reveals_explorer); y += row_h + 6;

            add_ctrl(st, L"STATIC", L"Sort by:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_NAV_SORT_BY, ctrl_x, y, ctrl_w, s_px(st->hwnd, 140), kSortKeys, 4, (int)d->sort_by); y += row_h + 4;
            add_ctrl(st, L"STATIC", L"Sort direction:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_NAV_SORT_ASC, ctrl_x, y, ctrl_w, s_px(st->hwnd, 120), kSortDirs, 2, d->sort_asc ? 0 : 1); y += row_h + 4;

            wchar_t hbuf[32];
            _snwprintf(hbuf, 32, L"%d", d->history_limit);
            add_ctrl(st, L"STATIC", L"History limit (5-100):", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_ctrl(st, L"EDIT", hbuf, WS_BORDER | ES_NUMBER | WS_TABSTOP, ctrl_x, y + 2, s_px(st->hwnd, 100), row_h - 4, IDC_NAV_HIST_LIMIT, true);
            y += row_h + 12;
            break;
        }

        case DM_SCAT_GALLERY: {
            static const wchar_t *kQPresets[] = {
                L"Efficient (12 fps, 1 job, 240 px, 48 MB)",
                L"Balanced (15 fps, 2 jobs, 320 px, 96 MB)",
                L"High (24 fps, 1 job, 480 px, 128 MB)",
                L"Custom"
            };
            static const wchar_t *kFps[] = { L"12 fps", L"15 fps", L"24 fps" };
            static const wchar_t *kJobs[] = { L"1 job", L"2 jobs", L"3 jobs", L"4 jobs" };
            static const wchar_t *kDim[] = { L"240 px", L"320 px", L"480 px" };
            static const wchar_t *kStillDim[] = { L"1024 px", L"1280 px", L"2048 px" };
            static const wchar_t *kLoops[] = {
                L"Source (Video holds 5s end; Anim obeys file)",
                L"Loop 5s segment",
                L"Infinite (Repeat cached frames forever)",
                L"Off (Hold first frame)"
            };
            int fps_i = (d->target_fps == 12) ? 0 : (d->target_fps == 24 ? 2 : 1);
            int job_i = (d->concurrent_jobs >= 1 && d->concurrent_jobs <= 4) ? (d->concurrent_jobs - 1) : 1;
            int dim_i = (d->max_preview_dim == 240) ? 0 : (d->max_preview_dim == 480 ? 2 : 1);
            int still_i = (d->selected_still_max_dim == 1024) ? 0 : (d->selected_still_max_dim == 2048 ? 2 : 1);

            add_ctrl(st, L"STATIC", L"Quality preset:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_GAL_QUALITY_PRESET, ctrl_x, y, ctrl_w, s_px(st->hwnd, 140), kQPresets, 4, (int)d->quality_preset);
            y += row_h + 6;

            add_checkbox(st, IDC_GAL_ANIMATE, L"Animate eligible gallery items in viewport", left, y, col_w, row_h, d->animate_eligible); y += row_h + 4;
            add_ctrl(st, L"STATIC", L"Video contract: 5-second max segment, ALWAYS muted in gallery", SS_LEFT | SS_CENTERIMAGE, left, y, col_w, row_h, 0, true); y += row_h + 6;

            add_ctrl(st, L"STATIC", L"Loop mode:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_GAL_LOOP_MODE, ctrl_x, y, ctrl_w, s_px(st->hwnd, 140), kLoops, 4, (int)d->loop_mode); y += row_h + 4;
            add_checkbox(st, IDC_GAL_LOOP_BLEND, L"Smooth loop boundary blend (250 ms)", left, y, col_w, row_h, d->blend_loop_boundary); y += row_h + 4;

            add_ctrl(st, L"STATIC", L"Target preview rate:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_GAL_FPS, ctrl_x, y, ctrl_w, s_px(st->hwnd, 120), kFps, 3, fps_i); y += row_h + 4;
            add_ctrl(st, L"STATIC", L"Concurrent preview jobs:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_GAL_JOBS, ctrl_x, y, ctrl_w, s_px(st->hwnd, 140), kJobs, 4, job_i); y += row_h + 4;
            add_ctrl(st, L"STATIC", L"Preview max edge:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_GAL_MAX_DIM, ctrl_x, y, ctrl_w, s_px(st->hwnd, 120), kDim, 3, dim_i); y += row_h + 4;
            add_ctrl(st, L"STATIC", L"Selected still max edge:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_GAL_STILL_DIM, ctrl_x, y, ctrl_w, s_px(st->hwnd, 120), kStillDim, 3, still_i); y += row_h + 4;
            {
                wchar_t mbuf[24];
                _snwprintf(mbuf, 24, L"%d", d->preview_memory_mb);
                add_ctrl(st, L"STATIC", L"Preview memory cap (MB):", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
                add_ctrl(st, L"EDIT", mbuf, WS_BORDER | ES_NUMBER | WS_TABSTOP, ctrl_x, y + 2, s_px(st->hwnd, 100), row_h - 4, IDC_GAL_MEM_MB, true);
                y += row_h + 6;
            }

            add_checkbox(st, IDC_GAL_PAUSE_OFF, L"Pause and release off-screen cards when over memory budget", left, y, col_w, row_h, d->pause_offscreen); y += row_h + 2;
            add_checkbox(st, IDC_GAL_PAUSE_INACT, L"Pause gallery playback when window is inactive/minimized", left, y, col_w, row_h, d->pause_inactive); y += row_h + 2;
            add_checkbox(st, IDC_GAL_MUTED_BADGE, L"Show MUTED badge on video cards", left, y, col_w, row_h, d->show_muted_badge); y += row_h + 2;
            add_checkbox(st, IDC_GAL_RESTART, L"Restart 5s segment from 0 when card re-enters view", left, y, col_w, row_h, d->restart_on_reenter); y += row_h + 8;

            /* Compressed Video Preview Cache Bake (independent from live viewport controls) */
            static const wchar_t *kVCachePresets[] = {
                L"Economy (160 px, 6 fps)",
                L"Balanced (240 px, 8 fps)",
                L"High (480 px, 15 fps)",
                L"Custom"
            };
            static const wchar_t *kVCacheJobs[] = { L"1 job", L"2 jobs", L"3 jobs", L"4 jobs" };
            int vcj = (d->video_cache_concurrent_jobs >= 1 && d->video_cache_concurrent_jobs <= 4)
                ? (d->video_cache_concurrent_jobs - 1) : 0;

            add_checkbox(st, IDC_GAL_VCACHE_ENABLE, L"Bake compressed 5s muted video preview cache for whole folder (.Xcache)", left, y, col_w, row_h, d->video_cache_enabled); y += row_h + 4;
            add_ctrl(st, L"STATIC", L"Video cache bake preset:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_GAL_VCACHE_PRESET, ctrl_x, y, ctrl_w, s_px(st->hwnd, 140), kVCachePresets, 4, (int)d->video_cache_preset); y += row_h + 4;
            {
                wchar_t vdim[16], vfps[16];
                _snwprintf(vdim, 16, L"%d", d->video_cache_max_dim_px);
                _snwprintf(vfps, 16, L"%d", d->video_cache_fps);
                add_ctrl(st, L"STATIC", L"Baked size max edge (128-1920 px):", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
                add_ctrl(st, L"EDIT", vdim, WS_BORDER | ES_NUMBER | WS_TABSTOP, ctrl_x, y + 2, s_px(st->hwnd, 90), row_h - 4, IDC_GAL_VCACHE_DIM, true);
                add_ctrl(st, L"STATIC", L"Aspect ratio preserved", SS_LEFT | SS_CENTERIMAGE, ctrl_x + s_px(st->hwnd, 100), y, ctrl_w - s_px(st->hwnd, 100), row_h, 0, false);
                y += row_h + 4;
                add_ctrl(st, L"STATIC", L"Baked preview FPS (1-30):", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
                add_ctrl(st, L"EDIT", vfps, WS_BORDER | ES_NUMBER | WS_TABSTOP, ctrl_x, y + 2, s_px(st->hwnd, 90), row_h - 4, IDC_GAL_VCACHE_FPS, true);
                y += row_h + 4;
            }
            add_ctrl(st, L"STATIC", L"Background bake workers:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_GAL_VCACHE_JOBS, ctrl_x, y, ctrl_w, s_px(st->hwnd, 120), kVCacheJobs, 4, vcj); y += row_h + 8;

            /* Audio Hover Preview (audio files only) */
            add_checkbox(st, IDC_GAL_AUDIO_HOVER, L"Enable audio hover playback (Audio files only; loops while hovered when Loop is enabled)", left, y, col_w, row_h, d->audio_hover_preview_enabled); y += row_h + 4;
            add_checkbox(st, IDC_GAL_AUDIO_LOOP, L"Loop audio preview until hover ends or playback is stopped", left, y, col_w, row_h, d->audio_preview_loop); y += row_h + 4;
            {
                wchar_t vbuf[16], dbuf[16], fbuf[16];
                _snwprintf(vbuf, 16, L"%d", d->audio_preview_volume_pct);
                _snwprintf(dbuf, 16, L"%d", d->audio_hover_delay_ms);
                _snwprintf(fbuf, 16, L"%d", d->audio_stop_fade_ms);
                add_ctrl(st, L"STATIC", L"Audio default volume %:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
                add_ctrl(st, L"EDIT", vbuf, WS_BORDER | ES_NUMBER | WS_TABSTOP, ctrl_x, y + 2, s_px(st->hwnd, 90), row_h - 4, IDC_GAL_AUDIO_VOL, true);
                y += row_h + 4;
                add_ctrl(st, L"STATIC", L"Audio hover delay (ms, 100-2000):", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
                add_ctrl(st, L"EDIT", dbuf, WS_BORDER | ES_NUMBER | WS_TABSTOP, ctrl_x, y + 2, s_px(st->hwnd, 90), row_h - 4, IDC_GAL_AUDIO_DWELL, true);
                y += row_h + 4;
                add_ctrl(st, L"STATIC", L"Audio stop fade on leave (ms):", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
                add_ctrl(st, L"EDIT", fbuf, WS_BORDER | ES_NUMBER | WS_TABSTOP, ctrl_x, y + 2, s_px(st->hwnd, 90), row_h - 4, IDC_GAL_AUDIO_FADE, true);
                y += row_h + 12;
            }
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
            {
                wchar_t fpsbuf[16];
                _snwprintf(fpsbuf, 16, L"%d", d->djv_sequence_fps);
                add_ctrl(st, L"STATIC", L"DJV sequence FPS (1-120):", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
                add_ctrl(st, L"EDIT", fpsbuf, WS_BORDER | ES_NUMBER | WS_TABSTOP, ctrl_x, y + 2, s_px(st->hwnd, 90), row_h - 4, IDC_QL_DJV_SEQ_FPS, true);
                y += row_h + 6;
            }

            add_ctrl(st, L"STATIC", L"Everything Search:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_ctrl(st, L"EDIT", wev, WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, ctrl_x, y + 2, edit_w, row_h - 4, IDC_QL_EVERYTHING_EDIT, true);
            add_ctrl(st, L"BUTTON", L"Browse...", BS_PUSHBUTTON | WS_TABSTOP, ctrl_x + edit_w + 6, y + 1, btn_w, row_h - 2, IDC_QL_EVERYTHING_BROWSE, false);
            y += row_h + 10;

            int act_w = s_px(st->hwnd, 160);
            add_ctrl(st, L"BUTTON", L"Auto-detect All Tools", BS_PUSHBUTTON | WS_TABSTOP, left, y, act_w, row_h, IDC_QL_AUTODETECT, false);
            add_ctrl(st, L"BUTTON", L"Test QuickLook", BS_PUSHBUTTON | WS_TABSTOP, left + act_w + 10, y, act_w, row_h, IDC_QL_TEST, false);
            y += row_h + 8;

            add_ctrl(st, L"STATIC", L"Spacebar triggers QuickLook. Right-click offers 'Open in DJV' (exact file) & 'Open Image Sequence in DJV...'.", SS_LEFT, left, y, col_w, row_h * 2, IDC_QL_STATUS, false);
            y += row_h * 2 + 8;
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
            y += s_px(st->hwnd, 42);
            break;
        }

        case DM_SCAT_CACHE: {
            static const wchar_t *kModes[] = { L"Automatic (Folder .Xcache w/ app fallback)", L"Portable (./.xcache beside EXE)" };
            static const wchar_t *kModelBg[] = { L"Dark Studio", L"Mid Gray", L"Light Studio" };
            add_ctrl(st, L"STATIC", L"Cache mode:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_CAC_MODE, ctrl_x, y, ctrl_w, s_px(st->hwnd, 100), kModes, 2, d->cache_mode == DM_CACHE_PORTABLE ? 1 : 0); y += row_h + 6;

            wchar_t mbuf[32], msbuf[32];
            _snwprintf(mbuf, 32, L"%d", d->max_cache_size_mb);
            _snwprintf(msbuf, 32, L"%d", d->models_thumb_size_px);
            add_ctrl(st, L"STATIC", L"Max cache size (MB):", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_ctrl(st, L"EDIT", mbuf, WS_BORDER | ES_NUMBER | WS_TABSTOP, ctrl_x, y + 2, s_px(st->hwnd, 120), row_h - 4, IDC_CAC_MAX_MB, true); y += row_h + 6;

            add_checkbox(st, IDC_CAC_AUTOCLEAN, L"Automatically clean obsolete thumbnail cache entries", left, y, col_w, row_h, d->auto_clean_obsolete); y += row_h + 2;
            add_checkbox(st, IDC_CAC_RETAIN, L"Retain persistent .dmthumb poster cache", left, y, col_w, row_h, d->retain_posters); y += row_h + 2;
            add_checkbox(st, IDC_CAC_TELEMETRY, L"Show .xcache count and size in status bar", left, y, col_w, row_h, d->show_cache_telemetry); y += row_h + 8;

            /* 3D Model Thumbnail Settings */
            static const wchar_t *kModelRenderer[] = { L"Built-in (Fast Native Geometry)", L"Blender (External Headless)" };
            add_checkbox(st, IDC_CAC_MODEL_THUMBS, L"Generate studio .xpng thumbnails for 3D & motion models (.glb/.fbx/.obj/.stl/.ply/.3ds/.3mf/.dae/.usd/.bvh/.ma)", left, y, col_w, row_h, d->models_generate_thumbnails); y += row_h + 4;
            add_ctrl(st, L"STATIC", L"3D default renderer:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_CAC_MODEL_RENDERER, ctrl_x, y, ctrl_w, s_px(st->hwnd, 100), kModelRenderer, 2, d->models_default_renderer == DM_MODEL_RENDERER_BLENDER ? 1 : 0); y += row_h + 4;
            add_checkbox(st, IDC_CAC_MODEL_SHELL, L"Prefer real Windows Shell thumbnail when an OS 3D handler is installed", left, y, col_w, row_h, d->models_prefer_shell_thumbnail); y += row_h + 4;
            add_ctrl(st, L"STATIC", L"3D thumbnail size (128-1024 px):", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_ctrl(st, L"EDIT", msbuf, WS_BORDER | ES_NUMBER | WS_TABSTOP, ctrl_x, y + 2, s_px(st->hwnd, 90), row_h - 4, IDC_CAC_MODEL_SIZE, true); y += row_h + 4;
            add_ctrl(st, L"STATIC", L"3D backdrop style:", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
            add_combo(st, IDC_CAC_MODEL_BG, ctrl_x, y, ctrl_w, s_px(st->hwnd, 120), kModelBg, 3, (int)d->models_bg_style); y += row_h + 4;
            add_checkbox(st, IDC_CAC_BLENDER_FB, L"Optional external Blender headless fallback when Built-in mode fails", left, y, col_w, row_h, d->models_blender_fallback_enabled); y += row_h + 4;
            {
                int btn_w = s_px(st->hwnd, 84);
                int edit_w = col_w - lbl_w - btn_w - s_px(st->hwnd, 18);
                wchar_t wbl[DM_MAX_PATH];
                dlg_u8_to_w(d->models_blender_exe_path, wbl, DM_MAX_PATH);
                add_ctrl(st, L"STATIC", L"Blender executable (optional):", SS_LEFT | SS_CENTERIMAGE, left, y, lbl_w, row_h, 0, false);
                add_ctrl(st, L"EDIT", wbl, WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, ctrl_x, y + 2, edit_w, row_h - 4, IDC_CAC_BLENDER_EDIT, true);
                add_ctrl(st, L"BUTTON", L"Browse...", BS_PUSHBUTTON | WS_TABSTOP, ctrl_x + edit_w + 6, y + 1, btn_w, row_h - 2, IDC_CAC_BLENDER_BROWSE, false);
                y += row_h + 8;
            }

            add_ctrl(st, L"STATIC", L"Loading .xcache stats...", SS_LEFT, left, y, col_w, row_h * 2, IDC_CAC_STATS, true); y += row_h * 2 + 8;
            add_ctrl(st, L"BUTTON", L"Clear Thumbnail Cache", BS_PUSHBUTTON | WS_TABSTOP, left, y, s_px(st->hwnd, 170), s_px(st->hwnd, 32), IDC_CAC_CLEAR_BTN, false);
            add_ctrl(st, L"BUTTON", L"Open Cache Folder", BS_PUSHBUTTON | WS_TABSTOP, left + s_px(st->hwnd, 184), y, s_px(st->hwnd, 160), s_px(st->hwnd, 32), IDC_CAC_OPEN_BTN, false);
            y += s_px(st->hwnd, 42);
            refresh_cache_stats_label(st);
            break;
        }

        case DM_SCAT_EXPLORER: {
            bool installed = dm_shell_is_context_menu_installed();
            bool reg3d = dm_shell_is_3d_provider_registered();
            wchar_t est[256];
            _snwprintf(est, 256,
                       L"Context Menu: %ls  |  3D Thumbnail COM: %ls",
                       installed ? L"INSTALLED (HKCU)" : L"NOT INSTALLED",
                       reg3d ? L"REGISTERED (HKCU)" : L"NOT REGISTERED");
            add_ctrl(st, L"STATIC", est,
                     SS_LEFT | SS_CENTERIMAGE, left, y, col_w, row_h, IDC_EXP_STATUS, true);
            y += row_h + 8;
            add_checkbox(st, IDC_EXP_ENABLE, L"Enable Windows Explorer right-click menu ('Bookmark in Dynamic Media')", left, y, col_w, row_h, installed);
            y += row_h + 6;
            add_checkbox(st, IDC_EXP_ENABLE_3D, L"Register optional HKCU Explorer 3D .xpng thumbnail handler (requires DynamicMediaThumbProvider.dll)", left, y, col_w, row_h, reg3d);
            y += row_h + 8;
            add_ctrl(st, L"STATIC", L"Context menu label (read-only):  Bookmark in Dynamic Media", SS_LEFT | SS_CENTERIMAGE, left, y, col_w, row_h, 0, true);
            y += row_h + 10;
            add_ctrl(st, L"BUTTON", L"Repair HKCU Integration", BS_PUSHBUTTON | WS_TABSTOP, left, y, s_px(st->hwnd, 190), s_px(st->hwnd, 32), IDC_EXP_REPAIR, false);
            y += s_px(st->hwnd, 42);
            break;
        }

        case DM_SCAT_SHORTCUTS: {
            add_ctrl(st, L"STATIC", L"Filter shortcuts:", SS_LEFT | SS_CENTERIMAGE, left, y, s_px(st->hwnd, 120), row_h, 0, false);
            add_ctrl(st, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, left + s_px(st->hwnd, 126), y + 2, col_w - s_px(st->hwnd, 130), row_h - 4, IDC_KEY_SEARCH, false);
            y += row_h + 8;
            int list_h = (rc.bottom - rc.top) - y - s_px(st->hwnd, 12);
            if (list_h < s_px(st->hwnd, 220)) list_h = s_px(st->hwnd, 220);
            add_ctrl(st, L"LISTBOX", L"", WS_BORDER | WS_VSCROLL | LBS_NOINTEGRALHEIGHT, left, y, col_w, list_h, IDC_KEY_LIST, true);
            populate_shortcuts_list(st, L"");
            y += list_h + 8;
            break;
        }

        case DM_SCAT_DIAGNOSTICS: {
            char diag[3072] = "";
            if (st->host.on_build_diagnostics) {
                st->host.on_build_diagnostics(diag, sizeof(diag), st->host.user_data);
            } else {
                dm_decoder_format_versions(diag, sizeof(diag));
            }
            wchar_t wdiag[3072];
            dlg_u8_to_w(diag, wdiag, 3072);
            int box_h = (rc.bottom - rc.top) - y - s_px(st->hwnd, 48);
            if (box_h < s_px(st->hwnd, 220)) box_h = s_px(st->hwnd, 220);
            add_ctrl(st, L"EDIT", wdiag, WS_BORDER | ES_MULTILINE | ES_READONLY | WS_VSCROLL, left, y, col_w, box_h, IDC_DIAG_TEXT, true);
            y += box_h + 10;
            int bw = s_px(st->hwnd, 170);
            add_ctrl(st, L"BUTTON", L"Copy Summary", BS_PUSHBUTTON | WS_TABSTOP, left, y, bw - 20, s_px(st->hwnd, 30), IDC_DIAG_COPY, false);
            add_ctrl(st, L"BUTTON", L"Reset App Layout", BS_PUSHBUTTON | WS_TABSTOP, left + bw - 10, y, bw - 10, s_px(st->hwnd, 30), IDC_DIAG_RESET_LAYOUT, false);
            add_ctrl(st, L"BUTTON", L"Restore Preferences", BS_PUSHBUTTON | WS_TABSTOP, left + bw * 2 - 10, y, bw, s_px(st->hwnd, 30), IDC_DIAG_RESTORE_PREFS, false);
            y += s_px(st->hwnd, 40);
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
                L"A responsive native Win32 media workspace with SQLite .Xcache poster caching, "
                L"ReadDirectoryChangesW live updates, bounded 5-second muted video playback, "
                L"hover audio preview, bidirectional OLE drag-and-drop, and optional QuickLook handoff.\r\n\r\n"
                L"Linked Libraries:\r\n%ls\r\n\r\n"
                L"Resampler Engine Version: v%d (Premultiplied Area + Bilinear/Lanczos)\r\n"
                L"QuickLook Notice:\r\n"
                L"QuickLook and Bridge are optional independent external applications (QL-Win/QuickLook) "
                L"licensed separately and never bundled inside Dynamic Media.\r\n\r\n"
                L"Repository: https://github.com/dvs-studio/dynamic-media",
                DM_APP_VERSION,
                wvers,
                DM_THUMB_RESAMPLER_VERSION
            );
            int bh = (rc.bottom - rc.top) - y - 10;
            if (bh < s_px(st->hwnd, 260)) bh = s_px(st->hwnd, 260);
            add_ctrl(st, L"EDIT", about, WS_BORDER | ES_MULTILINE | ES_READONLY | WS_VSCROLL, left, y, col_w, bh, IDC_ABOUT_TEXT, false);
            y += bh + 8;
            break;
        }

        default: break;
    }

    st->content_total_h = y + 8;
    update_pane_scrollbar(st);
    st->syncing_controls = false;
    if (prev_focus_id > 0 && st->content_pane) {
        HWND restore = GetDlgItem(st->content_pane, prev_focus_id);
        if (restore && IsWindowVisible(restore) && IsWindowEnabled(restore)) {
            SetFocus(restore);
        }
    }
}

static bool is_checked(HWND pane, int id) {
    HWND c = GetDlgItem(pane, id);
    return c ? (SendMessageW(c, BM_GETCHECK, 0, 0) == BST_CHECKED) : false;
}

static int combo_sel(HWND pane, int id) {
    HWND c = GetDlgItem(pane, id);
    return c ? (int)SendMessageW(c, CB_GETCURSEL, 0, 0) : 0;
}

static bool read_edit_hex_into_str(HWND pane, int id, char *out_hex, size_t out_cap) {
    HWND c = GetDlgItem(pane, id);
    if (!c || !out_hex || out_cap < 8) return false;
    wchar_t wbuf[32] = L"";
    GetWindowTextW(c, wbuf, 32);
    char u8[32] = "";
    dlg_w_to_u8(wbuf, u8, sizeof(u8));
    uint32_t rgb = 0;
    if (!dm_theme_parse_hex_rgb(u8, &rgb)) return false;
    dm_theme_format_hex_rgb(rgb, out_hex, out_cap);
    return true;
}

static void read_current_page_into_draft(DmSettingsDlgState *st) {
    if (!st || !st->content_pane || st->syncing_controls) return;
    HWND p = st->content_pane;
    DmSettings *d = &st->draft;

    switch (st->active_cat) {
        case DM_SCAT_GENERAL:
            d->startup_page = (combo_sel(p, IDC_GEN_STARTUP) == 1) ? DM_STARTUP_LAST_FOLDER : DM_STARTUP_QUICK_ACCESS;
            d->remember_last_folder = is_checked(p, IDC_GEN_REMEMBER_LAST);
            d->restore_window_geometry = is_checked(p, IDC_GEN_RESTORE_GEOM);
            d->start_maximized = is_checked(p, IDC_GEN_START_MAX);
            d->confirm_clear_cache = is_checked(p, IDC_GEN_CONFIRM_CACHE);
            d->confirm_remove_bookmark = is_checked(p, IDC_GEN_CONFIRM_BOOKMARK);
            d->single_click_folder = is_checked(p, IDC_GEN_SINGLE_CLICK);
            d->show_status_bar = is_checked(p, IDC_GEN_STATUS_BAR);
            break;

        case DM_SCAT_APPEARANCE: {
            d->theme_preset = (DmThemePreset)combo_sel(p, IDC_APP_PRESET);
            if (d->theme_preset == DM_PRESET_CUSTOM) {
                read_edit_hex_into_str(p, IDC_APP_WIN_HEX, d->custom_bg_hex, sizeof(d->custom_bg_hex));
                read_edit_hex_into_str(p, IDC_APP_PANEL_HEX, d->custom_surface1_hex, sizeof(d->custom_surface1_hex));
                read_edit_hex_into_str(p, IDC_APP_CARD_HEX, d->custom_surface2_hex, sizeof(d->custom_surface2_hex));
                if (read_edit_hex_into_str(p, IDC_APP_ACCENT_HEX, d->custom_accent_hex, sizeof(d->custom_accent_hex))) {
                    dm_copy_str(d->accent_color, sizeof(d->accent_color), d->custom_accent_hex);
                }
            }
            d->text_colour_mode = (DmTextColourMode)combo_sel(p, IDC_APP_TEXT_MODE);
            read_edit_hex_into_str(p, IDC_APP_TEXT_HEX, d->text_primary_custom_hex, sizeof(d->text_primary_custom_hex));
            d->icon_colour_mode = (DmIconColourMode)combo_sel(p, IDC_APP_ICON_MODE);
            read_edit_hex_into_str(p, IDC_APP_ICON_HEX, d->icon_custom_hex, sizeof(d->icon_custom_hex));

            d->font_profile = (DmFontProfile)combo_sel(p, IDC_APP_FONT_PROFILE);
            wchar_t wnum[32] = L"";
            GetDlgItemTextW(p, IDC_APP_FONT_SCALE, wnum, 32);
            d->font_size_pct = _wtoi(wnum);
            d->font_bold_ui = is_checked(p, IDC_APP_FONT_BOLD);

            d->material_enabled = is_checked(p, IDC_APP_MAT_ENABLE);
            d->material_mode = (DmMaterialMode)combo_sel(p, IDC_APP_MAT_MODE);
            d->material_scope = (DmMaterialScope)combo_sel(p, IDC_APP_MAT_SCOPE);
            GetDlgItemTextW(p, IDC_APP_MAT_OPACITY, wnum, 32);
            d->material_tint_opacity_pct = _wtoi(wnum);

            const int scales[] = { 0, 100, 125, 150, 200 };
            int sc = combo_sel(p, IDC_APP_SCALE);
            d->ui_scale_pct = (sc >= 0 && sc < 5) ? scales[sc] : 0;
            d->density = (DmDensityMode)combo_sel(p, IDC_APP_DENSITY);
            d->tile_size = (DmTileSize)combo_sel(p, IDC_APP_TILE_SIZE);
            d->toolbar_labels = (DmToolbarLabelMode)combo_sel(p, IDC_APP_TOOLBAR_LABELS);
            d->show_nav_pane = is_checked(p, IDC_APP_NAV_PANE);
            d->show_inspector_pane = is_checked(p, IDC_APP_INSP_PANE);
            d->show_filename = is_checked(p, IDC_APP_FILENAME);
            d->show_media_badge = is_checked(p, IDC_APP_MEDIA_BADGE);
            d->show_preview_meta = is_checked(p, IDC_APP_PREVIEW_META);

            DmThemePalette pal;
            dm_theme_resolve_palette(d, &pal);
            d->theme = pal.is_dark ? DM_THEME_DARK : DM_THEME_LIGHT;
            refresh_dlg_theme_resources(st);
            break;
        }

        case DM_SCAT_NAVIGATION: {
            d->show_drives = is_checked(p, IDC_NAV_SHOW_DRIVES);
            d->show_network = is_checked(p, IDC_NAV_SHOW_NET);
            d->show_hidden = is_checked(p, IDC_NAV_SHOW_HIDDEN);
            d->show_other_files = is_checked(p, IDC_NAV_SHOW_OTHER);
            d->use_thumbnails_for_other_files = is_checked(p, IDC_NAV_SHELL_THUMBS);
            d->show_folders_in_gallery = is_checked(p, IDC_NAV_SHOW_FOLDERS);
            d->folders_first = is_checked(p, IDC_NAV_FOLDERS_FIRST);
            d->watch_current_folder = is_checked(p, IDC_NAV_WATCH);
            d->restore_selection_refresh = is_checked(p, IDC_NAV_RESTORE_SEL);
            d->ctrl_click_reveals_explorer = is_checked(p, IDC_NAV_CTRL_REVEAL);
            d->sort_by = (DmSortKey)combo_sel(p, IDC_NAV_SORT_BY);
            d->sort_asc = (combo_sel(p, IDC_NAV_SORT_ASC) == 0);
            wchar_t wnum[32] = L"";
            GetDlgItemTextW(p, IDC_NAV_HIST_LIMIT, wnum, 32);
            d->history_limit = _wtoi(wnum);
            break;
        }

        case DM_SCAT_GALLERY: {
            const int fps_vals[] = { 12, 15, 24 };
            const int job_vals[] = { 1, 2, 3, 4 };
            const int dim_vals[] = { 240, 320, 480 };
            const int still_vals[] = { 1024, 1280, 2048 };
            d->quality_preset = (DmQualityPreset)combo_sel(p, IDC_GAL_QUALITY_PRESET);
            d->animate_eligible = is_checked(p, IDC_GAL_ANIMATE);
            int fi = combo_sel(p, IDC_GAL_FPS);
            int ji = combo_sel(p, IDC_GAL_JOBS);
            int di = combo_sel(p, IDC_GAL_MAX_DIM);
            int si = combo_sel(p, IDC_GAL_STILL_DIM);
            d->target_fps = (fi >= 0 && fi < 3) ? fps_vals[fi] : 15;
            d->concurrent_jobs = (ji >= 0 && ji < 4) ? job_vals[ji] : 2;
            d->max_preview_dim = (di >= 0 && di < 3) ? dim_vals[di] : 320;
            d->selected_still_max_dim = (si >= 0 && si < 3) ? still_vals[si] : 1280;

            wchar_t wnum[32] = L"";
            GetDlgItemTextW(p, IDC_GAL_MEM_MB, wnum, 32);
            d->preview_memory_mb = _wtoi(wnum);

            d->loop_mode = (DmPreviewLoopMode)combo_sel(p, IDC_GAL_LOOP_MODE);
            d->loop_animated_images = (d->loop_mode != DM_LOOP_OFF);
            d->blend_loop_boundary = is_checked(p, IDC_GAL_LOOP_BLEND);
            d->pause_offscreen = is_checked(p, IDC_GAL_PAUSE_OFF);
            d->pause_inactive = is_checked(p, IDC_GAL_PAUSE_INACT);
            d->show_muted_badge = is_checked(p, IDC_GAL_MUTED_BADGE);
            d->restart_on_reenter = is_checked(p, IDC_GAL_RESTART);

            d->video_cache_enabled = is_checked(p, IDC_GAL_VCACHE_ENABLE);
            d->video_cache_preset = (DmVideoCachePreset)combo_sel(p, IDC_GAL_VCACHE_PRESET);
            GetDlgItemTextW(p, IDC_GAL_VCACHE_DIM, wnum, 32);
            d->video_cache_max_dim_px = _wtoi(wnum);
            GetDlgItemTextW(p, IDC_GAL_VCACHE_FPS, wnum, 32);
            d->video_cache_fps = _wtoi(wnum);
            d->video_cache_concurrent_jobs = combo_sel(p, IDC_GAL_VCACHE_JOBS) + 1;

            d->audio_hover_preview_enabled = is_checked(p, IDC_GAL_AUDIO_HOVER);
            d->audio_preview_loop = is_checked(p, IDC_GAL_AUDIO_LOOP);
            GetDlgItemTextW(p, IDC_GAL_AUDIO_VOL, wnum, 32);
            d->audio_preview_volume_pct = _wtoi(wnum);
            GetDlgItemTextW(p, IDC_GAL_AUDIO_DWELL, wnum, 32);
            d->audio_hover_delay_ms = _wtoi(wnum);
            GetDlgItemTextW(p, IDC_GAL_AUDIO_FADE, wnum, 32);
            d->audio_stop_fade_ms = _wtoi(wnum);
            break;
        }

        case DM_SCAT_QUICKLOOK: {
            wchar_t wbuf[DM_MAX_PATH];
            d->quicklook_enabled = is_checked(p, IDC_QL_ENABLED);
            GetDlgItemTextW(p, IDC_QL_EXE_EDIT, wbuf, DM_MAX_PATH);
            dlg_w_to_u8(wbuf, d->quicklook_exe_path, sizeof(d->quicklook_exe_path));
            GetDlgItemTextW(p, IDC_QL_BRIDGE_EDIT, wbuf, DM_MAX_PATH);
            dlg_w_to_u8(wbuf, d->quicklook_bridge_path, sizeof(d->quicklook_bridge_path));
            GetDlgItemTextW(p, IDC_QL_DJV_EDIT, wbuf, DM_MAX_PATH);
            dlg_w_to_u8(wbuf, d->djv_exe_path, sizeof(d->djv_exe_path));
            GetDlgItemTextW(p, IDC_QL_DJV_SEQ_FPS, wbuf, 32);
            d->djv_sequence_fps = _wtoi(wbuf);
            GetDlgItemTextW(p, IDC_QL_EVERYTHING_EDIT, wbuf, DM_MAX_PATH);
            dlg_w_to_u8(wbuf, d->everything_exe_path, sizeof(d->everything_exe_path));
            d->quicklook_method = (DmQuickLookMethod)combo_sel(p, IDC_QL_METHOD);
            break;
        }

        case DM_SCAT_CACHE: {
            d->cache_mode = (combo_sel(p, IDC_CAC_MODE) == 1) ? DM_CACHE_PORTABLE : DM_CACHE_AUTO;
            wchar_t wbuf[DM_MAX_PATH];
            GetDlgItemTextW(p, IDC_CAC_MAX_MB, wbuf, 32);
            d->max_cache_size_mb = _wtoi(wbuf);
            d->auto_clean_obsolete = is_checked(p, IDC_CAC_AUTOCLEAN);
            d->retain_posters = is_checked(p, IDC_CAC_RETAIN);
            d->show_cache_telemetry = is_checked(p, IDC_CAC_TELEMETRY);

            d->models_generate_thumbnails = is_checked(p, IDC_CAC_MODEL_THUMBS);
            d->models_default_renderer = (combo_sel(p, IDC_CAC_MODEL_RENDERER) == 1) ? DM_MODEL_RENDERER_BLENDER : DM_MODEL_RENDERER_BUILTIN;
            d->models_prefer_shell_thumbnail = is_checked(p, IDC_CAC_MODEL_SHELL);
            GetDlgItemTextW(p, IDC_CAC_MODEL_SIZE, wbuf, 32);
            d->models_thumb_size_px = _wtoi(wbuf);
            d->models_bg_style = (DmModelBgStyle)combo_sel(p, IDC_CAC_MODEL_BG);
            d->models_blender_fallback_enabled = is_checked(p, IDC_CAC_BLENDER_FB);
            GetDlgItemTextW(p, IDC_CAC_BLENDER_EDIT, wbuf, DM_MAX_PATH);
            dlg_w_to_u8(wbuf, d->models_blender_exe_path, sizeof(d->models_blender_exe_path));
            break;
        }

        case DM_SCAT_EXPLORER:
            d->shell_register_3d_thumbnail_provider = is_checked(p, IDC_EXP_ENABLE_3D);
            break;

        default: break;
    }

    dm_settings_validate(d);
}

static bool pick_color_dialog(HWND owner, uint32_t *rgb_inout) {
    static COLORREF cust_colors[16] = {
        RGB(18, 20, 24), RGB(26, 29, 36), RGB(90, 167, 255), RGB(37, 99, 235),
        RGB(34, 211, 238), RGB(74, 222, 128), RGB(217, 119, 6), RGB(244, 63, 94)
    };
    CHOOSECOLORW cc;
    memset(&cc, 0, sizeof(cc));
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = owner;
    cc.rgbResult = cr_rgb(*rgb_inout);
    cc.lpCustColors = cust_colors;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (!ChooseColorW(&cc)) {
        return false;
    }
    *rgb_inout = ((uint32_t)GetRValue(cc.rgbResult) << 16) |
                 ((uint32_t)GetGValue(cc.rgbResult) << 8) |
                 (uint32_t)GetBValue(cc.rgbResult);
    return true;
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

static LRESULT CALLBACK settings_pane_proc(HWND pane, UINT msg, WPARAM wParam, LPARAM lParam) {
    DmSettingsDlgState *st = (DmSettingsDlgState *)GetWindowLongPtrW(pane, GWLP_USERDATA);

    switch (msg) {
        case WM_CREATE: {
            CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
            st = (DmSettingsDlgState *)cs->lpCreateParams;
            SetWindowLongPtrW(pane, GWLP_USERDATA, (LONG_PTR)st);
            return 0;
        }
        case WM_ERASEBKGND:
            if (st && st->brush_bg) {
                RECT rc;
                GetClientRect(pane, &rc);
                FillRect((HDC)wParam, &rc, st->brush_bg);
                return 1;
            }
            break;
        case WM_VSCROLL: {
            if (!st) break;
            RECT rc; GetClientRect(pane, &rc);
            int page = rc.bottom - rc.top, next = st->content_scroll_y;
            switch (LOWORD(wParam)) {
                case SB_LINEUP: next -= s_px(pane, 28); break;
                case SB_LINEDOWN: next += s_px(pane, 28); break;
                case SB_PAGEUP: next -= page; break;
                case SB_PAGEDOWN: next += page; break;
                default: break;
            }
            scroll_content_to(st, next);
            return 0;
        }
        case WM_MOUSEMOVE:
            if (st && st->dragging_scrollbar) {
                RECT track, thumb; get_custom_scrollbar_rects(st, &track, &thumb);
                int y = GET_Y_LPARAM(lParam) - st->scrollbar_drag_offset;
                int travel = (track.bottom - track.top) - (thumb.bottom - thumb.top);
                RECT cr; GetClientRect(pane, &cr);
                int max_scroll = st->content_total_h > cr.bottom ? st->content_total_h - cr.bottom : 0;
                if (travel > 0) scroll_content_to(st, ((y - track.top) * max_scroll) / travel);
                return 0;
            }
            break;
        case WM_LBUTTONUP:
            if (st && st->dragging_scrollbar) {
                st->dragging_scrollbar = false;
                ReleaseCapture();
                return 0;
            }
            break;
        case WM_MOUSEWHEEL: {
            if (!st) break;
            int delta = (short)HIWORD(wParam);
            WPARAM sb = (delta > 0) ? MAKEWPARAM(SB_LINEUP, 0) : MAKEWPARAM(SB_LINEDOWN, 0);
            SendMessageW(pane, WM_VSCROLL, sb, 0);
            SendMessageW(pane, WM_VSCROLL, sb, 0);
            return 0;
        }
        case WM_LBUTTONDOWN: {
            if (!st) break;
            RECT track, thumb; get_custom_scrollbar_rects(st, &track, &thumb);
            int x = GET_X_LPARAM(lParam), y = GET_Y_LPARAM(lParam);
            if (x >= track.left - s_px(pane, 4) && x <= track.right + s_px(pane, 4)) {
                if (y >= thumb.top && y < thumb.bottom) {
                    st->dragging_scrollbar = true;
                    st->scrollbar_drag_offset = y - thumb.top;
                    SetCapture(pane);
                } else {
                    RECT cr; GetClientRect(pane, &cr);
                    scroll_content_to(st, st->content_scroll_y + (y < thumb.top ? -(cr.bottom / 2) : (cr.bottom / 2)));
                }
                return 0;
            }
            if (st->active_cat == DM_SCAT_APPEARANCE) {
                int mx = x;
                int my = y + st->content_scroll_y;
                for (int i = 0; i < 5; ++i) {
                    RECT sr = st->swatch_rects[i];
                    if (mx >= sr.left && mx < sr.right && my >= sr.top && my < sr.bottom) {
                        st->draft.theme_preset = (DmThemePreset)i;
                        DmThemePalette pal;
                        dm_theme_get_preset_palette((DmThemePreset)i, &pal);
                        sync_custom_hexes_from_palette(&st->draft, &pal);
                        refresh_dlg_theme_resources(st);
                        build_category_page(st);
                        settings_invalidate_and_paint_tree(st->hwnd, true);
                        return 0;
                    }
                }
            }
            break;
        }
        case WM_DRAWITEM: {
            if (!st) break;
            DRAWITEMSTRUCT *dis = (DRAWITEMSTRUCT *)lParam;
            if (dis && dis->CtlType == ODT_BUTTON) {
                RECT rc = dis->rcItem; InflateRect(&rc, -3, -3);
                COLORREF base = cr_rgb(dm_theme_blend_rgb(st->preview_palette.surface_1, 0x000000u, st->preview_palette.is_dark ? 10 : 7));
                COLORREF edge = cr_rgb(dm_theme_blend_rgb(st->preview_palette.surface_1, st->preview_palette.border, 34));
                if (dis->itemState & ODS_SELECTED) base = cr_rgb(dm_theme_blend_rgb(st->preview_palette.surface_1, 0x000000u, 16));
                else if (dis->itemState & ODS_HOTLIGHT) base = cr_rgb(dm_theme_blend_rgb(st->preview_palette.surface_1, st->preview_palette.accent, 12));
                HPEN pen = CreatePen(PS_SOLID, 1, edge); HBRUSH br = CreateSolidBrush(base);
                HGDIOBJ op = SelectObject(dis->hDC, pen), ob = SelectObject(dis->hDC, br);
                RoundRect(dis->hDC, rc.left, rc.top, rc.right, rc.bottom, s_px(pane, 10), s_px(pane, 10));
                SelectObject(dis->hDC, ob); SelectObject(dis->hDC, op); DeleteObject(br); DeleteObject(pen);
                wchar_t label[128] = L""; GetWindowTextW(dis->hwndItem, label, 128);
                SetBkMode(dis->hDC, TRANSPARENT); SelectObject(dis->hDC, st->font_ui);
                SetTextColor(dis->hDC, (dis->itemState & ODS_DISABLED) ? cr_rgb(st->preview_palette.text_disabled) : cr_rgb(st->preview_palette.text_primary));
                DrawTextW(dis->hDC, label, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                return TRUE;
            }
            break;
        }
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN: {
            if (!st) break;
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, cr_rgb(st->preview_palette.text_primary));
            SetBkColor(hdc, cr_rgb(st->preview_palette.window_bg));
            SetBkMode(hdc, TRANSPARENT);
            return (LRESULT)st->brush_bg;
        }
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLOREDIT: {
            if (!st) break;
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, cr_rgb(st->preview_palette.text_primary));
            SetBkColor(hdc, cr_rgb(st->preview_palette.surface_2));
            return (LRESULT)st->brush_ctrl;
        }
        case WM_COMMAND:
            if (st && st->hwnd) {
                return SendMessageW(st->hwnd, WM_COMMAND, wParam, lParam);
            }
            break;
        case WM_PAINT: {
            if (!st) break;
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(pane, &ps);
            RECT rc;
            GetClientRect(pane, &rc);
            FillRect(hdc, &rc, st->brush_bg);

            if (st->active_cat == DM_SCAT_APPEARANCE && st->swatch_top >= 0) {
                SetBkMode(hdc, TRANSPARENT);
                for (int i = 0; i < 5; ++i) {
                    DmThemePalette p;
                    dm_theme_get_preset_palette((DmThemePreset)i, &p);
                    RECT sr = st->swatch_rects[i];
                    sr.top -= st->content_scroll_y;
                    sr.bottom -= st->content_scroll_y;
                    HBRUSH sb = CreateSolidBrush(cr_rgb(p.surface_1));
                    FillRect(hdc, &sr, sb);
                    DeleteObject(sb);

                    RECT acc_strip = { sr.left, sr.top, sr.right, sr.top + s_px(pane, 6) };
                    HBRUSH ab = CreateSolidBrush(cr_rgb(p.accent));
                    FillRect(hdc, &acc_strip, ab);
                    DeleteObject(ab);

                    bool active = (st->draft.theme_preset == (DmThemePreset)i);
                    HBRUSH fb = CreateSolidBrush(active ? cr_rgb(p.accent) : cr_rgb(p.border));
                    FrameRect(hdc, &sr, fb);
                    DeleteObject(fb);

                    SelectObject(hdc, st->font_ui);
                    SetTextColor(hdc, cr_rgb(p.text_primary));
                    RECT tr = { sr.left + 4, sr.top + 6, sr.right - 4, sr.bottom };
                    wchar_t wn[40];
                    dlg_u8_to_w(dm_theme_preset_label((DmThemePreset)i), wn, 40);
                    DrawTextW(hdc, wn, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                }

                if (st->preview_box_top >= 0) {
                    int left = s_px(pane, 12);
                    int pbox_w = (rc.right - rc.left) - left * 2 - s_px(pane, 6);
                    int ptop = st->preview_box_top - st->content_scroll_y;
                    RECT pr = { left, ptop, left + pbox_w, ptop + s_px(pane, 68) };
                    HBRUSH pbr = CreateSolidBrush(cr_rgb(st->preview_palette.surface_1));
                    FillRect(hdc, &pr, pbr);
                    DeleteObject(pbr);
                    HBRUSH pbd = CreateSolidBrush(cr_rgb(st->preview_palette.border));
                    FrameRect(hdc, &pr, pbd);
                    DeleteObject(pbd);

                    /* Mini card inside preview */
                    RECT mc = { pr.left + 10, pr.top + 8, pr.left + s_px(pane, 175), pr.bottom - 8 };
                    HBRUSH mcb = CreateSolidBrush(cr_rgb(st->preview_palette.surface_2));
                    FillRect(hdc, &mc, mcb);
                    DeleteObject(mcb);
                    HBRUSH mcd = CreateSolidBrush(cr_rgb(st->preview_palette.accent));
                    FrameRect(hdc, &mc, mcd);
                    DeleteObject(mcd);

                    RECT icon_rc = { mc.left + 8, mc.top + 12, mc.left + 32, mc.top + 36 };
                    dm_icon_draw(hdc, DM_ICON_VIDEO, icon_rc, cr_rgb(st->preview_palette.accent), false);

                    SelectObject(hdc, st->font_ui);
                    SetTextColor(hdc, cr_rgb(st->preview_palette.text_primary));
                    RECT txt_r = { mc.left + 40, mc.top + 8, mc.right - 6, mc.top + 28 };
                    DrawTextW(hdc, L"shot_004.mp4", -1, &txt_r, DT_LEFT | DT_SINGLELINE);

                    SelectObject(hdc, st->font_mono);
                    SetTextColor(hdc, cr_rgb(st->preview_palette.text_muted));
                    RECT mut_r = { mc.left + 40, mc.top + 28, mc.right - 6, mc.bottom - 4 };
                    DrawTextW(hdc, L"VIDEO \u00B7 5s MUTED", -1, &mut_r, DT_LEFT | DT_SINGLELINE);

                    /* Accent button inside preview */
                    RECT abtn = { pr.right - s_px(pane, 130), pr.top + 16, pr.right - 12, pr.bottom - 16 };
                    HBRUSH abb = CreateSolidBrush(cr_rgb(st->preview_palette.accent));
                    FillRect(hdc, &abtn, abb);
                    DeleteObject(abb);
                    SelectObject(hdc, st->font_ui);
                    uint32_t btn_fg = dm_theme_pick_auto_foreground(st->preview_palette.accent, 0xF2F5F9u, 0x17212Fu);
                    SetTextColor(hdc, cr_rgb(btn_fg));
                    DrawTextW(hdc, L"Active Button", -1, &abtn, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                }
            }

            RECT track, thumb; get_custom_scrollbar_rects(st, &track, &thumb);
            if (st->content_total_h > rc.bottom) {
                HBRUSH track_br = CreateSolidBrush(cr_rgb(dm_theme_blend_rgb(st->preview_palette.surface_1, st->preview_palette.surface_3, 24)));
                HBRUSH thumb_br = CreateSolidBrush(cr_rgb(dm_theme_blend_rgb(st->preview_palette.surface_3, st->preview_palette.text_muted, 24)));
                HPEN thumb_pen = CreatePen(PS_SOLID, 1, cr_rgb(dm_theme_blend_rgb(st->preview_palette.surface_3, st->preview_palette.border, 45)));
                FillRect(hdc, &track, track_br);
                HGDIOBJ oldp = SelectObject(hdc, thumb_pen), oldb = SelectObject(hdc, thumb_br);
                RoundRect(hdc, thumb.left, thumb.top, thumb.right, thumb.bottom, s_px(pane, 8), s_px(pane, 8));
                SelectObject(hdc, oldb); SelectObject(hdc, oldp);
                DeleteObject(thumb_pen); DeleteObject(track_br); DeleteObject(thumb_br);
            }
            EndPaint(pane, &ps);
            return 0;
        }
    }
    return DefWindowProcW(pane, msg, wParam, lParam);
}

static void layout_settings_frame(DmSettingsDlgState *st) {
    RECT rc;
    GetClientRect(st->hwnd, &rc);
    int pad = s_px(st->hwnd, 14);
    int left_w = s_px(st->hwnd, 210);
    int bot_h = s_px(st->hwnd, 52);
    int hdr_h = s_px(st->hwnd, 72);

    MoveWindow(st->cat_list, pad, pad, left_w, rc.bottom - pad * 2 - bot_h, TRUE);
    int pane_x = pad + left_w + s_px(st->hwnd, 10);
    int pane_w = rc.right - pane_x - pad;
    int pane_h = rc.bottom - hdr_h - bot_h - s_px(st->hwnd, 6);
    if (pane_w < 200) pane_w = 200;
    if (pane_h < 120) pane_h = 120;
    MoveWindow(st->content_pane, pane_x, hdr_h, pane_w, pane_h, TRUE);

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
            SetTimer(hwnd, 0xD350u, 1500u, NULL);

            st->cat_list = CreateWindowExW(
                0, L"LISTBOX", L"",
                WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT | WS_TABSTOP,
                10, 10, 210, 400, hwnd, (HMENU)(INT_PTR)IDC_SET_CAT_LIST, st->host.hinstance, NULL
            );
            SetWindowTheme(st->cat_list, L"", L"");
            SendMessageW(st->cat_list, WM_SETFONT, (WPARAM)st->font_ui, TRUE);
            SendMessageW(st->cat_list, LB_SETITEMHEIGHT, 0, (LPARAM)s_px(hwnd, 30));
            for (int i = 0; i < 11; ++i) {
                SendMessageW(st->cat_list, LB_ADDSTRING, 0, (LPARAM)kCatNames[i]);
            }
            SendMessageW(st->cat_list, LB_SETCURSEL, (WPARAM)st->active_cat, 0);

            st->content_pane = CreateWindowExW(
                0, DM_SETTINGS_PANE_CLASS, L"",
                WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN,
                232, 72, 540, 420, hwnd, NULL, st->host.hinstance, st
            );

            const struct { int id; const wchar_t *txt; } btns[] = {
                { IDC_SET_BTN_RESET_CAT, L"Reset Category" },
                { IDC_SET_BTN_RESET_ALL, L"Reset All..." },
                { IDC_SET_BTN_APPLY,     L"Apply" },
                { IDC_SET_BTN_SAVE,      L"Save && Close" },
                { IDC_SET_BTN_CANCEL,    L"Cancel" }
            };
            for (size_t i = 0; i < sizeof(btns) / sizeof(btns[0]); ++i) {
                HWND b = CreateWindowExW(0, L"BUTTON", btns[i].txt, WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP,
                                         0, 0, 100, 30, hwnd, (HMENU)(INT_PTR)btns[i].id, st->host.hinstance, NULL);
                SetWindowTheme(b, L"", L"");
                SendMessageW(b, WM_SETFONT, (WPARAM)st->font_ui, TRUE);
            }
            st->window_active = true;
            dm_theme_apply_window_chrome(hwnd, &st->draft, &st->preview_palette, false, st->window_active, NULL);
            layout_settings_frame(st);
            return 0;
        }

        case WM_ACTIVATE:
            if (st) {
                st->window_active = (LOWORD(wParam) != WA_INACTIVE);
                dm_theme_apply_window_chrome(hwnd, &st->draft, &st->preview_palette, false, st->window_active, NULL);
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

        case WM_DRAWITEM: {
            if (!st) break;
            DRAWITEMSTRUCT *dis = (DRAWITEMSTRUCT *)lParam;
            if (dis && dis->CtlType == ODT_BUTTON) {
                RECT rc = dis->rcItem; InflateRect(&rc, -3, -3);
                COLORREF base = cr_rgb(dm_theme_blend_rgb(st->preview_palette.surface_1, 0x000000u, st->preview_palette.is_dark ? 10 : 7));
                COLORREF edge = cr_rgb(dm_theme_blend_rgb(st->preview_palette.surface_1, st->preview_palette.border, 34));
                if (dis->itemState & ODS_SELECTED) base = cr_rgb(dm_theme_blend_rgb(st->preview_palette.surface_1, 0x000000u, 16));
                else if (dis->itemState & ODS_HOTLIGHT) base = cr_rgb(dm_theme_blend_rgb(st->preview_palette.surface_1, st->preview_palette.accent, 12));
                HPEN pen = CreatePen(PS_SOLID, 1, edge); HBRUSH br = CreateSolidBrush(base);
                HGDIOBJ op = SelectObject(dis->hDC, pen), ob = SelectObject(dis->hDC, br);
                RoundRect(dis->hDC, rc.left, rc.top, rc.right, rc.bottom, s_px(hwnd, 10), s_px(hwnd, 10));
                SelectObject(dis->hDC, ob); SelectObject(dis->hDC, op); DeleteObject(br); DeleteObject(pen);
                wchar_t label[128] = L""; GetWindowTextW(dis->hwndItem, label, 128);
                SetBkMode(dis->hDC, TRANSPARENT); SelectObject(dis->hDC, st->font_ui);
                SetTextColor(dis->hDC, (dis->itemState & ODS_DISABLED) ? cr_rgb(st->preview_palette.text_disabled) : cr_rgb(st->preview_palette.text_primary));
                DrawTextW(dis->hDC, label, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                return TRUE;
            }
            if (dis && dis->CtlID == IDC_SET_CAT_LIST && dis->itemID < 11) {
                bool sel = (dis->itemState & ODS_SELECTED) != 0;
                uint32_t row_rgb = sel ? st->preview_palette.accent
                    : dm_theme_blend_rgb(st->preview_palette.surface_1, 0x000000u, st->preview_palette.is_dark ? 10 : 7);
                COLORREF bg = cr_rgb(row_rgb);
                COLORREF fg = cr_rgb(st->preview_palette.text_primary);
                RECT item_rc = dis->rcItem;
                InflateRect(&item_rc, -s_px(hwnd, 3), -s_px(hwnd, 2));
                HPEN item_pen = CreatePen(PS_SOLID, 1, cr_rgb(dm_theme_blend_rgb(row_rgb, st->preview_palette.border, 24)));
                HBRUSH item_br = CreateSolidBrush(bg);
                HGDIOBJ old_pen = SelectObject(dis->hDC, item_pen);
                HGDIOBJ old_brush = SelectObject(dis->hDC, item_br);
                RoundRect(dis->hDC, item_rc.left, item_rc.top, item_rc.right, item_rc.bottom, s_px(hwnd, 9), s_px(hwnd, 9));
                SelectObject(dis->hDC, old_brush); SelectObject(dis->hDC, old_pen);
                DeleteObject(item_br); DeleteObject(item_pen);

                int pad = s_px(hwnd, 8);
                int isz = s_px(hwnd, 18);
                int cy = (dis->rcItem.top + dis->rcItem.bottom) / 2;
                RECT irc = { dis->rcItem.left + pad, cy - isz / 2, dis->rcItem.left + pad + isz, cy + isz / 2 };
                dm_icon_draw(dis->hDC, kCatIcons[dis->itemID], irc, fg, false);

                SetBkMode(dis->hDC, TRANSPARENT);
                SelectObject(dis->hDC, st->font_ui);
                SetTextColor(dis->hDC, fg);
                RECT tr = { irc.right + pad, dis->rcItem.top, dis->rcItem.right - 6, dis->rcItem.bottom };
                DrawTextW(dis->hDC, kCatNames[dis->itemID], -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                return TRUE;
            }
            break;
        }

        case WM_TIMER:
            if (st && wParam == 0xD350u) {
                /* Refresh only the changed dynamic readout control without disturbing user focus or inputs. */
                if (st->active_cat == DM_SCAT_CACHE && st->content_pane) {
                    refresh_cache_stats_label(st);
                    HWND lbl = GetDlgItem(st->content_pane, IDC_CAC_STATS);
                    if (lbl) {
                        InvalidateRect(lbl, NULL, TRUE);
                        UpdateWindow(lbl);
                    }
                } else if (st->active_cat == DM_SCAT_APPEARANCE && st->content_pane) {
                    update_contrast_status_label(st);
                    HWND lbl = GetDlgItem(st->content_pane, IDC_APP_CONTRAST_INFO);
                    if (lbl) {
                        InvalidateRect(lbl, NULL, TRUE);
                        UpdateWindow(lbl);
                    }
                }
                return 0;
            }
            break;

        case WM_SIZE:
            if (st) {
                read_current_page_into_draft(st);
                layout_settings_frame(st);
                InvalidateRect(hwnd, NULL, TRUE);
            }
            return 0;

        case WM_DPICHANGED:
            if (st) {
                read_current_page_into_draft(st);
                refresh_dlg_theme_resources(st);
                SendMessageW(st->cat_list, LB_SETITEMHEIGHT, 0, (LPARAM)s_px(hwnd, 30));
                RECT *sug = (RECT *)lParam;
                if (sug) {
                    SetWindowPos(hwnd, NULL, sug->left, sug->top,
                                 sug->right - sug->left, sug->bottom - sug->top,
                                 SWP_NOZORDER | SWP_NOACTIVATE);
                }
                layout_settings_frame(st);
                settings_invalidate_and_paint_tree(hwnd, true);
            }
            return 0;

        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN: {
            if (!st) break;
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, cr_rgb(st->preview_palette.text_primary));
            SetBkColor(hdc, cr_rgb(st->preview_palette.window_bg));
            SetBkMode(hdc, TRANSPARENT);
            return (LRESULT)st->brush_bg;
        }

        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLOREDIT: {
            if (!st) break;
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, cr_rgb(st->preview_palette.text_primary));
            SetBkColor(hdc, cr_rgb(st->preview_palette.surface_2));
            return (LRESULT)st->brush_ctrl;
        }

        case WM_PAINT: {
            if (!st) break;
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            FillRect(hdc, &rc, st->brush_bg);

            int left = s_px(hwnd, 234);
            SetBkMode(hdc, TRANSPARENT);
            SelectObject(hdc, st->font_title);
            SetTextColor(hdc, cr_rgb(st->preview_palette.text_primary));
            RECT tr = { left, s_px(hwnd, 14), rc.right - s_px(hwnd, 16), s_px(hwnd, 42) };
            DrawTextW(hdc, kCatNames[st->active_cat], -1, &tr, DT_LEFT | DT_SINGLELINE);

            SelectObject(hdc, st->font_ui);
            SetTextColor(hdc, cr_rgb(st->preview_palette.text_muted));
            RECT sr = { left, s_px(hwnd, 42), rc.right - s_px(hwnd, 16), s_px(hwnd, 66) };
            DrawTextW(hdc, kCatSubtitles[st->active_cat], -1, &sr, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);

            HPEN pen = CreatePen(PS_SOLID, 1, cr_rgb(st->preview_palette.border));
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
                    st->content_scroll_y = 0;
                    build_category_page(st);
                    InvalidateRect(hwnd, NULL, TRUE);
                }
                return 0;
            }

            if (st->syncing_controls) {
                return 0;
            }

            /* Appearance live feedback */
            if (st->active_cat == DM_SCAT_APPEARANCE) {
                if (id == IDC_APP_PRESET && code == CBN_SELCHANGE) {
                    int psel = combo_sel(st->content_pane, IDC_APP_PRESET);
                    st->draft.theme_preset = (DmThemePreset)psel;
                    if (psel < DM_PRESET_CUSTOM) {
                        DmThemePalette pal;
                        dm_theme_get_preset_palette((DmThemePreset)psel, &pal);
                        sync_custom_hexes_from_palette(&st->draft, &pal);
                    }
                    refresh_dlg_theme_resources(st);
                    build_category_page(st);
                    settings_invalidate_and_paint_tree(st->hwnd, true);
                    return 0;
                }
                if (id == IDC_APP_WIN_PICK || id == IDC_APP_PANEL_PICK ||
                    id == IDC_APP_CARD_PICK || id == IDC_APP_ACCENT_PICK ||
                    id == IDC_APP_TEXT_PICK || id == IDC_APP_ICON_PICK) {
                    read_current_page_into_draft(st);
                    if (st->draft.theme_preset != DM_PRESET_CUSTOM &&
                        id != IDC_APP_TEXT_PICK && id != IDC_APP_ICON_PICK) {
                        sync_custom_hexes_from_palette(&st->draft, &st->preview_palette);
                    }
                    char *target_hex = st->draft.custom_accent_hex;
                    size_t target_cap = sizeof(st->draft.custom_accent_hex);
                    uint32_t cur_rgb = st->preview_palette.accent;
                    if (id == IDC_APP_WIN_PICK) {
                        target_hex = st->draft.custom_bg_hex;
                        target_cap = sizeof(st->draft.custom_bg_hex);
                        cur_rgb = st->preview_palette.window_bg;
                    } else if (id == IDC_APP_PANEL_PICK) {
                        target_hex = st->draft.custom_surface1_hex;
                        target_cap = sizeof(st->draft.custom_surface1_hex);
                        cur_rgb = st->preview_palette.surface_1;
                    } else if (id == IDC_APP_CARD_PICK) {
                        target_hex = st->draft.custom_surface2_hex;
                        target_cap = sizeof(st->draft.custom_surface2_hex);
                        cur_rgb = st->preview_palette.surface_2;
                    } else if (id == IDC_APP_TEXT_PICK) {
                        target_hex = st->draft.text_primary_custom_hex;
                        target_cap = sizeof(st->draft.text_primary_custom_hex);
                        dm_theme_parse_hex_rgb(target_hex, &cur_rgb);
                        st->draft.text_colour_mode = DM_TEXT_CUSTOM;
                    } else if (id == IDC_APP_ICON_PICK) {
                        target_hex = st->draft.icon_custom_hex;
                        target_cap = sizeof(st->draft.icon_custom_hex);
                        dm_theme_parse_hex_rgb(target_hex, &cur_rgb);
                        st->draft.icon_colour_mode = DM_ICON_CUSTOM;
                    }
                    if (pick_color_dialog(hwnd, &cur_rgb)) {
                        dm_theme_format_hex_rgb(cur_rgb, target_hex, target_cap);
                        if (id == IDC_APP_ACCENT_PICK) {
                            dm_copy_str(st->draft.accent_color, sizeof(st->draft.accent_color), target_hex);
                        }
                        if (id != IDC_APP_TEXT_PICK && id != IDC_APP_ICON_PICK) {
                            st->draft.theme_preset = DM_PRESET_CUSTOM;
                        }
                        refresh_dlg_theme_resources(st);
                        build_category_page(st);
                        settings_invalidate_and_paint_tree(st->hwnd, true);
                    }
                    return 0;
                }
                if ((code == EN_CHANGE && (id == IDC_APP_WIN_HEX || id == IDC_APP_PANEL_HEX ||
                                           id == IDC_APP_CARD_HEX || id == IDC_APP_ACCENT_HEX ||
                                           id == IDC_APP_TEXT_HEX || id == IDC_APP_ICON_HEX ||
                                           id == IDC_APP_FONT_SCALE)) ||
                    (code == CBN_SELCHANGE && (id == IDC_APP_TEXT_MODE || id == IDC_APP_ICON_MODE ||
                                               id == IDC_APP_FONT_PROFILE || id == IDC_APP_MAT_MODE ||
                                               id == IDC_APP_MAT_SCOPE || id == IDC_APP_DENSITY)) ||
                    (code == BN_CLICKED && (id == IDC_APP_FONT_BOLD || id == IDC_APP_MAT_ENABLE))) {
                    if (code == EN_CHANGE && id != IDC_APP_TEXT_HEX && id != IDC_APP_ICON_HEX &&
                        id != IDC_APP_FONT_SCALE && st->draft.theme_preset != DM_PRESET_CUSTOM) {
                        sync_custom_hexes_from_palette(&st->draft, &st->preview_palette);
                        st->draft.theme_preset = DM_PRESET_CUSTOM;
                        SendMessageW(GetDlgItem(st->content_pane, IDC_APP_PRESET), CB_SETCURSEL, (WPARAM)DM_PRESET_CUSTOM, 0);
                    }
                    read_current_page_into_draft(st);
                    refresh_dlg_theme_resources(st);
                    update_contrast_status_label(st);
                    settings_invalidate_and_paint_tree(st->hwnd, true);
                    return 0;
                }
            }

            /* Gallery Quality & Video Cache Preset handlers */
            if (st->active_cat == DM_SCAT_GALLERY) {
                if (id == IDC_GAL_QUALITY_PRESET && code == CBN_SELCHANGE) {
                    int q = combo_sel(st->content_pane, IDC_GAL_QUALITY_PRESET);
                    if (q >= 0 && q < DM_QUALITY_CUSTOM) {
                        dm_settings_apply_quality_preset(&st->draft, (DmQualityPreset)q);
                        build_category_page(st);
                        RedrawWindow(st->content_pane, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_NOERASE);
                    }
                    return 0;
                }
                if ((code == CBN_SELCHANGE && (id == IDC_GAL_FPS || id == IDC_GAL_JOBS || id == IDC_GAL_MAX_DIM || id == IDC_GAL_STILL_DIM)) ||
                    (code == EN_CHANGE && id == IDC_GAL_MEM_MB)) {
                    SendMessageW(GetDlgItem(st->content_pane, IDC_GAL_QUALITY_PRESET), CB_SETCURSEL, (WPARAM)DM_QUALITY_CUSTOM, 0);
                    return 0;
                }
                if (id == IDC_GAL_VCACHE_PRESET && code == CBN_SELCHANGE) {
                    int vp = combo_sel(st->content_pane, IDC_GAL_VCACHE_PRESET);
                    if (vp >= 0 && vp < DM_VCACHE_CUSTOM) {
                        dm_settings_apply_video_cache_preset(&st->draft, (DmVideoCachePreset)vp);
                        build_category_page(st);
                        RedrawWindow(st->content_pane, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_NOERASE);
                    }
                    return 0;
                }
                if (code == EN_CHANGE && (id == IDC_GAL_VCACHE_DIM || id == IDC_GAL_VCACHE_FPS)) {
                    st->draft.video_cache_preset = DM_VCACHE_CUSTOM;
                    SendMessageW(GetDlgItem(st->content_pane, IDC_GAL_VCACHE_PRESET), CB_SETCURSEL, (WPARAM)DM_VCACHE_CUSTOM, 0);
                    return 0;
                }
            }

            if (id == IDC_KEY_SEARCH && code == EN_CHANGE) {
                wchar_t f[128] = L"";
                GetDlgItemTextW(st->content_pane, IDC_KEY_SEARCH, f, 128);
                populate_shortcuts_list(st, f);
                return 0;
            }
            if (id == IDC_QL_EXE_BROWSE || id == IDC_QL_BRIDGE_BROWSE ||
                id == IDC_QL_DJV_BROWSE || id == IDC_QL_EVERYTHING_BROWSE ||
                id == IDC_CAC_BLENDER_BROWSE) {
                int target_edit = (id == IDC_QL_EXE_BROWSE) ? IDC_QL_EXE_EDIT :
                                  (id == IDC_QL_BRIDGE_BROWSE) ? IDC_QL_BRIDGE_EDIT :
                                  (id == IDC_QL_DJV_BROWSE) ? IDC_QL_DJV_EDIT :
                                  (id == IDC_QL_EVERYTHING_BROWSE) ? IDC_QL_EVERYTHING_EDIT : IDC_CAC_BLENDER_EDIT;
                wchar_t path[DM_MAX_PATH] = L"";
                GetDlgItemTextW(st->content_pane, target_edit, path, DM_MAX_PATH);
                if (browse_exe_dialog(hwnd, path, DM_MAX_PATH)) {
                    SetDlgItemTextW(st->content_pane, target_edit, path);
                }
                return 0;
            }
            if (id == IDC_QL_AUTODETECT) {
                char ql[DM_MAX_PATH] = "", br[DM_MAX_PATH] = "", djv[DM_MAX_PATH] = "", ev[DM_MAX_PATH] = "";
                bool any_ql = dm_quicklook_auto_detect(ql, sizeof(ql), br, sizeof(br));
                bool any_djv = dm_djv_auto_detect(djv, sizeof(djv));
                bool any_ev = dm_everything_auto_detect(ev, sizeof(ev));
                wchar_t wtmp[DM_MAX_PATH];
                if (ql[0]) { dlg_u8_to_w(ql, wtmp, DM_MAX_PATH); SetDlgItemTextW(st->content_pane, IDC_QL_EXE_EDIT, wtmp); }
                if (br[0]) { dlg_u8_to_w(br, wtmp, DM_MAX_PATH); SetDlgItemTextW(st->content_pane, IDC_QL_BRIDGE_EDIT, wtmp); }
                if (djv[0]) { dlg_u8_to_w(djv, wtmp, DM_MAX_PATH); SetDlgItemTextW(st->content_pane, IDC_QL_DJV_EDIT, wtmp); }
                if (ev[0]) { dlg_u8_to_w(ev, wtmp, DM_MAX_PATH); SetDlgItemTextW(st->content_pane, IDC_QL_EVERYTHING_EDIT, wtmp); }
                SetDlgItemTextW(st->content_pane, IDC_QL_STATUS,
                                (any_ql || any_djv || any_ev)
                                    ? L"Auto-detect populated detected tool path(s)."
                                    : L"No optional external tools detected automatically; browse manually.");
                return 0;
            }
            if (id == IDC_QL_TEST) {
                read_current_page_into_draft(st);
                char test_msg[256] = "No active test callback.";
                if (st->host.on_test_quicklook) {
                    st->host.on_test_quicklook(&st->draft, test_msg, sizeof(test_msg), st->host.user_data);
                }
                wchar_t wmsg[256];
                dlg_u8_to_w(test_msg, wmsg, 256);
                SetDlgItemTextW(st->content_pane, IDC_QL_STATUS, wmsg);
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
                if (is_checked(st->content_pane, IDC_EXP_ENABLE)) {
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
            if (id == IDC_EXP_ENABLE_3D) {
                if (is_checked(st->content_pane, IDC_EXP_ENABLE_3D)) {
                    if (!dm_shell_register_3d_provider(NULL)) {
                        MessageBoxW(hwnd,
                                    L"Could not find DynamicMediaThumbProvider.dll next to DynamicMedia.exe or write HKCU registration.",
                                    L"3D Explorer Thumbnail Handler",
                                    MB_OK | MB_ICONWARNING);
                    }
                } else {
                    dm_shell_unregister_3d_provider();
                }
                st->draft.shell_register_3d_thumbnail_provider = dm_shell_is_3d_provider_registered();
                if (st->host.on_refresh_shell_state) {
                    st->host.on_refresh_shell_state(st->host.user_data);
                }
                build_category_page(st);
                return 0;
            }
            if (id == IDC_EXP_REPAIR) {
                dm_shell_install_context_menu(NULL);
                if (st->draft.shell_register_3d_thumbnail_provider || dm_shell_is_3d_provider_registered()) {
                    dm_shell_register_3d_provider(NULL);
                }
                if (st->host.on_refresh_shell_state) {
                    st->host.on_refresh_shell_state(st->host.user_data);
                }
                build_category_page(st);
                return 0;
            }
            if (id == IDC_DIAG_COPY) {
                wchar_t buf[3072] = L"";
                GetDlgItemTextW(st->content_pane, IDC_DIAG_TEXT, buf, 3072);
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
                    refresh_dlg_theme_resources(st);
                    build_category_page(st);
                    settings_invalidate_and_paint_tree(hwnd, true);
                }
                return 0;
            }
            if (id == IDC_SET_BTN_RESET_CAT) {
                dm_settings_reset_category(&st->draft, st->active_cat);
                refresh_dlg_theme_resources(st);
                build_category_page(st);
                settings_invalidate_and_paint_tree(hwnd, true);
                return 0;
            }
            if (id == IDC_SET_BTN_APPLY) {
                read_current_page_into_draft(st);
                st->applied_unpersisted = true;
                if (st->host.on_apply) {
                    st->host.on_apply(&st->draft, false, st->host.user_data);
                }
                refresh_dlg_theme_resources(st);
                settings_invalidate_and_paint_tree(hwnd, true);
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

        case WM_DM_THEME_CHANGED:
        case WM_THEMECHANGED:
        case WM_SYSCOLORCHANGE:
            if (st) {
                refresh_dlg_theme_resources(st);
                settings_invalidate_and_paint_tree(hwnd, true);
            }
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, 0xD350u);
            return 0;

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
    wc.lpfnWndProc = settings_pane_proc;
    wc.hInstance = host->hinstance;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = DM_SETTINGS_PANE_CLASS;
    RegisterClassExW(&wc);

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
    st.window_active = true;

    UINT dpi = host->owner_hwnd ? GetDpiForWindow(host->owner_hwnd) : 96;
    if (dpi == 0) dpi = 96;
    refresh_dlg_theme_resources(&st);

    int w = MulDiv(880, (int)dpi, 96);
    int h = MulDiv(630, (int)dpi, 96);

    HWND dlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME,
        DM_SETTINGS_CLASS,
        L"Dynamic Media - Settings",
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
    if (st.brush_bg) DeleteObject(st.brush_bg);
    if (st.brush_panel) DeleteObject(st.brush_panel);
    if (st.brush_ctrl) DeleteObject(st.brush_ctrl);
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
    DmThemePalette pal;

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
    bool window_active;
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
                    HPEN p = CreatePen(PS_SOLID, 2, cr_rgb(st->pal.accent));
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
            SetWindowTheme(l1, L"", L""); SetWindowTheme(l2, L"", L"");
            SendMessageW(l1, WM_SETFONT, (WPARAM)st->font_ui, TRUE);
            SendMessageW(l2, WM_SETFONT, (WPARAM)st->font_ui, TRUE);

            st->lb_vis = CreateWindowExW(0, L"LISTBOX", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_TABSTOP,
                                         p, p + s_px(hwnd, 26), lw, lh, hwnd, (HMENU)(INT_PTR)IDC_TBD_VISIBLE, st->host.hinstance, NULL);
            st->lb_hid = CreateWindowExW(0, L"LISTBOX", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_TABSTOP,
                                         p + lw + s_px(hwnd, 128), p + s_px(hwnd, 26), lw, lh, hwnd, (HMENU)(INT_PTR)IDC_TBD_HIDDEN, st->host.hinstance, NULL);
            SetWindowTheme(st->lb_vis, L"", L""); SetWindowTheme(st->lb_hid, L"", L"");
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
                HWND b = CreateWindowExW(0, L"BUTTON", mid_btns[i].t, WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP,
                                         mx, my + (int)i * (mh + s_px(hwnd, 8)), mw, mh, hwnd, (HMENU)(INT_PTR)mid_btns[i].id, st->host.hinstance, NULL);
                SetWindowTheme(b, L"", L"");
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
                HWND b = CreateWindowExW(0, L"BUTTON", bot_btns[i].t, WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP,
                                         bot_btns[i].x, by, bw, s_px(hwnd, 30), hwnd, (HMENU)(INT_PTR)bot_btns[i].id, st->host.hinstance, NULL);
                SetWindowTheme(b, L"", L"");
                SendMessageW(b, WM_SETFONT, (WPARAM)st->font_ui, TRUE);
            }

            sync_toolbar_listboxes(st, 0, 0);
            st->window_active = true;
            dm_theme_apply_window_chrome(hwnd, &st->snapshot, &st->pal, false, st->window_active, NULL);
            return 0;
        }

        case WM_ACTIVATE:
            if (st) {
                st->window_active = (LOWORD(wParam) != WA_INACTIVE);
                dm_theme_apply_window_chrome(hwnd, &st->snapshot, &st->pal, false, st->window_active, NULL);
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

        case WM_DRAWITEM: {
            if (!st) break;
            DRAWITEMSTRUCT *dis = (DRAWITEMSTRUCT *)lParam;
            if (dis && dis->CtlType == ODT_BUTTON) {
                RECT rc = dis->rcItem; InflateRect(&rc, -3, -3);
                COLORREF base = cr_rgb(dm_theme_blend_rgb(st->pal.surface_1, 0x000000u, st->pal.is_dark ? 10 : 7));
                COLORREF edge = cr_rgb(dm_theme_blend_rgb(st->pal.surface_1, st->pal.border, 34));
                if (dis->itemState & ODS_SELECTED) base = cr_rgb(dm_theme_blend_rgb(st->pal.surface_1, 0x000000u, 16));
                else if (dis->itemState & ODS_HOTLIGHT) base = cr_rgb(dm_theme_blend_rgb(st->pal.surface_1, st->pal.accent, 12));
                HPEN pen = CreatePen(PS_SOLID, 1, edge); HBRUSH br = CreateSolidBrush(base);
                HGDIOBJ op = SelectObject(dis->hDC, pen), ob = SelectObject(dis->hDC, br);
                RoundRect(dis->hDC, rc.left, rc.top, rc.right, rc.bottom, s_px(hwnd, 10), s_px(hwnd, 10));
                SelectObject(dis->hDC, ob); SelectObject(dis->hDC, op); DeleteObject(br); DeleteObject(pen);
                wchar_t label[128] = L""; GetWindowTextW(dis->hwndItem, label, 128);
                SetBkMode(dis->hDC, TRANSPARENT); SelectObject(dis->hDC, st->font_ui);
                SetTextColor(dis->hDC, (dis->itemState & ODS_DISABLED) ? cr_rgb(st->pal.text_disabled) : cr_rgb(st->pal.text_primary));
                DrawTextW(dis->hDC, label, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                return TRUE;
            }
            break;
        }
        case WM_CTLCOLORSTATIC: {
            if (!st) break;
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, cr_rgb(st->pal.text_primary));
            SetBkColor(hdc, cr_rgb(st->pal.window_bg));
            return (LRESULT)st->brush_bg;
        }
        case WM_CTLCOLORLISTBOX: {
            if (!st) break;
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, cr_rgb(st->pal.text_primary));
            SetBkColor(hdc, cr_rgb(st->pal.surface_2));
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
        case WM_DM_THEME_CHANGED:
        case WM_THEMECHANGED:
        case WM_SYSCOLORCHANGE:
            if (st && st->host.current_settings) {
                st->snapshot = *st->host.current_settings;
                dm_theme_resolve_palette(&st->snapshot, &st->pal);
                if (st->brush_bg) DeleteObject(st->brush_bg);
                if (st->brush_ctrl) DeleteObject(st->brush_ctrl);
                st->brush_bg = CreateSolidBrush(cr_rgb(st->pal.window_bg));
                st->brush_ctrl = CreateSolidBrush(cr_rgb(st->pal.surface_2));
                dm_theme_apply_window_chrome(hwnd, &st->snapshot, &st->pal, false, st->window_active, NULL);
                settings_invalidate_and_paint_tree(hwnd, true);
            }
            return 0;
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
    dm_theme_resolve_palette(&st.snapshot, &st.pal);
    memcpy(st.vis, host->current_settings->toolbar_items, sizeof(st.vis));
    st.vis_count = host->current_settings->toolbar_count;

    UINT dpi = host->owner_hwnd ? GetDpiForWindow(host->owner_hwnd) : 96;
    if (dpi == 0) dpi = 96;
    st.font_ui = CreateFontW(-MulDiv(13, (int)dpi, 96), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    st.brush_bg = CreateSolidBrush(cr_rgb(st.pal.window_bg));
    st.brush_ctrl = CreateSolidBrush(cr_rgb(st.pal.surface_2));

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
