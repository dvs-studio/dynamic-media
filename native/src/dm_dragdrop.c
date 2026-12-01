#include "dm_dragdrop.h"

#include "dm_paths.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool dm_str_case_eq(const char *a, const char *b) {
    if (!a || !b) {
        return false;
    }
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return false;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

bool dm_dragdrop_classify_paths(
    DmDropTargetZone zone,
    const DmDroppedPathItem *items,
    size_t count,
    DmDropPlan *out_plan) {
    if (!out_plan) {
        return false;
    }
    memset(out_plan, 0, sizeof(*out_plan));
    out_plan->zone = zone;
    out_plan->action = DM_DROP_ACTION_NONE;

    if (zone == DM_DROP_ZONE_NONE || !items || count == 0) {
        return false;
    }
    if (count > DM_MAX_DROP_ITEMS) {
        out_plan->action = DM_DROP_ACTION_REJECTED;
        snprintf(out_plan->status_note, sizeof(out_plan->status_note),
                 "Drop limit exceeded (max %d items).", DM_MAX_DROP_ITEMS);
        return false;
    }

    size_t dir_count = 0;
    size_t media_file_count = 0;
    char dirs[DM_MAX_DROP_ITEMS][DM_MAX_PATH];
    char media_files[DM_MAX_DROP_ITEMS][DM_MAX_PATH];
    char shared_parent[DM_MAX_PATH] = "";
    bool mixed_parents = false;

    for (size_t i = 0; i < count; i++) {
        if (!items[i].path[0]) {
            continue;
        }
        char norm[DM_MAX_PATH];
        if (!dm_normalize_path(items[i].path, norm, sizeof(norm))) {
            continue;
        }
        if (items[i].is_dir) {
            if (dir_count < DM_MAX_DROP_ITEMS) {
                snprintf(dirs[dir_count], DM_MAX_PATH, "%s", norm);
                dir_count++;
            }
        } else {
            DmMediaKind kind = dm_detect_media_kind(norm);
            if (kind == DM_MEDIA_UNKNOWN) {
                continue;
            }
            char parent[DM_MAX_PATH];
            if (!dm_path_parent(norm, parent, sizeof(parent))) {
                continue;
            }
            if (!shared_parent[0]) {
                snprintf(shared_parent, sizeof(shared_parent), "%s", parent);
            } else if (!dm_str_case_eq(shared_parent, parent)) {
                mixed_parents = true;
            }
            if (media_file_count < DM_MAX_DROP_ITEMS) {
                snprintf(media_files[media_file_count], DM_MAX_PATH, "%s", norm);
                media_file_count++;
            }
        }
    }

    if (zone == DM_DROP_ZONE_BOOKMARKS) {
        if (dir_count > 0 && media_file_count == 0) {
            out_plan->action = DM_DROP_ACTION_ADD_BOOKMARKS;
            for (size_t i = 0; i < dir_count; i++) {
                snprintf(out_plan->select_paths[i], DM_MAX_PATH, "%s", dirs[i]);
            }
            out_plan->select_count = dir_count;
            snprintf(out_plan->status_note, sizeof(out_plan->status_note),
                     "Drop to bookmark %zu folder(s).", dir_count);
            return true;
        }
        out_plan->action = DM_DROP_ACTION_REJECTED;
        snprintf(out_plan->status_note, sizeof(out_plan->status_note),
                 "Bookmarks accept folders only.");
        return false;
    }

    /* Gallery, Inspector, Tree */
    if (dir_count == 1 && media_file_count == 0) {
        out_plan->action = DM_DROP_ACTION_NAV_FOLDER;
        snprintf(out_plan->target_folder, sizeof(out_plan->target_folder), "%s", dirs[0]);
        snprintf(out_plan->status_note, sizeof(out_plan->status_note),
                 "Open folder in Dynamic Media.");
        return true;
    }
    if (dir_count > 1) {
        out_plan->action = DM_DROP_ACTION_REJECTED;
        snprintf(out_plan->status_note, sizeof(out_plan->status_note),
                 "Drop a single folder here or drop folders onto Bookmarks.");
        return false;
    }
    if (media_file_count > 0 && dir_count == 0) {
        if (mixed_parents) {
            out_plan->action = DM_DROP_ACTION_REJECTED;
            snprintf(out_plan->status_note, sizeof(out_plan->status_note),
                     "Dropped files must belong to the same folder.");
            return false;
        }
        out_plan->action = DM_DROP_ACTION_OPEN_FILE_AND_SELECT;
        snprintf(out_plan->target_folder, sizeof(out_plan->target_folder), "%s", shared_parent);
        for (size_t i = 0; i < media_file_count; i++) {
            snprintf(out_plan->select_paths[i], DM_MAX_PATH, "%s", media_files[i]);
        }
        out_plan->select_count = media_file_count;
        snprintf(out_plan->status_note, sizeof(out_plan->status_note),
                 "Open %zu dropped media item(s).", media_file_count);
        return true;
    }

    out_plan->action = DM_DROP_ACTION_REJECTED;
    snprintf(out_plan->status_note, sizeof(out_plan->status_note),
             "No supported media files or folders in drop.");
    return false;
}

#ifdef _WIN32

#include <oleidl.h>
#include <shellapi.h>

struct DmDropTargetHandle {
    IDropTarget iface;
    LONG ref_count;
    HWND hwnd;
    void *user_data;
    DmDropZoneHitTestFn hit_fn;
    DmDropFeedbackFn feedback_fn;
    DmDropCommitFn commit_fn;
    IDataObject *active_data_obj;
    bool has_valid_hdrop;
    DmDropPlan cached_plan;
    bool cached_ok;
};

static bool dm_extract_hdrop_plan(IDataObject *data_obj, DmDropTargetZone zone, DmDropPlan *out_plan, bool *out_has_hdrop) {
    *out_has_hdrop = false;
    if (!data_obj) {
        return false;
    }
    FORMATETC fmt = { CF_HDROP, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
    if (data_obj->lpVtbl->QueryGetData(data_obj, &fmt) != S_OK) {
        return false;
    }
    *out_has_hdrop = true;
    STGMEDIUM stg;
    memset(&stg, 0, sizeof(stg));
    if (FAILED(data_obj->lpVtbl->GetData(data_obj, &fmt, &stg))) {
        return false;
    }
    HDROP hdrop = (HDROP)stg.hGlobal;
    UINT total = DragQueryFileW(hdrop, 0xFFFFFFFFU, NULL, 0);
    if (total == 0) {
        ReleaseStgMedium(&stg);
        return false;
    }
    UINT cap = (total > DM_MAX_DROP_ITEMS + 1) ? (DM_MAX_DROP_ITEMS + 1) : total;
    DmDroppedPathItem *items = (DmDroppedPathItem *)calloc(cap, sizeof(DmDroppedPathItem));
    if (!items) {
        ReleaseStgMedium(&stg);
        return false;
    }
    for (UINT i = 0; i < cap; i++) {
        wchar_t wpath[MAX_PATH * 2];
        UINT len = DragQueryFileW(hdrop, i, wpath, (UINT)(sizeof(wpath) / sizeof(wpath[0])));
        if (len > 0) {
            DWORD attrs = GetFileAttributesW(wpath);
            if (attrs != INVALID_FILE_ATTRIBUTES) {
                items[i].is_dir = (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
                WideCharToMultiByte(CP_UTF8, 0, wpath, -1, items[i].path, DM_MAX_PATH, NULL, NULL);
            }
        }
    }
    bool ok = dm_dragdrop_classify_paths(zone, items, (size_t)cap, out_plan);
    free(items);
    ReleaseStgMedium(&stg);
    return ok;
}

static HRESULT STDMETHODCALLTYPE dm_dt_query_interface(IDropTarget *self, REFIID riid, void **ppv) {
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IDropTarget)) {
        *ppv = self;
        self->lpVtbl->AddRef(self);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE dm_dt_addref(IDropTarget *self) {
    DmDropTargetHandle *dt = (DmDropTargetHandle *)self;
    return (ULONG)InterlockedIncrement(&dt->ref_count);
}

static ULONG STDMETHODCALLTYPE dm_dt_release(IDropTarget *self) {
    DmDropTargetHandle *dt = (DmDropTargetHandle *)self;
    ULONG r = (ULONG)InterlockedDecrement(&dt->ref_count);
    if (r == 0) {
        if (dt->active_data_obj) {
            dt->active_data_obj->lpVtbl->Release(dt->active_data_obj);
            dt->active_data_obj = NULL;
        }
        free(dt);
    }
    return r;
}

static HRESULT STDMETHODCALLTYPE dm_dt_drag_enter(IDropTarget *self, IDataObject *data_obj, DWORD grfKeyState, POINTL pt, DWORD *pdwEffect) {
    (void)grfKeyState;
    DmDropTargetHandle *dt = (DmDropTargetHandle *)self;
    if (dt->active_data_obj) {
        dt->active_data_obj->lpVtbl->Release(dt->active_data_obj);
        dt->active_data_obj = NULL;
    }
    if (data_obj) {
        data_obj->lpVtbl->AddRef(data_obj);
        dt->active_data_obj = data_obj;
    }
    POINT cpt = { pt.x, pt.y };
    ScreenToClient(dt->hwnd, &cpt);
    DmDropTargetZone zone = dt->hit_fn ? dt->hit_fn(dt->user_data, cpt) : DM_DROP_ZONE_GALLERY;
    dt->cached_ok = dm_extract_hdrop_plan(data_obj, zone, &dt->cached_plan, &dt->has_valid_hdrop);
    if (pdwEffect) {
        *pdwEffect = (dt->has_valid_hdrop && dt->cached_ok) ? DROPEFFECT_LINK : DROPEFFECT_NONE;
    }
    if (dt->feedback_fn) {
        dt->feedback_fn(dt->user_data, zone, &dt->cached_plan, dt->has_valid_hdrop);
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE dm_dt_drag_over(IDropTarget *self, DWORD grfKeyState, POINTL pt, DWORD *pdwEffect) {
    (void)grfKeyState;
    DmDropTargetHandle *dt = (DmDropTargetHandle *)self;
    POINT cpt = { pt.x, pt.y };
    ScreenToClient(dt->hwnd, &cpt);
    DmDropTargetZone zone = dt->hit_fn ? dt->hit_fn(dt->user_data, cpt) : DM_DROP_ZONE_GALLERY;
    if (zone != dt->cached_plan.zone && dt->active_data_obj) {
        dt->cached_ok = dm_extract_hdrop_plan(dt->active_data_obj, zone, &dt->cached_plan, &dt->has_valid_hdrop);
    }
    if (pdwEffect) {
        *pdwEffect = (dt->has_valid_hdrop && dt->cached_ok) ? DROPEFFECT_LINK : DROPEFFECT_NONE;
    }
    if (dt->feedback_fn) {
        dt->feedback_fn(dt->user_data, zone, &dt->cached_plan, dt->has_valid_hdrop);
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE dm_dt_drag_leave(IDropTarget *self) {
    DmDropTargetHandle *dt = (DmDropTargetHandle *)self;
    if (dt->active_data_obj) {
        dt->active_data_obj->lpVtbl->Release(dt->active_data_obj);
        dt->active_data_obj = NULL;
    }
    if (dt->feedback_fn) {
        dt->feedback_fn(dt->user_data, DM_DROP_ZONE_NONE, NULL, false);
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE dm_dt_drop(IDropTarget *self, IDataObject *data_obj, DWORD grfKeyState, POINTL pt, DWORD *pdwEffect) {
    (void)grfKeyState;
    DmDropTargetHandle *dt = (DmDropTargetHandle *)self;
    if (dt->active_data_obj) {
        dt->active_data_obj->lpVtbl->Release(dt->active_data_obj);
        dt->active_data_obj = NULL;
    }
    POINT cpt = { pt.x, pt.y };
    ScreenToClient(dt->hwnd, &cpt);
    DmDropTargetZone zone = dt->hit_fn ? dt->hit_fn(dt->user_data, cpt) : DM_DROP_ZONE_GALLERY;
    DmDropPlan plan;
    bool has_hdrop = false;
    bool ok = dm_extract_hdrop_plan(data_obj, zone, &plan, &has_hdrop);
    if (dt->feedback_fn) {
        dt->feedback_fn(dt->user_data, DM_DROP_ZONE_NONE, NULL, false);
    }
    if (pdwEffect) {
        *pdwEffect = (has_hdrop && ok) ? DROPEFFECT_LINK : DROPEFFECT_NONE;
    }
    if (has_hdrop && ok && dt->commit_fn) {
        dt->commit_fn(dt->user_data, &plan);
    }
    return S_OK;
}

static IDropTargetVtbl DM_DROP_TARGET_VTBL = {
    dm_dt_query_interface,
    dm_dt_addref,
    dm_dt_release,
    dm_dt_drag_enter,
    dm_dt_drag_over,
    dm_dt_drag_leave,
    dm_dt_drop
};

DmDropTargetHandle *dm_dragdrop_register(
    HWND hwnd,
    void *user_data,
    DmDropZoneHitTestFn hit_fn,
    DmDropFeedbackFn feedback_fn,
    DmDropCommitFn commit_fn) {
    if (!hwnd) {
        return NULL;
    }
    DmDropTargetHandle *dt = (DmDropTargetHandle *)calloc(1, sizeof(DmDropTargetHandle));
    if (!dt) {
        return NULL;
    }
    dt->iface.lpVtbl = &DM_DROP_TARGET_VTBL;
    dt->ref_count = 1;
    dt->hwnd = hwnd;
    dt->user_data = user_data;
    dt->hit_fn = hit_fn;
    dt->feedback_fn = feedback_fn;
    dt->commit_fn = commit_fn;
    if (FAILED(RegisterDragDrop(hwnd, &dt->iface))) {
        free(dt);
        return NULL;
    }
    return dt;
}

void dm_dragdrop_revoke(DmDropTargetHandle *handle) {
    if (!handle) {
        return;
    }
    RevokeDragDrop(handle->hwnd);
    handle->iface.lpVtbl->Release(&handle->iface);
}

#endif /* _WIN32 */
