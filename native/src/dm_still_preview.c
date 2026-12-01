#include "dm_still_preview.h"
#include "dm_paths.h"

#include <stdlib.h>
#include <string.h>

int32_t dm_still_preview_target_dim(int32_t stage_w, int32_t stage_h, int32_t max_dim_cap) {
    int32_t cap = max_dim_cap > 0 ? max_dim_cap : DM_SELECTED_STILL_DEFAULT_DIM;
    if (cap < 512) cap = 512;
    if (cap > DM_SELECTED_STILL_MAX_DIM) cap = DM_SELECTED_STILL_MAX_DIM;

    int32_t edge = stage_w >= stage_h ? stage_w : stage_h;
    if (edge <= 0) edge = 360;
    int32_t desired = edge * 2;
    if (desired < 512) desired = 512;
    if (desired > cap) desired = cap;
    return desired;
}

void dm_still_cache_init(DmStillPreviewCache *cache) {
    if (!cache) return;
    memset(cache, 0, sizeof(*cache));
    cache->next_request_id = 1;
}

void dm_still_cache_clear(DmStillPreviewCache *cache) {
    if (!cache) return;
    for (size_t i = 0; i < DM_STILL_LRU_CAP; ++i) {
        free(cache->slots[i].bgra);
        memset(&cache->slots[i], 0, sizeof(cache->slots[i]));
    }
    cache->total_bytes = 0;
    cache->pending_path[0] = '\0';
}

const DmStillCacheSlot *dm_still_cache_find(
    DmStillPreviewCache *cache,
    const char *file_path,
    int64_t mtime,
    int64_t file_size,
    int32_t min_target_dim
) {
    if (!cache || !file_path || !*file_path) return NULL;
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(file_path, norm, sizeof(norm))) return NULL;

    for (size_t i = 0; i < DM_STILL_LRU_CAP; ++i) {
        DmStillCacheSlot *s = &cache->slots[i];
        if (!s->valid || !s->bgra) continue;
        if (dm_strcasecmp_ascii(s->file_path, norm) == 0 &&
            s->mtime == mtime && s->file_size == file_size) {
            bool exact_or_better = (s->target_dim >= min_target_dim) ||
                                   (s->width >= s->source_w && s->height >= s->source_h);
            if (exact_or_better) {
                s->last_use_seq = ++cache->use_seq;
                return s;
            }
        }
    }
    return NULL;
}

static void evict_slot(DmStillPreviewCache *cache, size_t idx) {
    if (!cache || idx >= DM_STILL_LRU_CAP) return;
    if (cache->slots[idx].valid) {
        if (cache->slots[idx].bytes <= cache->total_bytes) {
            cache->total_bytes -= cache->slots[idx].bytes;
        } else {
            cache->total_bytes = 0;
        }
        free(cache->slots[idx].bgra);
        memset(&cache->slots[idx], 0, sizeof(cache->slots[idx]));
    }
}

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
) {
    if (!cache || !file_path || !*file_path || !owned_bgra || width <= 0 || height <= 0) {
        free(owned_bgra);
        return false;
    }
    size_t bytes = (size_t)width * (size_t)height * 4u;
    if (bytes > DM_STILL_LRU_BUDGET_BYTES) {
        free(owned_bgra);
        return false;
    }
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(file_path, norm, sizeof(norm))) {
        free(owned_bgra);
        return false;
    }

    size_t pick = 0;
    uint64_t oldest_seq = UINT64_MAX;
    for (size_t i = 0; i < DM_STILL_LRU_CAP; ++i) {
        if (cache->slots[i].valid && dm_strcasecmp_ascii(cache->slots[i].file_path, norm) == 0) {
            pick = i;
            break;
        }
        if (!cache->slots[i].valid) {
            pick = i;
            break;
        }
        if (cache->slots[i].last_use_seq < oldest_seq) {
            oldest_seq = cache->slots[i].last_use_seq;
            pick = i;
        }
    }

    evict_slot(cache, pick);

    /* Ensure aggregate stays within budget before inserting */
    for (size_t i = 0; i < DM_STILL_LRU_CAP; ++i) {
        if (i != pick && cache->slots[i].valid && (cache->total_bytes + bytes > DM_STILL_LRU_BUDGET_BYTES)) {
            evict_slot(cache, i);
        }
    }

    DmStillCacheSlot *s = &cache->slots[pick];
    s->valid = true;
    dm_copy_str(s->file_path, sizeof(s->file_path), norm);
    s->mtime = mtime;
    s->file_size = file_size;
    s->target_dim = target_dim;
    s->source_w = source_w;
    s->source_h = source_h;
    s->width = width;
    s->height = height;
    s->bgra = owned_bgra;
    s->bytes = bytes;
    s->last_use_seq = ++cache->use_seq;
    cache->total_bytes += bytes;
    return true;
}

uint64_t dm_still_cache_begin_request(DmStillPreviewCache *cache, const char *file_path) {
    if (!cache || !file_path) return 0;
    uint64_t req = cache->next_request_id++;
    if (req == 0) req = cache->next_request_id++;
    cache->active_request_id = req;
    dm_normalize_path(file_path, cache->pending_path, sizeof(cache->pending_path));
    return req;
}

bool dm_still_cache_accept_request(const DmStillPreviewCache *cache, uint64_t req_id, const char *file_path) {
    if (!cache || req_id == 0 || req_id != cache->active_request_id || !file_path || !*file_path) {
        return false;
    }
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(file_path, norm, sizeof(norm))) return false;
    return dm_strcasecmp_ascii(cache->pending_path, norm) == 0;
}
