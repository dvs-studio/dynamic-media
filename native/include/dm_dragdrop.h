#ifndef DM_DRAGDROP_H
#define DM_DRAGDROP_H

#include "dm_types.h"

#define DM_MAX_DROP_ITEMS 256

typedef enum DmDropTargetZone {
    DM_DROP_ZONE_NONE = 0,
    DM_DROP_ZONE_TREE = 1,
    DM_DROP_ZONE_BOOKMARKS = 2,
    DM_DROP_ZONE_GALLERY = 3,
    DM_DROP_ZONE_INSPECTOR = 4
} DmDropTargetZone;

typedef enum DmDropActionKind {
    DM_DROP_ACTION_NONE = 0,
    DM_DROP_ACTION_NAV_FOLDER = 1,
    DM_DROP_ACTION_OPEN_FILE_AND_SELECT = 2,
    DM_DROP_ACTION_ADD_BOOKMARKS = 3,
    DM_DROP_ACTION_REJECTED = 4
} DmDropActionKind;

typedef struct DmDroppedPathItem {
    char path[DM_MAX_PATH];
    bool is_dir;
} DmDroppedPathItem;

typedef struct DmDropPlan {
    DmDropTargetZone zone;
    DmDropActionKind action;
    char target_folder[DM_MAX_PATH];
    char select_paths[DM_MAX_DROP_ITEMS][DM_MAX_PATH];
    size_t select_count;
    char status_note[160];
} DmDropPlan;

bool dm_dragdrop_classify_paths(
    DmDropTargetZone zone,
    const DmDroppedPathItem *items,
    size_t count,
    DmDropPlan *out_plan);

#ifdef _WIN32
#include <windows.h>

typedef DmDropTargetZone (*DmDropZoneHitTestFn)(void *user_data, POINT client_pt);
typedef void (*DmDropFeedbackFn)(void *user_data, DmDropTargetZone zone, const DmDropPlan *opt_plan, bool active);
typedef void (*DmDropCommitFn)(void *user_data, const DmDropPlan *plan);

typedef struct DmDropTargetHandle DmDropTargetHandle;

DmDropTargetHandle *dm_dragdrop_register(
    HWND hwnd,
    void *user_data,
    DmDropZoneHitTestFn hit_fn,
    DmDropFeedbackFn feedback_fn,
    DmDropCommitFn commit_fn);

void dm_dragdrop_revoke(DmDropTargetHandle *handle);
#endif

#endif /* DM_DRAGDROP_H */
