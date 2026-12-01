#ifndef DM_STILL_PREVIEW_H
#define DM_STILL_PREVIEW_H

#include "dm_types.h"

#define DM_STILL_LRU_CAP 2
#define DM_STILL_LRU_BUDGET_BYTES (32ULL * 1024ULL * 1024ULL)

typedef struct DmStillCacheSlot {
    bool valid;
    char file_path[DM_MAX_PATH];
    int64_t mtime;
    int64_t file_size;
    int32_t target_dim;
    int32_t source_w;
    int32_t source_h;
    int32_t width;
    int32_t height;
    uint8_t *bgra;
    size_t bytes;
    uint64_t last_use_seq;
} DmStillCacheSlot;

typedef struct DmStillPreviewCache {
    uint64_t next_request_id;
    uint64_t active_request_id;
    uint64_t use_seq;
    char pending_path[DM_MAX_PATH];
    size_t total_bytes;
    DmStillCacheSlot slots[DM_STILL_LRU_CAP];
} DmStillPreviewCache;

int32_t dm_still_preview_target_dim(int32_t stage_w, int32_t stage_h, int32_t max_dim_cap);

void dm_still_cache_init(DmStillPreviewCache *cache);
void dm_still_cache_clear(DmStillPreviewCache *cache);

const DmStillCacheSlot *dm_still_cache_find(
    DmStillPreviewCache *cache,
    const char *file_path,
    int64_t mtime,
    int64_t file_size,
    int32_t min_target_dim
);

bool dm_still_cache_insert(
    DmStillPreviewCache *cache,
    const char *file_path,
    int64_t mtime,
    int64_t file_size,
    int32_t target_dim,
    int32_t source_w,
    int32_t source_h,
    int32_t width,
    int32_t height,
    uint8_t *owned_bgra
);

uint64_t dm_still_cache_begin_request(DmStillPreviewCache *cache, const char *file_path);
bool dm_still_cache_accept_request(const DmStillPreviewCache *cache, uint64_t req_id, const char *file_path);

#endif /* DM_STILL_PREVIEW_H */
