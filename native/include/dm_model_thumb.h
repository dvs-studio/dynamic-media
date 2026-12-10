#ifndef DM_MODEL_THUMB_H
#define DM_MODEL_THUMB_H

#include "dm_db.h"
#include "dm_settings.h"
#include "dm_types.h"

#define DM_MODEL_MAX_VERTICES   600000u
#define DM_MODEL_MAX_TRIANGLES  800000u
#define DM_MODEL_MAX_NODE_DEPTH 64u
#define DM_MODEL_MAX_FILE_BYTES (128u * 1024u * 1024u)

/* Generates deterministic cache filename (<hash>.xpng) under .Xcache/model-thumbs. */
void dm_model_make_cache_filename(const char *source_path, bool is_override, char *out_name, size_t out_cap);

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

/* Parses GLB/glTF/FBX/OBJ/binary+ASCII STL/ASCII PLY and CPU-rasterizes a geometry-only studio thumbnail. Texture maps are optional; missing material/texture data uses the neutral studio material. */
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

/* Checks .xpng cache (honoring custom user overrides) or generates & persists thumbnail. */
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
