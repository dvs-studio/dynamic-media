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
#define DM_THUMB_RESAMPLER_VERSION 2
#define DM_SELECTED_STILL_DEFAULT_DIM 1280
#define DM_SELECTED_STILL_MAX_DIM 2048
#define DM_GALLERY_PREVIEW_SECONDS 5
#define DM_GALLERY_PREVIEW_MAX_MS 5000
#define DM_GALLERY_DEFAULT_FPS 15
#define DM_GALLERY_DEFAULT_MAX_DIM 320
#define DM_GALLERY_DEFAULT_JOBS 2
#define DM_MAX_ANIM_FRAMES 240
#define DM_AUDIO_WAVEFORM_BINS 48
#define DM_DEFAULT_CACHE_MEMORY_BUDGET_BYTES (96ULL * 1024ULL * 1024ULL)

typedef enum DmMediaKind {
    DM_MEDIA_UNKNOWN = 0,
    DM_MEDIA_VIDEO = 1,
    DM_MEDIA_GIF = 2,
    DM_MEDIA_WEBP = 3,
    DM_MEDIA_PNG = 4,
    DM_MEDIA_APNG = 5,
    DM_MEDIA_FOLDER = 6,
    DM_MEDIA_JPEG = 7,
    DM_MEDIA_BMP = 8,
    DM_MEDIA_TIFF = 9,
    DM_MEDIA_AUDIO = 10,
    DM_MEDIA_MODEL = 11,
    DM_MEDIA_OTHER = 12
} DmMediaKind;

typedef enum DmThumbSource {
    DM_THUMB_NONE = 0,
    DM_THUMB_SHELL_THUMBNAIL = 1,
    DM_THUMB_SHELL_ICON = 2,
    DM_THUMB_MODEL_GENERATED = 3,
    DM_THUMB_SRC_MODEL_AUTO = 3,
    DM_THUMB_MODEL_OVERRIDE = 4,
    DM_THUMB_SRC_MODEL_CUSTOM = 4,
    DM_THUMB_DECODED = 5
} DmThumbSource;

typedef enum DmFocusTier {
    DM_FOCUS_COLD = 0,
    DM_FOCUS_WARM = 1,
    DM_FOCUS_HOT  = 2
} DmFocusTier;

typedef enum DmSortKey {
    DM_SORT_NAME = 0,
    DM_SORT_TYPE = 1,
    DM_SORT_DATE = 2,
    DM_SORT_SIZE = 3
} DmSortKey;

typedef enum DmTileSize {
    DM_TILE_SMALL = 0,
    DM_TILE_MEDIUM = 1,
    DM_TILE_LARGE = 2,
    DM_TILE_AUTO = 3
} DmTileSize;

typedef enum DmPreviewLoopMode {
    DM_LOOP_SOURCE = 0,
    DM_LOOP_LOOP = 1,
    DM_LOOP_INFINITE = 2,
    DM_LOOP_OFF = 3
} DmPreviewLoopMode;

typedef enum DmQualityPreset {
    DM_QUALITY_EFFICIENT = 0,
    DM_QUALITY_BALANCED = 1,
    DM_QUALITY_HIGH = 2,
    DM_QUALITY_CUSTOM = 3
} DmQualityPreset;

typedef enum DmAudioSpeakerStatus {
    DM_SPEAKER_IDLE = 0,
    DM_SPEAKER_PLAYING = 1,
    DM_SPEAKER_MUTED = 2,
    DM_SPEAKER_UNAVAILABLE = 3,
    DM_SPEAKER_LOADING = 4,
    DM_SPEAKER_ERROR = 5
} DmAudioSpeakerStatus;

typedef enum DmModelRendererMode {
    DM_MODEL_RENDERER_BUILTIN = 0,
    DM_MODEL_RENDERER_BLENDER = 1
} DmModelRendererMode;

typedef struct DmRect {
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
} DmRect;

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
    int32_t thumb_max_dim;
    int32_t resampler_ver;
    int64_t cache_bytes;
    int64_t updated_at;
} DmThumbnailRecord;

typedef struct DmCacheStats {
    int64_t entry_count;
    int64_t total_bytes;
    int64_t bookmark_count;
} DmCacheStats;

#define DM_VIDEO_CACHE_VERSION 1

typedef struct DmVideoPreviewRecord {
    int64_t id;
    char source_path[DM_MAX_PATH];
    int64_t source_mtime;
    int64_t source_size;
    char cache_file[DM_MAX_NAME];
    int32_t cache_version;
    int32_t duration_ms;
    int32_t cache_fps;
    int32_t max_dim_px;
    int32_t out_width;
    int32_t out_height;
    char codec[32];
    char encoder[64];
    int64_t cache_bytes;
    int64_t last_accessed_at;
    int64_t updated_at;
} DmVideoPreviewRecord;

#define DM_MODEL_THUMB_VERSION 2

typedef enum DmModelRendererSource {
    DM_MODEL_RENDER_BUILTIN = 0,
    DM_MODEL_RENDER_BLENDER = 1,
    DM_MODEL_RENDER_SHELL = 2,
    DM_MODEL_RENDER_MAYA = 3,
    DM_MODEL_RENDER_OVERRIDE = 4
} DmModelRendererSource;

typedef enum DmModelThumbKind {
    DM_MODEL_THUMB_MESH_STUDIO = 0,
    DM_MODEL_THUMB_SKELETON_REST = 1,
    DM_MODEL_THUMB_ACTION_POSE = 2,
    DM_MODEL_THUMB_WIRE_POINTS = 3,
    DM_MODEL_THUMB_APPROXIMATE = 4,
    DM_MODEL_THUMB_CUSTOM_OVERRIDE = 5
} DmModelThumbKind;

typedef struct DmModelThumbRecord {
    int64_t id;
    char source_path[DM_MAX_PATH];
    int64_t source_mtime;
    int64_t source_size;
    char cache_file[DM_MAX_NAME];
    int32_t parser_ver;
    int32_t renderer_ver;
    int32_t renderer_source;
    int32_t thumb_kind;
    int32_t action_index;
    int64_t sample_time_ms;
    int32_t width;
    int32_t height;
    bool user_override;
    int32_t bg_style;
    int64_t cache_bytes;
    int64_t updated_at;
    char diag_summary[128];
} DmModelThumbRecord;

typedef struct DmFrame {
    uint8_t *bgra;
    int32_t width;
    int32_t height;
    int32_t delay_ms;
    int64_t pts_ms;
} DmFrame;

typedef struct DmDecodedMedia {
    DmMediaKind kind;
    int32_t source_width;
    int32_t source_height;
    int64_t duration_ms;
    int32_t loop_count; /* 0 = infinite, >0 = explicit count, -1 = no loop (video/still) */
    bool is_animated;
    bool has_audio_stream;
    size_t frame_count;
    DmFrame *frames;
    char codec_label[64];
} DmDecodedMedia;

typedef struct DmAudioWaveform {
    bool valid;
    int32_t sample_rate;
    int32_t channels;
    int64_t duration_ms;
    char codec_label[64];
    uint8_t peaks[DM_AUDIO_WAVEFORM_BINS];
} DmAudioWaveform;

typedef struct DmCardPreviewState {
    uint64_t active_request_id;
    DmFocusTier focus_tier;
    bool loading;
    bool failed;
    bool ready;
    bool deferred;
    bool finished_segment;
    bool paused;
    bool has_loop_override;
    DmPreviewLoopMode loop_override;
    size_t accounted_bytes;
    DmDecodedMedia media;
    size_t current_frame_idx;
    int64_t elapsed_ms;
    int64_t last_tick_ms;
    uint32_t warm_tick_acc_ms;
    int32_t loops_completed;
} DmCardPreviewState;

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
    bool thumb_failed;
    DmThumbSource thumb_source;
    char extension_label[16];
    bool custom_thumb_override;
    bool live_updated;
    bool selected;
    /* Folder-wide compressed video preview cache state for this source item. */
    bool video_cache_ready;
    bool video_cache_failed;
    char video_cache_path[DM_MAX_PATH];
    DmCardPreviewState preview;
    DmAudioWaveform audio_wave;
    uint32_t vu_phase;
    bool model_has_renderer_override;
    DmModelRendererMode model_renderer_override;
    bool model_animation_enabled;
    int32_t model_active_clip;
    bool model_has_mesh;
    bool model_has_skeleton;
    bool model_info_loaded;
    uint32_t model_bone_count;
    uint32_t model_clip_count;
    char model_diag_msg[128];
} DmMediaEntry;

#endif /* DM_TYPES_H */
