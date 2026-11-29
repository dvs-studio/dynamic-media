#ifndef DM_TYPES_H
#define DM_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DM_APP_NAME "Dynamic Media"
#define DM_APP_VERSION "1.0.0"
#define DM_MAX_PATH 1024
#define DM_MAX_NAME 256
#define DM_THUMB_MAX_DIM 256
#define DM_MAX_ANIM_FRAMES 240

typedef enum DmMediaKind {
    DM_MEDIA_UNKNOWN = 0,
    DM_MEDIA_VIDEO = 1,
    DM_MEDIA_GIF = 2,
    DM_MEDIA_WEBP = 3,
    DM_MEDIA_PNG = 4
} DmMediaKind;

typedef struct DmBookmark {
    int64_t id;
    char folder_path[DM_MAX_PATH];
    char display_name[DM_MAX_NAME];
    int64_t pinned_at;
    int64_t last_opened_at;
    int32_t media_count;
} DmBookmark;

typedef struct DmThumbnailRecord {
    int64_t id;
    char source_path[DM_MAX_PATH];
    int64_t source_mtime;
    int64_t source_size;
    char cache_file[DM_MAX_NAME];
    int32_t width;
    int32_t height;
    int64_t cache_bytes;
    int64_t updated_at;
} DmThumbnailRecord;

typedef struct DmCacheStats {
    int64_t entry_count;
    int64_t total_bytes;
    int64_t bookmark_count;
} DmCacheStats;

typedef struct DmFrame {
    uint8_t *bgra;
    int32_t width;
    int32_t height;
    int32_t delay_ms;
} DmFrame;

typedef struct DmDecodedMedia {
    DmMediaKind kind;
    int32_t source_width;
    int32_t source_height;
    int64_t duration_ms;
    size_t frame_count;
    DmFrame *frames;
    char codec_label[64];
} DmDecodedMedia;

typedef struct DmMediaEntry {
    char file_path[DM_MAX_PATH];
    char file_name[DM_MAX_NAME];
    DmMediaKind kind;
    int64_t file_size;
    int64_t mtime;
    int32_t thumb_width;
    int32_t thumb_height;
    uint8_t *thumb_bgra;
    bool thumb_ready;
    bool live_updated;
} DmMediaEntry;

#endif /* DM_TYPES_H */
