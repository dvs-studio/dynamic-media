#ifndef DM_SHELL_THUMBS_H
#define DM_SHELL_THUMBS_H

#include "dm_types.h"

typedef struct DmShellThumbResult {
    uint8_t *bgra;
    int32_t width;
    int32_t height;
    DmThumbSource source;
    char extension_label[16];
} DmShellThumbResult;

void dm_shell_extract_extension_label(
    const char *path,
    char *out_label,
    size_t label_cap);

const char *dm_thumb_source_label(DmThumbSource source);

bool dm_shell_thumbs_extract(
    const char *utf8_path,
    int32_t target_size_px,
    bool allow_shell_thumbnail,
    DmShellThumbResult *out_res);

/* Strict real-thumbnail probe (SIIGBF_THUMBNAILONLY): never falls back to a generic class icon. */
bool dm_shell_thumbs_extract_thumbnail_only(
    const char *utf8_path,
    int32_t target_size_px,
    DmShellThumbResult *out_res);

void dm_shell_thumb_result_free(DmShellThumbResult *res);

#endif /* DM_SHELL_THUMBS_H */
