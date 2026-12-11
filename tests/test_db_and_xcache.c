#include "dm_db.h"
#include "dm_decoder.h"
#include "dm_paths.h"
#include "dm_settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

#define DM_CHECK(cond)                                                          \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "CHECK FAILED (%s:%d): %s\n", __FILE__, __LINE__,   \
                    #cond);                                                     \
            return 1;                                                           \
        }                                                                       \
    } while (0)

static bool make_temp_xcache_dir(char *out, size_t cap) {
#ifdef _WIN32
    char tmp[DM_MAX_PATH];
    DWORD n = GetTempPathA(sizeof(tmp), tmp);
    if (n == 0 || n >= sizeof(tmp)) return false;
    snprintf(out, cap, "%sdm_test_xcache_%lu", tmp, (unsigned long)GetCurrentProcessId());
    return true;
#else
    snprintf(out, cap, "/tmp/dm_test_xcache_%d", (int)0x1234);
    return true;
#endif
}

static bool sqlite_get_cb(void *ctx, const char *key, char *out_val, size_t out_cap) {
    return dm_db_get_setting((DmDatabase *)ctx, key, out_val, out_cap);
}

static bool sqlite_set_cb(void *ctx, const char *key, const char *val) {
    return dm_db_set_setting((DmDatabase *)ctx, key, val);
}

int main(void) {
    char xcache_dir[DM_MAX_PATH];
    DM_CHECK(make_temp_xcache_dir(xcache_dir, sizeof(xcache_dir)));

    DmDatabase *db = NULL;
    DM_CHECK(dm_db_open(xcache_dir, &db));
    DM_CHECK(db != NULL);

    dm_db_clear_all_thumbnails(db, NULL);

    DM_CHECK(dm_db_add_bookmark(db, "C:\\Projects\\Renders", "Renders"));
    DM_CHECK(dm_db_add_bookmark(db, "C:\\Projects\\Sprites", NULL));
    DM_CHECK(dm_db_touch_bookmark(db, "C:\\Projects\\Renders", 42));

    DmBookmark *bookmarks = NULL;
    size_t bcount = 0;
    DM_CHECK(dm_db_list_bookmarks(db, &bookmarks, &bcount));
    DM_CHECK(bcount == 2);
    dm_db_free_bookmarks(bookmarks);

    DM_CHECK(dm_db_remove_bookmark(db, "C:\\Projects\\Sprites"));
    DM_CHECK(dm_db_list_bookmarks(db, &bookmarks, &bcount));
    DM_CHECK(bcount == 1);
    dm_db_free_bookmarks(bookmarks);

    uint8_t dummy_bgra[16 * 16 * 4];
    memset(dummy_bgra, 0xAB, sizeof(dummy_bgra));
    char thumb_name[64];
    DM_CHECK(dm_make_thumb_filename("C:\\Projects\\Renders\\shot.mp4", thumb_name, sizeof(thumb_name)));

    char full_thumb[DM_MAX_PATH];
    DM_CHECK(dm_path_join(dm_db_thumbs_dir(db), thumb_name, full_thumb, sizeof(full_thumb)));

    int64_t bytes_written = 0;
    DM_CHECK(dm_save_thumb_cache_file(full_thumb, dummy_bgra, 16, 16, &bytes_written));
    DM_CHECK(bytes_written > 0);

    DmThumbnailRecord rec;
    memset(&rec, 0, sizeof(rec));
    dm_copy_str(rec.source_path, sizeof(rec.source_path), "C:\\Projects\\Renders\\shot.mp4");
    rec.source_mtime = 1000;
    rec.source_size = 2048;
    dm_copy_str(rec.cache_file, sizeof(rec.cache_file), thumb_name);
    rec.width = 16;
    rec.height = 16;
    rec.thumb_max_dim = 256;
    rec.resampler_ver = DM_THUMB_RESAMPLER_VERSION;
    rec.cache_bytes = bytes_written;
    DM_CHECK(dm_db_upsert_thumbnail(db, &rec));

    DmThumbnailRecord loaded;
    bool found = false;
    DM_CHECK(dm_db_get_thumbnail(db, "C:\\Projects\\Renders\\shot.mp4", &loaded, &found));
    DM_CHECK(found);
    DM_CHECK(loaded.width == 16 && loaded.height == 16);
    DM_CHECK(loaded.thumb_max_dim == 256);
    DM_CHECK(loaded.resampler_ver == DM_THUMB_RESAMPLER_VERSION);
    DM_CHECK(dm_db_is_thumbnail_fresh(&loaded, 1000, 2048, 256));
    DmThumbnailRecord old_rec = loaded;
    old_rec.resampler_ver = 1;
    DM_CHECK(!dm_db_is_thumbnail_fresh(&old_rec, 1000, 2048, 256));
    DM_CHECK(!dm_db_is_thumbnail_fresh(&loaded, 1000, 2048, 512));
    DM_CHECK(!dm_db_is_thumbnail_fresh(&loaded, 1001, 2048, 256));
    DM_CHECK(!dm_db_is_thumbnail_fresh(&loaded, 1000, 4096, 256));

    uint8_t *loaded_bgra = NULL;
    int32_t lw = 0, lh = 0;
    DM_CHECK(dm_load_thumb_cache_file(full_thumb, &loaded_bgra, &lw, &lh));
    DM_CHECK(lw == 16 && lh == 16);
    DM_CHECK(memcmp(loaded_bgra, dummy_bgra, sizeof(dummy_bgra)) == 0);
    free(loaded_bgra);

    /* SQLite settings persistence + reset isolation */
    DmSettings saved_s;
    dm_settings_init_defaults(&saved_s);
    saved_s.ui_scale_pct = 125;
    saved_s.tile_size = DM_TILE_LARGE;
    saved_s.target_fps = 24;
    dm_copy_str(saved_s.quicklook_exe_path, sizeof(saved_s.quicklook_exe_path), "C:\\Tools\\QuickLook\\QuickLook.exe");
    DM_CHECK(dm_toolbar_parse_layout("back,forward,sep,quicklook,settings", saved_s.toolbar_items, &saved_s.toolbar_count, DM_MAX_TOOLBAR_ITEMS));
    DM_CHECK(dm_settings_save_store(&saved_s, sqlite_set_cb, db));

    DmSettings reloaded_s;
    DM_CHECK(dm_settings_load_all(&reloaded_s, NULL, sqlite_get_cb, db));
    DM_CHECK(reloaded_s.ui_scale_pct == 125);
    DM_CHECK(reloaded_s.tile_size == DM_TILE_LARGE);
    DM_CHECK(reloaded_s.target_fps == 24);
    DM_CHECK(reloaded_s.gallery_preview_seconds == 5);
    DM_CHECK(reloaded_s.gallery_preview_muted == true);
    DM_CHECK(strcmp(reloaded_s.quicklook_exe_path, "C:\\Tools\\QuickLook\\QuickLook.exe") == 0);
    DM_CHECK(reloaded_s.toolbar_count == 5);

    /* Resetting settings must preserve bookmarks and cached thumbnails */
    dm_settings_reset_all(&reloaded_s);
    DM_CHECK(dm_settings_save_store(&reloaded_s, sqlite_set_cb, db));

    DmCacheStats stats;
    DM_CHECK(dm_db_get_cache_stats(db, &stats));
    DM_CHECK(stats.entry_count == 1);
    DM_CHECK(stats.total_bytes == bytes_written);
    DM_CHECK(stats.bookmark_count == 1);

    /* Separate folder-local .Xcache store leaves app DB bookmarks & settings untouched */
    char folder_xcache[DM_MAX_PATH];
    DM_CHECK(dm_resolve_folder_xcache_root(xcache_dir, folder_xcache, sizeof(folder_xcache)));
    DmDatabase *fdb = NULL;
    DM_CHECK(dm_db_open(folder_xcache, &fdb));
    DM_CHECK(dm_db_upsert_thumbnail(fdb, &rec));
    DM_CHECK(dm_db_get_cache_stats(fdb, &stats));
    DM_CHECK(stats.entry_count == 1);
    DM_CHECK(dm_db_clear_all_thumbnails(fdb, NULL));
    DM_CHECK(dm_db_get_cache_stats(fdb, &stats));
    DM_CHECK(stats.entry_count == 0);
    dm_db_close(fdb);

    /* Invalid / non-writable folder .Xcache path must fail cleanly for app-cache fallback */
    DmDatabase *bad_db = NULL;
#ifdef _WIN32
    DM_CHECK(!dm_db_open("C:\\Invalid|Path\\:.Xcache", &bad_db));
#else
    DM_CHECK(!dm_db_open("/proc/1/invalid_dm_xcache/.Xcache", &bad_db));
#endif
    DM_CHECK(bad_db == NULL);

    int64_t removed_files = 0;
    DM_CHECK(dm_db_clear_all_thumbnails(db, &removed_files));
    DM_CHECK(removed_files >= 1);

    DM_CHECK(dm_db_get_cache_stats(db, &stats));
    DM_CHECK(stats.entry_count == 0);
    DM_CHECK(stats.total_bytes == 0);
    DM_CHECK(stats.bookmark_count == 1);

    /* Clearing thumbnails must preserve app_settings */
    DM_CHECK(dm_db_set_setting(db, "last_view", "home"));
    char setting_val[64];
    DM_CHECK(dm_db_get_setting(db, "last_view", setting_val, sizeof(setting_val)));
    DM_CHECK(strcmp(setting_val, "home") == 0);

    /* Video preview cache DB CRUD, freshness & LRU eviction */
    DmVideoPreviewRecord vp1;
    memset(&vp1, 0, sizeof(vp1));
    dm_copy_str(vp1.source_path, sizeof(vp1.source_path), "C:\\Projects\\clip1.mp4");
    vp1.source_mtime = 2000;
    vp1.source_size = 50000;
    dm_copy_str(vp1.cache_file, sizeof(vp1.cache_file), "clip1.mkv");
    vp1.cache_version = DM_VIDEO_CACHE_VERSION;
    vp1.duration_ms = 5000;
    vp1.cache_fps = 8;
    vp1.max_dim_px = 240;
    vp1.out_width = 240;
    vp1.out_height = 136;
    dm_copy_str(vp1.codec, sizeof(vp1.codec), "h264");
    dm_copy_str(vp1.encoder, sizeof(vp1.encoder), "libx264");
    vp1.cache_bytes = 120000;
    vp1.last_accessed_at = 100;
    DM_CHECK(dm_db_upsert_video_preview(db, &vp1));

    DmVideoPreviewRecord vp2 = vp1;
    dm_copy_str(vp2.source_path, sizeof(vp2.source_path), "C:\\Projects\\clip2.mp4");
    dm_copy_str(vp2.cache_file, sizeof(vp2.cache_file), "clip2.mkv");
    vp2.last_accessed_at = 500;
    DM_CHECK(dm_db_upsert_video_preview(db, &vp2));

    DmVideoPreviewRecord vp_loaded;
    bool vp_found = false;
    DM_CHECK(dm_db_get_video_preview(db, "C:\\Projects\\clip1.mp4", &vp_loaded, &vp_found));
    DM_CHECK(vp_found);
    DM_CHECK(dm_db_is_video_preview_fresh(&vp_loaded, 2000, 50000, 8, 240, "h264"));
    DM_CHECK(!dm_db_is_video_preview_fresh(&vp_loaded, 2001, 50000, 8, 240, "h264"));
    DM_CHECK(!dm_db_is_video_preview_fresh(&vp_loaded, 2000, 50000, 12, 240, "h264"));

    int64_t vp_cnt = 0, vp_bytes = 0;
    DM_CHECK(dm_db_get_video_cache_stats(db, &vp_cnt, &vp_bytes));
    DM_CHECK(vp_cnt == 2 && vp_bytes == 240000);
    DM_CHECK(dm_db_prune_video_previews_lru(db, 150000, NULL));
    DM_CHECK(dm_db_get_video_cache_stats(db, &vp_cnt, &vp_bytes));
    DM_CHECK(vp_cnt == 1);
    /* The preceding lookup touched clip1, so LRU pruning must evict the older clip2. */
    DM_CHECK(dm_db_get_video_preview(db, "C:\\Projects\\clip1.mp4", &vp_loaded, &vp_found) && vp_found);
    DM_CHECK(dm_db_get_video_preview(db, "C:\\Projects\\clip2.mp4", &vp_loaded, &vp_found) && !vp_found);
    DM_CHECK(dm_db_clear_all_video_previews(db, NULL));

    /* 3D model_thumbs CRUD & custom override preservation across non-override clear */
    DmModelThumbRecord mt_auto;
    memset(&mt_auto, 0, sizeof(mt_auto));
    dm_copy_str(mt_auto.source_path, sizeof(mt_auto.source_path), "C:\\Projects\\prop.glb");
    mt_auto.source_mtime = 1000;
    mt_auto.source_size = 4096;
    dm_copy_str(mt_auto.cache_file, sizeof(mt_auto.cache_file), "prop_auto.xpng");
    mt_auto.parser_ver = DM_MODEL_THUMB_VERSION;
    mt_auto.renderer_ver = DM_MODEL_THUMB_VERSION;
    mt_auto.width = 512;
    mt_auto.height = 512;
    mt_auto.user_override = false;
    mt_auto.bg_style = 0;
    mt_auto.cache_bytes = 8192;
    mt_auto.renderer_source = DM_MODEL_RENDER_BUILTIN;
    mt_auto.thumb_kind = DM_MODEL_THUMB_MESH_STUDIO;
    mt_auto.action_index = 0;
    mt_auto.sample_time_ms = 0;
    dm_copy_str(mt_auto.diag_summary, sizeof(mt_auto.diag_summary), "cgltf geometry OK");
    DM_CHECK(dm_db_upsert_model_thumb(db, &mt_auto));

    DmModelThumbRecord mt_ovr = mt_auto;
    dm_copy_str(mt_ovr.source_path, sizeof(mt_ovr.source_path), "C:\\Projects\\hero.fbx");
    dm_copy_str(mt_ovr.cache_file, sizeof(mt_ovr.cache_file), "hero_ovr.xpng");
    mt_ovr.user_override = true;
    DM_CHECK(dm_db_upsert_model_thumb(db, &mt_ovr));

    DmModelThumbRecord mt_loaded;
    bool mt_found = false;
    DM_CHECK(dm_db_get_model_thumb(db, "C:\\Projects\\prop.glb", &mt_loaded, &mt_found) && mt_found);
    DM_CHECK(dm_db_is_model_thumb_fresh(&mt_loaded, 1000, 4096, 512, 0));
    DM_CHECK(!dm_db_is_model_thumb_fresh(&mt_loaded, 1001, 4096, 512, 0));
    DM_CHECK(dm_db_is_model_thumb_fresh_ex(
        &mt_loaded, 1000, 4096, 512, 0,
        DM_MODEL_RENDER_BUILTIN, DM_MODEL_THUMB_MESH_STUDIO, 0, 0));
    DM_CHECK(!dm_db_is_model_thumb_fresh_ex(
        &mt_loaded, 1000, 4096, 512, 0,
        DM_MODEL_RENDER_BLENDER, DM_MODEL_THUMB_MESH_STUDIO, 0, 0));
    DM_CHECK(!dm_db_is_model_thumb_fresh_ex(
        &mt_loaded, 1000, 4096, 512, 0,
        DM_MODEL_RENDER_BUILTIN, DM_MODEL_THUMB_ACTION_POSE, 1, 250));
    DM_CHECK(strcmp(mt_loaded.diag_summary, "cgltf geometry OK") == 0);

    /* Custom override remains fresh even across renderer switches */
    DM_CHECK(dm_db_get_model_thumb(db, "C:\\Projects\\hero.fbx", &mt_loaded, &mt_found) && mt_found);
    DM_CHECK(dm_db_is_model_thumb_fresh_ex(
        &mt_loaded, 1000, 4096, 512, 0,
        DM_MODEL_RENDER_BLENDER, DM_MODEL_THUMB_ACTION_POSE, 2, 500));

    DM_CHECK(dm_db_clear_model_thumbs_non_override(db, NULL));
    DM_CHECK(dm_db_get_model_thumb(db, "C:\\Projects\\prop.glb", &mt_loaded, &mt_found) && !mt_found);
    DM_CHECK(dm_db_get_model_thumb(db, "C:\\Projects\\hero.fbx", &mt_loaded, &mt_found) && mt_found && mt_loaded.user_override);
    DM_CHECK(dm_db_reset_model_override(db, "C:\\Projects\\hero.fbx"));
    DM_CHECK(dm_db_get_model_thumb(db, "C:\\Projects\\hero.fbx", &mt_loaded, &mt_found) && !mt_found);

    dm_db_close(db);
    printf("test_db_and_xcache: PASSED\n");
    return 0;
}
