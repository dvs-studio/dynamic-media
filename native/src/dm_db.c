#include "dm_db.h"
#include "dm_paths.h"

#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <pthread.h>
#include <unistd.h>
#endif

struct DmDatabase {
    sqlite3 *conn;
    char xcache_root[DM_MAX_PATH];
    char thumbs_dir[DM_MAX_PATH];
    char video_previews_dir[DM_MAX_PATH];
    char model_thumbs_dir[DM_MAX_PATH];
    char db_path[DM_MAX_PATH];
#ifdef _WIN32
    CRITICAL_SECTION lock;
#else
    pthread_mutex_t lock;
#endif
};

static void db_lock(DmDatabase *db) {
#ifdef _WIN32
    EnterCriticalSection(&db->lock);
#else
    pthread_mutex_lock(&db->lock);
#endif
}

static void db_unlock(DmDatabase *db) {
#ifdef _WIN32
    LeaveCriticalSection(&db->lock);
#else
    pthread_mutex_unlock(&db->lock);
#endif
}

static int64_t now_epoch_sec(void) {
    return (int64_t)time(NULL);
}

static bool exec_sql(sqlite3 *conn, const char *sql) {
    char *err = NULL;
    int rc = sqlite3_exec(conn, sql, NULL, NULL, &err);
    if (err) {
        sqlite3_free(err);
    }
    return rc == SQLITE_OK;
}

static void delete_all_files_in_dir(const char *dir_path, int64_t *out_removed) {
    int64_t removed = 0;
#ifdef _WIN32
    char pattern[DM_MAX_PATH];
    if (!dm_path_join(dir_path, "*", pattern, sizeof(pattern))) {
        if (out_removed) *out_removed = 0;
        return;
    }
    wchar_t wpattern[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, pattern, -1, wpattern, DM_MAX_PATH) <= 0) {
        if (out_removed) *out_removed = 0;
        return;
    }
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(wpattern, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                continue;
            }
            char file_utf8[DM_MAX_NAME];
            if (WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1, file_utf8, sizeof(file_utf8), NULL, NULL) > 0) {
                char full_utf8[DM_MAX_PATH];
                if (dm_path_join(dir_path, file_utf8, full_utf8, sizeof(full_utf8))) {
                    wchar_t wfull[DM_MAX_PATH];
                    if (MultiByteToWideChar(CP_UTF8, 0, full_utf8, -1, wfull, DM_MAX_PATH) > 0) {
                        if (DeleteFileW(wfull)) {
                            ++removed;
                        }
                    }
                }
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
#else
    DIR *d = opendir(dir_path);
    if (d) {
        struct dirent *ent = NULL;
        while ((ent = readdir(d)) != NULL) {
            if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
                continue;
            }
            char full[DM_MAX_PATH];
            if (dm_path_join(dir_path, ent->d_name, full, sizeof(full))) {
                if (unlink(full) == 0) {
                    ++removed;
                }
            }
        }
        closedir(d);
    }
#endif
    if (out_removed) {
        *out_removed = removed;
    }
}

bool dm_db_open(const char *xcache_root, DmDatabase **out_db) {
    if (!xcache_root || !*xcache_root || !out_db) {
        return false;
    }
    *out_db = NULL;

    DmDatabase *db = (DmDatabase *)calloc(1, sizeof(DmDatabase));
    if (!db) {
        return false;
    }

    if (!dm_normalize_path(xcache_root, db->xcache_root, sizeof(db->xcache_root)) ||
        !dm_path_join(db->xcache_root, "thumbs", db->thumbs_dir, sizeof(db->thumbs_dir)) ||
        !dm_path_join(db->xcache_root, "video-previews", db->video_previews_dir, sizeof(db->video_previews_dir)) ||
        !dm_path_join(db->xcache_root, "model-thumbs", db->model_thumbs_dir, sizeof(db->model_thumbs_dir)) ||
        !dm_path_join(db->xcache_root, "xcache.db", db->db_path, sizeof(db->db_path))) {
        free(db);
        return false;
    }

    if (!dm_ensure_directory_tree(db->xcache_root) ||
        !dm_ensure_directory_tree(db->thumbs_dir) ||
        !dm_ensure_directory_tree(db->video_previews_dir) ||
        !dm_ensure_directory_tree(db->model_thumbs_dir)) {
        free(db);
        return false;
    }

    char base_name[DM_MAX_NAME];
    if (dm_path_basename(db->xcache_root, base_name, sizeof(base_name)) &&
        dm_is_xcache_dir_name(base_name)) {
        dm_mark_dir_hidden(db->xcache_root);
    }

#ifdef _WIN32
    InitializeCriticalSection(&db->lock);
#else
    pthread_mutex_init(&db->lock, NULL);
#endif

    int rc = sqlite3_open_v2(
        db->db_path,
        &db->conn,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX,
        NULL
    );
    if (rc != SQLITE_OK || !db->conn) {
        if (db->conn) sqlite3_close(db->conn);
#ifdef _WIN32
        DeleteCriticalSection(&db->lock);
#else
        pthread_mutex_destroy(&db->lock);
#endif
        free(db);
        return false;
    }

    sqlite3_busy_timeout(db->conn, 5000);

    const char *schema_sql =
        "PRAGMA journal_mode=WAL;"
        "PRAGMA synchronous=NORMAL;"
        "CREATE TABLE IF NOT EXISTS bookmarks ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  folder_path TEXT NOT NULL UNIQUE,"
        "  display_name TEXT NOT NULL,"
        "  pinned_at INTEGER NOT NULL,"
        "  last_opened_at INTEGER NOT NULL,"
        "  media_count INTEGER NOT NULL DEFAULT 0"
        ");"
        "CREATE TABLE IF NOT EXISTS thumbnails ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  source_path TEXT NOT NULL UNIQUE,"
        "  source_mtime INTEGER NOT NULL,"
        "  source_size INTEGER NOT NULL,"
        "  cache_file TEXT NOT NULL,"
        "  width INTEGER NOT NULL,"
        "  height INTEGER NOT NULL,"
        "  thumb_max_dim INTEGER NOT NULL DEFAULT 256,"
        "  resampler_ver INTEGER NOT NULL DEFAULT 1,"
        "  cache_bytes INTEGER NOT NULL,"
        "  updated_at INTEGER NOT NULL"
        ");"
        "CREATE TABLE IF NOT EXISTS video_previews ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  source_path TEXT NOT NULL UNIQUE,"
        "  source_mtime INTEGER NOT NULL,"
        "  source_size INTEGER NOT NULL,"
        "  cache_file TEXT NOT NULL,"
        "  cache_version INTEGER NOT NULL DEFAULT 1,"
        "  duration_ms INTEGER NOT NULL DEFAULT 5000,"
        "  cache_fps INTEGER NOT NULL DEFAULT 8,"
        "  max_dim_px INTEGER NOT NULL DEFAULT 240,"
        "  out_width INTEGER NOT NULL DEFAULT 0,"
        "  out_height INTEGER NOT NULL DEFAULT 0,"
        "  codec TEXT NOT NULL DEFAULT '',"
        "  encoder TEXT NOT NULL DEFAULT '',"
        "  cache_bytes INTEGER NOT NULL DEFAULT 0,"
        "  last_accessed_at INTEGER NOT NULL,"
        "  updated_at INTEGER NOT NULL"
        ");"
        "CREATE TABLE IF NOT EXISTS model_thumbs ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  source_path TEXT NOT NULL UNIQUE,"
        "  source_mtime INTEGER NOT NULL,"
        "  source_size INTEGER NOT NULL,"
        "  cache_file TEXT NOT NULL,"
        "  parser_ver INTEGER NOT NULL DEFAULT 1,"
        "  renderer_ver INTEGER NOT NULL DEFAULT 1,"
        "  renderer_source INTEGER NOT NULL DEFAULT 0,"
        "  thumb_kind INTEGER NOT NULL DEFAULT 0,"
        "  action_index INTEGER NOT NULL DEFAULT 0,"
        "  sample_time_ms INTEGER NOT NULL DEFAULT 0,"
        "  width INTEGER NOT NULL DEFAULT 0,"
        "  height INTEGER NOT NULL DEFAULT 0,"
        "  user_override INTEGER NOT NULL DEFAULT 0,"
        "  bg_style INTEGER NOT NULL DEFAULT 0,"
        "  cache_bytes INTEGER NOT NULL DEFAULT 0,"
        "  updated_at INTEGER NOT NULL,"
        "  diag_summary TEXT NOT NULL DEFAULT ''"
        ");"
        "CREATE TABLE IF NOT EXISTS app_settings ("
        "  key TEXT PRIMARY KEY,"
        "  value TEXT NOT NULL"
        ");";

    if (!exec_sql(db->conn, schema_sql)) {
        dm_db_close(db);
        return false;
    }

    /* Compatibility migrations for pre-existing xcache.db files */
    exec_sql(db->conn, "ALTER TABLE thumbnails ADD COLUMN thumb_max_dim INTEGER NOT NULL DEFAULT 256;");
    exec_sql(db->conn, "ALTER TABLE thumbnails ADD COLUMN resampler_ver INTEGER NOT NULL DEFAULT 1;");
    exec_sql(db->conn, "ALTER TABLE model_thumbs ADD COLUMN renderer_source INTEGER NOT NULL DEFAULT 0;");
    exec_sql(db->conn, "ALTER TABLE model_thumbs ADD COLUMN thumb_kind INTEGER NOT NULL DEFAULT 0;");
    exec_sql(db->conn, "ALTER TABLE model_thumbs ADD COLUMN action_index INTEGER NOT NULL DEFAULT 0;");
    exec_sql(db->conn, "ALTER TABLE model_thumbs ADD COLUMN sample_time_ms INTEGER NOT NULL DEFAULT 0;");
    exec_sql(db->conn, "ALTER TABLE model_thumbs ADD COLUMN diag_summary TEXT NOT NULL DEFAULT '';");

    *out_db = db;
    return true;
}

void dm_db_close(DmDatabase *db) {
    if (!db) {
        return;
    }
    if (db->conn) {
        sqlite3_close(db->conn);
        db->conn = NULL;
    }
#ifdef _WIN32
    DeleteCriticalSection(&db->lock);
#else
    pthread_mutex_destroy(&db->lock);
#endif
    free(db);
}

const char *dm_db_xcache_root(const DmDatabase *db) {
    return db ? db->xcache_root : "";
}

const char *dm_db_thumbs_dir(const DmDatabase *db) {
    return db ? db->thumbs_dir : "";
}

const char *dm_db_video_previews_dir(const DmDatabase *db) {
    return db ? db->video_previews_dir : "";
}

const char *dm_db_model_thumbs_dir(const DmDatabase *db) {
    return db ? db->model_thumbs_dir : "";
}

bool dm_db_add_bookmark(DmDatabase *db, const char *folder_path, const char *display_name) {
    if (!db || !db->conn || !folder_path || !*folder_path) {
        return false;
    }
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(folder_path, norm, sizeof(norm))) {
        return false;
    }
    char name_buf[DM_MAX_NAME];
    if (display_name && *display_name) {
        dm_copy_str(name_buf, sizeof(name_buf), display_name);
    } else if (!dm_path_basename(norm, name_buf, sizeof(name_buf))) {
        dm_copy_str(name_buf, sizeof(name_buf), norm);
    }

    int64_t ts = now_epoch_sec();
    const char *sql =
        "INSERT INTO bookmarks (folder_path, display_name, pinned_at, last_opened_at, media_count) "
        "VALUES (?1, ?2, ?3, ?3, 0) "
        "ON CONFLICT(folder_path) DO UPDATE SET "
        "display_name = excluded.display_name, "
        "last_opened_at = excluded.last_opened_at;";

    db_lock(db);
    sqlite3_stmt *stmt = NULL;
    bool ok = false;
    if (sqlite3_prepare_v2(db->conn, sql, -1, &stmt, NULL) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, norm, -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, name_buf, -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 3, ts);
        ok = (sqlite3_step(stmt) == SQLITE_DONE);
        sqlite3_finalize(stmt);
    }
    db_unlock(db);
    return ok;
}

bool dm_db_remove_bookmark(DmDatabase *db, const char *folder_path) {
    if (!db || !db->conn || !folder_path || !*folder_path) {
        return false;
    }
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(folder_path, norm, sizeof(norm))) {
        return false;
    }
    const char *sql = "DELETE FROM bookmarks WHERE folder_path = ?1;";
    db_lock(db);
    sqlite3_stmt *stmt = NULL;
    bool ok = false;
    if (sqlite3_prepare_v2(db->conn, sql, -1, &stmt, NULL) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, norm, -1, SQLITE_TRANSIENT);
        ok = (sqlite3_step(stmt) == SQLITE_DONE);
        sqlite3_finalize(stmt);
    }
    db_unlock(db);
    return ok;
}

bool dm_db_touch_bookmark(DmDatabase *db, const char *folder_path, int32_t media_count) {
    if (!db || !db->conn || !folder_path || !*folder_path) {
        return false;
    }
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(folder_path, norm, sizeof(norm))) {
        return false;
    }
    int64_t ts = now_epoch_sec();
    const char *sql =
        "UPDATE bookmarks SET last_opened_at = ?1, media_count = ?2 WHERE folder_path = ?3;";
    db_lock(db);
    sqlite3_stmt *stmt = NULL;
    bool ok = false;
    if (sqlite3_prepare_v2(db->conn, sql, -1, &stmt, NULL) == SQLITE_OK) {
        sqlite3_bind_int64(stmt, 1, ts);
        sqlite3_bind_int(stmt, 2, media_count);
        sqlite3_bind_text(stmt, 3, norm, -1, SQLITE_TRANSIENT);
        ok = (sqlite3_step(stmt) == SQLITE_DONE);
        sqlite3_finalize(stmt);
    }
    db_unlock(db);
    return ok;
}

bool dm_db_list_bookmarks(DmDatabase *db, DmBookmark **out_items, size_t *out_count) {
    if (!db || !db->conn || !out_items || !out_count) {
        return false;
    }
    *out_items = NULL;
    *out_count = 0;

    const char *sql =
        "SELECT id, folder_path, display_name, pinned_at, last_opened_at, media_count "
        "FROM bookmarks ORDER BY last_opened_at DESC, id DESC;";

    db_lock(db);
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db->conn, sql, -1, &stmt, NULL) != SQLITE_OK) {
        db_unlock(db);
        return false;
    }

    size_t cap = 16;
    size_t count = 0;
    DmBookmark *items = (DmBookmark *)calloc(cap, sizeof(DmBookmark));
    if (!items) {
        sqlite3_finalize(stmt);
        db_unlock(db);
        return false;
    }

    int rc;
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
        if (count == cap) {
            size_t next_cap = cap * 2;
            DmBookmark *grown = (DmBookmark *)realloc(items, next_cap * sizeof(DmBookmark));
            if (!grown) {
                free(items);
                sqlite3_finalize(stmt);
                db_unlock(db);
                return false;
            }
            items = grown;
            cap = next_cap;
        }
        DmBookmark *b = &items[count++];
        memset(b, 0, sizeof(*b));
        b->id = sqlite3_column_int64(stmt, 0);
        dm_copy_str(b->folder_path, sizeof(b->folder_path), (const char *)sqlite3_column_text(stmt, 1));
        dm_copy_str(b->display_name, sizeof(b->display_name), (const char *)sqlite3_column_text(stmt, 2));
        b->pinned_at = sqlite3_column_int64(stmt, 3);
        b->last_opened_at = sqlite3_column_int64(stmt, 4);
        b->media_count = sqlite3_column_int(stmt, 5);
    }

    sqlite3_finalize(stmt);
    db_unlock(db);

    if (rc != SQLITE_DONE) {
        free(items);
        return false;
    }
    if (count == 0) {
        free(items);
        items = NULL;
    }
    *out_items = items;
    *out_count = count;
    return true;
}

void dm_db_free_bookmarks(DmBookmark *items) {
    free(items);
}

bool dm_db_get_thumbnail(DmDatabase *db, const char *source_path, DmThumbnailRecord *out_rec, bool *out_found) {
    if (!db || !db->conn || !source_path || !out_rec || !out_found) {
        return false;
    }
    *out_found = false;
    memset(out_rec, 0, sizeof(*out_rec));

    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(source_path, norm, sizeof(norm))) {
        return false;
    }

    const char *sql =
        "SELECT id, source_path, source_mtime, source_size, cache_file, width, height, thumb_max_dim, resampler_ver, cache_bytes, updated_at "
        "FROM thumbnails WHERE source_path = ?1;";

    db_lock(db);
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db->conn, sql, -1, &stmt, NULL) != SQLITE_OK) {
        db_unlock(db);
        return false;
    }
    sqlite3_bind_text(stmt, 1, norm, -1, SQLITE_TRANSIENT);
    int rc = sqlite3_step(stmt);
    if (rc == SQLITE_ROW) {
        out_rec->id = sqlite3_column_int64(stmt, 0);
        dm_copy_str(out_rec->source_path, sizeof(out_rec->source_path), (const char *)sqlite3_column_text(stmt, 1));
        out_rec->source_mtime = sqlite3_column_int64(stmt, 2);
        out_rec->source_size = sqlite3_column_int64(stmt, 3);
        dm_copy_str(out_rec->cache_file, sizeof(out_rec->cache_file), (const char *)sqlite3_column_text(stmt, 4));
        out_rec->width = sqlite3_column_int(stmt, 5);
        out_rec->height = sqlite3_column_int(stmt, 6);
        out_rec->thumb_max_dim = sqlite3_column_int(stmt, 7);
        out_rec->resampler_ver = sqlite3_column_int(stmt, 8);
        out_rec->cache_bytes = sqlite3_column_int64(stmt, 9);
        out_rec->updated_at = sqlite3_column_int64(stmt, 10);
        *out_found = true;
    }
    sqlite3_finalize(stmt);
    db_unlock(db);
    return (rc == SQLITE_ROW || rc == SQLITE_DONE);
}

bool dm_db_is_thumbnail_fresh(
    const DmThumbnailRecord *rec,
    int64_t source_mtime,
    int64_t source_size,
    int32_t expected_thumb_max_dim
) {
    if (!rec || !rec->cache_file[0]) {
        return false;
    }
    if (rec->source_mtime != source_mtime || rec->source_size != source_size) {
        return false;
    }
    if (expected_thumb_max_dim > 0 && rec->thumb_max_dim > 0 &&
        rec->thumb_max_dim != expected_thumb_max_dim) {
        return false;
    }
    if (rec->resampler_ver != DM_THUMB_RESAMPLER_VERSION) {
        return false;
    }
    return true;
}

bool dm_db_upsert_thumbnail(DmDatabase *db, const DmThumbnailRecord *rec) {
    if (!db || !db->conn || !rec || !rec->source_path[0] || !rec->cache_file[0]) {
        return false;
    }
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(rec->source_path, norm, sizeof(norm))) {
        return false;
    }
    int64_t ts = rec->updated_at > 0 ? rec->updated_at : now_epoch_sec();
    int32_t tdim = rec->thumb_max_dim > 0 ? rec->thumb_max_dim : DM_THUMB_MAX_DIM;
    int32_t rver = rec->resampler_ver > 0 ? rec->resampler_ver : DM_THUMB_RESAMPLER_VERSION;

    const char *sql =
        "INSERT INTO thumbnails "
        "(source_path, source_mtime, source_size, cache_file, width, height, thumb_max_dim, resampler_ver, cache_bytes, updated_at) "
        "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10) "
        "ON CONFLICT(source_path) DO UPDATE SET "
        "source_mtime = excluded.source_mtime,"
        "source_size = excluded.source_size,"
        "cache_file = excluded.cache_file,"
        "width = excluded.width,"
        "height = excluded.height,"
        "thumb_max_dim = excluded.thumb_max_dim,"
        "resampler_ver = excluded.resampler_ver,"
        "cache_bytes = excluded.cache_bytes,"
        "updated_at = excluded.updated_at;";

    db_lock(db);
    sqlite3_stmt *stmt = NULL;
    bool ok = false;
    if (sqlite3_prepare_v2(db->conn, sql, -1, &stmt, NULL) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, norm, -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 2, rec->source_mtime);
        sqlite3_bind_int64(stmt, 3, rec->source_size);
        sqlite3_bind_text(stmt, 4, rec->cache_file, -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 5, rec->width);
        sqlite3_bind_int(stmt, 6, rec->height);
        sqlite3_bind_int(stmt, 7, tdim);
        sqlite3_bind_int(stmt, 8, rver);
        sqlite3_bind_int64(stmt, 9, rec->cache_bytes);
        sqlite3_bind_int64(stmt, 10, ts);
        ok = (sqlite3_step(stmt) == SQLITE_DONE);
        sqlite3_finalize(stmt);
    }
    db_unlock(db);
    return ok;
}

bool dm_db_invalidate_thumbnail(DmDatabase *db, const char *source_path) {
    if (!db || !db->conn || !source_path || !*source_path) {
        return false;
    }
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(source_path, norm, sizeof(norm))) {
        return false;
    }
    const char *sql = "DELETE FROM thumbnails WHERE source_path = ?1;";
    db_lock(db);
    sqlite3_stmt *stmt = NULL;
    bool ok = false;
    if (sqlite3_prepare_v2(db->conn, sql, -1, &stmt, NULL) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, norm, -1, SQLITE_TRANSIENT);
        ok = (sqlite3_step(stmt) == SQLITE_DONE);
        sqlite3_finalize(stmt);
    }
    db_unlock(db);
    return ok;
}

bool dm_db_get_cache_stats(DmDatabase *db, DmCacheStats *out_stats) {
    if (!db || !db->conn || !out_stats) {
        return false;
    }
    memset(out_stats, 0, sizeof(*out_stats));

    db_lock(db);
    sqlite3_stmt *stmt = NULL;
    bool ok = false;
    if (sqlite3_prepare_v2(
            db->conn,
            "SELECT COUNT(*), COALESCE(SUM(cache_bytes), 0) FROM thumbnails;",
            -1,
            &stmt,
            NULL) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            out_stats->entry_count = sqlite3_column_int64(stmt, 0);
            out_stats->total_bytes = sqlite3_column_int64(stmt, 1);
            ok = true;
        }
        sqlite3_finalize(stmt);
    }

    if (ok && sqlite3_prepare_v2(
            db->conn,
            "SELECT COUNT(*) FROM bookmarks;",
            -1,
            &stmt,
            NULL) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            out_stats->bookmark_count = sqlite3_column_int64(stmt, 0);
        }
        sqlite3_finalize(stmt);
    }
    db_unlock(db);
    return ok;
}

bool dm_db_clear_all_thumbnails(DmDatabase *db, int64_t *out_removed_files) {
    if (!db || !db->conn) {
        return false;
    }
    db_lock(db);
    delete_all_files_in_dir(db->thumbs_dir, out_removed_files);
    bool ok = exec_sql(db->conn, "DELETE FROM thumbnails;") &&
              exec_sql(db->conn, "VACUUM;");
    db_unlock(db);
    return ok;
}

static void delete_single_file_utf8(const char *full_path) {
    if (!full_path || !*full_path) return;
#ifdef _WIN32
    wchar_t wfull[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, full_path, -1, wfull, DM_MAX_PATH) > 0) {
        DeleteFileW(wfull);
    }
#else
    unlink(full_path);
#endif
}

bool dm_db_get_video_preview(DmDatabase *db, const char *source_path, DmVideoPreviewRecord *out_rec, bool *out_found) {
    if (!db || !db->conn || !source_path || !out_rec || !out_found) {
        return false;
    }
    *out_found = false;
    memset(out_rec, 0, sizeof(*out_rec));

    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(source_path, norm, sizeof(norm))) {
        return false;
    }

    const char *sql =
        "SELECT id, source_path, source_mtime, source_size, cache_file, cache_version, "
        "duration_ms, cache_fps, max_dim_px, out_width, out_height, codec, encoder, "
        "cache_bytes, last_accessed_at, updated_at "
        "FROM video_previews WHERE source_path = ?1;";

    db_lock(db);
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db->conn, sql, -1, &stmt, NULL) != SQLITE_OK) {
        db_unlock(db);
        return false;
    }
    sqlite3_bind_text(stmt, 1, norm, -1, SQLITE_TRANSIENT);
    int rc = sqlite3_step(stmt);
    if (rc == SQLITE_ROW) {
        out_rec->id = sqlite3_column_int64(stmt, 0);
        dm_copy_str(out_rec->source_path, sizeof(out_rec->source_path), (const char *)sqlite3_column_text(stmt, 1));
        out_rec->source_mtime = sqlite3_column_int64(stmt, 2);
        out_rec->source_size = sqlite3_column_int64(stmt, 3);
        dm_copy_str(out_rec->cache_file, sizeof(out_rec->cache_file), (const char *)sqlite3_column_text(stmt, 4));
        out_rec->cache_version = sqlite3_column_int(stmt, 5);
        out_rec->duration_ms = sqlite3_column_int(stmt, 6);
        out_rec->cache_fps = sqlite3_column_int(stmt, 7);
        out_rec->max_dim_px = sqlite3_column_int(stmt, 8);
        out_rec->out_width = sqlite3_column_int(stmt, 9);
        out_rec->out_height = sqlite3_column_int(stmt, 10);
        const char *cstr = (const char *)sqlite3_column_text(stmt, 11);
        const char *estr = (const char *)sqlite3_column_text(stmt, 12);
        if (cstr) dm_copy_str(out_rec->codec, sizeof(out_rec->codec), cstr);
        if (estr) dm_copy_str(out_rec->encoder, sizeof(out_rec->encoder), estr);
        out_rec->cache_bytes = sqlite3_column_int64(stmt, 13);
        out_rec->last_accessed_at = sqlite3_column_int64(stmt, 14);
        out_rec->updated_at = sqlite3_column_int64(stmt, 15);
        *out_found = true;
    }
    sqlite3_finalize(stmt);

    if (*out_found) {
        sqlite3_stmt *upd = NULL;
        if (sqlite3_prepare_v2(db->conn, "UPDATE video_previews SET last_accessed_at = ?1 WHERE id = ?2;", -1, &upd, NULL) == SQLITE_OK) {
            sqlite3_bind_int64(upd, 1, now_epoch_sec());
            sqlite3_bind_int64(upd, 2, out_rec->id);
            sqlite3_step(upd);
            sqlite3_finalize(upd);
        }
    }
    db_unlock(db);
    return (rc == SQLITE_ROW || rc == SQLITE_DONE);
}

bool dm_db_is_video_preview_fresh(
    const DmVideoPreviewRecord *rec,
    int64_t source_mtime,
    int64_t source_size,
    int32_t cache_fps,
    int32_t max_dim_px,
    const char *expected_codec
) {
    if (!rec || !rec->cache_file[0]) return false;
    if (strstr(rec->cache_file, "..") != NULL || strchr(rec->cache_file, '/') != NULL || strchr(rec->cache_file, '\\') != NULL) {
        return false;
    }
    if (rec->source_mtime != source_mtime || rec->source_size != source_size) return false;
    if (rec->cache_version != DM_VIDEO_CACHE_VERSION) return false;
    if (cache_fps > 0 && rec->cache_fps != cache_fps) return false;
    if (max_dim_px > 0 && rec->max_dim_px != max_dim_px) return false;
    if (rec->cache_bytes <= 0) return false;
    if (expected_codec && *expected_codec && dm_strcasecmp_ascii(expected_codec, "auto") != 0) {
        if (dm_strcasecmp_ascii(rec->codec, expected_codec) != 0 &&
            dm_strcasecmp_ascii(rec->encoder, expected_codec) != 0) {
            return false;
        }
    }
    return true;
}

bool dm_db_upsert_video_preview(DmDatabase *db, const DmVideoPreviewRecord *rec) {
    if (!db || !db->conn || !rec || !rec->source_path[0] || !rec->cache_file[0]) {
        return false;
    }
    if (strstr(rec->cache_file, "..") != NULL || strchr(rec->cache_file, '/') != NULL || strchr(rec->cache_file, '\\') != NULL) {
        return false;
    }
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(rec->source_path, norm, sizeof(norm))) {
        return false;
    }
    int64_t ts = rec->updated_at > 0 ? rec->updated_at : now_epoch_sec();
    int64_t lacc = rec->last_accessed_at > 0 ? rec->last_accessed_at : ts;
    int32_t ver = rec->cache_version > 0 ? rec->cache_version : DM_VIDEO_CACHE_VERSION;
    int32_t dur = rec->duration_ms > 0 ? rec->duration_ms : DM_GALLERY_PREVIEW_MAX_MS;

    const char *sql =
        "INSERT INTO video_previews "
        "(source_path, source_mtime, source_size, cache_file, cache_version, duration_ms, "
        " cache_fps, max_dim_px, out_width, out_height, codec, encoder, cache_bytes, last_accessed_at, updated_at) "
        "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15) "
        "ON CONFLICT(source_path) DO UPDATE SET "
        "source_mtime = excluded.source_mtime,"
        "source_size = excluded.source_size,"
        "cache_file = excluded.cache_file,"
        "cache_version = excluded.cache_version,"
        "duration_ms = excluded.duration_ms,"
        "cache_fps = excluded.cache_fps,"
        "max_dim_px = excluded.max_dim_px,"
        "out_width = excluded.out_width,"
        "out_height = excluded.out_height,"
        "codec = excluded.codec,"
        "encoder = excluded.encoder,"
        "cache_bytes = excluded.cache_bytes,"
        "last_accessed_at = excluded.last_accessed_at,"
        "updated_at = excluded.updated_at;";

    db_lock(db);
    sqlite3_stmt *stmt = NULL;
    bool ok = false;
    if (sqlite3_prepare_v2(db->conn, sql, -1, &stmt, NULL) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, norm, -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 2, rec->source_mtime);
        sqlite3_bind_int64(stmt, 3, rec->source_size);
        sqlite3_bind_text(stmt, 4, rec->cache_file, -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 5, ver);
        sqlite3_bind_int(stmt, 6, dur);
        sqlite3_bind_int(stmt, 7, rec->cache_fps);
        sqlite3_bind_int(stmt, 8, rec->max_dim_px);
        sqlite3_bind_int(stmt, 9, rec->out_width);
        sqlite3_bind_int(stmt, 10, rec->out_height);
        sqlite3_bind_text(stmt, 11, rec->codec, -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 12, rec->encoder, -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 13, rec->cache_bytes);
        sqlite3_bind_int64(stmt, 14, lacc);
        sqlite3_bind_int64(stmt, 15, ts);
        ok = (sqlite3_step(stmt) == SQLITE_DONE);
        sqlite3_finalize(stmt);
    }
    db_unlock(db);
    return ok;
}

bool dm_db_invalidate_video_preview(DmDatabase *db, const char *source_path) {
    if (!db || !db->conn || !source_path || !*source_path) {
        return false;
    }
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(source_path, norm, sizeof(norm))) {
        return false;
    }
    db_lock(db);
    char cache_file[DM_MAX_NAME] = "";
    sqlite3_stmt *q = NULL;
    if (sqlite3_prepare_v2(db->conn, "SELECT cache_file FROM video_previews WHERE source_path = ?1;", -1, &q, NULL) == SQLITE_OK) {
        sqlite3_bind_text(q, 1, norm, -1, SQLITE_TRANSIENT);
        if (sqlite3_step(q) == SQLITE_ROW) {
            const char *cf = (const char *)sqlite3_column_text(q, 0);
            if (cf) dm_copy_str(cache_file, sizeof(cache_file), cf);
        }
        sqlite3_finalize(q);
    }
    if (cache_file[0] && strstr(cache_file, "..") == NULL) {
        char full[DM_MAX_PATH];
        if (dm_path_join(db->video_previews_dir, cache_file, full, sizeof(full))) {
            delete_single_file_utf8(full);
        }
    }
    sqlite3_stmt *stmt = NULL;
    bool ok = false;
    if (sqlite3_prepare_v2(db->conn, "DELETE FROM video_previews WHERE source_path = ?1;", -1, &stmt, NULL) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, norm, -1, SQLITE_TRANSIENT);
        ok = (sqlite3_step(stmt) == SQLITE_DONE);
        sqlite3_finalize(stmt);
    }
    db_unlock(db);
    return ok;
}

bool dm_db_clear_all_video_previews(DmDatabase *db, int64_t *out_removed_files) {
    if (!db || !db->conn) {
        return false;
    }
    db_lock(db);
    delete_all_files_in_dir(db->video_previews_dir, out_removed_files);
    bool ok = exec_sql(db->conn, "DELETE FROM video_previews;");
    db_unlock(db);
    return ok;
}

bool dm_db_get_video_cache_stats(DmDatabase *db, int64_t *out_count, int64_t *out_bytes) {
    if (out_count) *out_count = 0;
    if (out_bytes) *out_bytes = 0;
    if (!db || !db->conn) return false;
    db_lock(db);
    sqlite3_stmt *stmt = NULL;
    bool ok = false;
    if (sqlite3_prepare_v2(
            db->conn,
            "SELECT COUNT(*), COALESCE(SUM(cache_bytes), 0) FROM video_previews;",
            -1,
            &stmt,
            NULL) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            if (out_count) *out_count = sqlite3_column_int64(stmt, 0);
            if (out_bytes) *out_bytes = sqlite3_column_int64(stmt, 1);
            ok = true;
        }
        sqlite3_finalize(stmt);
    }
    db_unlock(db);
    return ok;
}

bool dm_db_prune_video_previews_lru(DmDatabase *db, int64_t max_total_bytes, int64_t *out_removed_files) {
    if (out_removed_files) *out_removed_files = 0;
    if (!db || !db->conn || max_total_bytes <= 0) return false;

    int64_t total_bytes = 0;
    if (!dm_db_get_video_cache_stats(db, NULL, &total_bytes)) return false;
    if (total_bytes <= max_total_bytes) return true;

    int64_t removed = 0;
    db_lock(db);
    while (total_bytes > max_total_bytes) {
        sqlite3_stmt *q = NULL;
        int64_t row_id = 0;
        int64_t row_bytes = 0;
        char cfile[DM_MAX_NAME] = "";
        if (sqlite3_prepare_v2(
                db->conn,
                "SELECT id, cache_file, cache_bytes FROM video_previews ORDER BY last_accessed_at ASC, id ASC LIMIT 1;",
                -1, &q, NULL) != SQLITE_OK) {
            break;
        }
        bool has_row = (sqlite3_step(q) == SQLITE_ROW);
        if (has_row) {
            row_id = sqlite3_column_int64(q, 0);
            const char *cf = (const char *)sqlite3_column_text(q, 1);
            if (cf) dm_copy_str(cfile, sizeof(cfile), cf);
            row_bytes = sqlite3_column_int64(q, 2);
        }
        sqlite3_finalize(q);
        if (!has_row) break;

        if (cfile[0] && strstr(cfile, "..") == NULL) {
            char full[DM_MAX_PATH];
            if (dm_path_join(db->video_previews_dir, cfile, full, sizeof(full))) {
                delete_single_file_utf8(full);
            }
        }
        sqlite3_stmt *del = NULL;
        if (sqlite3_prepare_v2(db->conn, "DELETE FROM video_previews WHERE id = ?1;", -1, &del, NULL) == SQLITE_OK) {
            sqlite3_bind_int64(del, 1, row_id);
            sqlite3_step(del);
            sqlite3_finalize(del);
        }
        total_bytes -= row_bytes;
        if (total_bytes < 0) total_bytes = 0;
        ++removed;
    }
    db_unlock(db);
    if (out_removed_files) *out_removed_files = removed;
    return true;
}

bool dm_db_get_model_thumb(DmDatabase *db, const char *source_path, DmModelThumbRecord *out_rec, bool *out_found) {
    if (!db || !db->conn || !source_path || !out_rec || !out_found) {
        return false;
    }
    *out_found = false;
    memset(out_rec, 0, sizeof(*out_rec));

    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(source_path, norm, sizeof(norm))) {
        return false;
    }

    const char *sql =
        "SELECT id, source_path, source_mtime, source_size, cache_file, parser_ver, renderer_ver, "
        "renderer_source, thumb_kind, action_index, sample_time_ms, "
        "width, height, user_override, bg_style, cache_bytes, updated_at, diag_summary "
        "FROM model_thumbs WHERE source_path = ?1;";

    db_lock(db);
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db->conn, sql, -1, &stmt, NULL) != SQLITE_OK) {
        db_unlock(db);
        return false;
    }
    sqlite3_bind_text(stmt, 1, norm, -1, SQLITE_TRANSIENT);
    int rc = sqlite3_step(stmt);
    if (rc == SQLITE_ROW) {
        out_rec->id = sqlite3_column_int64(stmt, 0);
        const char *sp = (const char *)sqlite3_column_text(stmt, 1);
        dm_copy_str(out_rec->source_path, sizeof(out_rec->source_path), sp ? sp : "");
        out_rec->source_mtime = sqlite3_column_int64(stmt, 2);
        out_rec->source_size = sqlite3_column_int64(stmt, 3);
        const char *cf = (const char *)sqlite3_column_text(stmt, 4);
        dm_copy_str(out_rec->cache_file, sizeof(out_rec->cache_file), cf ? cf : "");
        out_rec->parser_ver = sqlite3_column_int(stmt, 5);
        out_rec->renderer_ver = sqlite3_column_int(stmt, 6);
        out_rec->renderer_source = sqlite3_column_int(stmt, 7);
        out_rec->thumb_kind = sqlite3_column_int(stmt, 8);
        out_rec->action_index = sqlite3_column_int(stmt, 9);
        out_rec->sample_time_ms = sqlite3_column_int64(stmt, 10);
        out_rec->width = sqlite3_column_int(stmt, 11);
        out_rec->height = sqlite3_column_int(stmt, 12);
        out_rec->user_override = (sqlite3_column_int(stmt, 13) != 0);
        out_rec->bg_style = sqlite3_column_int(stmt, 14);
        out_rec->cache_bytes = sqlite3_column_int64(stmt, 15);
        out_rec->updated_at = sqlite3_column_int64(stmt, 16);
        const char *ds = (const char *)sqlite3_column_text(stmt, 17);
        dm_copy_str(out_rec->diag_summary, sizeof(out_rec->diag_summary), ds ? ds : "");
        *out_found = true;
    }
    sqlite3_finalize(stmt);
    db_unlock(db);
    return (rc == SQLITE_ROW || rc == SQLITE_DONE);
}

bool dm_db_is_model_thumb_fresh(
    const DmModelThumbRecord *rec,
    int64_t source_mtime,
    int64_t source_size,
    int32_t expected_size_px,
    int32_t expected_bg_style
) {
    if (!rec || !rec->cache_file[0]) return false;
    if (strstr(rec->cache_file, "..") != NULL || strchr(rec->cache_file, '/') != NULL || strchr(rec->cache_file, '\\') != NULL) {
        return false;
    }
    /* Custom overrides remain valid for the model identity unless reset explicitly */
    if (rec->user_override) {
        return (rec->cache_bytes > 0);
    }
    if (rec->source_mtime != source_mtime || rec->source_size != source_size) return false;
    if (rec->renderer_ver != DM_MODEL_THUMB_VERSION) return false;
    if (expected_size_px > 0 && rec->width != expected_size_px) return false;
    if (rec->bg_style != expected_bg_style) return false;
    return rec->cache_bytes > 0;
}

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
) {
    if (!dm_db_is_model_thumb_fresh(rec, source_mtime, source_size, expected_size_px, expected_bg_style)) {
        return false;
    }
    if (rec->user_override) {
        return true;
    }
    if (rec->renderer_source != expected_renderer_source) return false;
    if (expected_thumb_kind >= 0 && rec->thumb_kind != expected_thumb_kind) return false;
    if (rec->thumb_kind == DM_MODEL_THUMB_ACTION_POSE) {
        if (rec->action_index != expected_action_index) return false;
        if (rec->sample_time_ms != expected_sample_time_ms) return false;
    }
    return true;
}

bool dm_db_upsert_model_thumb(DmDatabase *db, const DmModelThumbRecord *rec) {
    if (!db || !db->conn || !rec || !rec->source_path[0] || !rec->cache_file[0]) {
        return false;
    }
    if (strstr(rec->cache_file, "..") != NULL || strchr(rec->cache_file, '/') != NULL || strchr(rec->cache_file, '\\') != NULL) {
        return false;
    }
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(rec->source_path, norm, sizeof(norm))) {
        return false;
    }
    int64_t ts = rec->updated_at > 0 ? rec->updated_at : now_epoch_sec();

    const char *sql =
        "INSERT INTO model_thumbs "
        "(source_path, source_mtime, source_size, cache_file, parser_ver, renderer_ver, "
        " renderer_source, thumb_kind, action_index, sample_time_ms, "
        " width, height, user_override, bg_style, cache_bytes, updated_at, diag_summary) "
        "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16, ?17) "
        "ON CONFLICT(source_path) DO UPDATE SET "
        "source_mtime = excluded.source_mtime,"
        "source_size = excluded.source_size,"
        "cache_file = excluded.cache_file,"
        "parser_ver = excluded.parser_ver,"
        "renderer_ver = excluded.renderer_ver,"
        "renderer_source = excluded.renderer_source,"
        "thumb_kind = excluded.thumb_kind,"
        "action_index = excluded.action_index,"
        "sample_time_ms = excluded.sample_time_ms,"
        "width = excluded.width,"
        "height = excluded.height,"
        "user_override = excluded.user_override,"
        "bg_style = excluded.bg_style,"
        "cache_bytes = excluded.cache_bytes,"
        "updated_at = excluded.updated_at,"
        "diag_summary = excluded.diag_summary;";

    db_lock(db);
    sqlite3_stmt *stmt = NULL;
    bool ok = false;
    if (sqlite3_prepare_v2(db->conn, sql, -1, &stmt, NULL) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, norm, -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 2, rec->source_mtime);
        sqlite3_bind_int64(stmt, 3, rec->source_size);
        sqlite3_bind_text(stmt, 4, rec->cache_file, -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 5, rec->parser_ver > 0 ? rec->parser_ver : DM_MODEL_THUMB_VERSION);
        sqlite3_bind_int(stmt, 6, rec->renderer_ver > 0 ? rec->renderer_ver : DM_MODEL_THUMB_VERSION);
        sqlite3_bind_int(stmt, 7, rec->renderer_source);
        sqlite3_bind_int(stmt, 8, rec->thumb_kind);
        sqlite3_bind_int(stmt, 9, rec->action_index);
        sqlite3_bind_int64(stmt, 10, rec->sample_time_ms);
        sqlite3_bind_int(stmt, 11, rec->width);
        sqlite3_bind_int(stmt, 12, rec->height);
        sqlite3_bind_int(stmt, 13, rec->user_override ? 1 : 0);
        sqlite3_bind_int(stmt, 14, rec->bg_style);
        sqlite3_bind_int64(stmt, 15, rec->cache_bytes);
        sqlite3_bind_int64(stmt, 16, ts);
        sqlite3_bind_text(stmt, 17, rec->diag_summary, -1, SQLITE_TRANSIENT);
        ok = (sqlite3_step(stmt) == SQLITE_DONE);
        sqlite3_finalize(stmt);
    }
    db_unlock(db);
    return ok;
}

bool dm_db_reset_model_override(DmDatabase *db, const char *source_path) {
    if (!db || !db->conn || !source_path || !*source_path) return false;
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(source_path, norm, sizeof(norm))) return false;

    db_lock(db);
    char cache_file[DM_MAX_NAME] = "";
    sqlite3_stmt *q = NULL;
    if (sqlite3_prepare_v2(db->conn, "SELECT cache_file FROM model_thumbs WHERE source_path = ?1;", -1, &q, NULL) == SQLITE_OK) {
        sqlite3_bind_text(q, 1, norm, -1, SQLITE_TRANSIENT);
        if (sqlite3_step(q) == SQLITE_ROW) {
            const char *cf = (const char *)sqlite3_column_text(q, 0);
            if (cf) dm_copy_str(cache_file, sizeof(cache_file), cf);
        }
        sqlite3_finalize(q);
    }
    if (cache_file[0] && strstr(cache_file, "..") == NULL) {
        char full[DM_MAX_PATH];
        if (dm_path_join(db->model_thumbs_dir, cache_file, full, sizeof(full))) {
            delete_single_file_utf8(full);
        }
    }
    sqlite3_stmt *del = NULL;
    bool ok = false;
    if (sqlite3_prepare_v2(db->conn, "DELETE FROM model_thumbs WHERE source_path = ?1;", -1, &del, NULL) == SQLITE_OK) {
        sqlite3_bind_text(del, 1, norm, -1, SQLITE_TRANSIENT);
        ok = (sqlite3_step(del) == SQLITE_DONE);
        sqlite3_finalize(del);
    }
    db_unlock(db);
    return ok;
}

bool dm_db_clear_model_thumbs_non_override(DmDatabase *db, int64_t *out_removed_files) {
    if (out_removed_files) *out_removed_files = 0;
    if (!db || !db->conn) return false;

    db_lock(db);
    int64_t removed = 0;
    sqlite3_stmt *q = NULL;
    if (sqlite3_prepare_v2(db->conn, "SELECT cache_file FROM model_thumbs WHERE user_override = 0;", -1, &q, NULL) == SQLITE_OK) {
        while (sqlite3_step(q) == SQLITE_ROW) {
            const char *cf = (const char *)sqlite3_column_text(q, 0);
            if (cf && *cf && strstr(cf, "..") == NULL) {
                char full[DM_MAX_PATH];
                if (dm_path_join(db->model_thumbs_dir, cf, full, sizeof(full))) {
                    delete_single_file_utf8(full);
                    ++removed;
                }
            }
        }
        sqlite3_finalize(q);
    }
    bool ok = exec_sql(db->conn, "DELETE FROM model_thumbs WHERE user_override = 0;");
    db_unlock(db);
    if (out_removed_files) *out_removed_files = removed;
    return ok;
}

bool dm_db_set_setting(DmDatabase *db, const char *key, const char *value) {
    if (!db || !db->conn || !key || !value) {
        return false;
    }
    const char *sql =
        "INSERT INTO app_settings (key, value) VALUES (?1, ?2) "
        "ON CONFLICT(key) DO UPDATE SET value = excluded.value;";
    db_lock(db);
    sqlite3_stmt *stmt = NULL;
    bool ok = false;
    if (sqlite3_prepare_v2(db->conn, sql, -1, &stmt, NULL) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, key, -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, value, -1, SQLITE_TRANSIENT);
        ok = (sqlite3_step(stmt) == SQLITE_DONE);
        sqlite3_finalize(stmt);
    }
    db_unlock(db);
    return ok;
}

bool dm_db_get_setting(DmDatabase *db, const char *key, char *out_val, size_t out_cap) {
    if (!db || !db->conn || !key || !out_val || out_cap == 0) {
        return false;
    }
    out_val[0] = '\0';
    const char *sql = "SELECT value FROM app_settings WHERE key = ?1;";
    db_lock(db);
    sqlite3_stmt *stmt = NULL;
    bool found = false;
    if (sqlite3_prepare_v2(db->conn, sql, -1, &stmt, NULL) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, key, -1, SQLITE_TRANSIENT);
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            dm_copy_str(out_val, out_cap, (const char *)sqlite3_column_text(stmt, 0));
            found = true;
        }
        sqlite3_finalize(stmt);
    }
    db_unlock(db);
    return found;
}
