#ifndef DM_DRAGDROP_H
#define DM_DRAGDROP_H

#include "dm_types.h"

#define DM_SAFE_MAX_DROP_ITEMS 65535u
#define DM_MAX_DROP_ITEMS 256u

#define DM_OLE_EFFECT_NONE 0u
#define DM_OLE_EFFECT_COPY 1u
#define DM_OLE_EFFECT_MOVE 2u

typedef enum DmDropTargetZone {
    DM_DROP_ZONE_NONE = 0,
    DM_DROP_ZONE_TREE = 1,
    DM_DROP_ZONE_BOOKMARKS = 2,
    DM_DROP_ZONE_GALLERY = 3,
    DM_DROP_ZONE_INSPECTOR = 4,
    DM_DROP_ZONE_LOCATION = 5
} DmDropTargetZone;

typedef enum DmDropActionKind {
    DM_DROP_ACTION_NONE = 0,
    DM_DROP_ACTION_NAV_FOLDER = 1,
    DM_DROP_ACTION_OPEN_FILE_AND_SELECT = 2,
    DM_DROP_ACTION_ADD_BOOKMARKS = 3,
    DM_DROP_ACTION_COPY_FILES = 4,
    DM_DROP_ACTION_MOVE_FILES = 5,
    DM_DROP_ACTION_REJECTED = 6
} DmDropActionKind;

typedef enum DmTransferConflictChoice {
    DM_CONFLICT_ASK = 0,
    DM_CONFLICT_OVERWRITE = 1,
    DM_CONFLICT_SKIP = 2,
    DM_CONFLICT_RENAME = 3,
    DM_CONFLICT_CANCEL = 4
} DmTransferConflictChoice;

typedef struct DmDroppedPathItem {
    char path[DM_MAX_PATH];
    bool is_dir;
} DmDroppedPathItem;

typedef struct DmDropContext {
    DmDropTargetZone zone;
    char dest_folder[DM_MAX_PATH];
    bool dest_is_folder;
    bool is_home_bookmarks_view;
    bool nav_gesture;
    bool shift_move_requested;
    bool source_allows_copy;
    bool source_allows_move;
} DmDropContext;

typedef struct DmDropPlan {
    DmDropTargetZone zone;
    DmDropActionKind action;
    uint32_t ole_effect;
    char target_folder[DM_MAX_PATH];
    char (*select_paths)[DM_MAX_PATH];
    bool *select_is_dir;
    size_t select_count;
    size_t skipped_cache_count;
    char status_note[160];
} DmDropPlan;

typedef struct DmTransferConflictPrompt {
    char src_path[DM_MAX_PATH];
    char dst_path[DM_MAX_PATH];
    bool is_dir;
    bool apply_all;
    DmTransferConflictChoice choice;
} DmTransferConflictPrompt;

typedef struct DmTransferProgress {
    size_t items_total;
    size_t items_done;
    size_t items_copied_or_moved;
    size_t items_skipped;
    size_t items_failed;
    bool is_move;
    bool completed;
    bool cancelled;
    char dest_folder[DM_MAX_PATH];
    char current_item[DM_MAX_NAME];
    char error_summary[256];
} DmTransferProgress;

void dm_drop_plan_free(DmDropPlan *plan);
bool dm_drop_plan_clone(DmDropPlan *dst, const DmDropPlan *src);

bool dm_path_is_same_or_descendant(const char *parent_dir, const char *candidate_path);

bool dm_transfer_make_unique_name(
    const char *leaf_name,
    bool is_dir,
    int attempt,
    char *out_name,
    size_t out_cap);

bool dm_dragdrop_classify_with_context(
    const DmDropContext *ctx,
    const DmDroppedPathItem *items,
    size_t count,
    DmDropPlan *out_plan);

bool dm_dragdrop_classify_paths(
    DmDropTargetZone zone,
    const DmDroppedPathItem *items,
    size_t count,
    DmDropPlan *out_plan);

#ifdef _WIN32
#include <windows.h>

typedef struct DmTransferSession DmTransferSession;

typedef DmDropTargetZone (*DmDropZoneHitTestFn)(void *user_data, POINT client_pt);
typedef void (*DmDropContextResolveFn)(
    void *user_data,
    POINT client_pt,
    DWORD key_state,
    DWORD source_ok_effects,
    DmDropContext *out_ctx);
typedef void (*DmDropFeedbackFn)(void *user_data, DmDropTargetZone zone, const DmDropPlan *opt_plan, bool active);
typedef void (*DmDropCommitFn)(void *user_data, const DmDropPlan *plan);

typedef struct DmDropTargetHandle DmDropTargetHandle;

DmDropTargetHandle *dm_dragdrop_register_ex(
    HWND hwnd,
    void *user_data,
    DmDropContextResolveFn ctx_fn,
    DmDropFeedbackFn feedback_fn,
    DmDropCommitFn commit_fn);

DmDropTargetHandle *dm_dragdrop_register(
    HWND hwnd,
    void *user_data,
    DmDropZoneHitTestFn hit_fn,
    DmDropFeedbackFn feedback_fn,
    DmDropCommitFn commit_fn);

void dm_dragdrop_revoke(DmDropTargetHandle *handle);

bool dm_transfer_start_async(
    HWND notify_hwnd,
    UINT msg_progress,
    UINT msg_conflict,
    UINT msg_done,
    const DmDropPlan *plan,
    DmTransferSession **out_session);

void dm_transfer_request_cancel(DmTransferSession *session);
void dm_transfer_session_free(DmTransferSession *session);
#endif

#endif /* DM_DRAGDROP_H */
