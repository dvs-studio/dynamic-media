#ifndef DM_DB_H
#define DM_DB_H

#include "dm_types.h"

typedef struct DmDatabase DmDatabase;

bool dm_db_open(const char *xcache_root, DmDatabase **out_db);
void dm_db_close(DmDatabase *db);
const char *dm_db_xcache_root(const DmDatabase *db);
const char *dm_db_thumbs_dir(const DmDatabase *db);
const char *dm_db_video_previews_dir(const DmDatabase *db);
const char *dm_db_model_thumbs_dir(const DmDatabase *db);

bool dm_db_add_bookmark(DmDatabase *db, const char *folder_path, const char *display_name);
bool dm_db_remove_bookmark(DmDatabase *db, const char *folder_path);
bool dm_db_touch_bookmark(DmDatabase *db, const char *folder_path, int32_t media_count);
bool dm_db_list_bookmarks(DmDatabase *db, DmBookmark **out_items, size_t *out_count);
void dm_db_free_bookmarks(DmBookmark *items);

bool dm_db_get_thumbnail(DmDatabase *db, const char *source_path, DmThumbnailRecord *out_rec, bool *out_found);
bool dm_db_is_thumbnail_fresh(const DmThumbnailRecord *rec, int64_t source_mtime, int64_t source_size, int32_t expected_thumb_max_dim);
bool dm_db_upsert_thumbnail(DmDatabase *db, const DmThumbnailRecord *rec);
bool dm_db_invalidate_thumbnail(DmDatabase *db, const char *source_path);
bool dm_db_get_cache_stats(DmDatabase *db, DmCacheStats *out_stats);
bool dm_db_clear_all_thumbnails(DmDatabase *db, int64_t *out_removed_files);

bool dm_db_get_video_preview(DmDatabase *db, const char *source_path, DmVideoPreviewRecord *out_rec, bool *out_found);
bool dm_db_is_video_preview_fresh(
    const DmVideoPreviewRecord *rec,
    int64_t source_mtime,
    int64_t source_size,
    int32_t cache_fps,
    int32_t max_dim_px,
    const char *expected_codec
);
bool dm_db_upsert_video_preview(DmDatabase *db, const DmVideoPreviewRecord *rec);
bool dm_db_invalidate_video_preview(DmDatabase *db, const char *source_path);
bool dm_db_clear_all_video_previews(DmDatabase *db, int64_t *out_removed_files);
bool dm_db_get_video_cache_stats(DmDatabase *db, int64_t *out_count, int64_t *out_bytes);
bool dm_db_prune_video_previews_lru(DmDatabase *db, int64_t max_total_bytes, int64_t *out_removed_files);

bool dm_db_get_model_thumb(DmDatabase *db, const char *source_path, DmModelThumbRecord *out_rec, bool *out_found);
bool dm_db_is_model_thumb_fresh(
    const DmModelThumbRecord *rec,
    int64_t source_mtime,
    int64_t source_size,
    int32_t expected_size_px,
    int32_t expected_bg_style
);
bool dm_db_is_model_thumb_fresh_ex(
    const DmModelThumbRecord *rec,
    int64_t source_mtime,
    int64_t source_size,
    int32_t expected_size_px,
    int32_t expected_bg_style,
    int32_t expected_renderer_source,
    int32_t expected_thumb_kind,
    int32_t expected_action_index,
    int64_t expected_sample_time_ms
);
bool dm_db_upsert_model_thumb(DmDatabase *db, const DmModelThumbRecord *rec);
bool dm_db_reset_model_override(DmDatabase *db, const char *source_path);
bool dm_db_clear_model_thumbs_non_override(DmDatabase *db, int64_t *out_removed_files);

bool dm_db_set_setting(DmDatabase *db, const char *key, const char *value);
bool dm_db_get_setting(DmDatabase *db, const char *key, char *out_val, size_t out_cap);

#endif /* DM_DB_H */
