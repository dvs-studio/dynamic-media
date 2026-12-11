#ifndef DM_MODEL_THUMB_H
#define DM_MODEL_THUMB_H

#include "dm_db.h"
#include "dm_settings.h"
#include "dm_types.h"

#define DM_MODEL_MAX_VERTICES   600000u
#define DM_MODEL_MAX_TRIANGLES  800000u
#define DM_MODEL_MAX_NODE_DEPTH 64u
#define DM_MODEL_MAX_FILE_BYTES (128u * 1024u * 1024u)

typedef enum DmModelFallbackTier {
    DM_MODEL_FALLBACK_NONE = 0,
    DM_MODEL_FALLBACK_TRIANGLES = 1,
    DM_MODEL_FALLBACK_LINES_WIRE = 2,
    DM_MODEL_FALLBACK_POINTS = 3,
    DM_MODEL_FALLBACK_BOUNDS = 4,
    DM_MODEL_FALLBACK_SKELETON_REST = 5,
    DM_MODEL_FALLBACK_SKELETON_POSE = 6,
    DM_MODEL_FALLBACK_SWATCH = 7,
    DM_MODEL_FALLBACK_APPROXIMATE = 8
} DmModelFallbackTier;

typedef struct DmModelDiagInfo {
    bool success;
    char extension[16];
    int64_t file_bytes;
    char importer[32];
    DmModelRendererSource renderer_source;
    DmModelThumbKind thumb_kind;
    DmModelFallbackTier fallback_tier;
    bool approximate;
    bool has_mesh;
    bool has_skeleton;
    uint32_t mesh_count;
    uint32_t node_count;
    uint32_t primitive_count;
    uint32_t vertex_count;
    uint32_t triangle_count;
    uint32_t line_count;
    uint32_t point_count;
    uint32_t bone_count;
    uint32_t clip_count;
    char extensions_used[128];
    char extensions_required[128];
    char failure_reason[256];
} DmModelDiagInfo;

/* Generates deterministic cache filename (<hash>.xpng) under .Xcache/model-thumbs. */
void dm_model_make_cache_filename(const char *source_path, bool is_override, char *out_name, size_t out_cap);

/* Generates cache filename with explicit renderer/pose tag so Built-in, Blender, Rest, and Pose thumbnails do not collide. */
void dm_model_make_cache_filename_ex(
    const char *source_path,
    bool is_override,
    DmModelRendererSource renderer_source,
    DmModelThumbKind thumb_kind,
    int32_t action_index,
    int64_t sample_time_ms,
    char *out_name,
    size_t out_cap
);

/* Containment check for referenced model assets/URIs (blocks network & traversal). */
bool dm_model_is_uri_safe(const char *model_dir, const char *uri_or_path);

/* Writes straight-alpha BGRA buffer to an atomic PNG datastream (.xpng) using libpng. */
bool dm_model_write_xpng_atomic(
    const char *final_path,
    const uint8_t *bgra,
    int32_t width,
    int32_t height,
    int64_t *out_bytes
);

/* Reads and validates an .xpng / PNG image into straight-alpha BGRA. */
bool dm_model_read_png_bgra(
    const char *png_path,
    int32_t max_dim_if_scale,
    uint8_t **out_bgra,
    int32_t *out_w,
    int32_t *out_h
);

/* Parses supported 3D geometry/motion files and CPU-rasterizes a studio thumbnail with full diagnostics. */
bool dm_model_parse_and_render_ex(
    const char *model_path,
    int32_t size_px,
    DmModelBgStyle bg_style,
    uint8_t **out_bgra,
    int32_t *out_w,
    int32_t *out_h,
    DmModelDiagInfo *out_diag,
    char *out_error,
    size_t err_cap
);

/* Backward-compatible wrapper around dm_model_parse_and_render_ex. */
bool dm_model_parse_and_render(
    const char *model_path,
    int32_t size_px,
    DmModelBgStyle bg_style,
    uint8_t **out_bgra,
    int32_t *out_w,
    int32_t *out_h,
    char *out_error,
    size_t err_cap
);

/* Checks .xpng cache (honoring custom overrides, renderer selector, and optional Shell probe) or generates & persists thumbnail. */
bool dm_model_thumb_load_or_generate_ex(
    DmDatabase *db,
    const DmSettings *settings,
    const char *model_path,
    int64_t mtime,
    int64_t file_size,
    DmModelRendererMode requested_renderer,
    DmModelThumbKind requested_thumb_kind,
    int32_t action_index,
    int64_t sample_time_ms,
    uint8_t **out_bgra,
    int32_t *out_w,
    int32_t *out_h,
    DmModelDiagInfo *out_diag,
    bool *out_is_override
);

/* Backward-compatible wrapper around dm_model_thumb_load_or_generate_ex using default Built-in/Settings mode. */
bool dm_model_thumb_load_or_generate(
    DmDatabase *db,
    const DmSettings *settings,
    const char *model_path,
    int64_t mtime,
    int64_t file_size,
    uint8_t **out_bgra,
    int32_t *out_w,
    int32_t *out_h,
    bool *out_is_override
);

/* Copies & validates a user-chosen PNG into .Xcache/model-thumbs as an override (original untouched). */
bool dm_model_thumb_set_custom_png(
    DmDatabase *db,
    const char *model_path,
    int64_t mtime,
    int64_t file_size,
    const char *custom_png_path,
    int32_t target_size_px,
    char *out_error,
    size_t err_cap
);

bool dm_model_thumb_reset_custom(DmDatabase *db, const char *model_path);

#endif /* DM_MODEL_THUMB_H */
