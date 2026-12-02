#ifndef DM_DRAG_SOURCE_H
#define DM_DRAG_SOURCE_H

#include "dm_types.h"

#ifdef _WIN32
#include <windows.h>
#endif

typedef enum DmDragResult {
    DM_DRAG_RES_NONE = 0,
    DM_DRAG_RES_COPIED = 1,
    DM_DRAG_RES_CANCELLED = 2,
    DM_DRAG_RES_INVALID = 3,
    DM_DRAG_RES_FAILED = 4,
    DM_DRAG_RES_MOVED = 5
} DmDragResult;

bool dm_drag_source_validate_paths(
    const char *const *utf8_paths,
    size_t count);

#ifdef _WIN32
DmDragResult dm_drag_source_begin_files_ex(
    HWND owner,
    const wchar_t *const *paths,
    size_t path_count,
    HBITMAP opt_ghost_bmp,
    DWORD allowed_effects,
    DWORD *out_performed_effect);

DmDragResult dm_drag_source_begin_files(
    HWND owner,
    const wchar_t *const *paths,
    size_t path_count,
    HBITMAP opt_ghost_bmp);
#endif

#endif /* DM_DRAG_SOURCE_H */
