#ifndef DM_PATHS_H
#define DM_PATHS_H

#include "dm_types.h"
#include <stdio.h>

DmMediaKind dm_detect_media_kind(const char *path);
DmMediaKind dm_classify_file_kind(const char *path, bool include_other_files);
bool dm_is_video_candidate_ext(const char *path);
bool dm_is_audio_ext(const char *path);
bool dm_is_model_ext(const char *path);
bool dm_is_animatable_kind(DmMediaKind kind);
bool dm_is_still_image_kind(DmMediaKind kind);
bool dm_is_audio_kind(DmMediaKind kind);
bool dm_is_model_kind(DmMediaKind kind);
bool dm_is_other_kind(DmMediaKind kind);
bool dm_probe_png_is_apng(const char *path);
const char *dm_media_kind_label(DmMediaKind kind);

FILE *dm_fopen_utf8(const char *path, const char *mode);
bool dm_normalize_path(const char *input, char *out, size_t out_cap);
bool dm_path_basename(const char *path, char *out, size_t out_cap);
bool dm_path_extension(const char *path, char *out, size_t out_cap);
bool dm_path_parent(const char *path, char *out, size_t out_cap);
bool dm_path_join(const char *base, const char *leaf, char *out, size_t out_cap);
bool dm_path_is_absolute(const char *path);

uint64_t dm_fnv1a_64(const char *text);
bool dm_make_thumb_filename(const char *source_path, char *out, size_t out_cap);

bool dm_is_xcache_dir_name(const char *name);
bool dm_resolve_xcache_root(char *out_root, size_t out_cap);
bool dm_resolve_folder_xcache_root(const char *folder_path, char *out_root, size_t out_cap);
bool dm_resolve_defaults_ini_path(char *out_path, size_t out_cap);
bool dm_ensure_directory_tree(const char *dir_path);
bool dm_mark_dir_hidden(const char *dir_path);

int dm_strcasecmp_ascii(const char *a, const char *b);
bool dm_str_contains_ci(const char *haystack, const char *needle);
void dm_copy_str(char *dst, size_t dst_cap, const char *src);

#endif /* DM_PATHS_H */
