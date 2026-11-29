#ifndef DM_PATHS_H
#define DM_PATHS_H

#include "dm_types.h"

DmMediaKind dm_detect_media_kind(const char *path);
const char *dm_media_kind_label(DmMediaKind kind);

bool dm_normalize_path(const char *input, char *out, size_t out_cap);
bool dm_path_basename(const char *path, char *out, size_t out_cap);
bool dm_path_join(const char *base, const char *leaf, char *out, size_t out_cap);

uint64_t dm_fnv1a_64(const char *text);
bool dm_make_thumb_filename(const char *source_path, char *out, size_t out_cap);

bool dm_resolve_xcache_root(char *out_root, size_t out_cap);
bool dm_ensure_directory_tree(const char *dir_path);

int dm_strcasecmp_ascii(const char *a, const char *b);
void dm_copy_str(char *dst, size_t dst_cap, const char *src);

#endif /* DM_PATHS_H */
