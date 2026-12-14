#include "dm_bone_presenter.h"

#include "dm_model_anim.h"
#include "dm_paths.h"
#include "dm_theme.h"
#include "dm_ui_layout.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include <windowsx.h>

#define DM_BP_TIMER_PLAY 0xB04Eu
#define DM_BP_SPEED_COUNT 4

static const float g_bp_speeds[DM_BP_SPEED_COUNT] = { 0.25f, 0.5f, 1.0f, 2.0f };

static void bp_utf8_to_wide(const char *src, wchar_t *dst, size_t dst_chars) {
    if (!dst || dst_chars == 0) return;
    dst[0] = L'\0';
    if (!src || !*src) return;
    MultiByteToWideChar(CP_UTF8, 0, src, -1, dst, (int)dst_chars);
    dst[dst_chars - 1] = L'\0';
}

static void bp_wide_to_utf8(const wchar_t *src, char *dst, size_t dst_cap) {
    if (!dst || dst_cap == 0) return;
    dst[0] = '\0';
    if (!src || !*src) return;
    WideCharToMultiByte(CP_UTF8, 0, src, -1, dst, (int)dst_cap, NULL, NULL);
    dst[dst_cap - 1] = '\0';
}

static void bp_url_encode(const char *src, char *dst, size_t cap) {
    if (!dst || cap == 0) return;
    size_t pos = 0;
    static const char hex[] = "0123456789ABCDEF";
    for (size_t i = 0; src && src[i] && pos + 4 < cap; ++i) {
        unsigned char c = (unsigned char)src[i];
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~' || c == '/') {
            dst[pos++] = (char)c;
        } else if (c == '\\') {
            dst[pos++] = '/';
        } else {
            dst[pos++] = '%';
            dst[pos++] = hex[(c >> 4) & 0x0F];
            dst[pos++] = hex[c & 0x0F];
        }
    }
    dst[pos] = '\0';
}

static void bp_file_uri_encode(const char *src, char *dst, size_t cap) {
    if (!dst || cap == 0) return;
    size_t pos = 0;
    static const char hex[] = "0123456789ABCDEF";
    for (size_t i = 0; src && src[i] && pos + 4 < cap; ++i) {
        unsigned char c = (unsigned char)src[i];
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~' || c == '/' ||
            (c == ':' && i == 1)) {
            dst[pos++] = (char)c;
        } else if (c == '\\') {
            dst[pos++] = '/';
        } else {
            dst[pos++] = '%';
            dst[pos++] = hex[(c >> 4) & 0x0F];
            dst[pos++] = hex[c & 0x0F];
        }
    }
    dst[pos] = '\0';
}

bool dm_probe_webview2_evergreen(char *out_ver, size_t ver_cap) {
    if (out_ver && ver_cap > 0) out_ver[0] = '\0';
    static const wchar_t *kSubkeys[2] = {
        L"SOFTWARE\\Microsoft\\EdgeUpdate\\Clients\\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}",
        L"SOFTWARE\\WOW6432Node\\Microsoft\\EdgeUpdate\\Clients\\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}"
    };
    HKEY roots[2] = { HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER };
    for (int ri = 0; ri < 2; ++ri) {
        for (int ki = 0; ki < 2; ++ki) {
            HKEY hkey = NULL;
            if (RegOpenKeyExW(roots[ri], kSubkeys[ki], 0, KEY_READ, &hkey) == ERROR_SUCCESS) {
                wchar_t wver[128] = L"";
                DWORD cb = sizeof(wver);
                DWORD type = 0;
                LONG qr = RegQueryValueExW(hkey, L"pv", NULL, &type, (LPBYTE)wver, &cb);
                RegCloseKey(hkey);
                if (qr == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ) &&
                    wver[0] != L'\0' && wcscmp(wver, L"0.0.0.0") != 0) {
                    if (out_ver && ver_cap > 0) bp_wide_to_utf8(wver, out_ver, ver_cap);
                    return true;
                }
            }
        }
    }
    return false;
}

static bool bp_file_exists(const char *path) {
    if (!path || !*path) return false;
    FILE *fp = dm_fopen_utf8(path, "rb");
    if (!fp) return false;
    fclose(fp);
    return true;
}

bool dm_resolve_offline_viewer_html(char *out_path, size_t out_cap) {
    if (!out_path || out_cap == 0) return false;
    out_path[0] = '\0';
    wchar_t wexe[DM_MAX_PATH] = L"";
    if (GetModuleFileNameW(NULL, wexe, DM_MAX_PATH) > 0) {
        wchar_t *slash = wcsrchr(wexe, L'\\');
        if (slash) *slash = L'\0';
        char exe_dir[DM_MAX_PATH] = "";
        bp_wide_to_utf8(wexe, exe_dir, sizeof(exe_dir));

        char cand[DM_MAX_PATH] = "";
        if (dm_path_join(exe_dir, "resources\\viewer\\index.html", cand, sizeof(cand)) &&
            bp_file_exists(cand)) {
            dm_copy_str(out_path, out_cap, cand);
            return true;
        }
        char parent[DM_MAX_PATH] = "";
        if (dm_path_parent(exe_dir, parent, sizeof(parent)) &&
            dm_path_join(parent, "resources\\viewer\\index.html", cand, sizeof(cand)) &&
            bp_file_exists(cand)) {
            dm_copy_str(out_path, out_cap, cand);
            return true;
        }
    }
    if (bp_file_exists("resources\\viewer\\index.html")) {
        wchar_t wfull[DM_MAX_PATH] = L"";
        DWORD n = GetFullPathNameW(L"resources\\viewer\\index.html", DM_MAX_PATH, wfull, NULL);
        if (n > 0 && n < DM_MAX_PATH) {
            bp_wide_to_utf8(wfull, out_path, out_cap);
            return out_path[0] != '\0';
        }
        dm_copy_str(out_path, out_cap, "resources\\viewer\\index.html");
        return true;
    }
    return false;
}

static bool bp_find_msedge_exe(char *out_path, size_t out_cap) {
    if (!out_path || out_cap == 0) return false;
    out_path[0] = '\0';
    HKEY hkey = NULL;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
                      L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\msedge.exe",
                      0, KEY_READ, &hkey) == ERROR_SUCCESS) {
        wchar_t wpath[DM_MAX_PATH] = L"";
        DWORD cb = sizeof(wpath);
        DWORD type = 0;
        LONG qr = RegQueryValueExW(hkey, NULL, NULL, &type, (LPBYTE)wpath, &cb);
        RegCloseKey(hkey);
        if (qr == ERROR_SUCCESS && wpath[0]) {
            bp_wide_to_utf8(wpath, out_path, out_cap);
            if (bp_file_exists(out_path)) return true;
        }
    }
    static const char *kEdgeFallbacks[2] = {
        "C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe",
        "C:\\Program Files\\Microsoft\\Edge\\Application\\msedge.exe"
    };
    for (int i = 0; i < 2; ++i) {
        if (bp_file_exists(kEdgeFallbacks[i])) {
            dm_copy_str(out_path, out_cap, kEdgeFallbacks[i]);
            return true;
        }
    }
    return false;
}

typedef struct DmBonePresenterState {
    DmBonePresenterHost host;
    HWND hwnd;
    bool closed;
    bool active_window;

    DmSettings settings;
    DmThemePalette pal;
    DmThemeGdiCache gdi;
    UINT dpi;

    DmModelSkeletonInfo skel;
    DmModelPoseEval pose;
    bool has_pose;
    char pose_err[256];

    int32_t active_clip;
    int64_t time_ms;
    bool playing;
    bool loop_enabled;
    int32_t speed_idx;
    uint64_t last_tick_ms;

    float yaw_rad;
    float pitch_rad;
    float zoom;
    float pan_x;
    float pan_y;

    bool dragging_orbit;
    bool dragging_pan;
    bool dragging_scrub;
    int drag_last_x;
    int drag_last_y;

    uint8_t *render_bgra;
    int32_t render_px;
    bool render_dirty;

    HDC back_dc;
    HBITMAP back_bmp;
    int back_w;
    int back_h;

    DmRect header_rect;
    DmRect canvas_rect;
    DmRect scrub_track_rect;
    DmRect btn_play_rect;
    DmRect btn_loop_rect;
    DmRect btn_speed_rect;
    DmRect btn_clip_rect;
    DmRect btn_reset_rect;
    DmRect btn_bake_rect;
    DmRect btn_close_rect;
    DmRect status_rect;

    char status_msg[256];
} DmBonePresenterState;

static DmRect bp_rect(int32_t l, int32_t t, int32_t r, int32_t b) {
    DmRect rc = { l, t, r, b };
    return rc;
}

static RECT bp_win_rect(DmRect r) {
    RECT wr = { r.left, r.top, r.right, r.bottom };
    return wr;
}

static void bp_fill(HDC hdc, DmRect r, COLORREF c) {
    if (r.right <= r.left || r.bottom <= r.top) return;
    HBRUSH br = CreateSolidBrush(c);
    RECT wr = bp_win_rect(r);
    FillRect(hdc, &wr, br);
    DeleteObject(br);
}

static void bp_frame(HDC hdc, DmRect r, COLORREF c) {
    if (r.right <= r.left || r.bottom <= r.top) return;
    HBRUSH br = CreateSolidBrush(c);
    RECT wr = bp_win_rect(r);
    FrameRect(hdc, &wr, br);
    DeleteObject(br);
}

static void bp_draw_button(
    HDC hdc,
    const DmBonePresenterState *st,
    DmRect r,
    const wchar_t *label,
    bool accent,
    bool enabled
) {
    if (r.right <= r.left || r.bottom <= r.top) return;
    uint32_t bg = accent
        ? dm_theme_blend_rgb(st->pal.surface_2, st->pal.accent, 28)
        : st->pal.surface_2;
    uint32_t bd = accent ? st->pal.accent : st->pal.border;
    if (!enabled) {
        bg = st->pal.surface_1;
        bd = st->pal.border;
    }
    bp_fill(hdc, r, (COLORREF)dm_rgb_to_colorref(bg));
    bp_frame(hdc, r, (COLORREF)dm_rgb_to_colorref(bd));
    SelectObject(hdc, st->gdi.font_small);
    SetTextColor(hdc, (COLORREF)dm_rgb_to_colorref(enabled ? st->pal.text_primary : st->pal.text_disabled));
    RECT wr = bp_win_rect(r);
    DrawTextW(hdc, label, -1, &wr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

static void bp_ensure_backbuffer(DmBonePresenterState *st, int w, int h) {
    if (!st || w <= 0 || h <= 0) return;
    if (st->back_dc && st->back_w == w && st->back_h == h) return;
    if (st->back_dc) {
        DeleteDC(st->back_dc);
        st->back_dc = NULL;
    }
    if (st->back_bmp) {
        DeleteObject(st->back_bmp);
        st->back_bmp = NULL;
    }
    HDC hdc = GetDC(st->hwnd);
    if (hdc) {
        st->back_dc = CreateCompatibleDC(hdc);
        st->back_bmp = CreateCompatibleBitmap(hdc, w, h);
        if (st->back_dc && st->back_bmp) {
            SelectObject(st->back_dc, st->back_bmp);
            st->back_w = w;
            st->back_h = h;
        }
        ReleaseDC(st->hwnd, hdc);
    }
}

static void bp_compute_layout(DmBonePresenterState *st, int w, int h) {
    int pad = dm_ui_scale_px(12, (int32_t)st->dpi, st->settings.ui_scale_pct);
    int hdr_h = dm_ui_scale_px(42, (int32_t)st->dpi, st->settings.ui_scale_pct);
    int bar_h = dm_ui_scale_px(32, (int32_t)st->dpi, st->settings.ui_scale_pct);
    int scrub_h = dm_ui_scale_px(22, (int32_t)st->dpi, st->settings.ui_scale_pct);
    int stat_h = dm_ui_scale_px(24, (int32_t)st->dpi, st->settings.ui_scale_pct);

    st->header_rect = bp_rect(pad, pad, w - pad, pad + hdr_h);
    int footer_top = h - pad - stat_h - bar_h - scrub_h - 14;
    if (footer_top < st->header_rect.bottom + 120) footer_top = st->header_rect.bottom + 120;

    st->canvas_rect = bp_rect(pad, st->header_rect.bottom + 8, w - pad, footer_top);
    st->scrub_track_rect = bp_rect(pad, footer_top + 8, w - pad, footer_top + 8 + scrub_h);

    int btn_top = st->scrub_track_rect.bottom + 6;
    int bx = pad;
    int gap = dm_ui_scale_px(6, (int32_t)st->dpi, st->settings.ui_scale_pct);
    int w_play = dm_ui_scale_px(76, (int32_t)st->dpi, st->settings.ui_scale_pct);
    int w_loop = dm_ui_scale_px(72, (int32_t)st->dpi, st->settings.ui_scale_pct);
    int w_spd = dm_ui_scale_px(76, (int32_t)st->dpi, st->settings.ui_scale_pct);
    int w_clip = dm_ui_scale_px(176, (int32_t)st->dpi, st->settings.ui_scale_pct);
    int w_rst = dm_ui_scale_px(82, (int32_t)st->dpi, st->settings.ui_scale_pct);
    int w_bake = dm_ui_scale_px(110, (int32_t)st->dpi, st->settings.ui_scale_pct);
    int w_cls = dm_ui_scale_px(74, (int32_t)st->dpi, st->settings.ui_scale_pct);

    st->btn_play_rect = bp_rect(bx, btn_top, bx + w_play, btn_top + bar_h); bx += w_play + gap;
    st->btn_loop_rect = bp_rect(bx, btn_top, bx + w_loop, btn_top + bar_h); bx += w_loop + gap;
    st->btn_speed_rect = bp_rect(bx, btn_top, bx + w_spd, btn_top + bar_h); bx += w_spd + gap;
    st->btn_clip_rect = (st->skel.clip_count > 1)
        ? bp_rect(bx, btn_top, bx + w_clip, btn_top + bar_h)
        : bp_rect(0, 0, 0, 0);
    if (st->skel.clip_count > 1) bx += w_clip + gap;

    st->btn_close_rect = bp_rect(w - pad - w_cls, btn_top, w - pad, btn_top + bar_h);
    st->btn_bake_rect = bp_rect(st->btn_close_rect.left - gap - w_bake, btn_top,
                                st->btn_close_rect.left - gap, btn_top + bar_h);
    st->btn_reset_rect = bp_rect(st->btn_bake_rect.left - gap - w_rst, btn_top,
                                 st->btn_bake_rect.left - gap, btn_top + bar_h);

    st->status_rect = bp_rect(pad, btn_top + bar_h + 6, w - pad, h - pad);
}

static void bp_refresh_pose(DmBonePresenterState *st) {
    if (!st) return;
    int32_t eval_clip = (st->skel.clip_count > 0 && st->active_clip >= 0 &&
                         (uint32_t)st->active_clip < st->skel.clip_count)
        ? st->active_clip
        : -1;
    st->pose_err[0] = '\0';
    st->has_pose = dm_model_anim_evaluate_pose(
        st->host.model_path,
        eval_clip,
        st->time_ms,
        &st->pose,
        st->pose_err,
        sizeof(st->pose_err));
    if (!st->has_pose && eval_clip >= 0) {
        st->has_pose = dm_model_anim_evaluate_pose(
            st->host.model_path, -1, 0, &st->pose, st->pose_err, sizeof(st->pose_err));
    }
    st->render_dirty = true;
}

static void bp_ensure_render_frame(DmBonePresenterState *st) {
    if (!st || !st->render_dirty) return;
    st->render_dirty = false;
    free(st->render_bgra);
    st->render_bgra = NULL;
    int cw = st->canvas_rect.right - st->canvas_rect.left;
    int ch = st->canvas_rect.bottom - st->canvas_rect.top;
    int px = cw < ch ? cw : ch;
    if (px < 256) px = 256;
    if (px > 720) px = 720;
    st->render_px = px;
    if (st->has_pose) {
        dm_model_anim_rasterize_pose(
            &st->pose,
            px,
            (int32_t)st->settings.models_bg_style,
            st->yaw_rad,
            st->pitch_rad,
            st->zoom,
            st->pan_x,
            st->pan_y,
            &st->render_bgra);
    }
}

static void bp_paint(HDC hdc, DmBonePresenterState *st) {
    RECT client;
    GetClientRect(st->hwnd, &client);
    int w = client.right - client.left;
    int h = client.bottom - client.top;
    if (w <= 0 || h <= 0) return;

    bp_ensure_backbuffer(st, w, h);
    bp_compute_layout(st, w, h);
    bp_ensure_render_frame(st);

    HDC bdc = st->back_dc ? st->back_dc : hdc;
    DmRect full = bp_rect(0, 0, w, h);
    bp_fill(bdc, full, (COLORREF)dm_rgb_to_colorref(st->pal.window_bg));
    SetBkMode(bdc, TRANSPARENT);

    /* Header */
    bp_fill(bdc, st->header_rect, (COLORREF)dm_rgb_to_colorref(st->pal.surface_1));
    bp_frame(bdc, st->header_rect, (COLORREF)dm_rgb_to_colorref(st->pal.border));
    char fname[DM_MAX_NAME] = "";
    dm_path_basename(st->host.model_path, fname, sizeof(fname));
    char cap_line[160] = "";
    dm_model_format_capability_summary(
        st->skel.has_mesh, st->skel.has_skeleton, st->skel.bone_count, st->skel.clip_count,
        cap_line, sizeof(cap_line));
    wchar_t whdr[320];
    wchar_t wname[DM_MAX_NAME], wcap[160];
    bp_utf8_to_wide(fname, wname, DM_MAX_NAME);
    bp_utf8_to_wide(cap_line, wcap, 160);
    _snwprintf(whdr, 320, L"Bone Presenter — %ls   |   %ls", wname, wcap);
    RECT hrc = bp_win_rect(st->header_rect);
    hrc.left += 12;
    hrc.right -= 12;
    SelectObject(bdc, st->gdi.font_ui_bold ? st->gdi.font_ui_bold : st->gdi.font_ui);
    SetTextColor(bdc, (COLORREF)dm_rgb_to_colorref(st->pal.text_primary));
    DrawTextW(bdc, whdr, -1, &hrc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    /* Canvas */
    bp_fill(bdc, st->canvas_rect, (COLORREF)dm_rgb_to_colorref(st->pal.surface_1));
    bp_frame(bdc, st->canvas_rect, (COLORREF)dm_rgb_to_colorref(st->pal.border));
    if (st->render_bgra && st->render_px > 0) {
        int cw = st->canvas_rect.right - st->canvas_rect.left - 4;
        int ch = st->canvas_rect.bottom - st->canvas_rect.top - 4;
        int side = cw < ch ? cw : ch;
        if (side > 8) {
            int dx = st->canvas_rect.left + 2 + (cw - side) / 2;
            int dy = st->canvas_rect.top + 2 + (ch - side) / 2;
            BITMAPINFO bmi;
            memset(&bmi, 0, sizeof(bmi));
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = st->render_px;
            bmi.bmiHeader.biHeight = -st->render_px;
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biCompression = BI_RGB;
            SetStretchBltMode(bdc, HALFTONE);
            StretchDIBits(bdc, dx, dy, side, side,
                          0, 0, st->render_px, st->render_px,
                          st->render_bgra, &bmi, DIB_RGB_COLORS, SRCCOPY);
        }
    } else {
        wchar_t werr[280];
        bp_utf8_to_wide(st->pose_err[0] ? st->pose_err : st->skel.error_reason, werr, 280);
        if (!werr[0]) wcscpy(werr, L"No skeleton joints available in this asset.");
        RECT crc = bp_win_rect(st->canvas_rect);
        SelectObject(bdc, st->gdi.font_ui);
        SetTextColor(bdc, (COLORREF)dm_rgb_to_colorref(st->pal.text_muted));
        DrawTextW(bdc, werr, -1, &crc, DT_CENTER | DT_VCENTER | DT_WORDBREAK);
    }

    /* Timeline scrubber */
    int64_t clip_dur = 0;
    const char *clip_name = "Rest Pose";
    if (st->skel.clip_count > 0 && st->active_clip >= 0 && (uint32_t)st->active_clip < st->skel.clip_count) {
        clip_dur = st->skel.clips[st->active_clip].duration_ms;
        clip_name = st->skel.clips[st->active_clip].name;
    }
    bp_fill(bdc, st->scrub_track_rect, (COLORREF)dm_rgb_to_colorref(st->pal.surface_2));
    bp_frame(bdc, st->scrub_track_rect, (COLORREF)dm_rgb_to_colorref(st->pal.border));
    if (clip_dur > 0) {
        double frac = (double)st->time_ms / (double)clip_dur;
        if (frac < 0.0) frac = 0.0;
        if (frac > 1.0) frac = 1.0;
        int tw = st->scrub_track_rect.right - st->scrub_track_rect.left - 4;
        int fw = (int)(frac * (double)tw);
        if (fw > 0) {
            DmRect fill = bp_rect(st->scrub_track_rect.left + 2, st->scrub_track_rect.top + 2,
                                  st->scrub_track_rect.left + 2 + fw, st->scrub_track_rect.bottom - 2);
            bp_fill(bdc, fill, (COLORREF)dm_rgb_to_colorref(dm_theme_blend_rgb(st->pal.surface_2, st->pal.accent, 65)));
        }
    }
    wchar_t wscrub[160], wclip_n[96];
    bp_utf8_to_wide(clip_name, wclip_n, 96);
    _snwprintf(wscrub, 160, L"%ls   |   %lld / %lld ms", wclip_n, (long long)st->time_ms, (long long)clip_dur);
    RECT src = bp_win_rect(st->scrub_track_rect);
    SelectObject(bdc, st->gdi.font_small);
    SetTextColor(bdc, (COLORREF)dm_rgb_to_colorref(st->pal.text_primary));
    DrawTextW(bdc, wscrub, -1, &src, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    /* Controls */
    bool has_clips = st->skel.clip_count > 0;
    bp_draw_button(bdc, st, st->btn_play_rect, st->playing ? L"Pause" : L"Play", st->playing, has_clips);
    bp_draw_button(bdc, st, st->btn_loop_rect, st->loop_enabled ? L"Loop: On" : L"Loop: Off", st->loop_enabled, has_clips);
    wchar_t wspd[32];
    _snwprintf(wspd, 32, L"%.2gx", (double)g_bp_speeds[st->speed_idx]);
    bp_draw_button(bdc, st, st->btn_speed_rect, wspd, false, has_clips);
    if (st->skel.clip_count > 1) {
        wchar_t wcl[120];
        _snwprintf(wcl, 120, L"Clip %d/%u: %ls", st->active_clip + 1, st->skel.clip_count, wclip_n);
        bp_draw_button(bdc, st, st->btn_clip_rect, wcl, false, true);
    }
    bp_draw_button(bdc, st, st->btn_reset_rect, L"Fit / Reset", false, true);
    bp_draw_button(bdc, st, st->btn_bake_rect, L"Bake Pose .xpng", true, st->has_pose);
    bp_draw_button(bdc, st, st->btn_close_rect, L"Close", false, true);

    /* Status strip */
    RECT strc = bp_win_rect(st->status_rect);
    wchar_t wstat[280];
    bp_utf8_to_wide(
        st->status_msg[0] ? st->status_msg
                          : "Left-drag: Orbit  |  Right-drag: Pan  |  Wheel: Zoom  |  Space: Play/Pause  |  Esc: Close",
        wstat, 280);
    SelectObject(bdc, st->gdi.font_small);
    SetTextColor(bdc, (COLORREF)dm_rgb_to_colorref(st->pal.text_secondary));
    DrawTextW(bdc, wstat, -1, &strc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    if (st->back_dc) {
        BitBlt(hdc, 0, 0, w, h, st->back_dc, 0, 0, SRCCOPY);
    }
}

static void bp_scrub_at_x(DmBonePresenterState *st, int mx) {
    if (!st || st->skel.clip_count == 0 || st->active_clip < 0 || (uint32_t)st->active_clip >= st->skel.clip_count) return;
    int64_t dur = st->skel.clips[st->active_clip].duration_ms;
    if (dur <= 0) return;
    int left = st->scrub_track_rect.left + 2;
    int width = st->scrub_track_rect.right - st->scrub_track_rect.left - 4;
    if (width <= 1) return;
    double t = (double)(mx - left) / (double)width;
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;
    st->time_ms = (int64_t)(t * (double)dur + 0.5);
    bp_refresh_pose(st);
    InvalidateRect(st->hwnd, NULL, FALSE);
}

static void bp_toggle_play(DmBonePresenterState *st) {
    if (!st || st->skel.clip_count == 0) return;
    st->playing = !st->playing;
    if (st->playing) {
        st->last_tick_ms = GetTickCount64();
        SetTimer(st->hwnd, DM_BP_TIMER_PLAY, 33, NULL);
    } else {
        KillTimer(st->hwnd, DM_BP_TIMER_PLAY);
    }
    InvalidateRect(st->hwnd, NULL, FALSE);
}

static void bp_show_clip_menu(DmBonePresenterState *st) {
    if (!st || st->skel.clip_count <= 1) return;
    HMENU m = CreatePopupMenu();
    for (uint32_t i = 0; i < st->skel.clip_count && i < 64u; ++i) {
        wchar_t lbl[128], wn[96];
        bp_utf8_to_wide(st->skel.clips[i].name, wn, 96);
        _snwprintf(lbl, 128, L"%u. %ls (%lld ms)", i + 1, wn, (long long)st->skel.clips[i].duration_ms);
        AppendMenuW(m, MF_STRING | ((int32_t)i == st->active_clip ? MF_CHECKED : 0), 9100u + i, lbl);
    }
    POINT pt = { st->btn_clip_rect.left, st->btn_clip_rect.top };
    ClientToScreen(st->hwnd, &pt);
    UINT sel = (UINT)TrackPopupMenu(m, TPM_LEFTALIGN | TPM_BOTTOMALIGN | TPM_RETURNCMD, pt.x, pt.y, 0, st->hwnd, NULL);
    DestroyMenu(m);
    if (sel >= 9100u && (sel - 9100u) < st->skel.clip_count) {
        st->active_clip = (int32_t)(sel - 9100u);
        st->time_ms = 0;
        bp_refresh_pose(st);
        InvalidateRect(st->hwnd, NULL, FALSE);
    }
}

static LRESULT CALLBACK bp_wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    DmBonePresenterState *st = (DmBonePresenterState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
        case WM_CREATE: {
            CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
            st = (DmBonePresenterState *)cs->lpCreateParams;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);
            st->hwnd = hwnd;
            st->dpi = GetDpiForWindow(hwnd);
            if (st->dpi == 0) st->dpi = 96;
            dm_theme_gdi_init(&st->gdi);
            dm_theme_gdi_rebuild(&st->gdi, &st->pal, (int32_t)st->dpi);
            dm_theme_apply_window_chrome(hwnd, &st->settings, &st->pal, true, true, NULL);
            return 0;
        }
        case WM_ACTIVATE: {
            if (st) {
                st->active_window = (LOWORD(wParam) != WA_INACTIVE);
                dm_theme_apply_window_chrome(hwnd, &st->settings, &st->pal, true, st->active_window, NULL);
            }
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_SIZE:
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        case WM_DPICHANGED:
            if (st) {
                st->dpi = HIWORD(wParam);
                if (st->dpi == 0) st->dpi = 96;
                dm_theme_gdi_rebuild(&st->gdi, &st->pal, (int32_t)st->dpi);
                RECT *sug = (RECT *)lParam;
                if (sug) {
                    SetWindowPos(hwnd, NULL, sug->left, sug->top,
                                 sug->right - sug->left, sug->bottom - sug->top,
                                 SWP_NOZORDER | SWP_NOACTIVATE);
                }
                st->render_dirty = true;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        case WM_TIMER:
            if (st && wParam == DM_BP_TIMER_PLAY && st->playing) {
                uint64_t now = GetTickCount64();
                int64_t dt = (int64_t)(now - st->last_tick_ms);
                st->last_tick_ms = now;
                if (dt > 100) dt = 100;
                int64_t dur = (st->skel.clip_count > 0 && st->active_clip >= 0 &&
                               (uint32_t)st->active_clip < st->skel.clip_count)
                    ? st->skel.clips[st->active_clip].duration_ms
                    : 0;
                if (dur > 0) {
                    int64_t adv = (int64_t)((double)dt * (double)g_bp_speeds[st->speed_idx] + 0.5);
                    if (adv < 1) adv = 1;
                    st->time_ms += adv;
                    if (st->time_ms >= dur) {
                        if (st->loop_enabled) {
                            st->time_ms = st->time_ms % dur;
                        } else {
                            st->time_ms = dur;
                            st->playing = false;
                            KillTimer(hwnd, DM_BP_TIMER_PLAY);
                        }
                    }
                    bp_refresh_pose(st);
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            }
            return 0;
        case WM_LBUTTONDOWN:
            if (st) {
                SetFocus(hwnd);
                int mx = GET_X_LPARAM(lParam);
                int my = GET_Y_LPARAM(lParam);
                if (dm_ui_rect_contains(st->btn_close_rect, mx, my)) {
                    DestroyWindow(hwnd);
                    return 0;
                }
                if (dm_ui_rect_contains(st->btn_play_rect, mx, my)) {
                    bp_toggle_play(st);
                    return 0;
                }
                if (dm_ui_rect_contains(st->btn_loop_rect, mx, my)) {
                    st->loop_enabled = !st->loop_enabled;
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (dm_ui_rect_contains(st->btn_speed_rect, mx, my)) {
                    st->speed_idx = (st->speed_idx + 1) % DM_BP_SPEED_COUNT;
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (dm_ui_rect_contains(st->btn_clip_rect, mx, my)) {
                    bp_show_clip_menu(st);
                    return 0;
                }
                if (dm_ui_rect_contains(st->btn_reset_rect, mx, my)) {
                    st->yaw_rad = 0.0f;
                    st->pitch_rad = 0.0f;
                    st->zoom = 1.0f;
                    st->pan_x = 0.0f;
                    st->pan_y = 0.0f;
                    st->render_dirty = true;
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (dm_ui_rect_contains(st->btn_bake_rect, mx, my) && st->has_pose) {
                    if (st->host.on_bake_pose) {
                        st->host.on_bake_pose(st->host.model_path, st->active_clip, st->time_ms, st->host.user_data);
                    }
                    snprintf(st->status_msg, sizeof(st->status_msg),
                             "Baked pose thumbnail (.xpng) at clip %d, %lld ms.",
                             st->active_clip + 1, (long long)st->time_ms);
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (dm_ui_rect_contains(st->scrub_track_rect, mx, my)) {
                    st->dragging_scrub = true;
                    SetCapture(hwnd);
                    bp_scrub_at_x(st, mx);
                    return 0;
                }
                if (dm_ui_rect_contains(st->canvas_rect, mx, my)) {
                    st->dragging_orbit = true;
                    st->drag_last_x = mx;
                    st->drag_last_y = my;
                    SetCapture(hwnd);
                    return 0;
                }
            }
            return 0;
        case WM_RBUTTONDOWN:
        case WM_MBUTTONDOWN:
            if (st) {
                int mx = GET_X_LPARAM(lParam);
                int my = GET_Y_LPARAM(lParam);
                if (dm_ui_rect_contains(st->canvas_rect, mx, my)) {
                    st->dragging_pan = true;
                    st->drag_last_x = mx;
                    st->drag_last_y = my;
                    SetCapture(hwnd);
                    return 0;
                }
            }
            return 0;
        case WM_MOUSEMOVE:
            if (st) {
                int mx = GET_X_LPARAM(lParam);
                int my = GET_Y_LPARAM(lParam);
                if (st->dragging_scrub) {
                    bp_scrub_at_x(st, mx);
                    return 0;
                }
                if (st->dragging_orbit) {
                    int dx = mx - st->drag_last_x;
                    int dy = my - st->drag_last_y;
                    st->drag_last_x = mx;
                    st->drag_last_y = my;
                    st->yaw_rad += (float)dx * 0.012f;
                    st->pitch_rad += (float)dy * 0.010f;
                    if (st->pitch_rad < -1.35f) st->pitch_rad = -1.35f;
                    if (st->pitch_rad > 1.35f) st->pitch_rad = 1.35f;
                    st->render_dirty = true;
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (st->dragging_pan) {
                    int dx = mx - st->drag_last_x;
                    int dy = my - st->drag_last_y;
                    st->drag_last_x = mx;
                    st->drag_last_y = my;
                    float cw = (float)(st->canvas_rect.right - st->canvas_rect.left);
                    if (cw < 100.0f) cw = 100.0f;
                    st->pan_x += (float)dx / (cw * 0.5f);
                    st->pan_y += (float)dy / (cw * 0.5f);
                    st->render_dirty = true;
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
            }
            return 0;
        case WM_LBUTTONUP:
        case WM_RBUTTONUP:
        case WM_MBUTTONUP:
            if (st && (st->dragging_orbit || st->dragging_pan || st->dragging_scrub)) {
                st->dragging_orbit = false;
                st->dragging_pan = false;
                st->dragging_scrub = false;
                ReleaseCapture();
                return 0;
            }
            return 0;
        case WM_MOUSEWHEEL:
            if (st) {
                short delta = GET_WHEEL_DELTA_WPARAM(wParam);
                if (delta > 0) st->zoom *= 1.12f;
                else if (delta < 0) st->zoom *= 0.89f;
                if (st->zoom < 0.35f) st->zoom = 0.35f;
                if (st->zoom > 4.0f) st->zoom = 4.0f;
                st->render_dirty = true;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            return 0;
        case WM_KEYDOWN:
            if (st) {
                if (wParam == VK_ESCAPE) {
                    DestroyWindow(hwnd);
                    return 0;
                } else if (wParam == VK_SPACE) {
                    bp_toggle_play(st);
                    return 0;
                } else if (wParam == 'R') {
                    st->yaw_rad = 0.0f;
                    st->pitch_rad = 0.0f;
                    st->zoom = 1.0f;
                    st->pan_x = 0.0f;
                    st->pan_y = 0.0f;
                    st->render_dirty = true;
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                } else if (wParam == VK_LEFT || wParam == VK_RIGHT) {
                    if (st->skel.clip_count > 0 && st->active_clip >= 0 &&
                        (uint32_t)st->active_clip < st->skel.clip_count) {
                        int64_t dur = st->skel.clips[st->active_clip].duration_ms;
                        if (dur > 0) {
                            if (st->playing) {
                                st->playing = false;
                                KillTimer(hwnd, DM_BP_TIMER_PLAY);
                            }
                            int64_t step = (wParam == VK_RIGHT) ? 33 : -33;
                            st->time_ms += step;
                            if (st->time_ms < 0) st->time_ms = st->loop_enabled ? dur - 1 : 0;
                            if (st->time_ms > dur) st->time_ms = st->loop_enabled ? (st->time_ms % dur) : dur;
                            bp_refresh_pose(st);
                            InvalidateRect(hwnd, NULL, FALSE);
                        }
                    }
                    return 0;
                }
            }
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            if (st) bp_paint(hdc, st);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_DESTROY:
            if (st) {
                KillTimer(hwnd, DM_BP_TIMER_PLAY);
                st->playing = false;
                free(st->render_bgra);
                st->render_bgra = NULL;
                if (st->back_dc) { DeleteDC(st->back_dc); st->back_dc = NULL; }
                if (st->back_bmp) { DeleteObject(st->back_bmp); st->back_bmp = NULL; }
                dm_theme_gdi_destroy(&st->gdi);
                st->closed = true;
            }
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

bool dm_bone_presenter_open_modal(const DmBonePresenterHost *host) {
    if (!host || !host->model_path || !host->model_path[0]) return false;

    DmBonePresenterState *st = (DmBonePresenterState *)calloc(1, sizeof(DmBonePresenterState));
    if (!st) return false;
    st->host = *host;
    if (host->settings) st->settings = *host->settings;
    else dm_settings_init_defaults(&st->settings);
    dm_theme_resolve_palette(&st->settings, &st->pal);
    st->loop_enabled = true;
    st->speed_idx = 2; /* 1.0x */
    st->zoom = 1.0f;
    st->active_window = true;
    st->active_clip = host->initial_clip_index >= 0 ? host->initial_clip_index : 0;

    dm_model_anim_inspect(host->model_path, &st->skel);
    if (st->skel.clip_count == 0) st->active_clip = -1;
    else if ((uint32_t)st->active_clip >= st->skel.clip_count) st->active_clip = 0;
    bp_refresh_pose(st);

    HINSTANCE hi = host->hinstance ? host->hinstance : GetModuleHandleW(NULL);
    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = bp_wnd_proc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = L"DynamicMediaBonePresenterWnd";
    RegisterClassExW(&wc);

    int dlg_w = 880, dlg_h = 680;
    int px = CW_USEDEFAULT, py = CW_USEDEFAULT;
    if (host->owner && IsWindow(host->owner)) {
        RECT orc;
        if (GetWindowRect(host->owner, &orc)) {
            px = orc.left + ((orc.right - orc.left) - dlg_w) / 2;
            py = orc.top + ((orc.bottom - orc.top) - dlg_h) / 2;
        }
        EnableWindow(host->owner, FALSE);
    }

    HWND hwnd = CreateWindowExW(
        WS_EX_DLGMODALFRAME,
        L"DynamicMediaBonePresenterWnd",
        L"Dynamic Media — Bone Presenter",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_VISIBLE,
        px, py, dlg_w, dlg_h,
        host->owner, NULL, hi, st);
    if (!hwnd) {
        if (host->owner && IsWindow(host->owner)) EnableWindow(host->owner, TRUE);
        free(st);
        return false;
    }

    MSG msg;
    while (!st->closed && GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (host->owner && IsWindow(host->owner)) {
        EnableWindow(host->owner, TRUE);
        SetForegroundWindow(host->owner);
        SetFocus(host->owner);
    }
    free(st);
    return true;
}

bool dm_launch_full_model_preview(
    const DmBonePresenterHost *host,
    char *out_status,
    size_t status_cap
) {
    if (out_status && status_cap > 0) out_status[0] = '\0';
    if (!host || !host->model_path || !host->model_path[0]) return false;

    char ext[16] = "";
    dm_path_extension(host->model_path, ext, sizeof(ext));

    /* glTF/GLB -> Windows Open With / default associated viewer */
    if (dm_strcasecmp_ascii(ext, ".glb") == 0 || dm_strcasecmp_ascii(ext, ".gltf") == 0) {
        wchar_t wfile[DM_MAX_PATH] = L"";
        bp_utf8_to_wide(host->model_path, wfile, DM_MAX_PATH);
        HINSTANCE res = ShellExecuteW(host->owner, L"openas", wfile, NULL, NULL, SW_SHOWNORMAL);
        if ((INT_PTR)res <= 32) {
            res = ShellExecuteW(host->owner, L"open", wfile, NULL, NULL, SW_SHOWNORMAL);
        }
        if ((INT_PTR)res > 32) {
            if (out_status) snprintf(out_status, status_cap, "Opened %s in external Windows viewer.", ext);
            return true;
        }
    }

    /* FBX/BVH -> try Evergreen WebView2/Edge offline lightbox -> Blender GUI -> Bone Presenter modal fallback */
    if (dm_strcasecmp_ascii(ext, ".fbx") == 0 || dm_strcasecmp_ascii(ext, ".bvh") == 0) {
        char wv_ver[64] = "", html_path[DM_MAX_PATH] = "", edge_exe[DM_MAX_PATH] = "";
        if (dm_probe_webview2_evergreen(wv_ver, sizeof(wv_ver)) &&
            dm_resolve_offline_viewer_html(html_path, sizeof(html_path)) &&
            bp_find_msedge_exe(edge_exe, sizeof(edge_exe))) {
            DmModelSkeletonInfo skel;
            memset(&skel, 0, sizeof(skel));
            dm_model_anim_inspect(host->model_path, &skel);

            char fname[DM_MAX_NAME] = "";
            dm_path_basename(host->model_path, fname, sizeof(fname));
            char e_html[DM_MAX_PATH * 2] = "", e_file[DM_MAX_PATH * 2] = "", e_name[512] = "";
            bp_file_uri_encode(html_path, e_html, sizeof(e_html));
            bp_url_encode(host->model_path, e_file, sizeof(e_file));
            bp_url_encode(fname, e_name, sizeof(e_name));

            /* Isolate this Edge instance so the local-file access flag is applied
               even when the user's normal Edge profile is already running. */
            wchar_t wprofile[DM_MAX_PATH] = L"";
            DWORD temp_len = GetTempPathW(DM_MAX_PATH, wprofile);
            if (temp_len > 0 && temp_len < DM_MAX_PATH) {
                size_t plen = wcslen(wprofile);
                static const wchar_t suffix[] = L"DynamicMedia3DPreview";
                if (plen > 0 && wprofile[plen - 1] != L'\\' && wprofile[plen - 1] != L'/') {
                    wprofile[plen++] = L'\\';
                    wprofile[plen] = L'\0';
                }
                if (plen + (sizeof(suffix) / sizeof(suffix[0])) <= DM_MAX_PATH) {
                    wcscpy(wprofile + plen, suffix);
                    if (!CreateDirectoryW(wprofile, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
                        wprofile[0] = L'\0';
                    }
                } else {
                    wprofile[0] = L'\0';
                }
            }
            char profile_utf8[DM_MAX_PATH] = "";
            if (wprofile[0]) bp_wide_to_utf8(wprofile, profile_utf8, sizeof(profile_utf8));

            if (profile_utf8[0]) {
                char cmd_utf8[4096];
                snprintf(cmd_utf8, sizeof(cmd_utf8),
                         "\"%s\" --user-data-dir=\"%s\" --allow-file-access-from-files --no-first-run "
                         "--app=\"file:///%s?file=%s&name=%s&ext=%s&bones=%u&clips=%u\" --window-size=1280,820",
                         edge_exe, profile_utf8, e_html, e_file, e_name, ext, skel.bone_count, skel.clip_count);
                wchar_t wcmd[4096];
                bp_utf8_to_wide(cmd_utf8, wcmd, 4096);
            STARTUPINFOW si;
            PROCESS_INFORMATION pi;
            memset(&si, 0, sizeof(si));
            memset(&pi, 0, sizeof(pi));
            si.cb = sizeof(si);
                STARTUPINFOW si;
                PROCESS_INFORMATION pi;
                memset(&si, 0, sizeof(si));
                memset(&pi, 0, sizeof(pi));
                si.cb = sizeof(si);
                if (CreateProcessW(NULL, wcmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
                    CloseHandle(pi.hThread);
                    CloseHandle(pi.hProcess);
                    if (out_status) snprintf(out_status, status_cap, "Opened offline WebView2 Full Preview (Edge %s).", wv_ver);
                    return true;
                }
            }
        }

        if (host->settings && host->settings->models_blender_exe_path[0] &&
            bp_file_exists(host->settings->models_blender_exe_path)) {
            char cmd_utf8[DM_MAX_PATH * 2 + 16];
            snprintf(cmd_utf8, sizeof(cmd_utf8), "\"%s\" \"%s\"",
                     host->settings->models_blender_exe_path, host->model_path);
            wchar_t wcmd[DM_MAX_PATH * 2 + 16];
            bp_utf8_to_wide(cmd_utf8, wcmd, DM_MAX_PATH * 2 + 16);
            STARTUPINFOW si;
            PROCESS_INFORMATION pi;
            memset(&si, 0, sizeof(si));
            memset(&pi, 0, sizeof(pi));
            si.cb = sizeof(si);
            if (CreateProcessW(NULL, wcmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
                if (out_status) snprintf(out_status, status_cap, "Opened %s in Blender GUI.", ext);
                return true;
            }
        }
    }

    if (dm_bone_presenter_open_modal(host)) {
        if (out_status) snprintf(out_status, status_cap, "Opened built-in Bone Presenter modal.");
        return true;
    }
    if (out_status) snprintf(out_status, status_cap, "Cannot launch Full Preview for %s.", ext[0] ? ext : "model");
    return false;
}

#else

bool dm_probe_webview2_evergreen(char *out_ver, size_t ver_cap) {
    if (out_ver && ver_cap > 0) out_ver[0] = '\0';
    return false;
}

bool dm_resolve_offline_viewer_html(char *out_path, size_t out_cap) {
    if (!out_path || out_cap == 0) return false;
    out_path[0] = '\0';
    FILE *fp = dm_fopen_utf8("resources/viewer/index.html", "rb");
    if (fp) {
        fclose(fp);
        dm_copy_str(out_path, out_cap, "resources/viewer/index.html");
        return true;
    }
    return false;
}

bool dm_bone_presenter_open_modal(const DmBonePresenterHost *host) {
    (void)host;
    return false;
}

bool dm_launch_full_model_preview(
    const DmBonePresenterHost *host,
    char *out_status,
    size_t status_cap
) {
    (void)host;
    if (out_status && status_cap > 0) {
        snprintf(out_status, status_cap, "Full Preview GUI unavailable on POSIX.");
    }
    return false;
}

#endif
