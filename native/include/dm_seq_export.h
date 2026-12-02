#ifndef DM_SEQ_EXPORT_H
#define DM_SEQ_EXPORT_H

#include "dm_db.h"
#include "dm_settings.h"
#include "dm_types.h"

#ifdef _WIN32
#include <windows.h>
#endif

#define DM_SEQ_MAX_GAPS         64
#define DM_SEQ_MAX_ENCODERS     32
#define DM_SEQ_MAX_WIDTH        7680
#define DM_SEQ_MAX_HEIGHT       4320
#define DM_SEQ_MAX_PIXELS       33177600LL

typedef enum DmSeqPresetId {
    DM_SEQ_PRESET_BALANCED_MP4 = 0,
    DM_SEQ_PRESET_HQ_MP4       = 1,
    DM_SEQ_PRESET_COMPACT_WEBM = 2,
    DM_SEQ_PRESET_INTERMEDIATE = 3,
    DM_SEQ_PRESET_MANUAL       = 4
} DmSeqPresetId;

typedef enum DmSeqSizeMode {
    DM_SEQ_SIZE_AUTO   = 0,
    DM_SEQ_SIZE_MANUAL = 1
} DmSeqSizeMode;

typedef enum DmSeqFitMode {
    DM_SEQ_FIT_CONTAIN = 0,
    DM_SEQ_FIT_COVER   = 1,
    DM_SEQ_FIT_STRETCH = 2
} DmSeqFitMode;

typedef enum DmSeqGapPolicy {
    DM_SEQ_GAP_STOP = 0,
    DM_SEQ_GAP_SKIP = 1
} DmSeqGapPolicy;

typedef enum DmSeqQualityMode {
    DM_SEQ_QMODE_CRF      = 0,
    DM_SEQ_QMODE_BITRATE  = 1,
    DM_SEQ_QMODE_LOSSLESS = 2
} DmSeqQualityMode;

typedef enum DmSeqAlphaPolicy {
    DM_SEQ_ALPHA_FLATTEN = 0,
    DM_SEQ_ALPHA_KEEP    = 1
} DmSeqAlphaPolicy;

typedef enum DmSeqStage {
    DM_SEQ_STAGE_IDLE       = 0,
    DM_SEQ_STAGE_SCANNING   = 1,
    DM_SEQ_STAGE_PREPARING  = 2,
    DM_SEQ_STAGE_ENCODING   = 3,
    DM_SEQ_STAGE_FINALIZING = 4,
    DM_SEQ_STAGE_VALIDATING = 5,
    DM_SEQ_STAGE_COMPLETED  = 6,
    DM_SEQ_STAGE_CANCELLED  = 7,
    DM_SEQ_STAGE_FAILED     = 8
} DmSeqStage;

typedef struct DmSeqGapRange {
    int32_t start_frame;
    int32_t end_frame;
} DmSeqGapRange;

typedef struct DmSeqFrameItem {
    char file_path[DM_MAX_PATH];
    char file_name[DM_MAX_NAME];
    int32_t frame_num;
    int32_t width;
    int32_t height;
    bool has_alpha;
    bool probed;
} DmSeqFrameItem;

typedef struct DmSeqPlan {
    bool is_valid;
    bool is_numbered_sequence;
    bool preserve_explicit_order;
    char source_dir[DM_MAX_PATH];
    char prefix[DM_MAX_NAME];
    char extension[32];
    int32_t digit_width;
    int32_t first_frame;
    int32_t last_frame;
    int32_t filter_start_frame;
    int32_t filter_end_frame;
    size_t gap_count;
    DmSeqGapRange gaps[DM_SEQ_MAX_GAPS];
    bool has_duplicate_numbers;

    int32_t min_w;
    int32_t min_h;
    int32_t max_w;
    int32_t max_h;
    bool has_mixed_sizes;
    bool any_alpha;

    DmSeqFrameItem *items;
    size_t item_count;
    char fingerprint_hex[32];
} DmSeqPlan;

typedef struct DmSeqCodecChoice {
    char encoder_name[64];
    char long_name[96];
    char default_muxer[24];
    char pix_fmt_name[24];
    bool supports_crf;
    bool supports_lossless;
    bool supports_alpha;
    bool requires_even_dims;
    int32_t min_q;
    int32_t max_q;
    int32_t default_q;
} DmSeqCodecChoice;

typedef struct DmSeqPresetStatus {
    bool available;
    char muxer_name[24];
    char extension[16];
    char encoder_name[64];
    char reason[128];
} DmSeqPresetStatus;

typedef struct DmSeqExportCapabilities {
    DmSeqPresetStatus presets[4];
    DmSeqCodecChoice video_encoders[DM_SEQ_MAX_ENCODERS];
    size_t video_encoder_count;
    DmSeqCodecChoice audio_encoders[DM_SEQ_MAX_ENCODERS];
    size_t audio_encoder_count;
    bool any_preset_available;
    bool has_any_video_encoder;
} DmSeqExportCapabilities;

typedef struct DmSeqExportConfig {
    char output_path[DM_MAX_PATH];
    bool allow_overwrite;

    DmSeqPresetId preset;
    DmSeqGapPolicy gap_policy;
    bool natural_sort;
    int32_t start_index;
    int32_t end_index;

    int32_t fps_num;
    int32_t fps_den;

    DmSeqSizeMode size_mode;
    bool ignore_mixed_sizes;
    bool aspect_lock;
    bool enforce_even_dims;
    int32_t manual_width;
    int32_t manual_height;
    DmSeqFitMode fit_mode;
    uint32_t backdrop_rgb;

    char container_muxer[24];
    char video_encoder[64];
    char pix_fmt[24];
    DmSeqAlphaPolicy alpha_policy;
    DmSeqQualityMode quality_mode;
    int32_t quality_value;
    int32_t bitrate_kbps;
    int32_t gop_size;
    char encoder_preset[32];

    bool include_audio;
    char audio_path[DM_MAX_PATH];
    char audio_encoder[64];
    int32_t audio_sample_rate;
    int32_t audio_bitrate_kbps;
} DmSeqExportConfig;

typedef struct DmSeqExportProgress {
    DmSeqStage stage;
    size_t current_frame;
    size_t total_frames;
    double percent;
    int64_t elapsed_ms;
    int64_t eta_ms;
    bool measurable;
    char status_line[256];
} DmSeqExportProgress;

typedef void (*DmSeqProgressFn)(const DmSeqExportProgress *prog, void *user_data);

/* Case-insensitive natural filename comparison (e.g. shot_2 < shot_10). */
int dm_seq_natural_cmp(const char *a, const char *b);

/* Escapes a filesystem path for FFmpeg concat demuxer ('\' -> '\\', '\'' -> '\'\\''). */
bool dm_seq_escape_concat_path(const char *path, char *out_buf, size_t out_cap);

/* Builds an explicit sequence plan from selected gallery entries or a single sequence member. */
bool dm_seq_build_plan_from_selection(
    const DmMediaEntry *entries,
    size_t entry_count,
    const size_t *sel_indices,
    size_t sel_count,
    bool preserve_explicit_order,
    DmSeqPlan *out_plan
);

/* Probes every frame in the plan for exact width, height, and alpha presence. */
bool dm_seq_inspect_frames(DmSeqPlan *plan);

void dm_seq_plan_free(DmSeqPlan *plan);

/* Queries actually compiled encoders & muxers inside linked FFmpeg. */
void dm_seq_probe_capabilities(DmSeqExportCapabilities *out_caps);

/* Populates a safe default config given an inspected plan and runtime capabilities. */
void dm_seq_default_config(
    const DmSeqPlan *plan,
    const DmSeqExportCapabilities *caps,
    DmSeqExportConfig *out_cfg
);

/* Computes deterministic output dimensions from Auto-size or Manual settings. */
bool dm_seq_compute_output_canvas(
    const DmSeqPlan *plan,
    const DmSeqExportConfig *cfg,
    bool require_even,
    int32_t *out_w,
    int32_t *out_h
);

/* Computes Contain / Cover / Stretch destination + source crop rectangles. */
void dm_seq_compute_fit_rect(
    int32_t src_w,
    int32_t src_h,
    int32_t dst_w,
    int32_t dst_h,
    DmSeqFitMode fit,
    int32_t *out_dx,
    int32_t *out_dy,
    int32_t *out_dw,
    int32_t *out_dh,
    int32_t *out_sx,
    int32_t *out_sy,
    int32_t *out_sw,
    int32_t *out_sh
);

/* Validates configuration, dimensions, gaps policy, output safety, and FFmpeg muxer/encoder support. */
bool dm_seq_validate_config(
    const DmSeqPlan *plan,
    const DmSeqExportCapabilities *caps,
    const DmSeqExportConfig *cfg,
    char *out_err,
    size_t err_cap
);

/* Generates human-readable one-line summary, e.g. "MP4 . 1920x1080 . 24 FPS . H.264 . balanced". */
void dm_seq_format_human_summary(
    const DmSeqPlan *plan,
    const DmSeqExportConfig *cfg,
    char *out_buf,
    size_t out_cap
);

/* Cleans up abandoned .tmp.* or .manifest artifacts inside .Xcache/jobs. */
void dm_seq_cleanup_abandoned_jobs(const char *jobs_dir);

/* Verifies an encoded video clip via FFmpeg probe + smoke frame decode. */
bool dm_seq_verify_output(
    const char *video_path,
    int32_t expected_w,
    int32_t expected_h,
    int32_t *out_w,
    int32_t *out_h,
    double *out_duration_s
);

/* Executes library-mode encoding to atomic temp path in jobs_dir -> probe -> move to cfg->output_path. */
bool dm_seq_export_execute(
    const DmSeqPlan *plan,
    const DmSeqExportConfig *cfg,
    const char *jobs_dir,
    DmSeqProgressFn on_progress,
    bool (*should_cancel_cb)(void *user_data),
    void *user_data,
    char *out_diag,
    size_t diag_cap,
    char *out_error,
    size_t err_cap
);

#ifdef _WIN32
/* Opens the sequence review & simplified preset dialog; launches a non-blocking background loader on Render. */
void dm_seq_export_open_dialog(
    HWND owner,
    HINSTANCE hinst,
    const DmDatabase *db,
    const DmSettings *settings,
    const DmSeqPlan *initial_plan
);
#endif

#endif /* DM_SEQ_EXPORT_H */
