#ifndef COBJMACROS
#define COBJMACROS
#endif

#include "dm_dragdrop.h"

#include "dm_paths.h"
#include "dm_shell_actions.h"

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

void dm_drop_plan_free(DmDropPlan *plan) {
    if (!plan) {
        return;
    }
    free(plan->select_paths);
    free(plan->select_is_dir);
    memset(plan, 0, sizeof(*plan));
}

bool dm_drop_plan_clone(DmDropPlan *dst, const DmDropPlan *src) {
    if (!dst || !src) {
        return false;
    }
    dm_drop_plan_free(dst);
    *dst = *src;
    dst->select_paths = NULL;
    dst->select_is_dir = NULL;
    if (src->select_count > 0 && src->select_paths) {
        dst->select_paths = (char (*)[DM_MAX_PATH])calloc(src->select_count, sizeof(*dst->select_paths));
        if (!dst->select_paths) {
            dst->select_count = 0;
            return false;
        }
        memcpy(dst->select_paths, src->select_paths, src->select_count * sizeof(*dst->select_paths));
    }
    if (src->select_count > 0 && src->select_is_dir) {
        dst->select_is_dir = (bool *)calloc(src->select_count, sizeof(bool));
        if (!dst->select_is_dir) {
            free(dst->select_paths);
            dst->select_paths = NULL;
            dst->select_count = 0;
            return false;
        }
        memcpy(dst->select_is_dir, src->select_is_dir, src->select_count * sizeof(bool));
    }
    return true;
}

bool dm_path_is_same_or_descendant(const char *parent_dir, const char *candidate_path) {
    if (!parent_dir || !*parent_dir || !candidate_path || !*candidate_path) {
        return false;
    }
    char np[DM_MAX_PATH];
    char nc[DM_MAX_PATH];
    if (!dm_normalize_path(parent_dir, np, sizeof(np)) ||
        !dm_normalize_path(candidate_path, nc, sizeof(nc))) {
        return false;
    }
    size_t plen = strlen(np);
    size_t clen = strlen(nc);
    if (clen < plen) {
        return false;
    }
    for (size_t i = 0; i < plen; ++i) {
        if (tolower((unsigned char)np[i]) != tolower((unsigned char)nc[i])) {
            return false;
        }
    }
    if (clen == plen) {
        return true;
    }
    if (plen > 0 && (np[plen - 1] == '\\' || np[plen - 1] == '/')) {
        return true;
    }
    return nc[plen] == '\\' || nc[plen] == '/';
}

bool dm_transfer_make_unique_name(
    const char *leaf_name,
    bool is_dir,
    int attempt,
    char *out_name,
    size_t out_cap) {
    if (!leaf_name || !*leaf_name || !out_name || out_cap < 8 || attempt < 1) {
        return false;
    }
    if (is_dir) {
        int n = snprintf(out_name, out_cap, "%s (%d)", leaf_name, attempt);
        return n > 0 && (size_t)n < out_cap;
    }
    const char *dot = strrchr(leaf_name, '.');
    if (!dot || dot == leaf_name) {
        int n = snprintf(out_name, out_cap, "%s (%d)", leaf_name, attempt);
        return n > 0 && (size_t)n < out_cap;
    }
    size_t stem_len = (size_t)(dot - leaf_name);
    if (stem_len >= out_cap - 16) {
        stem_len = out_cap - 16;
    }
    char stem[DM_MAX_PATH];
    memcpy(stem, leaf_name, stem_len);
    stem[stem_len] = '\0';
    int n = snprintf(out_name, out_cap, "%s (%d)%s", stem, attempt, dot);
    return n > 0 && (size_t)n < out_cap;
}

static bool dm_plan_alloc_slots(DmDropPlan *plan, size_t count) {
    free(plan->select_paths);
    free(plan->select_is_dir);
    plan->select_paths = NULL;
    plan->select_is_dir = NULL;
    plan->select_count = 0;
    if (count == 0) {
        return true;
    }
    plan->select_paths = (char (*)[DM_MAX_PATH])calloc(count, sizeof(*plan->select_paths));
    plan->select_is_dir = (bool *)calloc(count, sizeof(bool));
    if (!plan->select_paths || !plan->select_is_dir) {
        free(plan->select_paths);
        free(plan->select_is_dir);
        plan->select_paths = NULL;
        plan->select_is_dir = NULL;
        return false;
    }
    return true;
}

bool dm_dragdrop_classify_with_context(
    const DmDropContext *ctx,
    const DmDroppedPathItem *items,
    size_t count,
    DmDropPlan *out_plan) {
    if (!out_plan) {
        return false;
    }
    dm_drop_plan_free(out_plan);
    if (!ctx) {
        return false;
    }

    out_plan->zone = ctx->zone;
    out_plan->action = DM_DROP_ACTION_NONE;
    out_plan->ole_effect = DM_OLE_EFFECT_NONE;

    if (ctx->zone == DM_DROP_ZONE_NONE || !items || count == 0) {
        return false;
    }
    if (count > DM_SAFE_MAX_DROP_ITEMS) {
        out_plan->action = DM_DROP_ACTION_REJECTED;
        snprintf(out_plan->status_note, sizeof(out_plan->status_note),
                 "Drop safety limit exceeded (max %u items).", (unsigned)DM_SAFE_MAX_DROP_ITEMS);
        return false;
    }

    bool transfer_mode = ctx->dest_is_folder && ctx->dest_folder[0] &&
                         !ctx->nav_gesture && !ctx->is_home_bookmarks_view &&
                         ctx->zone != DM_DROP_ZONE_BOOKMARKS &&
                         ctx->zone != DM_DROP_ZONE_LOCATION;

    if (transfer_mode) {
        char norm_dest[DM_MAX_PATH];
        if (!dm_normalize_path(ctx->dest_folder, norm_dest, sizeof(norm_dest))) {
            out_plan->action = DM_DROP_ACTION_REJECTED;
            snprintf(out_plan->status_note, sizeof(out_plan->status_note), "Invalid destination folder.");
            return false;
        }

        if (!dm_plan_alloc_slots(out_plan, count)) {
            out_plan->action = DM_DROP_ACTION_REJECTED;
            snprintf(out_plan->status_note, sizeof(out_plan->status_note), "Out of memory processing drop.");
            return false;
        }

        size_t valid_n = 0;
        size_t skipped_cache = 0;
        bool has_self_or_desc = false;
        bool all_already_in_dest = true;

        for (size_t i = 0; i < count; ++i) {
            if (!items[i].path[0]) continue;
            char norm[DM_MAX_PATH];
            if (!dm_normalize_path(items[i].path, norm, sizeof(norm))) continue;
            if (dm_shell_is_cache_internal_path(norm)) {
                ++skipped_cache;
                continue;
            }
            if (items[i].is_dir && dm_path_is_same_or_descendant(norm, norm_dest)) {
                has_self_or_desc = true;
                continue;
            }
            char src_parent[DM_MAX_PATH] = "";
            if (!dm_path_parent(norm, src_parent, sizeof(src_parent)) ||
                !dm_str_case_eq(src_parent, norm_dest)) {
                all_already_in_dest = false;
            }
            dm_copy_str(out_plan->select_paths[valid_n], DM_MAX_PATH, norm);
            out_plan->select_is_dir[valid_n] = items[i].is_dir;
            ++valid_n;
        }

        out_plan->skipped_cache_count = skipped_cache;
        if (valid_n == 0) {
            dm_drop_plan_free(out_plan);
            out_plan->zone = ctx->zone;
            out_plan->action = DM_DROP_ACTION_REJECTED;
            snprintf(out_plan->status_note, sizeof(out_plan->status_note),
                     has_self_or_desc
                         ? "Cannot drop a folder into itself or its subfolder."
                         : (skipped_cache > 0
                                ? "Internal .Xcache items cannot be transferred."
                                : "No valid files or folders to transfer."));
            return false;
        }

        bool want_move = false;
        if (ctx->shift_move_requested && ctx->source_allows_move) {
            want_move = true;
        } else if (!ctx->source_allows_copy && ctx->source_allows_move) {
            want_move = true;
        } else if (!ctx->source_allows_copy && !ctx->source_allows_move) {
            /* Default fallback for synthetic test contexts */
            want_move = ctx->shift_move_requested;
        }

        if (want_move && all_already_in_dest) {
            dm_drop_plan_free(out_plan);
            out_plan->zone = ctx->zone;
            out_plan->action = DM_DROP_ACTION_REJECTED;
            snprintf(out_plan->status_note, sizeof(out_plan->status_note),
                     "Items are already inside this folder.");
            return false;
        }

        dm_copy_str(out_plan->target_folder, sizeof(out_plan->target_folder), norm_dest);
        out_plan->select_count = valid_n;
        out_plan->action = want_move ? DM_DROP_ACTION_MOVE_FILES : DM_DROP_ACTION_COPY_FILES;
        out_plan->ole_effect = want_move ? DM_OLE_EFFECT_MOVE : DM_OLE_EFFECT_COPY;
        snprintf(out_plan->status_note, sizeof(out_plan->status_note),
                 "%s %zu item(s) to %.110s",
                 want_move ? "Move" : "Copy",
                 valid_n,
                 norm_dest);
        return true;
    }

    /* Navigation / Bookmarks / Open-Location classification */
    DmDroppedPathItem *dirs = (DmDroppedPathItem *)calloc(count, sizeof(DmDroppedPathItem));
    DmDroppedPathItem *files = (DmDroppedPathItem *)calloc(count, sizeof(DmDroppedPathItem));
    if (!dirs || !files) {
        free(dirs);
        free(files);
        out_plan->action = DM_DROP_ACTION_REJECTED;
        snprintf(out_plan->status_note, sizeof(out_plan->status_note), "Out of memory.");
        return false;
    }

    size_t dir_count = 0;
    size_t media_file_count = 0;
    char shared_parent[DM_MAX_PATH] = "";
    bool mixed_parents = false;

    for (size_t i = 0; i < count; ++i) {
        if (!items[i].path[0]) continue;
        char norm[DM_MAX_PATH];
        if (!dm_normalize_path(items[i].path, norm, sizeof(norm))) continue;
        if (dm_shell_is_cache_internal_path(norm)) {
            ++out_plan->skipped_cache_count;
            continue;
        }
        if (items[i].is_dir) {
            dm_copy_str(dirs[dir_count].path, DM_MAX_PATH, norm);
            dirs[dir_count].is_dir = true;
            ++dir_count;
        } else {
            DmMediaKind kind = dm_detect_media_kind(norm);
            if (kind == DM_MEDIA_UNKNOWN) {
                continue;
            }
            char parent[DM_MAX_PATH];
            if (!dm_path_parent(norm, parent, sizeof(parent))) continue;
            if (!shared_parent[0]) {
                dm_copy_str(shared_parent, sizeof(shared_parent), parent);
            } else if (!dm_str_case_eq(shared_parent, parent)) {
                mixed_parents = true;
            }
            dm_copy_str(files[media_file_count].path, DM_MAX_PATH, norm);
            files[media_file_count].is_dir = false;
            ++media_file_count;
        }
    }

    if (ctx->zone == DM_DROP_ZONE_BOOKMARKS) {
        if (dir_count > 0 && media_file_count == 0 && dm_plan_alloc_slots(out_plan, dir_count)) {
            out_plan->action = DM_DROP_ACTION_ADD_BOOKMARKS;
            out_plan->ole_effect = DM_OLE_EFFECT_COPY;
            for (size_t i = 0; i < dir_count; ++i) {
                dm_copy_str(out_plan->select_paths[i], DM_MAX_PATH, dirs[i].path);
                out_plan->select_is_dir[i] = true;
            }
            out_plan->select_count = dir_count;
            snprintf(out_plan->status_note, sizeof(out_plan->status_note),
                     "Drop to bookmark %zu folder(s).", dir_count);
            free(dirs);
            free(files);
            return true;
        }
        free(dirs);
        free(files);
        out_plan->action = DM_DROP_ACTION_REJECTED;
        snprintf(out_plan->status_note, sizeof(out_plan->status_note),
                 "Bookmarks accept folders only.");
        return false;
    }

    if (dir_count == 1 && media_file_count == 0) {
        out_plan->action = DM_DROP_ACTION_NAV_FOLDER;
        out_plan->ole_effect = DM_OLE_EFFECT_COPY;
        dm_copy_str(out_plan->target_folder, sizeof(out_plan->target_folder), dirs[0].path);
        snprintf(out_plan->status_note, sizeof(out_plan->status_note),
                 "Open folder in Dynamic Media.");
        free(dirs);
        free(files);
        return true;
    }
    if (dir_count > 1) {
        free(dirs);
        free(files);
        out_plan->action = DM_DROP_ACTION_REJECTED;
        snprintf(out_plan->status_note, sizeof(out_plan->status_note),
                 "Drop a single folder here to open or drop folders onto Bookmarks.");
        return false;
    }
    if (media_file_count > 0 && dir_count == 0) {
        if (mixed_parents) {
            free(dirs);
            free(files);
            out_plan->action = DM_DROP_ACTION_REJECTED;
            snprintf(out_plan->status_note, sizeof(out_plan->status_note),
                     "Hold nothing over a folder to copy mixed files, or drop same-folder files to open.");
            return false;
        }
        if (dm_plan_alloc_slots(out_plan, media_file_count)) {
            out_plan->action = DM_DROP_ACTION_OPEN_FILE_AND_SELECT;
            out_plan->ole_effect = DM_OLE_EFFECT_COPY;
            dm_copy_str(out_plan->target_folder, sizeof(out_plan->target_folder), shared_parent);
            for (size_t i = 0; i < media_file_count; ++i) {
                dm_copy_str(out_plan->select_paths[i], DM_MAX_PATH, files[i].path);
                out_plan->select_is_dir[i] = false;
            }
            out_plan->select_count = media_file_count;
            snprintf(out_plan->status_note, sizeof(out_plan->status_note),
                     "Open %zu dropped media item(s).", media_file_count);
            free(dirs);
            free(files);
            return true;
        }
    }

    free(dirs);
    free(files);
    out_plan->action = DM_DROP_ACTION_REJECTED;
    snprintf(out_plan->status_note, sizeof(out_plan->status_note),
             "No supported media files or folders in drop.");
    return false;
}

bool dm_dragdrop_classify_paths(
    DmDropTargetZone zone,
    const DmDroppedPathItem *items,
    size_t count,
    DmDropPlan *out_plan) {
    DmDropContext ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.zone = zone;
    ctx.source_allows_copy = true;
    ctx.source_allows_move = true;
    return dm_dragdrop_classify_with_context(&ctx, items, count, out_plan);
}

#ifdef _WIN32

#include <oleidl.h>
#include <shellapi.h>
#include <shlobj.h>

struct DmDropTargetHandle {
    IDropTarget iface;
    LONG ref_count;
    HWND hwnd;
    void *user_data;
    DmDropZoneHitTestFn hit_fn;
    DmDropContextResolveFn ctx_fn;
    DmDropFeedbackFn feedback_fn;
    DmDropCommitFn commit_fn;
    IDataObject *active_data_obj;
    bool has_valid_hdrop;
    DmDropContext cached_ctx;
    DmDropPlan cached_plan;
    bool cached_ok;
};

static DWORD dm_ole_effect_to_win32(uint32_t eff) {
    if (eff == DM_OLE_EFFECT_MOVE) return DROPEFFECT_MOVE;
    if (eff == DM_OLE_EFFECT_COPY) return DROPEFFECT_COPY;
    return DROPEFFECT_NONE;
}

static bool dm_extract_hdrop_plan(
    IDataObject *data_obj,
    const DmDropContext *ctx,
    DmDropPlan *out_plan,
    bool *out_has_hdrop) {
    *out_has_hdrop = false;
    dm_drop_plan_free(out_plan);
    if (!data_obj || !ctx) {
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
    if (total > DM_SAFE_MAX_DROP_ITEMS) {
        ReleaseStgMedium(&stg);
        out_plan->zone = ctx->zone;
        out_plan->action = DM_DROP_ACTION_REJECTED;
        snprintf(out_plan->status_note, sizeof(out_plan->status_note),
                 "Drop safety limit exceeded (%u items; max %u).", total, (unsigned)DM_SAFE_MAX_DROP_ITEMS);
        return false;
    }

    DmDroppedPathItem *items = (DmDroppedPathItem *)calloc(total, sizeof(DmDroppedPathItem));
    if (!items) {
        ReleaseStgMedium(&stg);
        return false;
    }
    for (UINT i = 0; i < total; i++) {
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
    bool ok = dm_dragdrop_classify_with_context(ctx, items, (size_t)total, out_plan);
    free(items);
    ReleaseStgMedium(&stg);
    return ok;
}

static void dm_notify_source_performed_effect(IDataObject *data_obj, DWORD effect) {
    if (!data_obj || effect == DROPEFFECT_NONE) return;
    static const wchar_t *kCfNames[2] = { CFSTR_PERFORMEDDROPEFFECT, CFSTR_LOGICALPERFORMEDDROPEFFECT };
    for (size_t i = 0; i < 2; ++i) {
        CLIPFORMAT cf = (CLIPFORMAT)RegisterClipboardFormatW(kCfNames[i]);
        if (cf == 0) continue;
        HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(DWORD));
        if (!hg) continue;
        DWORD *pdw = (DWORD *)GlobalLock(hg);
        if (pdw) {
            *pdw = effect;
            GlobalUnlock(hg);
            FORMATETC fmt = { cf, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
            STGMEDIUM med;
            memset(&med, 0, sizeof(med));
            med.tymed = TYMED_HGLOBAL;
            med.hGlobal = hg;
            if (FAILED(data_obj->lpVtbl->SetData(data_obj, &fmt, &med, TRUE))) {
                GlobalFree(hg);
            }
        } else {
            GlobalFree(hg);
        }
    }
}

static void dm_resolve_drop_context(
    const DmDropTargetHandle *dt,
    POINT client_pt,
    DWORD key_state,
    DWORD source_ok_effects,
    DmDropContext *out_ctx) {
    memset(out_ctx, 0, sizeof(*out_ctx));
    out_ctx->source_allows_copy = (source_ok_effects & DROPEFFECT_COPY) != 0 || source_ok_effects == 0;
    out_ctx->source_allows_move = (source_ok_effects & DROPEFFECT_MOVE) != 0;
    out_ctx->shift_move_requested = ((key_state & MK_SHIFT) != 0) && ((key_state & MK_CONTROL) == 0);
    out_ctx->nav_gesture = (key_state & MK_ALT) != 0;
    if (dt->ctx_fn) {
        dt->ctx_fn(dt->user_data, client_pt, key_state, source_ok_effects, out_ctx);
    } else if (dt->hit_fn) {
        out_ctx->zone = dt->hit_fn(dt->user_data, client_pt);
    } else {
        out_ctx->zone = DM_DROP_ZONE_GALLERY;
    }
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
        dm_drop_plan_free(&dt->cached_plan);
        free(dt);
    }
    return r;
}

static HRESULT STDMETHODCALLTYPE dm_dt_drag_enter(IDropTarget *self, IDataObject *data_obj, DWORD grfKeyState, POINTL pt, DWORD *pdwEffect) {
    DmDropTargetHandle *dt = (DmDropTargetHandle *)self;
    DWORD source_ok = pdwEffect ? *pdwEffect : (DROPEFFECT_COPY | DROPEFFECT_MOVE);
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
    dm_resolve_drop_context(dt, cpt, grfKeyState, source_ok, &dt->cached_ctx);
    dt->cached_ok = dm_extract_hdrop_plan(data_obj, &dt->cached_ctx, &dt->cached_plan, &dt->has_valid_hdrop);
    if (pdwEffect) {
        *pdwEffect = (dt->has_valid_hdrop && dt->cached_ok)
            ? dm_ole_effect_to_win32(dt->cached_plan.ole_effect)
            : DROPEFFECT_NONE;
    }
    if (dt->feedback_fn) {
        dt->feedback_fn(dt->user_data, dt->cached_ctx.zone, &dt->cached_plan, dt->has_valid_hdrop);
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE dm_dt_drag_over(IDropTarget *self, DWORD grfKeyState, POINTL pt, DWORD *pdwEffect) {
    DmDropTargetHandle *dt = (DmDropTargetHandle *)self;
    DWORD source_ok = pdwEffect ? *pdwEffect : (DROPEFFECT_COPY | DROPEFFECT_MOVE);
    POINT cpt = { pt.x, pt.y };
    ScreenToClient(dt->hwnd, &cpt);
    DmDropContext next_ctx;
    dm_resolve_drop_context(dt, cpt, grfKeyState, source_ok, &next_ctx);

    bool ctx_changed = (next_ctx.zone != dt->cached_ctx.zone ||
                        next_ctx.dest_is_folder != dt->cached_ctx.dest_is_folder ||
                        next_ctx.nav_gesture != dt->cached_ctx.nav_gesture ||
                        next_ctx.shift_move_requested != dt->cached_ctx.shift_move_requested ||
                        !dm_str_case_eq(next_ctx.dest_folder, dt->cached_ctx.dest_folder));

    if (ctx_changed && dt->active_data_obj) {
        dt->cached_ctx = next_ctx;
        dt->cached_ok = dm_extract_hdrop_plan(dt->active_data_obj, &next_ctx, &dt->cached_plan, &dt->has_valid_hdrop);
    }
    if (pdwEffect) {
        *pdwEffect = (dt->has_valid_hdrop && dt->cached_ok)
            ? dm_ole_effect_to_win32(dt->cached_plan.ole_effect)
            : DROPEFFECT_NONE;
    }
    if (dt->feedback_fn) {
        dt->feedback_fn(dt->user_data, next_ctx.zone, &dt->cached_plan, dt->has_valid_hdrop);
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE dm_dt_drag_leave(IDropTarget *self) {
    DmDropTargetHandle *dt = (DmDropTargetHandle *)self;
    if (dt->active_data_obj) {
        dt->active_data_obj->lpVtbl->Release(dt->active_data_obj);
        dt->active_data_obj = NULL;
    }
    dm_drop_plan_free(&dt->cached_plan);
    dt->cached_ok = false;
    dt->has_valid_hdrop = false;
    if (dt->feedback_fn) {
        dt->feedback_fn(dt->user_data, DM_DROP_ZONE_NONE, NULL, false);
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE dm_dt_drop(IDropTarget *self, IDataObject *data_obj, DWORD grfKeyState, POINTL pt, DWORD *pdwEffect) {
    DmDropTargetHandle *dt = (DmDropTargetHandle *)self;
    DWORD source_ok = pdwEffect ? *pdwEffect : (DROPEFFECT_COPY | DROPEFFECT_MOVE);
    if (dt->active_data_obj) {
        dt->active_data_obj->lpVtbl->Release(dt->active_data_obj);
        dt->active_data_obj = NULL;
    }
    dm_drop_plan_free(&dt->cached_plan);

    POINT cpt = { pt.x, pt.y };
    ScreenToClient(dt->hwnd, &cpt);
    DmDropContext ctx;
    dm_resolve_drop_context(dt, cpt, grfKeyState, source_ok, &ctx);

    DmDropPlan plan;
    memset(&plan, 0, sizeof(plan));
    bool has_hdrop = false;
    bool ok = dm_extract_hdrop_plan(data_obj, &ctx, &plan, &has_hdrop);
    if (dt->feedback_fn) {
        dt->feedback_fn(dt->user_data, DM_DROP_ZONE_NONE, NULL, false);
    }
    DWORD res_effect = (has_hdrop && ok) ? dm_ole_effect_to_win32(plan.ole_effect) : DROPEFFECT_NONE;
    if (pdwEffect) {
        *pdwEffect = res_effect;
    }
    if (res_effect != DROPEFFECT_NONE && data_obj) {
        dm_notify_source_performed_effect(data_obj, res_effect);
    }
    if (has_hdrop && ok && dt->commit_fn) {
        dt->commit_fn(dt->user_data, &plan);
    }
    dm_drop_plan_free(&plan);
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

DmDropTargetHandle *dm_dragdrop_register_ex(
    HWND hwnd,
    void *user_data,
    DmDropContextResolveFn ctx_fn,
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
    dt->ctx_fn = ctx_fn;
    dt->feedback_fn = feedback_fn;
    dt->commit_fn = commit_fn;
    if (FAILED(RegisterDragDrop(hwnd, &dt->iface))) {
        free(dt);
        return NULL;
    }
    return dt;
}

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

/* ============================================================================
 * Off-UI Recursive File Copy / Move Worker
 * ========================================================================== */

struct DmTransferSession {
    HWND notify_hwnd;
    UINT msg_progress;
    UINT msg_conflict;
    UINT msg_done;
    DmDropPlan plan;
    volatile LONG cancel_requested;
    HANDLE thread_handle;
    DmTransferConflictChoice all_choice;
    bool has_all_choice;
    DmTransferProgress progress;
};

static bool dm_utf8_to_wide_buf(const char *u, wchar_t *w, size_t cap) {
    if (!u || !w || cap == 0) return false;
    return MultiByteToWideChar(CP_UTF8, 0, u, -1, w, (int)cap) > 0;
}

static bool dm_wide_to_utf8_buf(const wchar_t *w, char *u, size_t cap) {
    if (!w || !u || cap == 0) return false;
    return WideCharToMultiByte(CP_UTF8, 0, w, -1, u, (int)cap, NULL, NULL) > 0;
}

static DWORD CALLBACK dm_copy_progress_cb(
    LARGE_INTEGER total_size,
    LARGE_INTEGER total_transferred,
    LARGE_INTEGER stream_size,
    LARGE_INTEGER stream_transferred,
    DWORD stream_num,
    DWORD reason,
    HANDLE src_h,
    HANDLE dst_h,
    LPVOID data) {
    (void)total_size; (void)total_transferred; (void)stream_size;
    (void)stream_transferred; (void)stream_num; (void)reason;
    (void)src_h; (void)dst_h;
    DmTransferSession *s = (DmTransferSession *)data;
    if (s && InterlockedCompareExchange(&s->cancel_requested, 0, 0) != 0) {
        return PROGRESS_CANCEL;
    }
    return PROGRESS_CONTINUE;
}

static DmTransferConflictChoice dm_transfer_resolve_conflict(
    DmTransferSession *s,
    const char *src_utf8,
    const char *dst_utf8,
    bool is_dir) {
    if (InterlockedCompareExchange(&s->cancel_requested, 0, 0) != 0) {
        return DM_CONFLICT_CANCEL;
    }
    if (s->has_all_choice) {
        return s->all_choice;
    }
    if (!s->notify_hwnd || !IsWindow(s->notify_hwnd)) {
        return DM_CONFLICT_RENAME;
    }
    DmTransferConflictPrompt prompt;
    memset(&prompt, 0, sizeof(prompt));
    dm_copy_str(prompt.src_path, sizeof(prompt.src_path), src_utf8);
    dm_copy_str(prompt.dst_path, sizeof(prompt.dst_path), dst_utf8);
    prompt.is_dir = is_dir;
    prompt.choice = DM_CONFLICT_SKIP;
    SendMessageW(s->notify_hwnd, s->msg_conflict, 0, (LPARAM)&prompt);
    if (prompt.apply_all &&
        (prompt.choice == DM_CONFLICT_OVERWRITE ||
         prompt.choice == DM_CONFLICT_SKIP ||
         prompt.choice == DM_CONFLICT_RENAME)) {
        s->all_choice = prompt.choice;
        s->has_all_choice = true;
    }
    if (prompt.choice == DM_CONFLICT_CANCEL) {
        InterlockedExchange(&s->cancel_requested, 1);
    }
    return prompt.choice;
}

static bool dm_transfer_choose_unique_dest(
    const char *dest_dir,
    const char *leaf_name,
    bool is_dir,
    char *out_path,
    size_t out_cap) {
    for (int attempt = 1; attempt <= 9999; ++attempt) {
        char cand_leaf[DM_MAX_PATH];
        if (!dm_transfer_make_unique_name(leaf_name, is_dir, attempt, cand_leaf, sizeof(cand_leaf))) {
            return false;
        }
        char cand_full[DM_MAX_PATH];
        if (!dm_path_join(dest_dir, cand_leaf, cand_full, sizeof(cand_full))) {
            return false;
        }
        wchar_t wcand[MAX_PATH * 2];
        if (!dm_utf8_to_wide_buf(cand_full, wcand, sizeof(wcand) / sizeof(wcand[0]))) {
            return false;
        }
        if (GetFileAttributesW(wcand) == INVALID_FILE_ATTRIBUTES) {
            dm_copy_str(out_path, out_cap, cand_full);
            return true;
        }
    }
    return false;
}

static bool dm_transfer_verify_sizes(const wchar_t *wsrc, const wchar_t *wdst) {
    WIN32_FILE_ATTRIBUTE_DATA sa, da;
    if (!GetFileAttributesExW(wsrc, GetFileExInfoStandard, &sa) ||
        !GetFileAttributesExW(wdst, GetFileExInfoStandard, &da)) {
        return false;
    }
    return sa.nFileSizeHigh == da.nFileSizeHigh && sa.nFileSizeLow == da.nFileSizeLow;
}

static bool dm_transfer_single_file(
    DmTransferSession *s,
    const char *src_utf8,
    const char *dest_dir_utf8,
    const char *leaf_utf8,
    bool is_move) {
    if (InterlockedCompareExchange(&s->cancel_requested, 0, 0) != 0) {
        return false;
    }
    if (dm_shell_is_cache_internal_path(src_utf8)) {
        return true;
    }

    char dst_utf8[DM_MAX_PATH];
    if (!dm_path_join(dest_dir_utf8, leaf_utf8, dst_utf8, sizeof(dst_utf8))) {
        return false;
    }

    wchar_t wsrc[MAX_PATH * 2];
    wchar_t wdst[MAX_PATH * 2];
    if (!dm_utf8_to_wide_buf(src_utf8, wsrc, sizeof(wsrc) / sizeof(wsrc[0])) ||
        !dm_utf8_to_wide_buf(dst_utf8, wdst, sizeof(wdst) / sizeof(wdst[0]))) {
        return false;
    }

    bool allow_overwrite = false;
    DWORD dst_attrs = GetFileAttributesW(wdst);
    if (dst_attrs != INVALID_FILE_ATTRIBUTES) {
        if (dm_str_case_eq(src_utf8, dst_utf8) && is_move) {
            ++s->progress.items_skipped;
            return true;
        }
        DmTransferConflictChoice ch = dm_transfer_resolve_conflict(s, src_utf8, dst_utf8, false);
        if (ch == DM_CONFLICT_CANCEL) {
            return false;
        }
        if (ch == DM_CONFLICT_SKIP) {
            ++s->progress.items_skipped;
            return true;
        }
        if (ch == DM_CONFLICT_RENAME || dm_str_case_eq(src_utf8, dst_utf8)) {
            if (!dm_transfer_choose_unique_dest(dest_dir_utf8, leaf_utf8, false, dst_utf8, sizeof(dst_utf8)) ||
                !dm_utf8_to_wide_buf(dst_utf8, wdst, sizeof(wdst) / sizeof(wdst[0]))) {
                return false;
            }
        } else if (ch == DM_CONFLICT_OVERWRITE) {
            if ((dst_attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                ++s->progress.items_failed;
                return false;
            }
            allow_overwrite = true;
        }
    }

    if (is_move && !allow_overwrite) {
        if (MoveFileExW(wsrc, wdst, 0)) {
            ++s->progress.items_copied_or_moved;
            return true;
        }
    }

    wchar_t wpart[MAX_PATH * 2];
    _snwprintf_s(wpart, sizeof(wpart) / sizeof(wpart[0]), _TRUNCATE, L"%ls.dm_part_%lu",
                 wdst, (unsigned long)GetCurrentThreadId());
    BOOL cancel_flag = FALSE;
    BOOL c_ok = CopyFileExW(
        wsrc,
        wpart,
        dm_copy_progress_cb,
        s,
        &cancel_flag,
        COPY_FILE_ALLOW_DECRYPTED_DESTINATION);
    if (!c_ok || InterlockedCompareExchange(&s->cancel_requested, 0, 0) != 0) {
        DeleteFileW(wpart);
        return false;
    }
    if (!dm_transfer_verify_sizes(wsrc, wpart)) {
        DeleteFileW(wpart);
        ++s->progress.items_failed;
        return false;
    }
    DWORD move_flags = allow_overwrite ? MOVEFILE_REPLACE_EXISTING : 0;
    if (!MoveFileExW(wpart, wdst, move_flags)) {
        DeleteFileW(wpart);
        ++s->progress.items_failed;
        return false;
    }
    if (is_move) {
        DeleteFileW(wsrc);
    }
    ++s->progress.items_copied_or_moved;
    return true;
}

static bool dm_transfer_entry_recursive(
    DmTransferSession *s,
    const char *src_utf8,
    const char *dest_parent_utf8,
    bool is_move,
    int depth) {
    if (depth > 32 || InterlockedCompareExchange(&s->cancel_requested, 0, 0) != 0) {
        return false;
    }
    if (dm_shell_is_cache_internal_path(src_utf8)) {
        return true;
    }

    char leaf[DM_MAX_PATH];
    if (!dm_path_basename(src_utf8, leaf, sizeof(leaf))) {
        ++s->progress.items_failed;
        return false;
    }
    dm_copy_str(s->progress.current_item, sizeof(s->progress.current_item), leaf);

    wchar_t wsrc[MAX_PATH * 2];
    if (!dm_utf8_to_wide_buf(src_utf8, wsrc, sizeof(wsrc) / sizeof(wsrc[0]))) {
        ++s->progress.items_failed;
        return false;
    }
    DWORD src_attrs = GetFileAttributesW(wsrc);
    if (src_attrs == INVALID_FILE_ATTRIBUTES) {
        ++s->progress.items_failed;
        return false;
    }
    if ((src_attrs & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
        /* Reparse-point loop safety: skip junctions/symlinks safely */
        ++s->progress.items_skipped;
        return true;
    }

    if ((src_attrs & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        return dm_transfer_single_file(s, src_utf8, dest_parent_utf8, leaf, is_move);
    }

    if (dm_path_is_same_or_descendant(src_utf8, dest_parent_utf8)) {
        ++s->progress.items_failed;
        return false;
    }

    char dst_dir[DM_MAX_PATH];
    if (!dm_path_join(dest_parent_utf8, leaf, dst_dir, sizeof(dst_dir))) {
        ++s->progress.items_failed;
        return false;
    }

    wchar_t wdst_dir[MAX_PATH * 2];
    if (!dm_utf8_to_wide_buf(dst_dir, wdst_dir, sizeof(wdst_dir) / sizeof(wdst_dir[0]))) {
        ++s->progress.items_failed;
        return false;
    }

    DWORD dst_attrs = GetFileAttributesW(wdst_dir);
    if (dst_attrs != INVALID_FILE_ATTRIBUTES) {
        if ((dst_attrs & FILE_ATTRIBUTE_DIRECTORY) == 0) {
            DmTransferConflictChoice ch = dm_transfer_resolve_conflict(s, src_utf8, dst_dir, true);
            if (ch == DM_CONFLICT_CANCEL) return false;
            if (ch == DM_CONFLICT_SKIP) {
                ++s->progress.items_skipped;
                return true;
            }
            if (!dm_transfer_choose_unique_dest(dest_parent_utf8, leaf, true, dst_dir, sizeof(dst_dir)) ||
                !dm_utf8_to_wide_buf(dst_dir, wdst_dir, sizeof(wdst_dir) / sizeof(wdst_dir[0]))) {
                return false;
            }
        }
    } else if (is_move) {
        if (MoveFileExW(wsrc, wdst_dir, 0)) {
            ++s->progress.items_copied_or_moved;
            return true;
        }
    }

    if (!dm_ensure_directory_tree(dst_dir)) {
        ++s->progress.items_failed;
        return false;
    }

    char pat[DM_MAX_PATH];
    if (!dm_path_join(src_utf8, "*", pat, sizeof(pat))) {
        return false;
    }
    wchar_t wpat[MAX_PATH * 2];
    if (!dm_utf8_to_wide_buf(pat, wpat, sizeof(wpat) / sizeof(wpat[0]))) {
        return false;
    }

    WIN32_FIND_DATAW fd;
    HANDLE hf = FindFirstFileW(wpat, &fd);
    bool sub_ok = true;
    if (hf != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) continue;
            char cname[DM_MAX_NAME];
            if (!dm_wide_to_utf8_buf(fd.cFileName, cname, sizeof(cname))) continue;
            if (dm_is_xcache_dir_name(cname) ||
                dm_strcasecmp_ascii(cname, "Thumbs.db") == 0 ||
                dm_strcasecmp_ascii(cname, "desktop.ini") == 0) {
                continue;
            }
            char child_src[DM_MAX_PATH];
            if (!dm_path_join(src_utf8, cname, child_src, sizeof(child_src))) continue;
            if (!dm_transfer_entry_recursive(s, child_src, dst_dir, is_move, depth + 1)) {
                sub_ok = false;
                if (InterlockedCompareExchange(&s->cancel_requested, 0, 0) != 0) break;
            }
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }

    if (is_move && sub_ok && InterlockedCompareExchange(&s->cancel_requested, 0, 0) == 0) {
        RemoveDirectoryW(wsrc);
    }
    return sub_ok;
}

static void dm_post_transfer_progress(DmTransferSession *s, UINT msg) {
    if (!s->notify_hwnd || !IsWindow(s->notify_hwnd)) return;
    DmTransferProgress *copy = (DmTransferProgress *)calloc(1, sizeof(DmTransferProgress));
    if (!copy) return;
    *copy = s->progress;
    if (!PostMessageW(s->notify_hwnd, msg, 0, (LPARAM)copy)) {
        free(copy);
    }
}

static DWORD WINAPI dm_transfer_worker_proc(LPVOID param) {
    DmTransferSession *s = (DmTransferSession *)param;
    bool is_move = (s->plan.action == DM_DROP_ACTION_MOVE_FILES);

    for (size_t i = 0; i < s->plan.select_count; ++i) {
        if (InterlockedCompareExchange(&s->cancel_requested, 0, 0) != 0) {
            break;
        }
        dm_transfer_entry_recursive(s, s->plan.select_paths[i], s->plan.target_folder, is_move, 0);
        s->progress.items_done = i + 1;
        dm_post_transfer_progress(s, s->msg_progress);
    }

    s->progress.completed = true;
    s->progress.cancelled = (InterlockedCompareExchange(&s->cancel_requested, 0, 0) != 0);
    if (s->progress.items_failed > 0 && !s->progress.error_summary[0]) {
        snprintf(s->progress.error_summary, sizeof(s->progress.error_summary),
                 "%zu item(s) could not be transferred.", s->progress.items_failed);
    }
    dm_post_transfer_progress(s, s->msg_done);
    return 0;
}

bool dm_transfer_start_async(
    HWND notify_hwnd,
    UINT msg_progress,
    UINT msg_conflict,
    UINT msg_done,
    const DmDropPlan *plan,
    DmTransferSession **out_session) {
    if (out_session) *out_session = NULL;
    if (!plan || plan->select_count == 0 || !plan->target_folder[0] ||
        (plan->action != DM_DROP_ACTION_COPY_FILES && plan->action != DM_DROP_ACTION_MOVE_FILES)) {
        return false;
    }

    DmTransferSession *s = (DmTransferSession *)calloc(1, sizeof(DmTransferSession));
    if (!s) return false;
    s->notify_hwnd = notify_hwnd;
    s->msg_progress = msg_progress;
    s->msg_conflict = msg_conflict;
    s->msg_done = msg_done;
    if (!dm_drop_plan_clone(&s->plan, plan)) {
        free(s);
        return false;
    }
    s->progress.items_total = plan->select_count;
    s->progress.is_move = (plan->action == DM_DROP_ACTION_MOVE_FILES);
    dm_copy_str(s->progress.dest_folder, sizeof(s->progress.dest_folder), plan->target_folder);

    s->thread_handle = CreateThread(NULL, 0, dm_transfer_worker_proc, s, 0, NULL);
    if (!s->thread_handle) {
        dm_drop_plan_free(&s->plan);
        free(s);
        return false;
    }
    if (out_session) {
        *out_session = s;
    } else {
        CloseHandle(s->thread_handle);
        s->thread_handle = NULL;
    }
    return true;
}

void dm_transfer_request_cancel(DmTransferSession *session) {
    if (session) {
        InterlockedExchange(&session->cancel_requested, 1);
    }
}

void dm_transfer_session_free(DmTransferSession *session) {
    if (!session) return;
    InterlockedExchange(&session->cancel_requested, 1);
    if (session->thread_handle) {
        WaitForSingleObject(session->thread_handle, 5000);
        CloseHandle(session->thread_handle);
        session->thread_handle = NULL;
    }
    dm_drop_plan_free(&session->plan);
    free(session);
}

#endif /* _WIN32 */
