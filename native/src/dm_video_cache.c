#include "dm_video_cache.h"
#include "dm_paths.h"

#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

static bool file_exists_utf8(const char *path, int64_t *out_size) {
    if (out_size) *out_size = 0;
    if (!path || !*path) return false;
#ifdef _WIN32
    wchar_t wpath[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, DM_MAX_PATH) <= 0) return false;
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExW(wpath, GetFileExInfoStandard, &fad)) return false;
    if ((fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) return false;
    if (out_size) {
        ULARGE_INTEGER sz = { .LowPart = fad.nFileSizeLow, .HighPart = fad.nFileSizeHigh };
        *out_size = (int64_t)sz.QuadPart;
    }
    return true;
#else
    struct stat st;
    if (stat(path, &st) != 0 || S_ISDIR(st.st_mode)) return false;
    if (out_size) *out_size = (int64_t)st.st_size;
    return true;
#endif
}

static bool atomic_replace_utf8(const char *tmp_path, const char *final_path) {
#ifdef _WIN32
    wchar_t wtmp[DM_MAX_PATH], wdst[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, tmp_path, -1, wtmp, DM_MAX_PATH) <= 0 ||
        MultiByteToWideChar(CP_UTF8, 0, final_path, -1, wdst, DM_MAX_PATH) <= 0) {
        return false;
    }
    if (MoveFileExW(wtmp, wdst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        return true;
    }
    DeleteFileW(wtmp);
    return false;
#else
    if (rename(tmp_path, final_path) == 0) {
        return true;
    }
    unlink(tmp_path);
    return false;
#endif
}

static void delete_file_utf8(const char *path) {
    if (!path || !*path) return;
#ifdef _WIN32
    wchar_t wpath[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, DM_MAX_PATH) > 0) {
        DeleteFileW(wpath);
    }
#else
    unlink(path);
#endif
}

bool dm_video_cache_compute_encode_dims(
    int32_t src_w,
    int32_t src_h,
    int32_t max_dim_px,
    int32_t *out_w,
    int32_t *out_h
) {
    if (!out_w || !out_h || src_w <= 0 || src_h <= 0) {
        return false;
    }
    int32_t cap = max_dim_px;
    if (cap < 128) cap = 128;
    if (cap > 1920) cap = 1920;

    int32_t w = src_w;
    int32_t h = src_h;
    int32_t max_edge = (src_w > src_h) ? src_w : src_h;
    /* Never upscale source video */
    if (max_edge > cap) {
        double scale = (double)cap / (double)max_edge;
        w = (int32_t)((double)src_w * scale + 0.5);
        h = (int32_t)((double)src_h * scale + 0.5);
    }
    /* Encoder-compatible even dimensions >= 16 */
    w &= ~1;
    h &= ~1;
    if (w < 16) w = 16;
    if (h < 16) h = 16;
    *out_w = w;
    *out_h = h;
    return true;
}

static uint64_t fnv1a_64_str(const char *s, uint64_t seed) {
    uint64_t h = seed;
    if (!s) return h;
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + ('a' - 'A'));
        h ^= (uint64_t)c;
        h *= 1099511628211ULL;
    }
    return h;
}

void dm_video_cache_make_filename(
    const char *source_path,
    int32_t cache_fps,
    int32_t max_dim_px,
    const char *codec_family,
    char *out_name,
    size_t out_cap
) {
    if (!out_name || out_cap == 0) return;
    out_name[0] = '\0';

    char norm[DM_MAX_PATH] = "";
    if (!source_path || !dm_normalize_path(source_path, norm, sizeof(norm))) {
        dm_copy_str(norm, sizeof(norm), source_path ? source_path : "");
    }
    uint64_t h1 = fnv1a_64_str(norm, 14695981039346656037ULL);
    uint64_t h2 = fnv1a_64_str(codec_family ? codec_family : "auto", h1 ^ ((uint64_t)cache_fps << 16) ^ (uint64_t)max_dim_px);
    snprintf(out_name, out_cap, "vp_%016llx_%dx%dfps.mkv",
             (unsigned long long)h2,
             (int)max_dim_px,
             (int)cache_fps);
}

typedef struct DmCandidateEnc {
    const char *encoder;
    const char *family;
    int32_t priority;
} DmCandidateEnc;

static const DmCandidateEnc k_candidate_encoders[] = {
    { "libsvtav1",  "av1",   100 },
    { "libaom-av1", "av1",    95 },
    { "libvpx-vp9", "vp9",    85 },
    { "libx265",    "hevc",   80 },
    { "libx264",    "h264",   75 },
    { "libvpx",     "vp8",    65 },
    { "mpeg4",      "mpeg4",  50 },
    { "ffv1",       "ffv1",   30 },
    { "mjpeg",      "mjpeg",  20 }
};

static bool encoder_supports_yuv420p(const AVCodec *c) {
    if (!c) return false;
#if LIBAVCODEC_VERSION_MAJOR >= 61
    const void *cfgs = NULL;
    int num = 0;
    if (avcodec_get_supported_config(NULL, c, AV_CODEC_CONFIG_PIX_FORMAT, 0, &cfgs, &num) >= 0 && cfgs && num > 0) {
        const enum AVPixelFormat *fmts = (const enum AVPixelFormat *)cfgs;
        for (int i = 0; i < num; ++i) {
            if (fmts[i] == AV_PIX_FMT_YUV420P) return true;
        }
        return false;
    }
    return true;
#else
    if (!c->pix_fmts) return true;
    for (const enum AVPixelFormat *p = c->pix_fmts; *p != AV_PIX_FMT_NONE; ++p) {
        if (*p == AV_PIX_FMT_YUV420P) return true;
    }
    return false;
#endif
}

size_t dm_video_cache_probe_encoders(DmVideoEncoderInfo *out_list, size_t max_items) {
    size_t found = 0;
    size_t n = sizeof(k_candidate_encoders) / sizeof(k_candidate_encoders[0]);
    for (size_t i = 0; i < n; ++i) {
        const AVCodec *c = avcodec_find_encoder_by_name(k_candidate_encoders[i].encoder);
        if (!c || c->type != AVMEDIA_TYPE_VIDEO) continue;
        bool yuv420 = encoder_supports_yuv420p(c);
        if (out_list && found < max_items) {
            DmVideoEncoderInfo *info = &out_list[found];
            memset(info, 0, sizeof(*info));
            dm_copy_str(info->encoder_name, sizeof(info->encoder_name), k_candidate_encoders[i].encoder);
            dm_copy_str(info->codec_family, sizeof(info->codec_family), k_candidate_encoders[i].family);
            info->priority = k_candidate_encoders[i].priority;
            info->supports_yuv420p = yuv420;
        }
        ++found;
    }
    return found;
}

bool dm_video_cache_select_encoder(
    const char *requested_codec,
    char *out_encoder,
    size_t enc_cap,
    char *out_codec_family,
    size_t fam_cap
) {
    if (!out_encoder || enc_cap == 0 || !out_codec_family || fam_cap == 0) {
        return false;
    }
    out_encoder[0] = '\0';
    out_codec_family[0] = '\0';

    DmVideoEncoderInfo avail[16];
    size_t count = dm_video_cache_probe_encoders(avail, 16);
    if (count == 0) {
        return false;
    }

    if (requested_codec && *requested_codec && dm_strcasecmp_ascii(requested_codec, "auto") != 0) {
        for (size_t i = 0; i < count; ++i) {
            if (dm_strcasecmp_ascii(avail[i].encoder_name, requested_codec) == 0 ||
                dm_strcasecmp_ascii(avail[i].codec_family, requested_codec) == 0) {
                dm_copy_str(out_encoder, enc_cap, avail[i].encoder_name);
                dm_copy_str(out_codec_family, fam_cap, avail[i].codec_family);
                return true;
            }
        }
    }

    dm_copy_str(out_encoder, enc_cap, avail[0].encoder_name);
    dm_copy_str(out_codec_family, fam_cap, avail[0].codec_family);
    return true;
}

bool dm_video_cache_verify_clip(const char *clip_path, int32_t *out_w, int32_t *out_h, bool *out_has_audio) {
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (out_has_audio) *out_has_audio = false;
    if (!clip_path || !*clip_path) return false;

    int64_t fsz = 0;
    if (!file_exists_utf8(clip_path, &fsz) || fsz <= 0) {
        return false;
    }

    AVFormatContext *fmt = NULL;
    if (avformat_open_input(&fmt, clip_path, NULL, NULL) < 0) {
        return false;
    }
    if (avformat_find_stream_info(fmt, NULL) < 0) {
        avformat_close_input(&fmt);
        return false;
    }

    int v_idx = -1;
    bool has_audio = false;
    for (unsigned i = 0; i < fmt->nb_streams; ++i) {
        AVStream *st = fmt->streams[i];
        if (!st || !st->codecpar) continue;
        if (st->codecpar->codec_type == AVMEDIA_TYPE_AUDIO) {
            has_audio = true;
        } else if (st->codecpar->codec_type == AVMEDIA_TYPE_VIDEO && v_idx < 0) {
            v_idx = (int)i;
        }
    }
    if (out_has_audio) *out_has_audio = has_audio;

    bool ok = false;
    if (v_idx >= 0 && !has_audio) {
        AVCodecParameters *par = fmt->streams[v_idx]->codecpar;
        const AVCodec *dec = avcodec_find_decoder(par->codec_id);
        if (dec && par->width > 0 && par->height > 0) {
            if (out_w) *out_w = par->width;
            if (out_h) *out_h = par->height;
            AVPacket *pkt = av_packet_alloc();
            if (pkt) {
                while (av_read_frame(fmt, pkt) >= 0) {
                    if (pkt->stream_index == v_idx && pkt->size > 0) {
                        ok = true;
                        av_packet_unref(pkt);
                        break;
                    }
                    av_packet_unref(pkt);
                }
                av_packet_free(&pkt);
            }
        }
    }

    avformat_close_input(&fmt);
    return ok;
}

bool dm_video_cache_lookup_fresh(
    DmDatabase *db,
    const char *source_path,
    int64_t source_mtime,
    int64_t source_size,
    const DmSettings *settings,
    char *out_full_path,
    size_t path_cap,
    DmVideoPreviewRecord *out_rec
) {
    if (out_full_path && path_cap > 0) out_full_path[0] = '\0';
    if (!db || !source_path || !*source_path || !settings) return false;

    DmVideoPreviewRecord rec;
    bool found = false;
    if (!dm_db_get_video_preview(db, source_path, &rec, &found) || !found) {
        return false;
    }
    if (!dm_db_is_video_preview_fresh(
            &rec,
            source_mtime,
            source_size,
            settings->video_cache_fps,
            settings->video_cache_max_dim_px,
            settings->video_cache_codec)) {
        return false;
    }

    char full_clip[DM_MAX_PATH];
    if (!dm_path_join(dm_db_video_previews_dir(db), rec.cache_file, full_clip, sizeof(full_clip))) {
        return false;
    }
    int64_t disk_bytes = 0;
    if (!file_exists_utf8(full_clip, &disk_bytes) || disk_bytes <= 0) {
        dm_db_invalidate_video_preview(db, source_path);
        return false;
    }

    if (out_full_path && path_cap > 0) {
        dm_copy_str(out_full_path, path_cap, full_clip);
    }
    if (out_rec) *out_rec = rec;
    return true;
}

static enum AVPixelFormat normalize_src_fmt(enum AVPixelFormat fmt) {
    switch (fmt) {
        case AV_PIX_FMT_YUVJ420P: return AV_PIX_FMT_YUV420P;
        case AV_PIX_FMT_YUVJ422P: return AV_PIX_FMT_YUV422P;
        case AV_PIX_FMT_YUVJ444P: return AV_PIX_FMT_YUV444P;
        case AV_PIX_FMT_YUVJ440P: return AV_PIX_FMT_YUV440P;
        default: return fmt;
    }
}

static void configure_encoder_quality(AVCodecContext *enc_ctx, const char *encoder_name) {
    if (!enc_ctx || !encoder_name) return;
    enc_ctx->bit_rate = 0;
    if (strcmp(encoder_name, "libsvtav1") == 0) {
        av_opt_set(enc_ctx->priv_data, "preset", "10", 0);
        av_opt_set(enc_ctx->priv_data, "crf", "44", 0);
    } else if (strcmp(encoder_name, "libaom-av1") == 0) {
        av_opt_set(enc_ctx->priv_data, "cpu-used", "8", 0);
        av_opt_set(enc_ctx->priv_data, "crf", "42", 0);
        av_opt_set(enc_ctx->priv_data, "usage", "realtime", 0);
    } else if (strcmp(encoder_name, "libvpx-vp9") == 0 || strcmp(encoder_name, "libvpx") == 0) {
        av_opt_set(enc_ctx->priv_data, "deadline", "realtime", 0);
        av_opt_set(enc_ctx->priv_data, "cpu-used", "5", 0);
        av_opt_set(enc_ctx->priv_data, "crf", "38", 0);
    } else if (strcmp(encoder_name, "libx265") == 0 || strcmp(encoder_name, "libx264") == 0) {
        av_opt_set(enc_ctx->priv_data, "preset", "veryfast", 0);
        av_opt_set(enc_ctx->priv_data, "crf", "32", 0);
    } else if (strcmp(encoder_name, "mpeg4") == 0) {
        enc_ctx->bit_rate = 180000;
        enc_ctx->qmin = 4;
        enc_ctx->qmax = 18;
    } else if (strcmp(encoder_name, "mjpeg") == 0) {
        enc_ctx->flags |= AV_CODEC_FLAG_QSCALE;
        enc_ctx->global_quality = FF_QP2LAMBDA * 8;
    }
}

bool dm_video_cache_bake_single(
    DmDatabase *db,
    const char *source_path,
    int64_t source_mtime,
    int64_t source_size,
    const DmSettings *settings,
    bool (*should_cancel_cb)(void *user),
    void *user,
    DmVideoPreviewRecord *out_rec,
    char *out_error,
    size_t err_cap
) {
    if (out_error && err_cap > 0) out_error[0] = '\0';
    if (!db || !source_path || !*source_path || !settings) {
        if (out_error) dm_copy_str(out_error, err_cap, "Invalid bake parameters");
        return false;
    }

    int32_t fps = settings->video_cache_fps;
    if (fps < 1) fps = 1;
    if (fps > 30) fps = 30;
    int32_t max_dim = settings->video_cache_max_dim_px;
    if (max_dim < 128) max_dim = 128;
    if (max_dim > 1920) max_dim = 1920;

    char enc_name[64] = "";
    char codec_family[32] = "";
    if (!dm_video_cache_select_encoder(settings->video_cache_codec, enc_name, sizeof(enc_name), codec_family, sizeof(codec_family))) {
        if (out_error) dm_copy_str(out_error, err_cap, "No FFmpeg video encoder available");
        return false;
    }

    const AVCodec *enc = avcodec_find_encoder_by_name(enc_name);
    if (!enc) {
        if (out_error) dm_copy_str(out_error, err_cap, "Selected FFmpeg encoder unavailable");
        return false;
    }

    /* Open input source */
    AVFormatContext *in_fmt = NULL;
    if (avformat_open_input(&in_fmt, source_path, NULL, NULL) < 0 ||
        avformat_find_stream_info(in_fmt, NULL) < 0) {
        if (in_fmt) avformat_close_input(&in_fmt);
        if (out_error) dm_copy_str(out_error, err_cap, "Cannot open source video");
        return false;
    }

    int in_vidx = -1;
    const AVCodec *dec = NULL;
    for (unsigned i = 0; i < in_fmt->nb_streams; ++i) {
        AVStream *st = in_fmt->streams[i];
        if (st && st->codecpar && st->codecpar->codec_type == AVMEDIA_TYPE_VIDEO &&
            (st->disposition & AV_DISPOSITION_ATTACHED_PIC) == 0 && in_vidx < 0) {
            const AVCodec *c = avcodec_find_decoder(st->codecpar->codec_id);
            if (c) {
                in_vidx = (int)i;
                dec = c;
            }
        } else if (st) {
            /* Strip audio, subtitles, attachments: muted video preview only */
            st->discard = AVDISCARD_ALL;
        }
    }
    if (in_vidx < 0 || !dec) {
        avformat_close_input(&in_fmt);
        if (out_error) dm_copy_str(out_error, err_cap, "No decodable video stream");
        return false;
    }

    AVStream *in_st = in_fmt->streams[in_vidx];
    AVCodecContext *dec_ctx = avcodec_alloc_context3(dec);
    if (!dec_ctx || avcodec_parameters_to_context(dec_ctx, in_st->codecpar) < 0 ||
        avcodec_open2(dec_ctx, dec, NULL) < 0 ||
        dec_ctx->width <= 0 || dec_ctx->height <= 0 ||
        dec_ctx->width > 16384 || dec_ctx->height > 16384) {
        avcodec_free_context(&dec_ctx);
        avformat_close_input(&in_fmt);
        if (out_error) dm_copy_str(out_error, err_cap, "Decoder init failed");
        return false;
    }

    int32_t out_w = 0, out_h = 0;
    if (!dm_video_cache_compute_encode_dims(dec_ctx->width, dec_ctx->height, max_dim, &out_w, &out_h)) {
        avcodec_free_context(&dec_ctx);
        avformat_close_input(&in_fmt);
        if (out_error) dm_copy_str(out_error, err_cap, "Invalid video dimensions");
        return false;
    }

    char rel_name[DM_MAX_NAME] = "";
    dm_video_cache_make_filename(source_path, fps, max_dim, codec_family, rel_name, sizeof(rel_name));

    char final_path[DM_MAX_PATH] = "";
    char tmp_path[DM_MAX_PATH] = "";
    char tmp_name[DM_MAX_NAME] = "";
    snprintf(tmp_name, sizeof(tmp_name), "%s.tmp.mkv", rel_name);
    if (!dm_path_join(dm_db_video_previews_dir(db), rel_name, final_path, sizeof(final_path)) ||
        !dm_path_join(dm_db_video_previews_dir(db), tmp_name, tmp_path, sizeof(tmp_path))) {
        avcodec_free_context(&dec_ctx);
        avformat_close_input(&in_fmt);
        if (out_error) dm_copy_str(out_error, err_cap, "Path buffer overflow");
        return false;
    }

    AVFormatContext *out_fmt = NULL;
    if (avformat_alloc_output_context2(&out_fmt, NULL, "matroska", tmp_path) < 0 || !out_fmt) {
        avcodec_free_context(&dec_ctx);
        avformat_close_input(&in_fmt);
        if (out_error) dm_copy_str(out_error, err_cap, "Matroska muxer allocation failed");
        return false;
    }

    AVStream *out_st = avformat_new_stream(out_fmt, NULL);
    AVCodecContext *enc_ctx = avcodec_alloc_context3(enc);
    if (!out_st || !enc_ctx) {
        avcodec_free_context(&enc_ctx);
        avformat_free_context(out_fmt);
        avcodec_free_context(&dec_ctx);
        avformat_close_input(&in_fmt);
        if (out_error) dm_copy_str(out_error, err_cap, "Encoder context alloc failed");
        return false;
    }

    enum AVPixelFormat enc_pix_fmt = (strcmp(enc_name, "mjpeg") == 0) ? AV_PIX_FMT_YUVJ420P : AV_PIX_FMT_YUV420P;
    enc_ctx->width = out_w;
    enc_ctx->height = out_h;
    enc_ctx->pix_fmt = enc_pix_fmt;
    enc_ctx->time_base = (AVRational){ 1, fps };
    enc_ctx->framerate = (AVRational){ fps, 1 };
    enc_ctx->gop_size = fps * 2;
    if (enc_ctx->gop_size < 4) enc_ctx->gop_size = 4;
    if (out_fmt->oformat->flags & AVFMT_GLOBALHEADER) {
        enc_ctx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }
    configure_encoder_quality(enc_ctx, enc_name);

    if (avcodec_open2(enc_ctx, enc, NULL) < 0 ||
        avcodec_parameters_from_context(out_st->codecpar, enc_ctx) < 0) {
        avcodec_free_context(&enc_ctx);
        avformat_free_context(out_fmt);
        avcodec_free_context(&dec_ctx);
        avformat_close_input(&in_fmt);
        if (out_error) dm_copy_str(out_error, err_cap, "Encoder open failed");
        return false;
    }
    out_st->time_base = enc_ctx->time_base;

    if (!(out_fmt->oformat->flags & AVFMT_NOFILE)) {
        if (avio_open(&out_fmt->pb, tmp_path, AVIO_FLAG_WRITE) < 0) {
            avcodec_free_context(&enc_ctx);
            avformat_free_context(out_fmt);
            avcodec_free_context(&dec_ctx);
            avformat_close_input(&in_fmt);
            if (out_error) dm_copy_str(out_error, err_cap, "Cannot open temp output file");
            return false;
        }
    }

    if (avformat_write_header(out_fmt, NULL) < 0) {
        if (out_fmt->pb) avio_closep(&out_fmt->pb);
        avcodec_free_context(&enc_ctx);
        avformat_free_context(out_fmt);
        avcodec_free_context(&dec_ctx);
        avformat_close_input(&in_fmt);
        delete_file_utf8(tmp_path);
        if (out_error) dm_copy_str(out_error, err_cap, "Write header failed");
        return false;
    }

    enum AVPixelFormat active_src_fmt = normalize_src_fmt(dec_ctx->pix_fmt);
    int32_t cur_sw = dec_ctx->width;
    int32_t cur_sh = dec_ctx->height;
    int sws_flags = (out_w < cur_sw || out_h < cur_sh) ? SWS_AREA : SWS_BICUBIC;
    struct SwsContext *sws = sws_getContext(
        cur_sw, cur_sh, active_src_fmt,
        out_w, out_h, enc_pix_fmt,
        sws_flags, NULL, NULL, NULL);

    AVPacket *in_pkt = av_packet_alloc();
    AVPacket *out_pkt = av_packet_alloc();
    AVFrame *dec_frm = av_frame_alloc();
    AVFrame *enc_frm = av_frame_alloc();
    if (!sws || !in_pkt || !out_pkt || !dec_frm || !enc_frm) {
        if (sws) sws_freeContext(sws);
        av_packet_free(&in_pkt);
        av_packet_free(&out_pkt);
        av_frame_free(&dec_frm);
        av_frame_free(&enc_frm);
        if (out_fmt->pb) avio_closep(&out_fmt->pb);
        avcodec_free_context(&enc_ctx);
        avformat_free_context(out_fmt);
        avcodec_free_context(&dec_ctx);
        avformat_close_input(&in_fmt);
        delete_file_utf8(tmp_path);
        if (out_error) dm_copy_str(out_error, err_cap, "Encoder buffer allocation failed");
        return false;
    }

    enc_frm->format = enc_pix_fmt;
    enc_frm->width = out_w;
    enc_frm->height = out_h;
    if (av_frame_get_buffer(enc_frm, 32) < 0) {
        sws_freeContext(sws);
        av_packet_free(&in_pkt);
        av_packet_free(&out_pkt);
        av_frame_free(&dec_frm);
        av_frame_free(&enc_frm);
        if (out_fmt->pb) avio_closep(&out_fmt->pb);
        avcodec_free_context(&enc_ctx);
        avformat_free_context(out_fmt);
        avcodec_free_context(&dec_ctx);
        avformat_close_input(&in_fmt);
        delete_file_utf8(tmp_path);
        if (out_error) dm_copy_str(out_error, err_cap, "Output frame alloc failed");
        return false;
    }

    const int64_t step_ms = 1000LL / (int64_t)fps;
    const size_t max_out_frames = (size_t)fps * DM_GALLERY_PREVIEW_SECONDS + 2u;
    size_t encoded_frames = 0;
    bool has_base_pts = false;
    int64_t base_pts_ms = 0;
    int64_t last_kept_pts_ms = -1;
    bool cancelled = false;
    bool stop_segment = false;

    for (int pass = 0; pass < 2 && !cancelled && !stop_segment && encoded_frames < max_out_frames; ++pass) {
        for (;;) {
            if (should_cancel_cb && should_cancel_cb(user)) {
                cancelled = true;
                break;
            }
            if (stop_segment || encoded_frames >= max_out_frames) break;

            int rr = (pass == 0) ? av_read_frame(in_fmt, in_pkt) : AVERROR_EOF;
            if (pass == 0 && rr < 0) break;
            if (pass == 0 && in_pkt->stream_index != in_vidx) {
                av_packet_unref(in_pkt);
                continue;
            }
            int s_rc = avcodec_send_packet(dec_ctx, (pass == 0) ? in_pkt : NULL);
            if (pass == 0) av_packet_unref(in_pkt);
            if (s_rc < 0 && pass == 1) break;

            while (!cancelled && !stop_segment && encoded_frames < max_out_frames &&
                   avcodec_receive_frame(dec_ctx, dec_frm) >= 0) {
                if (dec_frm->width <= 0 || dec_frm->height <= 0 || dec_frm->format == AV_PIX_FMT_NONE) {
                    av_frame_unref(dec_frm);
                    continue;
                }
                int64_t raw_pts = (dec_frm->best_effort_timestamp != AV_NOPTS_VALUE)
                    ? dec_frm->best_effort_timestamp : dec_frm->pts;
                int64_t pts_ms = 0;
                if (raw_pts != AV_NOPTS_VALUE && in_st->time_base.den > 0) {
                    AVRational ms_tb = { 1, 1000 };
                    pts_ms = av_rescale_q(raw_pts, in_st->time_base, ms_tb);
                    if (!has_base_pts) {
                        base_pts_ms = pts_ms;
                        has_base_pts = true;
                    }
                    pts_ms -= base_pts_ms;
                    if (pts_ms < 0) pts_ms = 0;
                } else {
                    pts_ms = (int64_t)encoded_frames * (step_ms > 0 ? step_ms : 125);
                }

                if (encoded_frames > 0 && pts_ms > DM_GALLERY_PREVIEW_MAX_MS) {
                    stop_segment = true;
                    av_frame_unref(dec_frm);
                    break;
                }
                if (encoded_frames > 0 && step_ms > 0 && (pts_ms - last_kept_pts_ms) < step_ms) {
                    av_frame_unref(dec_frm);
                    continue;
                }

                enum AVPixelFormat f_fmt = normalize_src_fmt((enum AVPixelFormat)dec_frm->format);
                if (dec_frm->width != cur_sw || dec_frm->height != cur_sh || f_fmt != active_src_fmt) {
                    struct SwsContext *nsws = sws_getCachedContext(
                        sws, dec_frm->width, dec_frm->height, f_fmt,
                        out_w, out_h, enc_pix_fmt, sws_flags, NULL, NULL, NULL);
                    if (!nsws) {
                        av_frame_unref(dec_frm);
                        stop_segment = true;
                        break;
                    }
                    sws = nsws;
                    cur_sw = dec_frm->width;
                    cur_sh = dec_frm->height;
                    active_src_fmt = f_fmt;
                }

                av_frame_make_writable(enc_frm);
                sws_scale(sws, (const uint8_t *const *)dec_frm->data, dec_frm->linesize,
                          0, cur_sh, enc_frm->data, enc_frm->linesize);
                enc_frm->pts = (int64_t)encoded_frames;
                enc_frm->pict_type = (encoded_frames == 0) ? AV_PICTURE_TYPE_I : AV_PICTURE_TYPE_NONE;

                if (avcodec_send_frame(enc_ctx, enc_frm) >= 0) {
                    while (avcodec_receive_packet(enc_ctx, out_pkt) >= 0) {
                        av_packet_rescale_ts(out_pkt, enc_ctx->time_base, out_st->time_base);
                        out_pkt->stream_index = out_st->index;
                        av_interleaved_write_frame(out_fmt, out_pkt);
                        av_packet_unref(out_pkt);
                    }
                }
                last_kept_pts_ms = pts_ms;
                ++encoded_frames;
                av_frame_unref(dec_frm);
            }
            if (pass == 1) break;
        }
    }

    if (!cancelled && encoded_frames > 0) {
        avcodec_send_frame(enc_ctx, NULL);
        while (avcodec_receive_packet(enc_ctx, out_pkt) >= 0) {
            av_packet_rescale_ts(out_pkt, enc_ctx->time_base, out_st->time_base);
            out_pkt->stream_index = out_st->index;
            av_interleaved_write_frame(out_fmt, out_pkt);
            av_packet_unref(out_pkt);
        }
        av_write_trailer(out_fmt);
    }

    sws_freeContext(sws);
    av_packet_free(&in_pkt);
    av_packet_free(&out_pkt);
    av_frame_free(&dec_frm);
    av_frame_free(&enc_frm);
    if (out_fmt->pb) avio_closep(&out_fmt->pb);
    avcodec_free_context(&enc_ctx);
    avformat_free_context(out_fmt);
    avcodec_free_context(&dec_ctx);
    avformat_close_input(&in_fmt);

    if (cancelled || encoded_frames == 0) {
        delete_file_utf8(tmp_path);
        if (out_error) {
            dm_copy_str(out_error, err_cap, cancelled ? "Cancelled" : "No frames encoded");
        }
        return false;
    }

    int32_t vw = 0, vh = 0;
    bool has_audio = true;
    if (!dm_video_cache_verify_clip(tmp_path, &vw, &vh, &has_audio) || has_audio) {
        delete_file_utf8(tmp_path);
        if (out_error) dm_copy_str(out_error, err_cap, "Output probe verification failed");
        return false;
    }

    if (!atomic_replace_utf8(tmp_path, final_path)) {
        delete_file_utf8(tmp_path);
        if (out_error) dm_copy_str(out_error, err_cap, "Atomic rename failed");
        return false;
    }

    int64_t final_bytes = 0;
    file_exists_utf8(final_path, &final_bytes);

    DmVideoPreviewRecord rec;
    memset(&rec, 0, sizeof(rec));
    dm_copy_str(rec.source_path, sizeof(rec.source_path), source_path);
    rec.source_mtime = source_mtime;
    rec.source_size = source_size;
    dm_copy_str(rec.cache_file, sizeof(rec.cache_file), rel_name);
    rec.cache_version = DM_VIDEO_CACHE_VERSION;
    rec.duration_ms = DM_GALLERY_PREVIEW_MAX_MS;
    rec.cache_fps = fps;
    rec.max_dim_px = max_dim;
    rec.out_width = vw > 0 ? vw : out_w;
    rec.out_height = vh > 0 ? vh : out_h;
    dm_copy_str(rec.codec, sizeof(rec.codec), codec_family);
    dm_copy_str(rec.encoder, sizeof(rec.encoder), enc_name);
    rec.cache_bytes = final_bytes;
    if (!dm_db_upsert_video_preview(db, &rec)) {
        if (out_error) dm_copy_str(out_error, err_cap, "Database upsert failed");
        return false;
    }

    if (db && settings->max_cache_size_mb > 0) {
        int64_t budget_bytes = (int64_t)settings->max_cache_size_mb * 1024LL * 1024LL;
        int64_t pruned = 0;
        dm_db_prune_video_previews_lru(db, budget_bytes, &pruned);
    }

    if (out_rec) *out_rec = rec;
    return true;
}
