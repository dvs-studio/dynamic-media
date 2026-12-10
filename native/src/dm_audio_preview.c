#include "dm_audio_preview.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32

#ifndef COBJMACROS
#define COBJMACROS
#endif

#include <windows.h>
#include <audioclient.h>
#include <mmdeviceapi.h>

#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>

static const GUID DM_CLSID_MMDeviceEnumerator = {
    0xbcde0395, 0xe52f, 0x467c, {0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e}
};
static const GUID DM_IID_IMMDeviceEnumerator = {
    0xa95664d2, 0x9614, 0x4f35, {0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6}
};
static const GUID DM_IID_IAudioClient = {
    0x1cb9ad4c, 0xdbfa, 0x4c32, {0xb1, 0x78, 0xc2, 0xf5, 0x68, 0xa7, 0x03, 0xb2}
};
static const GUID DM_IID_IAudioRenderClient = {
    0xf294acfc, 0x3146, 0x4483, {0xa7, 0xbf, 0xad, 0xdc, 0xa7, 0xc2, 0x60, 0xe2}
};

struct DmAudioPreviewService {
    CRITICAL_SECTION cs;
    HANDLE wake_event;
    HANDLE thread;
    volatile LONG stop_requested;
    volatile LONG shutdown_requested;
    volatile LONG fade_requested;
    volatile LONG volume_pct;
    volatile LONG loop_enabled;

    uint64_t token;
    char requested_path[DM_MAX_PATH];
    char active_path[DM_MAX_PATH];
    int stop_fade_ms;

    DmAudioSpeakerStatus status;
    float left_rms;
    float right_rms;
    int64_t elapsed_ms;
};

static void dm_audio_calc_rms(const float *interleaved_stereo, size_t frames, float *out_l, float *out_r) {
    if (!interleaved_stereo || frames == 0) {
        *out_l = 0.0f;
        *out_r = 0.0f;
        return;
    }
    double sum_l = 0.0;
    double sum_r = 0.0;
    for (size_t i = 0; i < frames; i++) {
        float l = interleaved_stereo[i * 2];
        float r = interleaved_stereo[i * 2 + 1];
        sum_l += (double)l * (double)l;
        sum_r += (double)r * (double)r;
    }
    double rl = sqrt(sum_l / (double)frames) * 2.4;
    double rr = sqrt(sum_r / (double)frames) * 2.4;
    if (rl > 1.0) rl = 1.0;
    if (rr > 1.0) rr = 1.0;
    *out_l = (float)rl;
    *out_r = (float)rr;
}

static void dm_audio_play_job(DmAudioPreviewService *svc, const char *path, uint64_t my_token, int stop_fade_ms) {
    AVFormatContext *fmt = NULL;
    AVCodecContext *dec = NULL;
    SwrContext *swr = NULL;
    AVPacket *pkt = NULL;
    AVFrame *frame = NULL;
    IMMDeviceEnumerator *enumerator = NULL;
    IMMDevice *device = NULL;
    IAudioClient *client = NULL;
    IAudioRenderClient *render = NULL;
    WAVEFORMATEX *mix_fmt = NULL;
    float *ring = NULL;
    bool client_started = false;

    if (avformat_open_input(&fmt, path, NULL, NULL) < 0 ||
        avformat_find_stream_info(fmt, NULL) < 0) {
        EnterCriticalSection(&svc->cs);
        if (svc->token == my_token) {
            svc->status = DM_SPEAKER_ERROR;
        }
        LeaveCriticalSection(&svc->cs);
        goto cleanup;
    }

    const AVCodec *codec = NULL;
    int aidx = av_find_best_stream(fmt, AVMEDIA_TYPE_AUDIO, -1, -1, &codec, 0);
    if (aidx < 0 || !codec) {
        EnterCriticalSection(&svc->cs);
        if (svc->token == my_token) {
            svc->status = DM_SPEAKER_UNAVAILABLE;
        }
        LeaveCriticalSection(&svc->cs);
        goto cleanup;
    }

    dec = avcodec_alloc_context3(codec);
    if (!dec || avcodec_parameters_to_context(dec, fmt->streams[aidx]->codecpar) < 0 ||
        avcodec_open2(dec, codec, NULL) < 0) {
        EnterCriticalSection(&svc->cs);
        if (svc->token == my_token) {
            svc->status = DM_SPEAKER_ERROR;
        }
        LeaveCriticalSection(&svc->cs);
        goto cleanup;
    }

    HRESULT hr = CoCreateInstance(&DM_CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL,
                                  &DM_IID_IMMDeviceEnumerator, (void **)&enumerator);
    if (FAILED(hr) || !enumerator) {
        EnterCriticalSection(&svc->cs);
        if (svc->token == my_token) svc->status = DM_SPEAKER_UNAVAILABLE;
        LeaveCriticalSection(&svc->cs);
        goto cleanup;
    }

    hr = IMMDeviceEnumerator_GetDefaultAudioEndpoint(enumerator, eRender, eConsole, &device);
    if (FAILED(hr) || !device) {
        EnterCriticalSection(&svc->cs);
        if (svc->token == my_token) svc->status = DM_SPEAKER_UNAVAILABLE;
        LeaveCriticalSection(&svc->cs);
        goto cleanup;
    }

    hr = IMMDevice_Activate(device, &DM_IID_IAudioClient, CLSCTX_ALL, NULL, (void **)&client);
    if (FAILED(hr) || !client) {
        EnterCriticalSection(&svc->cs);
        if (svc->token == my_token) svc->status = DM_SPEAKER_UNAVAILABLE;
        LeaveCriticalSection(&svc->cs);
        goto cleanup;
    }

    WAVEFORMATEX target_fmt;
    memset(&target_fmt, 0, sizeof(target_fmt));
    target_fmt.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
    target_fmt.nChannels = 2;
    target_fmt.nSamplesPerSec = 48000;
    target_fmt.wBitsPerSample = 32;
    target_fmt.nBlockAlign = (target_fmt.nChannels * target_fmt.wBitsPerSample) / 8;
    target_fmt.nAvgBytesPerSec = target_fmt.nSamplesPerSec * target_fmt.nBlockAlign;

    REFERENCE_TIME hns_buf = 2000000; /* 200 ms */
    hr = IAudioClient_Initialize(
        client,
        AUDCLNT_SHAREMODE_SHARED,
        AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
        hns_buf,
        0,
        &target_fmt,
        NULL);
    if (FAILED(hr)) {
        hr = IAudioClient_GetMixFormat(client, &mix_fmt);
        if (SUCCEEDED(hr) && mix_fmt) {
            hr = IAudioClient_Initialize(
                client,
                AUDCLNT_SHAREMODE_SHARED,
                AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
                hns_buf,
                0,
                &target_fmt,
                NULL);
        }
    }
    if (FAILED(hr)) {
        EnterCriticalSection(&svc->cs);
        if (svc->token == my_token) svc->status = DM_SPEAKER_UNAVAILABLE;
        LeaveCriticalSection(&svc->cs);
        goto cleanup;
    }

    UINT32 buf_frames = 0;
    if (FAILED(IAudioClient_GetBufferSize(client, &buf_frames)) || buf_frames == 0) {
        goto cleanup;
    }
    if (FAILED(IAudioClient_GetService(client, &DM_IID_IAudioRenderClient, (void **)&render)) || !render) {
        goto cleanup;
    }

    AVChannelLayout out_ch = AV_CHANNEL_LAYOUT_STEREO;
    AVChannelLayout in_ch = dec->ch_layout;
    if (in_ch.nb_channels <= 0) {
        av_channel_layout_default(&in_ch, 2);
    }
    if (swr_alloc_set_opts2(&swr, &out_ch, AV_SAMPLE_FMT_FLT, 48000,
                            &in_ch, dec->sample_fmt, dec->sample_rate, 0, NULL) < 0 ||
        !swr || swr_init(swr) < 0) {
        goto cleanup;
    }

    pkt = av_packet_alloc();
    frame = av_frame_alloc();
    size_t ring_cap_frames = 48000 / 2; /* 500 ms stereo float cap */
    ring = (float *)calloc(ring_cap_frames * 2, sizeof(float));
    if (!pkt || !frame || !ring) {
        goto cleanup;
    }

    if (FAILED(IAudioClient_Start(client))) {
        goto cleanup;
    }
    client_started = true;

    EnterCriticalSection(&svc->cs);
    if (svc->token == my_token && !svc->stop_requested && !svc->shutdown_requested) {
        svc->status = DM_SPEAKER_PLAYING;
        svc->elapsed_ms = 0;
    }
    LeaveCriticalSection(&svc->cs);

    uint64_t fade_start_tick = 0;
    bool eof = false;
    size_t ring_read = 0;
    size_t ring_write = 0;
    size_t ring_count = 0;
    uint64_t start_tick = GetTickCount64();

    for (;;) {
        if (svc->shutdown_requested) {
            break;
        }
        bool token_changed = false;
        EnterCriticalSection(&svc->cs);
        token_changed = (svc->token != my_token);
        LeaveCriticalSection(&svc->cs);
        if (token_changed || (svc->stop_requested && !svc->fade_requested)) {
            break;
        }

        uint64_t now_tick = GetTickCount64();
        int64_t elapsed = (int64_t)(now_tick - start_tick); /* Status telemetry only; never a playback cutoff. */

        float fade_gain = 1.0f;
        if (svc->stop_requested && svc->fade_requested) {
            if (fade_start_tick == 0) {
                fade_start_tick = now_tick;
            }
            if (stop_fade_ms <= 0 || (int)(now_tick - fade_start_tick) >= stop_fade_ms) {
                break;
            }
            fade_gain = 1.0f - (float)(now_tick - fade_start_tick) / (float)stop_fade_ms;
            if (fade_gain < 0.0f) fade_gain = 0.0f;
        }

        /* Refill ring while below 250 ms and not EOF */
        while (!eof && ring_count < 12000) {
            int rr = av_read_frame(fmt, pkt);
            if (rr < 0) {
                eof = true;
                avcodec_send_packet(dec, NULL);
            } else {
                if (pkt->stream_index != aidx) {
                    av_packet_unref(pkt);
                    continue;
                }
                avcodec_send_packet(dec, pkt);
                av_packet_unref(pkt);
            }
            while (avcodec_receive_frame(dec, frame) == 0) {
                int max_out = swr_get_out_samples(swr, frame->nb_samples) + 64;
                if (max_out > 0) {
                    float *tmp = (float *)malloc((size_t)max_out * 2 * sizeof(float));
                    if (tmp) {
                        uint8_t *out_planes[1] = { (uint8_t *)tmp };
                        int converted = swr_convert(
                            swr,
                            out_planes,
                            max_out,
                            (const uint8_t **)frame->extended_data,
                            frame->nb_samples);
                        if (converted > 0) {
                            for (int i = 0; i < converted && ring_count < ring_cap_frames; i++) {
                                ring[ring_write * 2] = tmp[i * 2];
                                ring[ring_write * 2 + 1] = tmp[i * 2 + 1];
                                ring_write = (ring_write + 1) % ring_cap_frames;
                                ring_count++;
                            }
                        }
                        free(tmp);
                    }
                }
                av_frame_unref(frame);
            }
        }

        UINT32 padding = 0;
        hr = IAudioClient_GetCurrentPadding(client, &padding);
        if (FAILED(hr)) {
            EnterCriticalSection(&svc->cs);
            if (svc->token == my_token) svc->status = DM_SPEAKER_UNAVAILABLE;
            LeaveCriticalSection(&svc->cs);
            break;
        }
        UINT32 avail = (buf_frames > padding) ? (buf_frames - padding) : 0;
        UINT32 to_write = avail;
        if ((size_t)to_write > ring_count) {
            to_write = (UINT32)ring_count;
        }
        if (to_write > 0) {
            BYTE *wasapi_buf = NULL;
            hr = IAudioRenderClient_GetBuffer(render, to_write, &wasapi_buf);
            if (SUCCEEDED(hr) && wasapi_buf) {
                float *dst = (float *)wasapi_buf;
                int vpct = (int)svc->volume_pct;
                if (vpct < 0) vpct = 0;
                if (vpct > 100) vpct = 100;
                float gain = ((float)vpct / 100.0f) * fade_gain;
                for (UINT32 i = 0; i < to_write; i++) {
                    dst[i * 2] = ring[ring_read * 2] * gain;
                    dst[i * 2 + 1] = ring[ring_read * 2 + 1] * gain;
                    ring_read = (ring_read + 1) % ring_cap_frames;
                    ring_count--;
                }
                float lrms = 0.0f, rrms = 0.0f;
                dm_audio_calc_rms(dst, to_write, &lrms, &rrms);
                EnterCriticalSection(&svc->cs);
                if (svc->token == my_token) {
                    svc->left_rms = lrms;
                    svc->right_rms = rrms;
                    svc->elapsed_ms = elapsed;
                }
                LeaveCriticalSection(&svc->cs);
                IAudioRenderClient_ReleaseBuffer(render, to_write, 0);
            }
        }

        if (eof && ring_count == 0 && padding == 0) {
            bool loop_enabled = (InterlockedCompareExchange(&svc->loop_enabled, 0, 0) != 0);
            if (loop_enabled && !svc->stop_requested && !svc->shutdown_requested &&
                svc->token == my_token) {
                int64_t seek_ts = fmt->streams[aidx]->start_time;
                if (seek_ts == AV_NOPTS_VALUE) seek_ts = 0;
                if (av_seek_frame(fmt, aidx, seek_ts, AVSEEK_FLAG_BACKWARD) >= 0) {
                    avcodec_flush_buffers(dec);
                    avformat_flush(fmt);
                    swr_close(swr);
                    if (swr_init(swr) >= 0) {
                        eof = false;
                        continue;
                    }
                }
            }
            break;
        }
        Sleep(12);
    }

cleanup:
    if (client_started && client) {
        IAudioClient_Stop(client);
    }
    if (render) IAudioRenderClient_Release(render);
    if (client) IAudioClient_Release(client);
    if (device) IMMDevice_Release(device);
    if (enumerator) IMMDeviceEnumerator_Release(enumerator);
    if (mix_fmt) CoTaskMemFree(mix_fmt);
    if (ring) free(ring);
    if (frame) av_frame_free(&frame);
    if (pkt) av_packet_free(&pkt);
    if (swr) swr_free(&swr);
    if (dec) avcodec_free_context(&dec);
    if (fmt) avformat_close_input(&fmt);

    EnterCriticalSection(&svc->cs);
    if (svc->token == my_token) {
        if (svc->status == DM_SPEAKER_PLAYING || svc->status == DM_SPEAKER_LOADING) {
            svc->status = DM_SPEAKER_IDLE;
        }
        svc->left_rms = 0.0f;
        svc->right_rms = 0.0f;
        svc->active_path[0] = '\0';
    }
    LeaveCriticalSection(&svc->cs);
}

static DWORD WINAPI dm_audio_thread_proc(LPVOID param) {
    DmAudioPreviewService *svc = (DmAudioPreviewService *)param;
    CoInitializeEx(NULL, COINIT_MULTITHREADED);

    uint64_t handled_token = 0;
    for (;;) {
        WaitForSingleObject(svc->wake_event, 250);
        if (svc->shutdown_requested) {
            break;
        }

        char path[DM_MAX_PATH];
        uint64_t tok = 0;
        int fade_ms = 100;
        EnterCriticalSection(&svc->cs);
        if (svc->token != handled_token && svc->requested_path[0] && !svc->stop_requested) {
            tok = svc->token;
            snprintf(path, sizeof(path), "%s", svc->requested_path);
            snprintf(svc->active_path, sizeof(svc->active_path), "%s", path);
            fade_ms = svc->stop_fade_ms;
            svc->status = DM_SPEAKER_LOADING;
        } else {
            path[0] = '\0';
        }
        LeaveCriticalSection(&svc->cs);

        if (tok != 0 && path[0]) {
            handled_token = tok;
            dm_audio_play_job(svc, path, tok, fade_ms);
        }
    }

    CoUninitialize();
    return 0;
}

DmAudioPreviewService *dm_audio_preview_create(void) {
    DmAudioPreviewService *svc = (DmAudioPreviewService *)calloc(1, sizeof(DmAudioPreviewService));
    if (!svc) {
        return NULL;
    }
    InitializeCriticalSection(&svc->cs);
    svc->wake_event = CreateEventW(NULL, FALSE, FALSE, NULL);
    svc->volume_pct = 30;
    svc->stop_fade_ms = 100;
    svc->status = DM_SPEAKER_IDLE;
    svc->thread = CreateThread(NULL, 0, dm_audio_thread_proc, svc, 0, NULL);
    return svc;
}

void dm_audio_preview_destroy(DmAudioPreviewService *svc) {
    if (!svc) {
        return;
    }
    dm_audio_preview_shutdown(svc);
    if (svc->wake_event) {
        CloseHandle(svc->wake_event);
    }
    DeleteCriticalSection(&svc->cs);
    free(svc);
}

uint64_t dm_audio_preview_start(
    DmAudioPreviewService *svc,
    const char *path,
    int volume_pct,
    int stop_fade_ms) {
    if (!svc || !path || !path[0]) {
        return 0;
    }
    if (volume_pct < 0) volume_pct = 0;
    if (volume_pct > 100) volume_pct = 100;
    EnterCriticalSection(&svc->cs);
    svc->token++;
    uint64_t tok = svc->token;
    snprintf(svc->requested_path, sizeof(svc->requested_path), "%s", path);
    svc->stop_requested = 0;
    svc->fade_requested = 0;
    svc->volume_pct = volume_pct;
    svc->stop_fade_ms = stop_fade_ms;
    svc->status = DM_SPEAKER_LOADING;
    LeaveCriticalSection(&svc->cs);

    if (svc->wake_event) {
        SetEvent(svc->wake_event);
    }
    return tok;
}

void dm_audio_preview_stop(DmAudioPreviewService *svc, bool fade_out) {
    if (!svc) {
        return;
    }
    EnterCriticalSection(&svc->cs);
    svc->fade_requested = fade_out ? 1 : 0;
    svc->stop_requested = 1;
    if (!fade_out) {
        svc->token++;
        svc->requested_path[0] = '\0';
        svc->active_path[0] = '\0';
        svc->status = DM_SPEAKER_IDLE;
        svc->left_rms = 0.0f;
        svc->right_rms = 0.0f;
    }
    LeaveCriticalSection(&svc->cs);
}

void dm_audio_preview_set_volume(DmAudioPreviewService *svc, int volume_pct) {
    if (!svc) {
        return;
    }
    if (volume_pct < 0) volume_pct = 0;
    if (volume_pct > 100) volume_pct = 100;
    InterlockedExchange(&svc->volume_pct, volume_pct);
}

void dm_audio_preview_set_loop(DmAudioPreviewService *svc, bool enabled) {
    if (!svc) return;
    InterlockedExchange(&svc->loop_enabled, enabled ? 1 : 0);
}

void dm_audio_preview_shutdown(DmAudioPreviewService *svc) {
    if (!svc) {
        return;
    }
    svc->shutdown_requested = 1;
    svc->stop_requested = 1;
    if (svc->wake_event) {
        SetEvent(svc->wake_event);
    }
    if (svc->thread) {
        WaitForSingleObject(svc->thread, 3000);
        CloseHandle(svc->thread);
        svc->thread = NULL;
    }
}

DmAudioSpeakerStatus dm_audio_preview_get_status(
    DmAudioPreviewService *svc,
    char *out_active_path,
    size_t path_cap,
    uint64_t *out_token,
    float *out_left_rms,
    float *out_right_rms,
    int64_t *out_elapsed_ms) {
    if (out_active_path && path_cap > 0) out_active_path[0] = '\0';
    if (out_token) *out_token = 0;
    if (out_left_rms) *out_left_rms = 0.0f;
    if (out_right_rms) *out_right_rms = 0.0f;
    if (out_elapsed_ms) *out_elapsed_ms = 0;
    if (!svc) {
        return DM_SPEAKER_IDLE;
    }
    EnterCriticalSection(&svc->cs);
    DmAudioSpeakerStatus st = svc->status;
    if (out_active_path && path_cap > 0) {
        snprintf(out_active_path, path_cap, "%s", svc->active_path);
    }
    if (out_token) *out_token = svc->token;
    if (out_left_rms) *out_left_rms = svc->left_rms;
    if (out_right_rms) *out_right_rms = svc->right_rms;
    if (out_elapsed_ms) *out_elapsed_ms = svc->elapsed_ms;
    LeaveCriticalSection(&svc->cs);
    return st;
}

#else

struct DmAudioPreviewService {
    uint64_t token;
    int volume_pct;
    bool loop_enabled;
    char active_path[DM_MAX_PATH];
    DmAudioSpeakerStatus status;
};

DmAudioPreviewService *dm_audio_preview_create(void) {
    DmAudioPreviewService *svc = (DmAudioPreviewService *)calloc(1, sizeof(DmAudioPreviewService));
    if (svc) {
        svc->volume_pct = 30;
        svc->status = DM_SPEAKER_IDLE;
    }
    return svc;
}

void dm_audio_preview_destroy(DmAudioPreviewService *svc) {
    free(svc);
}

uint64_t dm_audio_preview_start(
    DmAudioPreviewService *svc,
    const char *path,
    int volume_pct,
    int stop_fade_ms) {
    (void)stop_fade_ms;
    if (!svc || !path || !path[0]) return 0;
    svc->token++;
    svc->volume_pct = volume_pct;
    snprintf(svc->active_path, sizeof(svc->active_path), "%s", path);
    svc->status = DM_SPEAKER_UNAVAILABLE;
    return svc->token;
}

void dm_audio_preview_stop(DmAudioPreviewService *svc, bool fade_out) {
    (void)fade_out;
    if (!svc) return;
    svc->active_path[0] = '\0';
    svc->status = DM_SPEAKER_IDLE;
}

void dm_audio_preview_set_volume(DmAudioPreviewService *svc, int volume_pct) {
    if (svc) svc->volume_pct = volume_pct;
}

void dm_audio_preview_set_loop(DmAudioPreviewService *svc, bool enabled) {
    if (svc) svc->loop_enabled = enabled;
}

void dm_audio_preview_shutdown(DmAudioPreviewService *svc) {
    (void)svc;
}

DmAudioSpeakerStatus dm_audio_preview_get_status(
    DmAudioPreviewService *svc,
    char *out_active_path,
    size_t path_cap,
    uint64_t *out_token,
    float *out_left_rms,
    float *out_right_rms,
    int64_t *out_elapsed_ms) {
    if (out_active_path && path_cap > 0) out_active_path[0] = '\0';
    if (out_token) *out_token = 0;
    if (out_left_rms) *out_left_rms = 0.0f;
    if (out_right_rms) *out_right_rms = 0.0f;
    if (out_elapsed_ms) *out_elapsed_ms = 0;
    if (!svc) return DM_SPEAKER_IDLE;
    if (out_active_path && path_cap > 0) snprintf(out_active_path, path_cap, "%s", svc->active_path);
    if (out_token) *out_token = svc->token;
    return svc->status;
}

#endif
