#include "dm_db.h"
#include "dm_decoder.h"
#include "dm_paths.h"
#include "dm_shell.h"
#include "dm_types.h"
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
#include <shellapi.h>
#include <shlobj.h>

#define WM_DM_THUMB_READY (WM_APP + 1)
#define WM_DM_FILE_CHANGED (WM_APP + 2)
#define WM_DM_PREVIEW_READY (WM_APP + 3)

#define ID_BTN_HOME 1001
#define ID_BTN_ADD_BOOKMARK 1002
#define ID_BTN_CLEAR_CACHE 1003
#define ID_BTN_TOGGLE_SHELL 1004
#define ID_BTN_PLAY_PAUSE 1005
#define ID_BTN_REFRESH_FOLDER 1006
#define ID_TIMER_ANIM 2001

#define DM_WND_CLASS L"DynamicMediaMainWindowClass"
#define DM_COPYDATA_BOOKMARK 0x444D424BUL

typedef enum DmViewMode {
    DM_VIEW_HOME = 0,
    DM_VIEW_FOLDER = 1
} DmViewMode;

typedef struct DmAppState {
    HWND hwnd;
    HFONT font_ui;
    HFONT font_title;
    HFONT font_mono;
    HBRUSH brush_bg;
    HBRUSH brush_card;
    HBRUSH brush_accent;

    DmDatabase *db;
    DmViewMode view_mode;
    bool shell_installed;

    DmBookmark *bookmarks;
    size_t bookmark_count;

    char active_folder[DM_MAX_PATH];
    DmMediaEntry *entries;
    size_t entry_count;
    int selected_index;
    int scroll_y;

    DmWatcher *watcher;
    CRITICAL_SECTION media_lock;
    volatile LONG folder_generation;
    volatile LONG active_workers;

    DmDecodedMedia preview_media;
    size_t preview_frame_idx;
    bool preview_playing;
    char preview_path[DM_MAX_PATH];

    DmCacheStats cache_stats;
    char status_text[256];
} DmAppState;

typedef struct DmThumbTaskArgs {
    DmAppState *app;
    LONG generation;
    char folder_path[DM_MAX_PATH];
} DmThumbTaskArgs;

typedef struct DmPreviewTaskArgs {
    DmAppState *app;
    LONG generation;
    char file_path[DM_MAX_PATH];
} DmPreviewTaskArgs;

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
    dm_db_close(db);

    unsigned av_ver = avcodec_version();
    int webp_ver = WebPGetDecoderVersion();
    png_uint_32 png_ver = png_access_version_number();
    const char *sq_ver = sqlite3_libversion();

    if (!stats_ok || av_ver == 0 || webp_ver == 0 || png_ver == 0 || !sq_ver) {
        return 3;
    }
    return 0;
}

static void free_entries(DmAppState *app) {
    EnterCriticalSection(&app->media_lock);
    if (app->entries) {
        for (size_t i = 0; i < app->entry_count; ++i) {
            free(app->entries[i].thumb_bgra);
        }
        free(app->entries);
    }
    app->entries = NULL;
    app->entry_count = 0;
    app->selected_index = -1;
    LeaveCriticalSection(&app->media_lock);
}

static void reload_bookmarks(DmAppState *app) {
    dm_db_free_bookmarks(app->bookmarks);
    app->bookmarks = NULL;
    app->bookmark_count = 0;
    dm_db_list_bookmarks(app->db, &app->bookmarks, &app->bookmark_count);
    dm_db_get_cache_stats(app->db, &app->cache_stats);
}

static void blit_bgra_fit(HDC hdc, const uint8_t *bgra, int32_t w, int32_t h, RECT box) {
    if (!bgra || w <= 0 || h <= 0) {
        return;
    }
    int bw = box.right - box.left;
    int bh = box.bottom - box.top;
    if (bw <= 2 || bh <= 2) {
        return;
    }
    double sx = (double)bw / (double)w;
    double sy = (double)bh / (double)h;
    double scale = sx < sy ? sx : sy;
    int dw = (int)(w * scale);
    int dh = (int)(h * scale);
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;
    int dx = box.left + (bw - dw) / 2;
    int dy = box.top + (bh - dh) / 2;

    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h; /* top-down */
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    SetStretchBltMode(hdc, HALFTONE);
    StretchDIBits(hdc, dx, dy, dw, dh, 0, 0, w, h, bgra, &bmi, DIB_RGB_COLORS, SRCCOPY);
}

static DWORD WINAPI preview_worker_proc(LPVOID param) {
    DmPreviewTaskArgs *args = (DmPreviewTaskArgs *)param;
    DmAppState *app = args->app;
    LONG gen = args->generation;

    DmDecodedMedia *decoded = (DmDecodedMedia *)calloc(1, sizeof(DmDecodedMedia));
    if (decoded && dm_decode_media_file(args->file_path, 720, DM_MAX_ANIM_FRAMES, decoded)) {
        if (InterlockedCompareExchange(&app->folder_generation, 0, 0) == gen) {
            char *path_copy = _strdup(args->file_path);
            if (!PostMessageW(app->hwnd, WM_DM_PREVIEW_READY, (WPARAM)decoded, (LPARAM)path_copy)) {
                free(path_copy);
                dm_decoded_media_free(decoded);
                free(decoded);
            }
        } else {
            dm_decoded_media_free(decoded);
            free(decoded);
        }
    } else {
        dm_decoded_media_free(decoded);
        free(decoded);
    }
    free(args);
    InterlockedDecrement(&app->active_workers);
    return 0;
}

static void request_preview_decode(DmAppState *app, const char *file_path) {
    if (!file_path || !*file_path) return;
    DmPreviewTaskArgs *args = (DmPreviewTaskArgs *)calloc(1, sizeof(DmPreviewTaskArgs));
    if (!args) return;
    args->app = app;
    args->generation = InterlockedCompareExchange(&app->folder_generation, 0, 0);
    dm_copy_str(args->file_path, sizeof(args->file_path), file_path);
    InterlockedIncrement(&app->active_workers);
    HANDLE h = CreateThread(NULL, 0, preview_worker_proc, args, 0, NULL);
    if (h) {
        CloseHandle(h);
    } else {
        InterlockedDecrement(&app->active_workers);
        free(args);
    }
}

static DWORD WINAPI thumb_worker_proc(LPVOID param) {
    DmThumbTaskArgs *args = (DmThumbTaskArgs *)param;
    DmAppState *app = args->app;
    LONG gen = args->generation;

    for (size_t i = 0; ; ++i) {
        if (InterlockedCompareExchange(&app->folder_generation, 0, 0) != gen) {
            break;
        }
        char file_path[DM_MAX_PATH];
        int64_t fsize = 0;
        int64_t fmtime = 0;
        bool has_item = false;
        bool already_ready = false;

        EnterCriticalSection(&app->media_lock);
        if (i < app->entry_count) {
            has_item = true;
            already_ready = app->entries[i].thumb_ready;
            dm_copy_str(file_path, sizeof(file_path), app->entries[i].file_path);
            fsize = app->entries[i].file_size;
            fmtime = app->entries[i].mtime;
        }
        LeaveCriticalSection(&app->media_lock);

        if (!has_item) {
            break;
        }
        if (already_ready) {
            continue;
        }

        uint8_t *bgra = NULL;
        int32_t tw = 0, th = 0;
        bool loaded_from_cache = false;

        DmThumbnailRecord rec;
        bool found = false;
        if (dm_db_get_thumbnail(app->db, file_path, &rec, &found) && found &&
            rec.source_mtime == fmtime && rec.source_size == fsize) {
            char full_cache[DM_MAX_PATH];
            if (dm_path_join(dm_db_thumbs_dir(app->db), rec.cache_file, full_cache, sizeof(full_cache))) {
                loaded_from_cache = dm_load_thumb_cache_file(full_cache, &bgra, &tw, &th);
            }
        }

        if (!loaded_from_cache) {
            if (dm_decode_thumbnail(file_path, DM_THUMB_MAX_DIM, &bgra, &tw, &th)) {
                char cache_name[DM_MAX_NAME];
                char full_cache[DM_MAX_PATH];
                if (dm_make_thumb_filename(file_path, cache_name, sizeof(cache_name)) &&
                    dm_path_join(dm_db_thumbs_dir(app->db), cache_name, full_cache, sizeof(full_cache))) {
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
                        new_rec.cache_bytes = written;
                        dm_db_upsert_thumbnail(app->db, &new_rec);
                    }
                }
            }
        }

        if (bgra) {
            EnterCriticalSection(&app->media_lock);
            if (InterlockedCompareExchange(&app->folder_generation, 0, 0) == gen &&
                i < app->entry_count &&
                strcmp(app->entries[i].file_path, file_path) == 0) {
                free(app->entries[i].thumb_bgra);
                app->entries[i].thumb_bgra = bgra;
                app->entries[i].thumb_width = tw;
                app->entries[i].thumb_height = th;
                app->entries[i].thumb_ready = true;
                bgra = NULL;
            }
            LeaveCriticalSection(&app->media_lock);
            free(bgra);
            PostMessageW(app->hwnd, WM_DM_THUMB_READY, (WPARAM)gen, 0);
        }
    }

    free(args);
    InterlockedDecrement(&app->active_workers);
    return 0;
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

static void open_folder(DmAppState *app, const char *folder_path) {
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(folder_path, norm, sizeof(norm))) {
        return;
    }

    dm_watcher_stop(app->watcher);
    app->watcher = NULL;
    InterlockedIncrement(&app->folder_generation);
    free_entries(app);

    KillTimer(app->hwnd, ID_TIMER_ANIM);
    dm_decoded_media_free(&app->preview_media);
    app->preview_frame_idx = 0;
    app->preview_path[0] = '\0';

    dm_copy_str(app->active_folder, sizeof(app->active_folder), norm);
    app->view_mode = DM_VIEW_FOLDER;
    app->scroll_y = 0;

    char pattern[DM_MAX_PATH];
    dm_path_join(norm, "*", pattern, sizeof(pattern));
    wchar_t wpattern[DM_MAX_PATH];
    utf8_to_wide(pattern, wpattern, DM_MAX_PATH);

    size_t cap = 32;
    size_t count = 0;
    DmMediaEntry *list = (DmMediaEntry *)calloc(cap, sizeof(DmMediaEntry));

    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW(wpattern, &fd);
    if (hFind != INVALID_HANDLE_VALUE && list) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                continue;
            }
            char fname[DM_MAX_NAME];
            wide_to_utf8(fd.cFileName, fname, sizeof(fname));
            DmMediaKind kind = dm_detect_media_kind(fname);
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
            ULARGE_INTEGER sz;
            sz.LowPart = fd.nFileSizeLow;
            sz.HighPart = fd.nFileSizeHigh;
            ent->file_size = (int64_t)sz.QuadPart;
            ULARGE_INTEGER mt;
            mt.LowPart = fd.ftLastWriteTime.dwLowDateTime;
            mt.HighPart = fd.ftLastWriteTime.dwHighDateTime;
            ent->mtime = (int64_t)mt.QuadPart;
        } while (FindNextFileW(hFind, &fd));
        FindClose(hFind);
    }

    EnterCriticalSection(&app->media_lock);
    app->entries = list;
    app->entry_count = count;
    app->selected_index = count > 0 ? 0 : -1;
    LeaveCriticalSection(&app->media_lock);

    dm_db_add_bookmark(app->db, norm, NULL);
    dm_db_touch_bookmark(app->db, norm, (int32_t)count);
    reload_bookmarks(app);

    dm_watcher_start(norm, on_folder_file_changed, app, &app->watcher);

    if (count > 0) {
        request_preview_decode(app, list[0].file_path);
        DmThumbTaskArgs *targs = (DmThumbTaskArgs *)calloc(1, sizeof(DmThumbTaskArgs));
        if (targs) {
            targs->app = app;
            targs->generation = InterlockedCompareExchange(&app->folder_generation, 0, 0);
            dm_copy_str(targs->folder_path, sizeof(targs->folder_path), norm);
            InterlockedIncrement(&app->active_workers);
            HANDLE th = CreateThread(NULL, 0, thumb_worker_proc, targs, 0, NULL);
            if (th) {
                CloseHandle(th);
            } else {
                InterlockedDecrement(&app->active_workers);
                free(targs);
            }
        }
    }

    snprintf(app->status_text, sizeof(app->status_text), "Live watch active: %s (%zu items)", norm, count);
    InvalidateRect(app->hwnd, NULL, TRUE);
}

static bool pick_folder_dialog(HWND owner, char *out_path, size_t out_cap) {
    BROWSEINFOW bi;
    memset(&bi, 0, sizeof(bi));
    bi.hwndOwner = owner;
    bi.lpszTitle = L"Select project folder to bookmark in Dynamic Media";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_USENEWUI;
    LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
    if (!pidl) {
        return false;
    }
    wchar_t wpath[DM_MAX_PATH];
    BOOL ok = SHGetPathFromIDListW(pidl, wpath);
    CoTaskMemFree(pidl);
    if (!ok) {
        return false;
    }
    wide_to_utf8(wpath, out_path, (int)out_cap);
    return out_path[0] != '\0';
}

static void draw_header(HDC hdc, DmAppState *app, int width) {
    RECT hdr = { 0, 0, width, 58 };
    FillRect(hdc, &hdr, app->brush_card);

    HPEN pen = CreatePen(PS_SOLID, 1, RGB(42, 48, 60));
    HPEN old_pen = (HPEN)SelectObject(hdc, pen);
    MoveToEx(hdc, 0, 57, NULL);
    LineTo(hdc, width, 57);
    SelectObject(hdc, old_pen);
    DeleteObject(pen);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(241, 245, 249));
    SelectObject(hdc, app->font_title);
    RECT title_rc = { 16, 16, 220, 44 };
    DrawTextW(hdc, L"Dynamic Media", -1, &title_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    SelectObject(hdc, app->font_mono);
    SetTextColor(hdc, RGB(148, 163, 184));
    double mb = (double)app->cache_stats.total_bytes / (1024.0 * 1024.0);
    wchar_t stats_w[160];
    _snwprintf(
        stats_w,
        160,
        L".xcache: %lld thumbs  |  %.2f MB  |  %lld bookmarks",
        (long long)app->cache_stats.entry_count,
        mb,
        (long long)app->cache_stats.bookmark_count
    );
    RECT stats_rc = { 620, 18, width - 16, 42 };
    if (stats_rc.right > stats_rc.left) {
        DrawTextW(hdc, stats_w, -1, &stats_rc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
}

static void paint_home_view(HDC hdc, DmAppState *app, RECT client) {
    int y_start = 74;
    SelectObject(hdc, app->font_title);
    SetTextColor(hdc, RGB(226, 232, 240));
    RECT sec_rc = { 20, y_start, client.right - 20, y_start + 28 };
    DrawTextW(hdc, L"Bookmarks Homepage — Pinned Project Folders", -1, &sec_rc, DT_LEFT | DT_SINGLELINE);

    if (app->bookmark_count == 0) {
        SelectObject(hdc, app->font_ui);
        SetTextColor(hdc, RGB(148, 163, 184));
        RECT empty_rc = { 20, y_start + 48, client.right - 20, y_start + 120 };
        DrawTextW(
            hdc,
            L"No bookmarked folders yet. Click 'Add Bookmark' above or enable the Windows Explorer right-click menu to pin folders directly from explorer.exe.",
            -1,
            &empty_rc,
            DT_LEFT | DT_WORDBREAK
        );
        return;
    }

    int card_w = 340;
    int card_h = 96;
    int gap = 16;
    int cols = (client.right - 40 + gap) / (card_w + gap);
    if (cols < 1) cols = 1;

    HPEN border_pen = CreatePen(PS_SOLID, 1, RGB(42, 48, 60));
    HPEN old_pen = (HPEN)SelectObject(hdc, border_pen);
    HBRUSH old_brush = (HBRUSH)SelectObject(hdc, app->brush_card);

    for (size_t i = 0; i < app->bookmark_count; ++i) {
        int col = (int)(i % (size_t)cols);
        int row = (int)(i / (size_t)cols);
        int x = 20 + col * (card_w + gap);
        int y = y_start + 42 + row * (card_h + gap) - app->scroll_y;
        if (y + card_h < 60 || y > client.bottom - 30) {
            continue;
        }
        Rectangle(hdc, x, y, x + card_w, y + card_h);

        wchar_t wname[DM_MAX_NAME];
        wchar_t wpath[DM_MAX_PATH];
        utf8_to_wide(app->bookmarks[i].display_name, wname, DM_MAX_NAME);
        utf8_to_wide(app->bookmarks[i].folder_path, wpath, DM_MAX_PATH);

        SelectObject(hdc, app->font_title);
        SetTextColor(hdc, RGB(248, 250, 252));
        RECT nr = { x + 14, y + 12, x + card_w - 70, y + 36 };
        DrawTextW(hdc, wname, -1, &nr, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);

        SelectObject(hdc, app->font_mono);
        SetTextColor(hdc, RGB(148, 163, 184));
        RECT pr = { x + 14, y + 38, x + card_w - 14, y + 58 };
        DrawTextW(hdc, wpath, -1, &pr, DT_LEFT | DT_SINGLELINE | DT_PATH_ELLIPSIS);

        wchar_t meta[64];
        _snwprintf(meta, 64, L"%d media items  (click to open)", app->bookmarks[i].media_count);
        SetTextColor(hdc, RGB(96, 165, 250));
        RECT mr = { x + 14, y + 64, x + card_w - 80, y + 84 };
        DrawTextW(hdc, meta, -1, &mr, DT_LEFT | DT_SINGLELINE);

        SelectObject(hdc, app->font_ui);
        SetTextColor(hdc, RGB(248, 113, 113));
        RECT ur = { x + card_w - 64, y + 12, x + card_w - 12, y + 32 };
        DrawTextW(hdc, L"Unpin", -1, &ur, DT_RIGHT | DT_SINGLELINE);
    }

    SelectObject(hdc, old_brush);
    SelectObject(hdc, old_pen);
    DeleteObject(border_pen);
}

static void paint_folder_view(HDC hdc, DmAppState *app, RECT client) {
    int split_x = client.right - 400;
    if (split_x < 340) split_x = client.right / 2;

    HPEN border_pen = CreatePen(PS_SOLID, 1, RGB(42, 48, 60));
    HPEN accent_pen = CreatePen(PS_SOLID, 2, RGB(59, 130, 246));

    /* Left Grid */
    EnterCriticalSection(&app->media_lock);
    int card_w = 180;
    int card_h = 172;
    int gap = 14;
    int cols = (split_x - 32 + gap) / (card_w + gap);
    if (cols < 1) cols = 1;

    for (size_t i = 0; i < app->entry_count; ++i) {
        int col = (int)(i % (size_t)cols);
        int row = (int)(i / (size_t)cols);
        int x = 18 + col * (card_w + gap);
        int y = 72 + row * (card_h + gap) - app->scroll_y;
        if (y + card_h < 60 || y > client.bottom - 30) {
            continue;
        }

        bool is_sel = ((int)i == app->selected_index);
        SelectObject(hdc, is_sel ? accent_pen : border_pen);
        SelectObject(hdc, app->brush_card);
        Rectangle(hdc, x, y, x + card_w, y + card_h);

        RECT thumb_box = { x + 8, y + 8, x + card_w - 8, y + card_h - 46 };
        if (app->entries[i].thumb_ready && app->entries[i].thumb_bgra) {
            blit_bgra_fit(hdc, app->entries[i].thumb_bgra, app->entries[i].thumb_width, app->entries[i].thumb_height, thumb_box);
        } else {
            SelectObject(hdc, app->font_mono);
            SetTextColor(hdc, RGB(100, 116, 139));
            DrawTextW(hdc, L"Decoding...", -1, &thumb_box, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }

        wchar_t wname[DM_MAX_NAME];
        utf8_to_wide(app->entries[i].file_name, wname, DM_MAX_NAME);
        SelectObject(hdc, app->font_ui);
        SetTextColor(hdc, RGB(241, 245, 249));
        RECT fr = { x + 8, y + card_h - 40, x + card_w - 8, y + card_h - 22 };
        DrawTextW(hdc, wname, -1, &fr, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);

        wchar_t kind_w[64];
        utf8_to_wide(dm_media_kind_label(app->entries[i].kind), kind_w, 32);
        if (app->entries[i].live_updated) {
            wcsncat(kind_w, L"  ·  UPDATED", 63 - wcslen(kind_w));
            SetTextColor(hdc, RGB(52, 211, 153));
        } else {
            SetTextColor(hdc, RGB(148, 163, 184));
        }
        SelectObject(hdc, app->font_mono);
        RECT kr = { x + 8, y + card_h - 22, x + card_w - 8, y + card_h - 6 };
        DrawTextW(hdc, kind_w, -1, &kr, DT_LEFT | DT_SINGLELINE);
    }
    LeaveCriticalSection(&app->media_lock);

    /* Right Inspector Panel */
    RECT insp = { split_x + 8, 70, client.right - 16, client.bottom - 34 };
    SelectObject(hdc, border_pen);
    SelectObject(hdc, app->brush_card);
    Rectangle(hdc, insp.left, insp.top, insp.right, insp.bottom);

    RECT stage = { insp.left + 12, insp.top + 12, insp.right - 12, insp.bottom - 110 };
    if (app->preview_media.frame_count > 0 && app->preview_frame_idx < app->preview_media.frame_count) {
        const DmFrame *f = &app->preview_media.frames[app->preview_frame_idx];
        blit_bgra_fit(hdc, f->bgra, f->width, f->height, stage);

        wchar_t info[256];
        wchar_t wcodec[64];
        utf8_to_wide(app->preview_media.codec_label, wcodec, 64);
        _snwprintf(
            info,
            256,
            L"%dx%d  |  Codec: %ls  |  Frame %zu/%zu",
            app->preview_media.source_width,
            app->preview_media.source_height,
            wcodec,
            app->preview_frame_idx + 1,
            app->preview_media.frame_count
        );
        SelectObject(hdc, app->font_mono);
        SetTextColor(hdc, RGB(203, 213, 225));
        RECT ir = { insp.left + 14, insp.bottom - 94, insp.right - 14, insp.bottom - 66 };
        DrawTextW(hdc, info, -1, &ir, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else {
        SelectObject(hdc, app->font_ui);
        SetTextColor(hdc, RGB(148, 163, 184));
        DrawTextW(hdc, L"Select a media item to preview live frames", -1, &stage, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    DeleteObject(border_pen);
    DeleteObject(accent_pen);
}

static void handle_mouse_click(DmAppState *app, int mx, int my) {
    RECT client;
    GetClientRect(app->hwnd, &client);

    if (app->view_mode == DM_VIEW_HOME) {
        int y_start = 74;
        int card_w = 340;
        int card_h = 96;
        int gap = 16;
        int cols = (client.right - 40 + gap) / (card_w + gap);
        if (cols < 1) cols = 1;

        for (size_t i = 0; i < app->bookmark_count; ++i) {
            int col = (int)(i % (size_t)cols);
            int row = (int)(i / (size_t)cols);
            int x = 20 + col * (card_w + gap);
            int y = y_start + 42 + row * (card_h + gap) - app->scroll_y;
            if (mx >= x && mx <= x + card_w && my >= y && my <= y + card_h) {
                if (mx >= x + card_w - 72 && my <= y + 36) {
                    dm_db_remove_bookmark(app->db, app->bookmarks[i].folder_path);
                    reload_bookmarks(app);
                    InvalidateRect(app->hwnd, NULL, TRUE);
                } else {
                    open_folder(app, app->bookmarks[i].folder_path);
                }
                return;
            }
        }
    } else {
        int split_x = client.right - 400;
        if (split_x < 340) split_x = client.right / 2;
        if (mx < split_x) {
            int card_w = 180;
            int card_h = 172;
            int gap = 14;
            int cols = (split_x - 32 + gap) / (card_w + gap);
            if (cols < 1) cols = 1;

            char selected_path[DM_MAX_PATH] = "";
            EnterCriticalSection(&app->media_lock);
            for (size_t i = 0; i < app->entry_count; ++i) {
                int col = (int)(i % (size_t)cols);
                int row = (int)(i / (size_t)cols);
                int x = 18 + col * (card_w + gap);
                int y = 72 + row * (card_h + gap) - app->scroll_y;
                if (mx >= x && mx <= x + card_w && my >= y && my <= y + card_h) {
                    app->selected_index = (int)i;
                    dm_copy_str(selected_path, sizeof(selected_path), app->entries[i].file_path);
                    break;
                }
            }
            LeaveCriticalSection(&app->media_lock);
            if (selected_path[0]) {
                request_preview_decode(app, selected_path);
                InvalidateRect(app->hwnd, NULL, FALSE);
            }
        }
    }
}

static LRESULT CALLBACK main_wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    DmAppState *app = (DmAppState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
        case WM_CREATE: {
            CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
            app = (DmAppState *)cs->lpCreateParams;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)app);
            app->hwnd = hwnd;

            CreateWindowW(L"BUTTON", L"Bookmarks", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 170, 14, 92, 30, hwnd, (HMENU)ID_BTN_HOME, cs->hInstance, NULL);
            CreateWindowW(L"BUTTON", L"Add Bookmark", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 270, 14, 110, 30, hwnd, (HMENU)ID_BTN_ADD_BOOKMARK, cs->hInstance, NULL);
            CreateWindowW(
                L"BUTTON",
                app->shell_installed ? L"Explorer Menu: ON" : L"Explorer Menu: OFF",
                WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                388,
                14,
                136,
                30,
                hwnd,
                (HMENU)ID_BTN_TOGGLE_SHELL,
                cs->hInstance,
                NULL
            );
            CreateWindowW(L"BUTTON", L"Clear .xcache", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 532, 14, 110, 30, hwnd, (HMENU)ID_BTN_CLEAR_CACHE, cs->hInstance, NULL);
            return 0;
        }

        case WM_COMMAND: {
            int id = LOWORD(wParam);
            if (!app) break;
            if (id == ID_BTN_HOME) {
                dm_watcher_stop(app->watcher);
                app->watcher = NULL;
                InterlockedIncrement(&app->folder_generation);
                app->view_mode = DM_VIEW_HOME;
                app->scroll_y = 0;
                reload_bookmarks(app);
                InvalidateRect(hwnd, NULL, TRUE);
            } else if (id == ID_BTN_ADD_BOOKMARK) {
                char picked[DM_MAX_PATH];
                if (pick_folder_dialog(hwnd, picked, sizeof(picked))) {
                    dm_db_add_bookmark(app->db, picked, NULL);
                    open_folder(app, picked);
                }
            } else if (id == ID_BTN_TOGGLE_SHELL) {
                if (app->shell_installed) {
                    dm_shell_uninstall_context_menu();
                } else {
                    dm_shell_install_context_menu(NULL);
                }
                app->shell_installed = dm_shell_is_context_menu_installed();
                SetDlgItemTextW(
                    hwnd,
                    ID_BTN_TOGGLE_SHELL,
                    app->shell_installed ? L"Explorer Menu: ON" : L"Explorer Menu: OFF"
                );
            } else if (id == ID_BTN_CLEAR_CACHE) {
                int64_t removed = 0;
                dm_db_clear_all_thumbnails(app->db, &removed);
                EnterCriticalSection(&app->media_lock);
                for (size_t i = 0; i < app->entry_count; ++i) {
                    free(app->entries[i].thumb_bgra);
                    app->entries[i].thumb_bgra = NULL;
                    app->entries[i].thumb_ready = false;
                }
                LeaveCriticalSection(&app->media_lock);
                reload_bookmarks(app);
                snprintf(app->status_text, sizeof(app->status_text), "Cleared .xcache (%lld thumbnail files removed)", (long long)removed);
                InvalidateRect(hwnd, NULL, TRUE);
            }
            return 0;
        }

        case WM_COPYDATA: {
            COPYDATASTRUCT *cds = (COPYDATASTRUCT *)lParam;
            if (app && cds && cds->dwData == DM_COPYDATA_BOOKMARK && cds->lpData && cds->cbData > 0) {
                const char *folder = (const char *)cds->lpData;
                dm_db_add_bookmark(app->db, folder, NULL);
                open_folder(app, folder);
                SetForegroundWindow(hwnd);
                return TRUE;
            }
            return FALSE;
        }

        case WM_DM_THUMB_READY: {
            if (app) {
                dm_db_get_cache_stats(app->db, &app->cache_stats);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_DM_PREVIEW_READY: {
            DmDecodedMedia *decoded = (DmDecodedMedia *)wParam;
            char *path_copy = (char *)lParam;
            if (app && decoded) {
                KillTimer(hwnd, ID_TIMER_ANIM);
                dm_decoded_media_free(&app->preview_media);
                app->preview_media = *decoded;
                free(decoded);
                app->preview_frame_idx = 0;
                app->preview_playing = (app->preview_media.frame_count > 1);
                if (path_copy) {
                    dm_copy_str(app->preview_path, sizeof(app->preview_path), path_copy);
                }
                if (app->preview_playing) {
                    UINT delay = (UINT)app->preview_media.frames[0].delay_ms;
                    if (delay < 16) delay = 16;
                    SetTimer(hwnd, ID_TIMER_ANIM, delay, NULL);
                }
                InvalidateRect(hwnd, NULL, FALSE);
            } else {
                if (decoded) {
                    dm_decoded_media_free(decoded);
                    free(decoded);
                }
            }
            free(path_copy);
            return 0;
        }

        case WM_DM_FILE_CHANGED: {
            bool is_removal = (wParam != 0);
            char *changed_path = (char *)lParam;
            if (app && changed_path) {
                dm_db_invalidate_thumbnail(app->db, changed_path);
                if (!is_removal) {
                    EnterCriticalSection(&app->media_lock);
                    for (size_t i = 0; i < app->entry_count; ++i) {
                        if (dm_strcasecmp_ascii(app->entries[i].file_path, changed_path) == 0) {
                            app->entries[i].thumb_ready = false;
                            app->entries[i].live_updated = true;
                            break;
                        }
                    }
                    LeaveCriticalSection(&app->media_lock);

                    if (dm_strcasecmp_ascii(app->preview_path, changed_path) == 0) {
                        request_preview_decode(app, changed_path);
                    }
                    DmThumbTaskArgs *targs = (DmThumbTaskArgs *)calloc(1, sizeof(DmThumbTaskArgs));
                    if (targs) {
                        targs->app = app;
                        targs->generation = InterlockedCompareExchange(&app->folder_generation, 0, 0);
                        dm_copy_str(targs->folder_path, sizeof(targs->folder_path), app->active_folder);
                        InterlockedIncrement(&app->active_workers);
                        HANDLE th = CreateThread(NULL, 0, thumb_worker_proc, targs, 0, NULL);
                        if (th) {
                            CloseHandle(th);
                        } else {
                            InterlockedDecrement(&app->active_workers);
                            free(targs);
                        }
                    }
                } else {
                    open_folder(app, app->active_folder);
                }
                InvalidateRect(hwnd, NULL, FALSE);
            }
            free(changed_path);
            return 0;
        }

        case WM_TIMER: {
            if (app && wParam == ID_TIMER_ANIM && app->preview_playing && app->preview_media.frame_count > 1) {
                app->preview_frame_idx = (app->preview_frame_idx + 1) % app->preview_media.frame_count;
                UINT next_delay = (UINT)app->preview_media.frames[app->preview_frame_idx].delay_ms;
                if (next_delay < 16) next_delay = 16;
                SetTimer(hwnd, ID_TIMER_ANIM, next_delay, NULL);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_MOUSEWHEEL: {
            if (app) {
                int delta = GET_WHEEL_DELTA_WPARAM(wParam);
                app->scroll_y -= (delta / 3);
                if (app->scroll_y < 0) app->scroll_y = 0;
                InvalidateRect(hwnd, NULL, TRUE);
            }
            return 0;
        }

        case WM_LBUTTONDOWN: {
            if (app) {
                int mx = (int)(short)LOWORD(lParam);
                int my = (int)(short)HIWORD(lParam);
                handle_mouse_click(app, mx, my);
            }
            return 0;
        }

        case WM_PAINT: {
            if (!app) break;
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT client;
            GetClientRect(hwnd, &client);

            FillRect(hdc, &client, app->brush_bg);
            draw_header(hdc, app, client.right);

            if (app->view_mode == DM_VIEW_HOME) {
                paint_home_view(hdc, app, client);
            } else {
                paint_folder_view(hdc, app, client);
            }

            /* Status footer */
            RECT foot = { 0, client.bottom - 26, client.right, client.bottom };
            FillRect(hdc, &foot, app->brush_card);
            SelectObject(hdc, app->font_mono);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(148, 163, 184));
            wchar_t st_w[256];
            utf8_to_wide(app->status_text, st_w, 256);
            RECT strc = { 16, client.bottom - 24, client.right - 16, client.bottom - 2 };
            DrawTextW(hdc, st_w, -1, &strc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_DESTROY: {
            if (app) {
                KillTimer(hwnd, ID_TIMER_ANIM);
                dm_watcher_stop(app->watcher);
                app->watcher = NULL;
                InterlockedIncrement(&app->folder_generation);
            }
            PostQuitMessage(0);
            return 0;
        }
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

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    InitCommonControls();

    char xcache_root[DM_MAX_PATH];
    if (!dm_resolve_xcache_root(xcache_root, sizeof(xcache_root))) {
        return 1;
    }

    DmDatabase *db = NULL;
    if (!dm_db_open(xcache_root, &db)) {
        return 1;
    }

    if (clear_cache) {
        dm_db_clear_all_thumbnails(db, NULL);
        dm_db_close(db);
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
            return 0;
        }
    }

    DmAppState app;
    memset(&app, 0, sizeof(app));
    app.db = db;
    app.selected_index = -1;
    app.view_mode = DM_VIEW_HOME;
    app.shell_installed = dm_shell_is_context_menu_installed();
    InitializeCriticalSection(&app.media_lock);

    app.font_ui = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    app.font_title = CreateFontW(-16, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    app.font_mono = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");
    app.brush_bg = CreateSolidBrush(RGB(17, 19, 24));
    app.brush_card = CreateSolidBrush(RGB(25, 28, 36));
    app.brush_accent = CreateSolidBrush(RGB(59, 130, 246));

    reload_bookmarks(&app);
    snprintf(app.status_text, sizeof(app.status_text), "Ready  |  .xcache at %s", dm_db_xcache_root(db));

    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = main_wnd_proc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = app.brush_bg;
    wc.lpszClassName = DM_WND_CLASS;
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(
        0,
        DM_WND_CLASS,
        L"Dynamic Media",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        1200,
        780,
        NULL,
        NULL,
        hInstance,
        &app
    );

    if (!hwnd) {
        dm_db_close(db);
        return 1;
    }

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    if (bookmark_arg && *bookmark_arg) {
        open_folder(&app, bookmark_arg);
    }

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    InterlockedIncrement(&app.folder_generation);
    for (int wait_step = 0; wait_step < 300; ++wait_step) {
        if (InterlockedCompareExchange(&app.active_workers, 0, 0) <= 0) {
            break;
        }
        Sleep(10);
    }

    free_entries(&app);
    dm_decoded_media_free(&app.preview_media);
    dm_db_free_bookmarks(app.bookmarks);
    dm_db_close(db);
    DeleteObject(app.font_ui);
    DeleteObject(app.font_title);
    DeleteObject(app.font_mono);
    DeleteObject(app.brush_bg);
    DeleteObject(app.brush_card);
    DeleteObject(app.brush_accent);
    DeleteCriticalSection(&app.media_lock);
    CoUninitialize();
    return (int)msg.wParam;
}

#else

int main(int argc, char **argv) {
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--self-check") == 0) {
            return 0;
        }
    }
    printf("Dynamic Media native GUI targets Windows x64.\n");
    return 0;
}

#endif
