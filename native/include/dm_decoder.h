#ifndef DM_DECODER_H
#define DM_DECODER_H

#include "dm_types.h"

void dm_decoded_media_free(DmDecodedMedia *media);

bool dm_decode_media_file(const char *file_path, int32_t max_dim, size_t max_frames, DmDecodedMedia *out_media);
bool dm_decode_thumbnail(const char *file_path, int32_t thumb_max_dim, uint8_t **out_bgra, int32_t *out_w, int32_t *out_h);

bool dm_save_thumb_cache_file(const char *cache_file_path, const uint8_t *bgra, int32_t width, int32_t height, int64_t *out_bytes_written);
bool dm_load_thumb_cache_file(const char *cache_file_path, uint8_t **out_bgra, int32_t *out_w, int32_t *out_h);

#endif /* DM_DECODER_H */
