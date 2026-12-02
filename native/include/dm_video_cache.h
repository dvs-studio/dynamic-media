#ifndef DM_VIDEO_CACHE_H
#define DM_VIDEO_CACHE_H

#include "dm_db.h"
#include "dm_settings.h"
#include "dm_types.h"

typedef struct DmVideoEncoderInfo {
    char encoder_name[64];
    char codec_family[32];
    int32_t priority;
    bool supports_yuv420p;
} DmVideoEncoderInfo;

typedef struct DmVideoBakeProgress {
    size_t total_videos;
    size_t completed_videos;
    size_t cache_hits;
    size_t encoded_ok;
    size_t failed_count;
    char current_file[DM_MAX_NAME];
    char active_encoder[64];
    bool cancelled;
    bool done;
} DmVideoBakeProgress;

/* Computes aspect-preserving even output dimensions <= max_dim_px without upscaling. */
bool dm_video_cache_compute_encode_dims(
    int32_t src_w,
    int32_t src_h,
    int32_t max_dim_px,
    int32_t *out_w,
    int32_t *out_h
);

/* Generates a safe relative cache filename (<hash>.mkv) inside .Xcache/video-previews. */
void dm_video_cache_make_filename(
    const char *source_path,
    int32_t cache_fps,
    int32_t max_dim_px,
    const char *codec_family,
    char *out_name,
    size_t out_cap
);

/* Probes actually available video encoders compiled into linked FFmpeg libraries. */
size_t dm_video_cache_probe_encoders(
    DmVideoEncoderInfo *out_list,
    size_t max_items
);

/* Selects the best compact Matroska-compatible encoder for the requested preset ("auto" or encoder/codec name). */
bool dm_video_cache_select_encoder(
    const char *requested_codec,
    char *out_encoder,
    size_t enc_cap,
    char *out_codec_family,
    size_t fam_cap
);

/* Checks DB freshness and verifies the encoded .mkv exists on disk and passes container probe. */
bool dm_video_cache_lookup_fresh(
    DmDatabase *db,
    const char *source_path,
    int64_t source_mtime,
    int64_t source_size,
    const DmSettings *settings,
    char *out_full_path,
    size_t path_cap,
    DmVideoPreviewRecord *out_rec
);

/* Probes a baked preview clip to verify valid video stream, non-zero frames, and no audio stream. */
bool dm_video_cache_verify_clip(const char *clip_path, int32_t *out_w, int32_t *out_h, bool *out_has_audio);

/* Transcodes the muted first segment (<= DM_GALLERY_PREVIEW_MAX_MS) to an atomic .tmp.mkv -> verified .mkv and updates DB. */
bool dm_video_cache_bake_single(
    DmDatabase *db,
    const char *source_path,
    int64_t source_mtime,
    int64_t source_size,
    const DmSettings *settings,
    bool (*should_cancel_cb)(void *user),
    void *user,
    DmVideoPreviewRecord *out_rec,
    char *out_error,
    size_t err_cap
);

#endif /* DM_VIDEO_CACHE_H */
