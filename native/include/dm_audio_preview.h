#ifndef DM_AUDIO_PREVIEW_H
#define DM_AUDIO_PREVIEW_H

#include "dm_types.h"

typedef struct DmAudioPreviewService DmAudioPreviewService;

DmAudioPreviewService *dm_audio_preview_create(void);
void dm_audio_preview_destroy(DmAudioPreviewService *svc);

uint64_t dm_audio_preview_start(
    DmAudioPreviewService *svc,
    const char *path,
    int volume_pct,
    int stop_fade_ms);

void dm_audio_preview_stop(DmAudioPreviewService *svc, bool fade_out);
void dm_audio_preview_set_volume(DmAudioPreviewService *svc, int volume_pct);
void dm_audio_preview_set_loop(DmAudioPreviewService *svc, bool enabled);
void dm_audio_preview_shutdown(DmAudioPreviewService *svc);

DmAudioSpeakerStatus dm_audio_preview_get_status(
    DmAudioPreviewService *svc,
    char *out_active_path,
    size_t path_cap,
    uint64_t *out_token,
    float *out_left_rms,
    float *out_right_rms,
    int64_t *out_elapsed_ms);

#endif /* DM_AUDIO_PREVIEW_H */
