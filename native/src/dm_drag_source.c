#ifndef COBJMACROS
#define COBJMACROS
#endif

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

typedef struct DmStoredFormat {
    FORMATETC fmt;
    STGMEDIUM med;
} DmStoredFormat;

typedef struct DmDropSourceObj {
    IDropSource iface;
    LONG ref_count;
} DmDropSourceObj;

typedef struct DmEnumFormatEtc {
    IEnumFORMATETC iface;
    LONG ref_count;
    ULONG index;
    ULONG count;
    FORMATETC *formats;
} DmEnumFormatEtc;

typedef struct DmDataObjectObj {
    IDataObject iface;
    LONG ref_count;
    DmStoredFormat *entries;
    size_t entry_count;
    size_t entry_cap;
} DmDataObjectObj;

static HRESULT dm_copy_stg_medium(const STGMEDIUM *src, STGMEDIUM *dst) {
    if (!src || !dst) return E_POINTER;
    memset(dst, 0, sizeof(*dst));
    if (src->tymed == TYMED_HGLOBAL) {
        if (!src->hGlobal) return DV_E_STGMEDIUM;
        SIZE_T sz = GlobalSize(src->hGlobal);
        HGLOBAL copy = GlobalAlloc(GMEM_MOVEABLE, sz > 0 ? sz : 1);
        if (!copy) return E_OUTOFMEMORY;
        void *p_src = GlobalLock(src->hGlobal);
        void *p_dst = GlobalLock(copy);
        if (!p_src || !p_dst) {
            if (p_src) GlobalUnlock(src->hGlobal);
            if (p_dst) GlobalUnlock(copy);
            GlobalFree(copy);
            return E_OUTOFMEMORY;
        }
        if (sz > 0) memcpy(p_dst, p_src, sz);
        GlobalUnlock(copy);
        GlobalUnlock(src->hGlobal);
        dst->tymed = TYMED_HGLOBAL;
        dst->hGlobal = copy;
        dst->pUnkForRelease = NULL;
        return S_OK;
    }
    if (src->tymed == TYMED_ISTREAM && src->pstm) {
        dst->tymed = TYMED_ISTREAM;
        dst->pstm = src->pstm;
        dst->pstm->lpVtbl->AddRef(dst->pstm);
        dst->pUnkForRelease = NULL;
        return S_OK;
    }
    if (src->tymed == TYMED_ISTORAGE && src->pstg) {
        dst->tymed = TYMED_ISTORAGE;
        dst->pstg = src->pstg;
        dst->pstg->lpVtbl->AddRef(dst->pstg);
        dst->pUnkForRelease = NULL;
        return S_OK;
    }
    return DV_E_TYMED;
}

static bool dm_format_matches(const FORMATETC *a, const FORMATETC *b) {
    if (!a || !b) return false;
    return a->cfFormat == b->cfFormat &&
           a->dwAspect == b->dwAspect &&
           a->lindex == b->lindex &&
           ((a->tymed & b->tymed) != 0);
}

static HRESULT dm_data_obj_store(
    DmDataObjectObj *d,
    const FORMATETC *pfmt,
    const STGMEDIUM *pmed,
    BOOL take_ownership) {
    if (!d || !pfmt || !pmed) return E_POINTER;

    STGMEDIUM owned;
    memset(&owned, 0, sizeof(owned));
    if (take_ownership) {
        owned = *pmed;
    } else {
        HRESULT hr = dm_copy_stg_medium(pmed, &owned);
        if (FAILED(hr)) return hr;
    }

    for (size_t i = 0; i < d->entry_count; ++i) {
        if (d->entries[i].fmt.cfFormat == pfmt->cfFormat &&
            d->entries[i].fmt.dwAspect == pfmt->dwAspect &&
            d->entries[i].fmt.lindex == pfmt->lindex) {
            ReleaseStgMedium(&d->entries[i].med);
            d->entries[i].fmt = *pfmt;
            d->entries[i].fmt.ptd = NULL;
            d->entries[i].med = owned;
            return S_OK;
        }
    }

    if (d->entry_count == d->entry_cap) {
        size_t new_cap = d->entry_cap ? d->entry_cap * 2u : 8u;
        DmStoredFormat *grown = (DmStoredFormat *)realloc(d->entries, new_cap * sizeof(DmStoredFormat));
        if (!grown) {
            if (!take_ownership) {
                ReleaseStgMedium(&owned);
            }
            return E_OUTOFMEMORY;
        }
        d->entries = grown;
        d->entry_cap = new_cap;
    }

    DmStoredFormat *slot = &d->entries[d->entry_count++];
    memset(slot, 0, sizeof(*slot));
    slot->fmt = *pfmt;
    slot->fmt.ptd = NULL;
    slot->med = owned;
    return S_OK;
}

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
    if (r == 0) {
        free(e->formats);
        free(e);
    }
    return r;
}

static HRESULT STDMETHODCALLTYPE dm_ef_next(IEnumFORMATETC *self, ULONG celt, FORMATETC *rgelt, ULONG *pceltFetched) {
    DmEnumFormatEtc *e = (DmEnumFormatEtc *)self;
    if (!rgelt) return E_POINTER;
    if (pceltFetched) *pceltFetched = 0;
    if (celt == 0) return S_OK;

    ULONG copied = 0;
    while (copied < celt && e->index < e->count) {
        rgelt[copied++] = e->formats[e->index++];
    }
    if (pceltFetched) *pceltFetched = copied;
    return (copied == celt) ? S_OK : S_FALSE;
}

static HRESULT STDMETHODCALLTYPE dm_ef_skip(IEnumFORMATETC *self, ULONG celt) {
    DmEnumFormatEtc *e = (DmEnumFormatEtc *)self;
    e->index += celt;
    return (e->index <= e->count) ? S_OK : S_FALSE;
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
    c->count = e->count;
    if (e->count > 0 && e->formats) {
        c->formats = (FORMATETC *)malloc(e->count * sizeof(FORMATETC));
        if (!c->formats) {
            free(c);
            return E_OUTOFMEMORY;
        }
        memcpy(c->formats, e->formats, e->count * sizeof(FORMATETC));
    }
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
        for (size_t i = 0; i < d->entry_count; ++i) {
            ReleaseStgMedium(&d->entries[i].med);
        }
        free(d->entries);
        free(d);
    }
    return r;
}

static HRESULT STDMETHODCALLTYPE dm_do_get_data(IDataObject *self, FORMATETC *pfmt, STGMEDIUM *pmed) {
    DmDataObjectObj *d = (DmDataObjectObj *)self;
    if (!pfmt || !pmed) return E_POINTER;
    memset(pmed, 0, sizeof(*pmed));
    for (size_t i = 0; i < d->entry_count; ++i) {
        if (dm_format_matches(&d->entries[i].fmt, pfmt)) {
            return dm_copy_stg_medium(&d->entries[i].med, pmed);
        }
    }
    return DV_E_FORMATETC;
}

static HRESULT STDMETHODCALLTYPE dm_do_get_data_here(IDataObject *self, FORMATETC *pfmt, STGMEDIUM *pmed) {
    (void)self; (void)pfmt; (void)pmed;
    return DATA_E_FORMATETC;
}

static HRESULT STDMETHODCALLTYPE dm_do_query_get_data(IDataObject *self, FORMATETC *pfmt) {
    DmDataObjectObj *d = (DmDataObjectObj *)self;
    if (!pfmt) return E_POINTER;
    for (size_t i = 0; i < d->entry_count; ++i) {
        if (dm_format_matches(&d->entries[i].fmt, pfmt)) {
            return S_OK;
        }
    }
    return DV_E_FORMATETC;
}

static HRESULT STDMETHODCALLTYPE dm_do_get_canon(IDataObject *self, FORMATETC *in, FORMATETC *out) {
    (void)self; (void)in;
    if (out) out->ptd = NULL;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE dm_do_set_data(IDataObject *self, FORMATETC *pfmt, STGMEDIUM *pmed, BOOL release) {
    DmDataObjectObj *d = (DmDataObjectObj *)self;
    if (!pfmt || !pmed) return E_POINTER;
    return dm_data_obj_store(d, pfmt, pmed, release);
}

static HRESULT STDMETHODCALLTYPE dm_do_enum_fmt(IDataObject *self, DWORD dir, IEnumFORMATETC **ppenum) {
    DmDataObjectObj *d = (DmDataObjectObj *)self;
    if (!ppenum) return E_POINTER;
    *ppenum = NULL;
    if (dir != DATADIR_GET) {
        return E_NOTIMPL;
    }
    DmEnumFormatEtc *e = (DmEnumFormatEtc *)calloc(1, sizeof(DmEnumFormatEtc));
    if (!e) return E_OUTOFMEMORY;
    e->iface.lpVtbl = &DM_ENUM_FMT_VTBL;
    e->ref_count = 1;
    e->count = (ULONG)d->entry_count;
    if (d->entry_count > 0) {
        e->formats = (FORMATETC *)malloc(d->entry_count * sizeof(FORMATETC));
        if (!e->formats) {
            free(e);
            return E_OUTOFMEMORY;
        }
        for (size_t i = 0; i < d->entry_count; ++i) {
            e->formats[i] = d->entries[i].fmt;
        }
    }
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
    const size_t max_chars = (SIZE_MAX - sizeof(DROPFILES)) / sizeof(wchar_t);
    for (size_t i = 0; i < path_count; i++) {
        if (!paths[i] || !paths[i][0]) continue;
        DWORD attrs = GetFileAttributesW(paths[i]);
        if (attrs == INVALID_FILE_ATTRIBUTES) continue;
        size_t len = wcslen(paths[i]);
        if (len + 1 > max_chars - total_chars) {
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

DmDragResult dm_drag_source_begin_files_ex(
    HWND owner,
    const wchar_t *const *paths,
    size_t path_count,
    HBITMAP opt_ghost_bmp,
    DWORD allowed_effects,
    DWORD *out_performed_effect) {
    (void)owner;
    if (out_performed_effect) *out_performed_effect = DROPEFFECT_NONE;
    allowed_effects &= (DROPEFFECT_COPY | DROPEFFECT_MOVE);
    if (allowed_effects == 0) {
        allowed_effects = DROPEFFECT_COPY | DROPEFFECT_MOVE;
    }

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

    drop_src->iface.lpVtbl = &DM_DROP_SOURCE_VTBL;
    drop_src->ref_count = 1;

    FORMATETC hdrop_fmt = { CF_HDROP, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
    STGMEDIUM hdrop_med;
    memset(&hdrop_med, 0, sizeof(hdrop_med));
    hdrop_med.tymed = TYMED_HGLOBAL;
    hdrop_med.hGlobal = hg;
    if (FAILED(dm_data_obj_store(data_obj, &hdrop_fmt, &hdrop_med, TRUE))) {
        GlobalFree(hg);
        data_obj->iface.lpVtbl->Release(&data_obj->iface);
        drop_src->iface.lpVtbl->Release(&drop_src->iface);
        return DM_DRAG_RES_FAILED;
    }

    CLIPFORMAT cf_pref = (CLIPFORMAT)RegisterClipboardFormatW(CFSTR_PREFERREDDROPEFFECT);
    if (cf_pref != 0) {
        HGLOBAL hpref = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(DWORD));
        if (hpref) {
            DWORD *pdw = (DWORD *)GlobalLock(hpref);
            if (pdw) {
                *pdw = (allowed_effects & DROPEFFECT_COPY) ? DROPEFFECT_COPY : DROPEFFECT_MOVE;
                GlobalUnlock(hpref);
                FORMATETC pf_fmt = { cf_pref, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
                STGMEDIUM pf_med;
                memset(&pf_med, 0, sizeof(pf_med));
                pf_med.tymed = TYMED_HGLOBAL;
                pf_med.hGlobal = hpref;
                if (FAILED(dm_data_obj_store(data_obj, &pf_fmt, &pf_med, TRUE))) {
                    GlobalFree(hpref);
                }
            } else {
                GlobalFree(hpref);
            }
        }
    }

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
    HRESULT hr = DoDragDrop(&data_obj->iface, &drop_src->iface, allowed_effects, &effect);

    if (effect == DROPEFFECT_NONE) {
        CLIPFORMAT cf_perf = (CLIPFORMAT)RegisterClipboardFormatW(CFSTR_PERFORMEDDROPEFFECT);
        if (cf_perf != 0) {
            FORMATETC pf_fmt = { cf_perf, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
            STGMEDIUM pf_med;
            if (SUCCEEDED(data_obj->iface.lpVtbl->GetData(&data_obj->iface, &pf_fmt, &pf_med))) {
                DWORD *pdw = (DWORD *)GlobalLock(pf_med.hGlobal);
                if (pdw) {
                    effect = *pdw;
                    GlobalUnlock(pf_med.hGlobal);
                }
                ReleaseStgMedium(&pf_med);
            }
        }
    }

    if (out_performed_effect) *out_performed_effect = effect;

    data_obj->iface.lpVtbl->Release(&data_obj->iface);
    drop_src->iface.lpVtbl->Release(&drop_src->iface);

    if (hr == DRAGDROP_S_DROP) {
        if ((effect & DROPEFFECT_MOVE) != 0) return DM_DRAG_RES_MOVED;
        if ((effect & DROPEFFECT_COPY) != 0) return DM_DRAG_RES_COPIED;
        return DM_DRAG_RES_CANCELLED;
    }
    if (hr == DRAGDROP_S_CANCEL) {
        return DM_DRAG_RES_CANCELLED;
    }
    return DM_DRAG_RES_FAILED;
}

DmDragResult dm_drag_source_begin_files(
    HWND owner,
    const wchar_t *const *paths,
    size_t path_count,
    HBITMAP opt_ghost_bmp) {
    return dm_drag_source_begin_files_ex(
        owner,
        paths,
        path_count,
        opt_ghost_bmp,
        DROPEFFECT_COPY | DROPEFFECT_MOVE,
        NULL);
}

#endif /* _WIN32 */
