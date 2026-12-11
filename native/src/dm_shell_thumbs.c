#ifndef COBJMACROS
#define COBJMACROS
#endif

#include "dm_shell_thumbs.h"

#include "dm_paths.h"
#include "dm_resampler.h"
#include "dm_shell_actions.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void dm_shell_extract_extension_label(const char *path, char *out_label, size_t label_cap) {
    if (!out_label || label_cap == 0) {
        return;
    }
    out_label[0] = '\0';
    if (!path || !*path) {
        dm_copy_str(out_label, label_cap, "FILE");
        return;
    }
    char base[DM_MAX_PATH];
    if (!dm_path_basename(path, base, sizeof(base))) {
        dm_copy_str(out_label, label_cap, "FILE");
        return;
    }
    const char *dot = strrchr(base, '.');
    if (!dot || dot[1] == '\0') {
        dm_copy_str(out_label, label_cap, "FILE");
        return;
    }
    const char *ext = dot + 1;
    size_t out_i = 0;
    for (size_t i = 0; ext[i] != '\0' && out_i + 1 < label_cap && out_i < 8; ++i) {
        unsigned char c = (unsigned char)ext[i];
        out_label[out_i++] = (char)toupper(c);
    }
    out_label[out_i] = '\0';
    if (out_i == 0) {
        dm_copy_str(out_label, label_cap, "FILE");
    }
}

const char *dm_thumb_source_label(DmThumbSource source) {
    switch (source) {
        case DM_THUMB_SHELL_THUMBNAIL: return "SHELL_THUMBNAIL";
        case DM_THUMB_SHELL_ICON:      return "SHELL_ICON";
        case DM_THUMB_MODEL_GENERATED: return "MODEL_GENERATED";
        case DM_THUMB_MODEL_OVERRIDE:  return "MODEL_OVERRIDE";
        case DM_THUMB_DECODED:         return "DECODED";
        default:                       return "NONE";
    }
}

void dm_shell_thumb_result_free(DmShellThumbResult *res) {
    if (!res) {
        return;
    }
    free(res->bgra);
    memset(res, 0, sizeof(*res));
}

#ifdef _WIN32

#include <windows.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>

static uint8_t dm_clamp_u8(int v) {
    if (v < 0) return 0;
    if (v > 255) return 255;
    return (uint8_t)v;
}

static void dm_fix_opaque_zero_alpha_bgra(uint8_t *bgra, int32_t w, int32_t h) {
    if (!bgra || w <= 0 || h <= 0) {
        return;
    }
    size_t count = (size_t)w * (size_t)h;
    bool any_nonzero_alpha = false;
    bool any_nonzero_rgb = false;
    for (size_t i = 0; i < count; ++i) {
        uint8_t *p = bgra + i * 4;
        if (p[3] != 0) {
            any_nonzero_alpha = true;
            break;
        }
        if (p[0] != 0 || p[1] != 0 || p[2] != 0) {
            any_nonzero_rgb = true;
        }
    }
    if (!any_nonzero_alpha && any_nonzero_rgb) {
        for (size_t i = 0; i < count; ++i) {
            bgra[i * 4 + 3] = 255;
        }
    }
}

static bool dm_hbitmap_to_bgra(HBITMAP hbmp, int32_t target_dim, uint8_t **out_bgra, int32_t *out_w, int32_t *out_h) {
    *out_bgra = NULL;
    *out_w = 0;
    *out_h = 0;
    if (!hbmp) {
        return false;
    }

    BITMAP bm;
    memset(&bm, 0, sizeof(bm));
    if (GetObjectW(hbmp, sizeof(bm), &bm) <= 0 || bm.bmWidth <= 0 || bm.bmHeight <= 0) {
        return false;
    }
    int32_t w = (int32_t)bm.bmWidth;
    int32_t h = (int32_t)bm.bmHeight;
    if (w > 4096 || h > 4096) {
        return false;
    }

    size_t px_bytes = (size_t)w * (size_t)h * 4u;
    uint8_t *raw = (uint8_t *)malloc(px_bytes);
    if (!raw) {
        return false;
    }

    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h; /* top-down */
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    HDC hdc = GetDC(NULL);
    int scan_res = GetDIBits(hdc, hbmp, 0, (UINT)h, raw, &bi, DIB_RGB_COLORS);
    ReleaseDC(NULL, hdc);
    if (scan_res == 0) {
        free(raw);
        return false;
    }

    dm_fix_opaque_zero_alpha_bgra(raw, w, h);

    if (target_dim > 0 && (w > target_dim || h > target_dim)) {
        int32_t dw = 0, dh = 0;
        dm_compute_fit_dims(w, h, target_dim, false, &dw, &dh);
        uint8_t *scaled = dm_resample_bgra_auto(raw, w, h, dw, dh);
        free(raw);
        if (!scaled) {
            return false;
        }
        *out_bgra = scaled;
        *out_w = dw;
        *out_h = dh;
        return true;
    }

    *out_bgra = raw;
    *out_w = w;
    *out_h = h;
    return true;
}

static bool dm_hicon_to_bgra(HICON hicon, int32_t dim, uint8_t **out_bgra, int32_t *out_w, int32_t *out_h) {
    *out_bgra = NULL;
    *out_w = 0;
    *out_h = 0;
    if (!hicon) {
        return false;
    }
    if (dim < 32) dim = 32;
    if (dim > 256) dim = 256;

    HDC screen_dc = GetDC(NULL);
    HDC dc_black = CreateCompatibleDC(screen_dc);
    HDC dc_white = CreateCompatibleDC(screen_dc);

    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = dim;
    bi.bmiHeader.biHeight = -dim;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    uint32_t *px_black = NULL;
    uint32_t *px_white = NULL;
    HBITMAP bmp_black = CreateDIBSection(screen_dc, &bi, DIB_RGB_COLORS, (void **)&px_black, NULL, 0);
    HBITMAP bmp_white = CreateDIBSection(screen_dc, &bi, DIB_RGB_COLORS, (void **)&px_white, NULL, 0);
    ReleaseDC(NULL, screen_dc);

    if (!dc_black || !dc_white || !bmp_black || !bmp_white || !px_black || !px_white) {
        if (bmp_black) DeleteObject(bmp_black);
        if (bmp_white) DeleteObject(bmp_white);
        if (dc_black) DeleteDC(dc_black);
        if (dc_white) DeleteDC(dc_white);
        return false;
    }

    size_t count = (size_t)dim * (size_t)dim;
    for (size_t i = 0; i < count; ++i) {
        px_black[i] = 0x00000000u;
        px_white[i] = 0x00FFFFFFu;
    }

    HGDIOBJ old_b = SelectObject(dc_black, bmp_black);
    HGDIOBJ old_w = SelectObject(dc_white, bmp_white);
    DrawIconEx(dc_black, 0, 0, hicon, dim, dim, 0, NULL, DI_NORMAL);
    DrawIconEx(dc_white, 0, 0, hicon, dim, dim, 0, NULL, DI_NORMAL);
    GdiFlush();
    SelectObject(dc_black, old_b);
    SelectObject(dc_white, old_w);

    uint8_t *out = (uint8_t *)malloc(count * 4u);
    if (out) {
        const uint8_t *bb = (const uint8_t *)px_black;
        const uint8_t *ww = (const uint8_t *)px_white;
        for (size_t i = 0; i < count; ++i) {
            int b_blk = bb[i * 4 + 0];
            int g_blk = bb[i * 4 + 1];
            int r_blk = bb[i * 4 + 2];

            int b_wht = ww[i * 4 + 0];
            int g_wht = ww[i * 4 + 1];
            int r_wht = ww[i * 4 + 2];

            int a_b = 255 - (b_wht - b_blk);
            int a_g = 255 - (g_wht - g_blk);
            int a_r = 255 - (r_wht - r_blk);
            int a = (a_b + a_g + a_r) / 3;
            if (a < 0) a = 0;
            if (a > 255) a = 255;

            uint8_t *dst = out + i * 4;
            if (a == 0) {
                dst[0] = 0;
                dst[1] = 0;
                dst[2] = 0;
                dst[3] = 0;
            } else if (a == 255) {
                dst[0] = (uint8_t)b_blk;
                dst[1] = (uint8_t)g_blk;
                dst[2] = (uint8_t)r_blk;
                dst[3] = 255;
            } else {
                dst[0] = dm_clamp_u8((b_blk * 255 + a / 2) / a);
                dst[1] = dm_clamp_u8((g_blk * 255 + a / 2) / a);
                dst[2] = dm_clamp_u8((r_blk * 255 + a / 2) / a);
                dst[3] = (uint8_t)a;
            }
        }
    }

    DeleteObject(bmp_black);
    DeleteObject(bmp_white);
    DeleteDC(dc_black);
    DeleteDC(dc_white);

    if (!out) {
        return false;
    }
    *out_bgra = out;
    *out_w = dim;
    *out_h = dim;
    return true;
}

bool dm_shell_thumbs_extract(
    const char *utf8_path,
    int32_t target_size_px,
    bool allow_shell_thumbnail,
    DmShellThumbResult *out_res) {
    if (!out_res) {
        return false;
    }
    memset(out_res, 0, sizeof(*out_res));
    dm_shell_extract_extension_label(utf8_path, out_res->extension_label, sizeof(out_res->extension_label));

    if (!utf8_path || !utf8_path[0] || dm_shell_is_cache_internal_path(utf8_path)) {
        return false;
    }
    if (target_size_px < 48) target_size_px = 48;
    if (target_size_px > 512) target_size_px = 512;

    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(utf8_path, norm, sizeof(norm))) {
        dm_copy_str(norm, sizeof(norm), utf8_path);
    }
    wchar_t wpath[MAX_PATH * 2];
    if (MultiByteToWideChar(CP_UTF8, 0, norm, -1, wpath, (int)(sizeof(wpath) / sizeof(wpath[0]))) <= 0) {
        return false;
    }
    DWORD attrs = GetFileAttributesW(wpath);
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        return false;
    }

    HRESULT hr_com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    bool need_uninit = (hr_com == S_OK || hr_com == S_FALSE);

    bool ok = false;
    if (allow_shell_thumbnail) {
        IShellItemImageFactory *factory = NULL;
        HRESULT hr = SHCreateItemFromParsingName(wpath, NULL, &IID_IShellItemImageFactory, (void **)&factory);
        if (SUCCEEDED(hr) && factory) {
            SIZE sz = { target_size_px, target_size_px };
            HBITMAP hbmp = NULL;
            hr = factory->lpVtbl->GetImage(factory, sz, SIIGBF_THUMBNAILONLY | SIIGBF_BIGGERSIZEOK, &hbmp);
            if (SUCCEEDED(hr) && hbmp) {
                if (dm_hbitmap_to_bgra(hbmp, target_size_px, &out_res->bgra, &out_res->width, &out_res->height)) {
                    out_res->source = DM_THUMB_SHELL_THUMBNAIL;
                    ok = true;
                }
                DeleteObject(hbmp);
                hbmp = NULL;
            }
            if (!ok) {
                hr = factory->lpVtbl->GetImage(factory, sz, SIIGBF_ICONONLY | SIIGBF_BIGGERSIZEOK, &hbmp);
                if (SUCCEEDED(hr) && hbmp) {
                    if (dm_hbitmap_to_bgra(hbmp, target_size_px, &out_res->bgra, &out_res->width, &out_res->height)) {
                        out_res->source = DM_THUMB_SHELL_ICON;
                        ok = true;
                    }
                    DeleteObject(hbmp);
                    hbmp = NULL;
                }
            }
            factory->lpVtbl->Release(factory);
        }
    }

    if (!ok) {
        SHFILEINFOW sfi;
        memset(&sfi, 0, sizeof(sfi));
        if (SHGetFileInfoW(wpath, 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_LARGEICON) != 0 && sfi.hIcon) {
            int32_t icon_dim = target_size_px > 96 ? 96 : target_size_px;
            if (dm_hicon_to_bgra(sfi.hIcon, icon_dim, &out_res->bgra, &out_res->width, &out_res->height)) {
                out_res->source = DM_THUMB_SHELL_ICON;
                ok = true;
            }
            DestroyIcon(sfi.hIcon);
        }
    }

    if (need_uninit) {
        CoUninitialize();
    }
    return ok;
}

bool dm_shell_thumbs_extract_thumbnail_only(
    const char *utf8_path,
    int32_t target_size_px,
    DmShellThumbResult *out_res) {
    if (!out_res) {
        return false;
    }
    memset(out_res, 0, sizeof(*out_res));
    dm_shell_extract_extension_label(utf8_path, out_res->extension_label, sizeof(out_res->extension_label));

    if (!utf8_path || !utf8_path[0] || dm_shell_is_cache_internal_path(utf8_path)) {
        return false;
    }
    if (target_size_px < 48) target_size_px = 48;
    if (target_size_px > 512) target_size_px = 512;

    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(utf8_path, norm, sizeof(norm))) {
        dm_copy_str(norm, sizeof(norm), utf8_path);
    }
    wchar_t wpath[MAX_PATH * 2];
    if (MultiByteToWideChar(CP_UTF8, 0, norm, -1, wpath, (int)(sizeof(wpath) / sizeof(wpath[0]))) <= 0) {
        return false;
    }
    if (GetFileAttributesW(wpath) == INVALID_FILE_ATTRIBUTES) {
        return false;
    }

    HRESULT hr_com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    bool need_uninit = (hr_com == S_OK || hr_com == S_FALSE);

    bool ok = false;
    IShellItemImageFactory *factory = NULL;
    HRESULT hr = SHCreateItemFromParsingName(wpath, NULL, &IID_IShellItemImageFactory, (void **)&factory);
    if (SUCCEEDED(hr) && factory) {
        SIZE sz = { target_size_px, target_size_px };
        HBITMAP hbmp = NULL;
        hr = factory->lpVtbl->GetImage(factory, sz, SIIGBF_THUMBNAILONLY | SIIGBF_BIGGERSIZEOK, &hbmp);
        if (SUCCEEDED(hr) && hbmp) {
            if (dm_hbitmap_to_bgra(hbmp, target_size_px, &out_res->bgra, &out_res->width, &out_res->height)) {
                out_res->source = DM_THUMB_SHELL_THUMBNAIL;
                ok = true;
            }
            DeleteObject(hbmp);
        }
        factory->lpVtbl->Release(factory);
    }

    if (need_uninit) {
        CoUninitialize();
    }
    return ok;
}

#else /* POSIX build / test stub */

bool dm_shell_thumbs_extract(
    const char *utf8_path,
    int32_t target_size_px,
    bool allow_shell_thumbnail,
    DmShellThumbResult *out_res) {
    (void)target_size_px;
    (void)allow_shell_thumbnail;
    if (!out_res) {
        return false;
    }
    memset(out_res, 0, sizeof(*out_res));
    dm_shell_extract_extension_label(utf8_path, out_res->extension_label, sizeof(out_res->extension_label));
    return false;
}

bool dm_shell_thumbs_extract_thumbnail_only(
    const char *utf8_path,
    int32_t target_size_px,
    DmShellThumbResult *out_res) {
    (void)target_size_px;
    if (!out_res) {
        return false;
    }
    memset(out_res, 0, sizeof(*out_res));
    dm_shell_extract_extension_label(utf8_path, out_res->extension_label, sizeof(out_res->extension_label));
    return false;
}

#endif
