#ifndef COBJMACROS
#define COBJMACROS
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <objbase.h>
#include <shlwapi.h>
#include <thumbcache.h>
#include <propsys.h>
#include <png.h>

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* {A7E8B31C-5E4A-4B9D-9E6F-3C2A8D1F40B2} */
static const CLSID CLSID_DmModelThumbProvider = {
    0xa7e8b31c, 0x5e4a, 0x4b9d, { 0x9e, 0x6f, 0x3c, 0x2a, 0x8d, 0x1f, 0x40, 0xb2 }
};

static LONG g_dll_ref_count = 0;

static uint64_t fnv1a_path_key(const char *utf8_path) {
    uint64_t h = 14695981039346656037ULL;
    if (!utf8_path) return h;
    char norm[1024];
    size_t len = strlen(utf8_path);
    if (len >= sizeof(norm)) len = sizeof(norm) - 1;
    memcpy(norm, utf8_path, len);
    norm[len] = '\0';
    for (size_t i = 0; i < len; ++i) {
        if (norm[i] == '/') norm[i] = '\\';
    }
    while (len > 3 && norm[len - 1] == '\\') {
        norm[--len] = '\0';
    }
    for (size_t i = 0; i < len; ++i) {
        unsigned char c = (unsigned char)norm[i];
        if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + ('a' - 'A'));
        h ^= (uint64_t)c;
        h *= 1099511628211ULL;
    }
    return h;
}

static bool decode_xpng_to_hbitmap(const wchar_t *xpng_wpath, UINT target_cx, HBITMAP *out_hbmp) {
    if (!xpng_wpath || !*xpng_wpath || !out_hbmp || target_cx == 0) return false;
    *out_hbmp = NULL;

    FILE *fp = _wfopen(xpng_wpath, L"rb");
    if (!fp) return false;

    uint8_t sig[8] = { 0 };
    if (fread(sig, 1, 8, fp) != 8 || png_sig_cmp(sig, 0, 8) != 0) {
        fclose(fp);
        return false;
    }

    png_structp png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    png_infop info_ptr = png_ptr ? png_create_info_struct(png_ptr) : NULL;
    if (!png_ptr || !info_ptr) {
        if (png_ptr) png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        fclose(fp);
        return false;
    }

    png_bytep *rows = NULL;
    uint8_t *bgra = NULL;
    if (setjmp(png_jmpbuf(png_ptr))) {
        free(rows);
        free(bgra);
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        fclose(fp);
        return false;
    }

    png_init_io(png_ptr, fp);
    png_set_sig_bytes(png_ptr, 8);
    png_read_info(png_ptr, info_ptr);

    png_uint_32 w = png_get_image_width(png_ptr, info_ptr);
    png_uint_32 h = png_get_image_height(png_ptr, info_ptr);
    png_byte ctype = png_get_color_type(png_ptr, info_ptr);
    png_byte bdepth = png_get_bit_depth(png_ptr, info_ptr);
    if (w == 0 || h == 0 || w > 4096 || h > 4096) longjmp(png_jmpbuf(png_ptr), 1);

    if (bdepth == 16) png_set_strip_16(png_ptr);
    if (ctype == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png_ptr);
    if (ctype == PNG_COLOR_TYPE_GRAY && bdepth < 8) png_set_expand_gray_1_2_4_to_8(png_ptr);
    if (png_get_valid(png_ptr, info_ptr, PNG_INFO_tRNS)) png_set_tRNS_to_alpha(png_ptr);
    if (ctype == PNG_COLOR_TYPE_RGB || ctype == PNG_COLOR_TYPE_GRAY || ctype == PNG_COLOR_TYPE_PALETTE) {
        png_set_filler(png_ptr, 0xFF, PNG_FILLER_AFTER);
    }
    if (ctype == PNG_COLOR_TYPE_GRAY || ctype == PNG_COLOR_TYPE_GRAY_ALPHA) {
        png_set_gray_to_rgb(png_ptr);
    }
    png_set_bgr(png_ptr);
    png_read_update_info(png_ptr, info_ptr);

    size_t row_bytes = png_get_rowbytes(png_ptr, info_ptr);
    bgra = (uint8_t *)malloc(row_bytes * (size_t)h);
    rows = (png_bytep *)malloc((size_t)h * sizeof(png_bytep));
    if (!bgra || !rows) longjmp(png_jmpbuf(png_ptr), 1);

    for (png_uint_32 y = 0; y < h; ++y) {
        rows[y] = bgra + (size_t)y * row_bytes;
    }
    png_read_image(png_ptr, rows);
    png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
    fclose(fp);
    free(rows);

    int32_t dw = (int32_t)w;
    int32_t dh = (int32_t)h;
    int32_t max_e = (dw > dh) ? dw : dh;
    if (max_e > (int32_t)target_cx) {
        double s = (double)target_cx / (double)max_e;
        dw = (int32_t)((double)dw * s + 0.5);
        dh = (int32_t)((double)dh * s + 0.5);
        if (dw < 1) dw = 1;
        if (dh < 1) dh = 1;
    }

    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = dw;
    bmi.bmiHeader.biHeight = -dh; /* Top-down DIB */
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void *bits = NULL;
    HBITMAP hbmp = CreateDIBSection(NULL, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!hbmp || !bits) {
        if (hbmp) DeleteObject(hbmp);
        free(bgra);
        return false;
    }

    uint8_t *dst = (uint8_t *)bits;
    for (int32_t y = 0; y < dh; ++y) {
        int32_t sy = (int32_t)(((int64_t)y * (int64_t)h) / dh);
        if (sy >= (int32_t)h) sy = (int32_t)h - 1;
        for (int32_t x = 0; x < dw; ++x) {
            int32_t sx = (int32_t)(((int64_t)x * (int64_t)w) / dw);
            if (sx >= (int32_t)w) sx = (int32_t)w - 1;
            const uint8_t *sp = bgra + (size_t)sy * row_bytes + (size_t)sx * 4u;
            uint8_t *dp = dst + ((size_t)y * (size_t)dw + (size_t)x) * 4u;
            uint32_t a = sp[3];
            /* WTSAT_ARGB expects premultiplied ARGB bytes in Explorer */
            dp[0] = (uint8_t)((sp[0] * a + 127u) / 255u);
            dp[1] = (uint8_t)((sp[1] * a + 127u) / 255u);
            dp[2] = (uint8_t)((sp[2] * a + 127u) / 255u);
            dp[3] = (uint8_t)a;
        }
    }

    free(bgra);
    *out_hbmp = hbmp;
    return true;
}

typedef struct DmThumbProviderObj {
    IThumbnailProvider iface_thumb;
    IInitializeWithFile iface_init;
    LONG ref_count;
    wchar_t file_path[1024];
} DmThumbProviderObj;

static DmThumbProviderObj *from_thumb_iface(IThumbnailProvider *p) {
    return (DmThumbProviderObj *)((char *)p - offsetof(DmThumbProviderObj, iface_thumb));
}

static DmThumbProviderObj *from_init_iface(IInitializeWithFile *p) {
    return (DmThumbProviderObj *)((char *)p - offsetof(DmThumbProviderObj, iface_init));
}

static HRESULT STDMETHODCALLTYPE tp_query_interface(IThumbnailProvider *This, REFIID riid, void **ppv) {
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    DmThumbProviderObj *self = from_thumb_iface(This);
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IThumbnailProvider)) {
        *ppv = &self->iface_thumb;
    } else if (IsEqualIID(riid, &IID_IInitializeWithFile)) {
        *ppv = &self->iface_init;
    } else {
        return E_NOINTERFACE;
    }
    IUnknown_AddRef((IUnknown *)(*ppv));
    return S_OK;
}

static ULONG STDMETHODCALLTYPE tp_add_ref(IThumbnailProvider *This) {
    DmThumbProviderObj *self = from_thumb_iface(This);
    return (ULONG)InterlockedIncrement(&self->ref_count);
}

static ULONG STDMETHODCALLTYPE tp_release(IThumbnailProvider *This) {
    DmThumbProviderObj *self = from_thumb_iface(This);
    ULONG r = (ULONG)InterlockedDecrement(&self->ref_count);
    if (r == 0) {
        free(self);
        InterlockedDecrement(&g_dll_ref_count);
    }
    return r;
}

static HRESULT STDMETHODCALLTYPE tp_get_thumbnail(IThumbnailProvider *This, UINT cx, HBITMAP *phbmp, WTS_ALPHATYPE *pdwAlpha) {
    if (!phbmp || !pdwAlpha) return E_POINTER;
    *phbmp = NULL;
    *pdwAlpha = WTSAT_UNKNOWN;

    DmThumbProviderObj *self = from_thumb_iface(This);
    if (!self->file_path[0]) return E_FAIL;

    char utf8[1024] = "";
    if (WideCharToMultiByte(CP_UTF8, 0, self->file_path, -1, utf8, sizeof(utf8), NULL, NULL) <= 0) {
        return E_FAIL;
    }
    uint64_t h = fnv1a_path_key(utf8);

    wchar_t dir_w[1024];
    wcsncpy_s(dir_w, 1024, self->file_path, _TRUNCATE);
    wchar_t *slash = wcsrchr(dir_w, L'\\');
    if (!slash) slash = wcsrchr(dir_w, L'/');
    if (!slash) return E_FAIL;
    *slash = L'\0';

    wchar_t cand_usr[1024];
    wchar_t cand_gen[1024];
    _snwprintf_s(cand_usr, 1024, _TRUNCATE, L"%ls\\.Xcache\\model-thumbs\\mdl_%016llx_usr.xpng", dir_w, (unsigned long long)h);
    _snwprintf_s(cand_gen, 1024, _TRUNCATE, L"%ls\\.Xcache\\model-thumbs\\mdl_%016llx.xpng", dir_w, (unsigned long long)h);

    if (decode_xpng_to_hbitmap(cand_usr, cx, phbmp) ||
        decode_xpng_to_hbitmap(cand_gen, cx, phbmp)) {
        *pdwAlpha = WTSAT_ARGB;
        return S_OK;
    }

    wchar_t cand_pat[1024];
    _snwprintf_s(cand_pat, 1024, _TRUNCATE, L"%ls\\.Xcache\\model-thumbs\\mdl_%016llx_r*.xpng", dir_w, (unsigned long long)h);
    WIN32_FIND_DATAW fd;
    HANDLE hf = FindFirstFileW(cand_pat, &fd);
    if (hf != INVALID_HANDLE_VALUE) {
        BOOL found_ok = FALSE;
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 && fd.cFileName[0]) {
                wchar_t cand_var[1024];
                _snwprintf_s(cand_var, 1024, _TRUNCATE, L"%ls\\.Xcache\\model-thumbs\\%ls", dir_w, fd.cFileName);
                if (decode_xpng_to_hbitmap(cand_var, cx, phbmp)) {
                    *pdwAlpha = WTSAT_ARGB;
                    found_ok = TRUE;
                    break;
                }
            }
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
        if (found_ok) {
            return S_OK;
        }
    }
    return WTS_E_FAILEDEXTRACTION;
}

static HRESULT STDMETHODCALLTYPE init_query_interface(IInitializeWithFile *This, REFIID riid, void **ppv) {
    DmThumbProviderObj *self = from_init_iface(This);
    return tp_query_interface(&self->iface_thumb, riid, ppv);
}

static ULONG STDMETHODCALLTYPE init_add_ref(IInitializeWithFile *This) {
    DmThumbProviderObj *self = from_init_iface(This);
    return tp_add_ref(&self->iface_thumb);
}

static ULONG STDMETHODCALLTYPE init_release(IInitializeWithFile *This) {
    DmThumbProviderObj *self = from_init_iface(This);
    return tp_release(&self->iface_thumb);
}

static HRESULT STDMETHODCALLTYPE init_initialize(IInitializeWithFile *This, LPCWSTR pszFilePath, DWORD grfMode) {
    (void)grfMode;
    if (!pszFilePath || !*pszFilePath) return E_INVALIDARG;
    DmThumbProviderObj *self = from_init_iface(This);
    wcsncpy_s(self->file_path, 1024, pszFilePath, _TRUNCATE);
    return S_OK;
}

static IThumbnailProviderVtbl k_thumb_vtbl = {
    tp_query_interface,
    tp_add_ref,
    tp_release,
    tp_get_thumbnail
};

static IInitializeWithFileVtbl k_init_vtbl = {
    init_query_interface,
    init_add_ref,
    init_release,
    init_initialize
};

typedef struct DmClassFactoryObj {
    IClassFactory iface;
    LONG ref_count;
} DmClassFactoryObj;

static HRESULT STDMETHODCALLTYPE cf_query_interface(IClassFactory *This, REFIID riid, void **ppv) {
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IClassFactory)) {
        *ppv = This;
        IClassFactory_AddRef(This);
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE cf_add_ref(IClassFactory *This) {
    DmClassFactoryObj *cf = (DmClassFactoryObj *)This;
    return (ULONG)InterlockedIncrement(&cf->ref_count);
}

static ULONG STDMETHODCALLTYPE cf_release(IClassFactory *This) {
    DmClassFactoryObj *cf = (DmClassFactoryObj *)This;
    ULONG r = (ULONG)InterlockedDecrement(&cf->ref_count);
    if (r == 0) {
        free(cf);
        InterlockedDecrement(&g_dll_ref_count);
    }
    return r;
}

static HRESULT STDMETHODCALLTYPE cf_create_instance(IClassFactory *This, IUnknown *pUnkOuter, REFIID riid, void **ppv) {
    (void)This;
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (pUnkOuter != NULL) return CLASS_E_NOAGGREGATION;

    DmThumbProviderObj *obj = (DmThumbProviderObj *)calloc(1, sizeof(DmThumbProviderObj));
    if (!obj) return E_OUTOFMEMORY;
    obj->iface_thumb.lpVtbl = &k_thumb_vtbl;
    obj->iface_init.lpVtbl = &k_init_vtbl;
    obj->ref_count = 1;
    InterlockedIncrement(&g_dll_ref_count);

    HRESULT hr = tp_query_interface(&obj->iface_thumb, riid, ppv);
    tp_release(&obj->iface_thumb);
    return hr;
}

static HRESULT STDMETHODCALLTYPE cf_lock_server(IClassFactory *This, BOOL fLock) {
    (void)This;
    if (fLock) InterlockedIncrement(&g_dll_ref_count);
    else InterlockedDecrement(&g_dll_ref_count);
    return S_OK;
}

static IClassFactoryVtbl k_cf_vtbl = {
    cf_query_interface,
    cf_add_ref,
    cf_release,
    cf_create_instance,
    cf_lock_server
};

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv) {
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!IsEqualCLSID(rclsid, &CLSID_DmModelThumbProvider)) {
        return CLASS_E_CLASSNOTAVAILABLE;
    }
    DmClassFactoryObj *cf = (DmClassFactoryObj *)calloc(1, sizeof(DmClassFactoryObj));
    if (!cf) return E_OUTOFMEMORY;
    cf->iface.lpVtbl = &k_cf_vtbl;
    cf->ref_count = 1;
    InterlockedIncrement(&g_dll_ref_count);

    HRESULT hr = cf_query_interface(&cf->iface, riid, ppv);
    cf_release(&cf->iface);
    return hr;
}

STDAPI DllCanUnloadNow(void) {
    return (g_dll_ref_count == 0) ? S_OK : S_FALSE;
}
