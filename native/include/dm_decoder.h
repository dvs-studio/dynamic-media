#ifndef DM_DECODER_H
#define DM_DECODER_H

#include "dm_types.h"

typedef struct DmVideoProbeInfo {
    bool is_decodable_video;
    bool has_audio_stream;
    int32_t width;
    int32_t height;
    int64_t duration_ms;
    char codec_label[64];
} DmVideoProbeInfo;

typedef struct DmDecoderDiag {
    bool actl_found;
    uint32_t actl_num_frames;
    uint32_t actl_num_plays;
    bool open_ok;
    bool stream_info_ok;
    bool decoder_found;
    bool codec_open_ok;
    bool packet_read_ok;
    bool frame_receive_ok;
    int last_ffmpeg_err;
    char input_format[64];
    char stream_codec_name[64];
    char decoder_name[64];
    char last_error[128];
    size_t decoded_frames;
    int64_t first_pts_ms;
    int64_t second_pts_ms;
} DmDecoderDiag;

void dm_decoded_media_free(DmDecodedMedia *media);

bool dm_probe_video_file(const char *file_path, DmVideoProbeInfo *out_info);
bool dm_decoder_diagnose_ffmpeg(const char *file_path, DmDecoderDiag *out_diag);

bool dm_decode_media_file(const char *file_path, int32_t max_dim, size_t max_frames, DmDecodedMedia *out_media);
bool dm_decode_gallery_preview(
    const char *file_path,
    int32_t max_dim,
    int32_t target_fps,
    int32_t max_duration_ms,
    DmDecodedMedia *out_media
);
bool dm_decode_thumbnail(const char *file_path, int32_t thumb_max_dim, uint8_t **out_bgra, int32_t *out_w, int32_t *out_h);
bool dm_decode_still_preview(const char *file_path, int32_t max_dim, DmDecodedMedia *out_media);
bool dm_decode_audio_waveform(const char *file_path, DmAudioWaveform *out_wave);

bool dm_save_thumb_cache_file(const char *cache_file_path, const uint8_t *bgra, int32_t width, int32_t height, int64_t *out_bytes_written);
bool dm_load_thumb_cache_file(const char *cache_file_path, uint8_t **out_bgra, int32_t *out_w, int32_t *out_h);

void dm_decoder_format_versions(char *out_buf, size_t out_cap);

#endif /* DM_DECODER_H */
