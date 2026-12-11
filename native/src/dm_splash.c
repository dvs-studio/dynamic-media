#include "dm_splash.h"

#include "dm_icons.h"

#include <stdio.h>
#include <string.h>

#define DM_SPLASH_MIN_VISIBLE_MS 280ULL

void dm_splash_init(DmSplashState *splash, const DmThemePalette *palette, const char *version_text) {
    if (!splash) {
        return;
    }
    memset(splash, 0, sizeof(*splash));
    if (palette) {
        splash->palette = *palette;
    } else {
        dm_theme_get_preset_palette(DM_PRESET_GRAPHITE_STUDIO, &splash->palette);
    }
    splash->indeterminate = true;
    splash->progress_pct = 0;
    snprintf(splash->stage, sizeof(splash->stage), "Initializing workspace...");
    if (version_text && version_text[0]) {
        snprintf(splash->version_text, sizeof(splash->version_text), "%s", version_text);
    } else {
        snprintf(splash->version_text, sizeof(splash->version_text), "Dynamic Media C17");
    }
}

bool dm_splash_can_close(const DmSplashState *splash, uint64_t now_ms) {
    if (!splash || !splash->open) {
        return true;
    }
    if (now_ms < splash->opened_ms) {
        return true;
    }
    return (now_ms - splash->opened_ms) >= DM_SPLASH_MIN_VISIBLE_MS;
}

#ifdef _WIN32

static COLORREF dm_splash_colorref(uint32_t rgb) {
    return RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
}

static LRESULT CALLBACK dm_splash_wndproc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    DmSplashState *sp = (DmSplashState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
        case WM_NCCREATE: {
            CREATESTRUCTW *cs = (CREATESTRUCTW *)lparam;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
            return TRUE;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            if (sp) {
                HBRUSH bg = CreateSolidBrush(dm_splash_colorref(sp->palette.surface_1));
                HBRUSH card = CreateSolidBrush(dm_splash_colorref(sp->palette.surface_2));
                HBRUSH accent = CreateSolidBrush(dm_splash_colorref(sp->palette.accent));
                HBRUSH border = CreateSolidBrush(dm_splash_colorref(sp->palette.border));
                FillRect(hdc, &rc, bg);
                FrameRect(hdc, &rc, border);

                RECT icon_rc = { 28, 28, 72, 72 };
                dm_icon_draw(hdc, DM_ICON_APP_MARK, icon_rc, dm_splash_colorref(sp->palette.accent), false);

                SetBkMode(hdc, TRANSPARENT);
                HFONT title_f = CreateFontW(-20, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
                HFONT body_f = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                           DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                           CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
                HGDIOBJ old_f = SelectObject(hdc, title_f);
                SetTextColor(hdc, dm_splash_colorref(sp->palette.text_primary));
                RECT tr = { 86, 28, rc.right - 24, 56 };
                DrawTextW(hdc, L"Dynamic Media", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

                SelectObject(hdc, body_f);
                SetTextColor(hdc, dm_splash_colorref(sp->palette.text_muted));
                wchar_t wver[96];
                MultiByteToWideChar(CP_UTF8, 0, sp->version_text, -1, wver, 96);
                RECT vr = { 86, 54, rc.right - 24, 74 };
                DrawTextW(hdc, wver, -1, &vr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

                SetTextColor(hdc, dm_splash_colorref(sp->palette.text_secondary));
                wchar_t wstage[160];
                MultiByteToWideChar(CP_UTF8, 0, sp->stage, -1, wstage, 160);
                RECT sr = { 28, 96, rc.right - 28, 118 };
                DrawTextW(hdc, wstage, -1, &sr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

                RECT track = { 28, 128, rc.right - 28, 134 };
                FillRect(hdc, &track, card);
                int pct = sp->progress_pct;
                if (sp->indeterminate) {
                    int span = (track.right - track.left) / 3;
                    int pos = (int)((GetTickCount64() / 18ULL) % (uint64_t)((track.right - track.left) - span));
                    RECT fill = { track.left + pos, track.top, track.left + pos + span, track.bottom };
                    FillRect(hdc, &fill, accent);
                } else {
                    if (pct < 0) pct = 0;
                    if (pct > 100) pct = 100;
                    int fw = ((track.right - track.left) * pct) / 100;
                    RECT fill = { track.left, track.top, track.left + fw, track.bottom };
                    FillRect(hdc, &fill, accent);
                }

                SelectObject(hdc, old_f);
                DeleteObject(title_f);
                DeleteObject(body_f);
                DeleteObject(bg);
                DeleteObject(card);
                DeleteObject(accent);
                DeleteObject(border);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        default:
            return DefWindowProcW(hwnd, msg, wparam, lparam);
    }
}

bool dm_splash_open(DmSplashState *splash, void *hinstance, uint64_t opened_ms) {
    if (!splash) {
        return false;
    }
    splash->opened_ms = opened_ms;
    splash->generation++;
    splash->open = true;

    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = dm_splash_wndproc;
    wc.hInstance = (HINSTANCE)hinstance;
    wc.lpszClassName = L"DynamicMediaSplashWnd";
    wc.hCursor = LoadCursorW(NULL, IDC_WAIT);
    RegisterClassExW(&wc);

    int w = 420;
    int h = 166;
    int sx = GetSystemMetrics(SM_CXSCREEN);
    int sy = GetSystemMetrics(SM_CYSCREEN);
    int x = (sx - w) / 2;
    int y = (sy - h) / 2;

    splash->hwnd = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
        L"DynamicMediaSplashWnd",
        L"Dynamic Media",
        WS_POPUP | WS_VISIBLE,
        x, y, w, h,
        NULL, NULL, (HINSTANCE)hinstance, splash);
    if (!splash->hwnd) {
        return false;
    }
    dm_theme_apply_window_chrome(splash->hwnd, NULL, &splash->palette, true, true, NULL);
    UpdateWindow(splash->hwnd);
    dm_splash_pump(splash);
    return true;
}

void dm_splash_set_stage(DmSplashState *splash, const char *stage, int progress_pct, bool indeterminate) {
    if (!splash) {
        return;
    }
    if (stage && stage[0]) {
        snprintf(splash->stage, sizeof(splash->stage), "%s", stage);
    }
    splash->progress_pct = progress_pct;
    splash->indeterminate = indeterminate;
    if (splash->hwnd && IsWindow(splash->hwnd)) {
        InvalidateRect(splash->hwnd, NULL, FALSE);
        UpdateWindow(splash->hwnd);
        dm_splash_pump(splash);
    }
}

void dm_splash_pump(DmSplashState *splash) {
    if (!splash || !splash->hwnd) {
        return;
    }
    MSG msg;
    int guard = 0;
    while (guard++ < 32 && PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

void dm_splash_close(DmSplashState *splash, uint64_t now_ms) {
    if (!splash) {
        return;
    }
    if (splash->open && !dm_splash_can_close(splash, now_ms)) {
        uint64_t wait_ms = DM_SPLASH_MIN_VISIBLE_MS - (now_ms - splash->opened_ms);
        if (wait_ms > 0 && wait_ms <= DM_SPLASH_MIN_VISIBLE_MS) {
            Sleep((DWORD)wait_ms);
        }
    }
    splash->open = false;
    if (splash->hwnd && IsWindow(splash->hwnd)) {
        DestroyWindow(splash->hwnd);
    }
    splash->hwnd = NULL;
}

#else

bool dm_splash_open(DmSplashState *splash, void *hinstance, uint64_t opened_ms) {
    (void)hinstance;
    if (!splash) {
        return false;
    }
    splash->opened_ms = opened_ms;
    splash->generation++;
    splash->open = true;
    return true;
}

void dm_splash_set_stage(DmSplashState *splash, const char *stage, int progress_pct, bool indeterminate) {
    if (!splash) {
        return;
    }
    if (stage && stage[0]) {
        snprintf(splash->stage, sizeof(splash->stage), "%s", stage);
    }
    splash->progress_pct = progress_pct;
    splash->indeterminate = indeterminate;
}

void dm_splash_pump(DmSplashState *splash) {
    (void)splash;
}

void dm_splash_close(DmSplashState *splash, uint64_t now_ms) {
    (void)now_ms;
    if (!splash) {
        return;
    }
    splash->open = false;
}

#endif
