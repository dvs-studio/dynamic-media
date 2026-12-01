#include "dm_drag_source.h"

#include "dm_shell_actions.h"

#include <stdlib.h>
#include <string.h>

bool dm_drag_source_validate_paths(const char *const *utf8_paths, size_t count) {
    if (!utf8_paths || count == 0) {
        return false;
    }
    for (size_t i = 0; i < count; i++) {
        if (!utf8_paths[i] || !utf8_paths[i][0]) {
            return false;
        }
        if (dm_shell_is_cache_internal_path(utf8_paths[i])) {
            return false;
        }
    }
    return true;
}

#ifdef _WIN32

#include <oleidl.h>
#include <shlobj.h>

typedef struct DmDropSourceObj {
    IDropSource iface;
    LONG ref_count;
} DmDropSourceObj;

typedef struct DmEnumFormatEtc {
    IEnumFORMATETC iface;
    LONG ref_count;
    ULONG index;
} DmEnumFormatEtc;

typedef struct DmDataObjectObj {
    IDataObject iface;
    LONG ref_count;
    HGLOBAL hdrop_global;
} DmDataObjectObj;

static HRESULT STDMETHODCALLTYPE dm_ds_qi(IDropSource *self, REFIID riid, void **ppv) {
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IDropSource)) {
        *ppv = self;
        self->lpVtbl->AddRef(self);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE dm_ds_addref(IDropSource *self) {
    DmDropSourceObj *o = (DmDropSourceObj *)self;
    return (ULONG)InterlockedIncrement(&o->ref_count);
}

static ULONG STDMETHODCALLTYPE dm_ds_release(IDropSource *self) {
    DmDropSourceObj *o = (DmDropSourceObj *)self;
    ULONG r = (ULONG)InterlockedDecrement(&o->ref_count);
    if (r == 0) free(o);
    return r;
}

static HRESULT STDMETHODCALLTYPE dm_ds_query_continue(IDropSource *self, BOOL esc_pressed, DWORD key_state) {
    (void)self;
    if (esc_pressed) {
        return DRAGDROP_S_CANCEL;
    }
    if ((key_state & MK_LBUTTON) == 0) {
        return DRAGDROP_S_DROP;
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE dm_ds_give_feedback(IDropSource *self, DWORD effect) {
    (void)self;
    (void)effect;
    return DRAGDROP_S_USEDEFAULTCURSORS;
}

static IDropSourceVtbl DM_DROP_SOURCE_VTBL = {
    dm_ds_qi,
    dm_ds_addref,
    dm_ds_release,
    dm_ds_query_continue,
    dm_ds_give_feedback
};

static IEnumFORMATETCVtbl DM_ENUM_FMT_VTBL;

static HRESULT STDMETHODCALLTYPE dm_ef_qi(IEnumFORMATETC *self, REFIID riid, void **ppv) {
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IEnumFORMATETC)) {
        *ppv = self;
        self->lpVtbl->AddRef(self);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE dm_ef_addref(IEnumFORMATETC *self) {
    DmEnumFormatEtc *e = (DmEnumFormatEtc *)self;
    return (ULONG)InterlockedIncrement(&e->ref_count);
}

static ULONG STDMETHODCALLTYPE dm_ef_release(IEnumFORMATETC *self) {
    DmEnumFormatEtc *e = (DmEnumFormatEtc *)self;
    ULONG r = (ULONG)InterlockedDecrement(&e->ref_count);
    if (r == 0) free(e);
    return r;
}

static HRESULT STDMETHODCALLTYPE dm_ef_next(IEnumFORMATETC *self, ULONG celt, FORMATETC *rgelt, ULONG *pceltFetched) {
    DmEnumFormatEtc *e = (DmEnumFormatEtc *)self;
    if (!rgelt) return E_POINTER;
    if (pceltFetched) *pceltFetched = 0;
    if (celt == 0) return S_OK;
    if (e->index == 0) {
        rgelt[0].cfFormat = CF_HDROP;
        rgelt[0].ptd = NULL;
        rgelt[0].dwAspect = DVASPECT_CONTENT;
        rgelt[0].lindex = -1;
        rgelt[0].tymed = TYMED_HGLOBAL;
        e->index = 1;
        if (pceltFetched) *pceltFetched = 1;
        return (celt == 1) ? S_OK : S_FALSE;
    }
    return S_FALSE;
}

static HRESULT STDMETHODCALLTYPE dm_ef_skip(IEnumFORMATETC *self, ULONG celt) {
    DmEnumFormatEtc *e = (DmEnumFormatEtc *)self;
    e->index += celt;
    return (e->index <= 1) ? S_OK : S_FALSE;
}

static HRESULT STDMETHODCALLTYPE dm_ef_reset(IEnumFORMATETC *self) {
    DmEnumFormatEtc *e = (DmEnumFormatEtc *)self;
    e->index = 0;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE dm_ef_clone(IEnumFORMATETC *self, IEnumFORMATETC **ppenum) {
    if (!ppenum) return E_POINTER;
    DmEnumFormatEtc *e = (DmEnumFormatEtc *)self;
    DmEnumFormatEtc *c = (DmEnumFormatEtc *)calloc(1, sizeof(DmEnumFormatEtc));
    if (!c) return E_OUTOFMEMORY;
    c->iface.lpVtbl = &DM_ENUM_FMT_VTBL;
    c->ref_count = 1;
    c->index = e->index;
    *ppenum = &c->iface;
    return S_OK;
}

static IEnumFORMATETCVtbl DM_ENUM_FMT_VTBL = {
    dm_ef_qi,
    dm_ef_addref,
    dm_ef_release,
    dm_ef_next,
    dm_ef_skip,
    dm_ef_reset,
    dm_ef_clone
};

static HRESULT STDMETHODCALLTYPE dm_do_qi(IDataObject *self, REFIID riid, void **ppv) {
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IDataObject)) {
        *ppv = self;
        self->lpVtbl->AddRef(self);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE dm_do_addref(IDataObject *self) {
    DmDataObjectObj *d = (DmDataObjectObj *)self;
    return (ULONG)InterlockedIncrement(&d->ref_count);
}

static ULONG STDMETHODCALLTYPE dm_do_release(IDataObject *self) {
    DmDataObjectObj *d = (DmDataObjectObj *)self;
    ULONG r = (ULONG)InterlockedDecrement(&d->ref_count);
    if (r == 0) {
        if (d->hdrop_global) {
            GlobalFree(d->hdrop_global);
        }
        free(d);
    }
    return r;
}

static HRESULT STDMETHODCALLTYPE dm_do_get_data(IDataObject *self, FORMATETC *pfmt, STGMEDIUM *pmed) {
    DmDataObjectObj *d = (DmDataObjectObj *)self;
    if (!pfmt || !pmed) return E_POINTER;
    if (pfmt->cfFormat != CF_HDROP || (pfmt->tymed & TYMED_HGLOBAL) == 0 || !d->hdrop_global) {
        return DV_E_FORMATETC;
    }
    SIZE_T sz = GlobalSize(d->hdrop_global);
    HGLOBAL copy = GlobalAlloc(GMEM_MOVEABLE, sz);
    if (!copy) return E_OUTOFMEMORY;
    void *src = GlobalLock(d->hdrop_global);
    void *dst = GlobalLock(copy);
    if (!src || !dst) {
        if (src) GlobalUnlock(d->hdrop_global);
        if (dst) GlobalUnlock(copy);
        GlobalFree(copy);
        return E_OUTOFMEMORY;
    }
    memcpy(dst, src, sz);
    GlobalUnlock(copy);
    GlobalUnlock(d->hdrop_global);

    pmed->tymed = TYMED_HGLOBAL;
    pmed->hGlobal = copy;
    pmed->pUnkForRelease = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE dm_do_get_data_here(IDataObject *self, FORMATETC *pfmt, STGMEDIUM *pmed) {
    (void)self; (void)pfmt; (void)pmed;
    return DATA_E_FORMATETC;
}

static HRESULT STDMETHODCALLTYPE dm_do_query_get_data(IDataObject *self, FORMATETC *pfmt) {
    (void)self;
    if (!pfmt) return E_POINTER;
    if (pfmt->cfFormat == CF_HDROP && (pfmt->tymed & TYMED_HGLOBAL) != 0) {
        return S_OK;
    }
    return DV_E_FORMATETC;
}

static HRESULT STDMETHODCALLTYPE dm_do_get_canon(IDataObject *self, FORMATETC *in, FORMATETC *out) {
    (void)self; (void)in;
    if (out) out->ptd = NULL;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE dm_do_set_data(IDataObject *self, FORMATETC *pfmt, STGMEDIUM *pmed, BOOL release) {
    (void)self; (void)pfmt; (void)pmed; (void)release;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE dm_do_enum_fmt(IDataObject *self, DWORD dir, IEnumFORMATETC **ppenum) {
    (void)self;
    if (!ppenum) return E_POINTER;
    if (dir != DATADIR_GET) {
        *ppenum = NULL;
        return E_NOTIMPL;
    }
    DmEnumFormatEtc *e = (DmEnumFormatEtc *)calloc(1, sizeof(DmEnumFormatEtc));
    if (!e) return E_OUTOFMEMORY;
    e->iface.lpVtbl = &DM_ENUM_FMT_VTBL;
    e->ref_count = 1;
    *ppenum = &e->iface;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE dm_do_dadvise(IDataObject *self, FORMATETC *pfmt, DWORD advf, IAdviseSink *pSink, DWORD *pdwConn) {
    (void)self; (void)pfmt; (void)advf; (void)pSink; (void)pdwConn;
    return OLE_E_ADVISENOTSUPPORTED;
}

static HRESULT STDMETHODCALLTYPE dm_do_dunadvise(IDataObject *self, DWORD dwConn) {
    (void)self; (void)dwConn;
    return OLE_E_ADVISENOTSUPPORTED;
}

static HRESULT STDMETHODCALLTYPE dm_do_enum_dadvise(IDataObject *self, IEnumSTATDATA **ppenum) {
    (void)self; (void)ppenum;
    return OLE_E_ADVISENOTSUPPORTED;
}

static IDataObjectVtbl DM_DATA_OBJ_VTBL = {
    dm_do_qi,
    dm_do_addref,
    dm_do_release,
    dm_do_get_data,
    dm_do_get_data_here,
    dm_do_query_get_data,
    dm_do_get_canon,
    dm_do_set_data,
    dm_do_enum_fmt,
    dm_do_dadvise,
    dm_do_dunadvise,
    dm_do_enum_dadvise
};

static HGLOBAL dm_build_hdrop_global(const wchar_t *const *paths, size_t path_count, size_t *out_valid_count) {
    *out_valid_count = 0;
    if (!paths || path_count == 0) {
        return NULL;
    }
    size_t total_chars = 1; /* trailing final NUL */
    size_t valid = 0;
    for (size_t i = 0; i < path_count; i++) {
        if (!paths[i] || !paths[i][0]) continue;
        DWORD attrs = GetFileAttributesW(paths[i]);
        if (attrs == INVALID_FILE_ATTRIBUTES) continue;
        size_t len = wcslen(paths[i]);
        if (len > (SIZE_MAX - total_chars - 2) / sizeof(wchar_t)) {
            return NULL;
        }
        total_chars += len + 1;
        valid++;
    }
    if (valid == 0) {
        return NULL;
    }

    size_t total_bytes = sizeof(DROPFILES) + total_chars * sizeof(wchar_t);
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, total_bytes);
    if (!hg) {
        return NULL;
    }
    BYTE *ptr = (BYTE *)GlobalLock(hg);
    if (!ptr) {
        GlobalFree(hg);
        return NULL;
    }
    DROPFILES *df = (DROPFILES *)ptr;
    df->pFiles = sizeof(DROPFILES);
    df->fWide = TRUE;

    wchar_t *dst = (wchar_t *)(ptr + sizeof(DROPFILES));
    size_t cursor = 0;
    for (size_t i = 0; i < path_count; i++) {
        if (!paths[i] || !paths[i][0]) continue;
        DWORD attrs = GetFileAttributesW(paths[i]);
        if (attrs == INVALID_FILE_ATTRIBUTES) continue;
        size_t len = wcslen(paths[i]);
        memcpy(dst + cursor, paths[i], (len + 1) * sizeof(wchar_t));
        cursor += len + 1;
    }
    dst[cursor] = L'\0';
    GlobalUnlock(hg);
    *out_valid_count = valid;
    return hg;
}

DmDragResult dm_drag_source_begin_files(
    HWND owner,
    const wchar_t *const *paths,
    size_t path_count,
    HBITMAP opt_ghost_bmp) {
    (void)owner;
    size_t valid_count = 0;
    HGLOBAL hg = dm_build_hdrop_global(paths, path_count, &valid_count);
    if (!hg || valid_count == 0) {
        if (hg) GlobalFree(hg);
        return DM_DRAG_RES_INVALID;
    }

    DmDataObjectObj *data_obj = (DmDataObjectObj *)calloc(1, sizeof(DmDataObjectObj));
    DmDropSourceObj *drop_src = (DmDropSourceObj *)calloc(1, sizeof(DmDropSourceObj));
    if (!data_obj || !drop_src) {
        if (data_obj) free(data_obj);
        if (drop_src) free(drop_src);
        GlobalFree(hg);
        return DM_DRAG_RES_FAILED;
    }

    data_obj->iface.lpVtbl = &DM_DATA_OBJ_VTBL;
    data_obj->ref_count = 1;
    data_obj->hdrop_global = hg;

    drop_src->iface.lpVtbl = &DM_DROP_SOURCE_VTBL;
    drop_src->ref_count = 1;

    if (opt_ghost_bmp) {
        IDragSourceHelper *helper = NULL;
        if (SUCCEEDED(CoCreateInstance(&CLSID_DragDropHelper, NULL, CLSCTX_INPROC_SERVER,
                                       &IID_IDragSourceHelper, (void **)&helper)) && helper) {
            SHDRAGIMAGE sdi;
            BITMAP bm;
            if (GetObjectW(opt_ghost_bmp, sizeof(bm), &bm) > 0) {
                memset(&sdi, 0, sizeof(sdi));
                sdi.sizeDragImage.cx = bm.bmWidth;
                sdi.sizeDragImage.cy = bm.bmHeight;
                sdi.ptOffset.x = bm.bmWidth / 2;
                sdi.ptOffset.y = bm.bmHeight / 2;
                sdi.hbmpDragImage = opt_ghost_bmp;
                sdi.crColorKey = RGB(0, 0, 0);
                helper->lpVtbl->InitializeFromBitmap(helper, &sdi, &data_obj->iface);
            }
            helper->lpVtbl->Release(helper);
        }
    }

    DWORD effect = DROPEFFECT_NONE;
    HRESULT hr = DoDragDrop(&data_obj->iface, &drop_src->iface, DROPEFFECT_COPY, &effect);

    data_obj->iface.lpVtbl->Release(&data_obj->iface);
    drop_src->iface.lpVtbl->Release(&drop_src->iface);

    if (hr == DRAGDROP_S_DROP) {
        return (effect != DROPEFFECT_NONE) ? DM_DRAG_RES_COPIED : DM_DRAG_RES_CANCELLED;
    }
    if (hr == DRAGDROP_S_CANCEL) {
        return DM_DRAG_RES_CANCELLED;
    }
    return DM_DRAG_RES_FAILED;
}

#endif /* _WIN32 */
