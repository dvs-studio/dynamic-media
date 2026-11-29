#include "dm_decoder.h"
#include "dm_paths.h"

#include <gif_lib.h>
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>
#include <png.h>
#include <webp/decode.h>
#include <webp/demux.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

static FILE *dm_fopen_utf8(const char *path, const char *mode) {
#ifdef _WIN32
    wchar_t wpath[DM_MAX_PATH];
    wchar_t wmode[16];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, DM_MAX_PATH) <= 0) {
        return NULL;
    }
    if (MultiByteToWideChar(CP_UTF8, 0, mode, -1, wmode, 16) <= 0) {
        return NULL;
    }
    return _wfopen(wpath, wmode);
#else
    return fopen(path, mode);
#endif
}

static bool dm_read_entire_file(const char *path, uint8_t **out_data, size_t *out_size) {
    *out_data = NULL;
    *out_size = 0;
    FILE *fp = dm_fopen_utf8(path, "rb");
    if (!fp) {
        return false;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return false;
    }
    long sz = ftell(fp);
    if (sz <= 0 || sz > 256L * 1024L * 1024L) {
        fclose(fp);
        return false;
    }
    rewind(fp);
    uint8_t *buf = (uint8_t *)malloc((size_t)sz);
    if (!buf) {
        fclose(fp);
        return false;
    }
    size_t read_bytes = fread(buf, 1, (size_t)sz, fp);
    fclose(fp);
    if (read_bytes != (size_t)sz) {
        free(buf);
        return false;
    }
    *out_data = buf;
    *out_size = (size_t)sz;
    return true;
}

static void compute_scaled_dims(int32_t src_w, int32_t src_h, int32_t max_dim, int32_t *out_w, int32_t *out_h) {
    if (src_w <= 0) src_w = 1;
    if (src_h <= 0) src_h = 1;
    if (max_dim <= 0 || (src_w <= max_dim && src_h <= max_dim)) {
        *out_w = src_w;
        *out_h = src_h;
        return;
    }
    if (src_w >= src_h) {
        *out_w = max_dim;
        int32_t h = (int32_t)(((int64_t)src_h * max_dim) / src_w);
        *out_h = h > 0 ? h : 1;
    } else {
        *out_h = max_dim;
        int32_t w = (int32_t)(((int64_t)src_w * max_dim) / src_h);
        *out_w = w > 0 ? w : 1;
    }
}

static uint8_t *scale_bgra_bilinear(const uint8_t *src, int32_t sw, int32_t sh, int32_t dw, int32_t dh) {
    if (!src || sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) {
        return NULL;
    }
    size_t out_bytes = (size_t)dw * (size_t)dh * 4u;
    uint8_t *dst = (uint8_t *)malloc(out_bytes);
    if (!dst) {
        return NULL;
    }
    if (sw == dw && sh == dh) {
        memcpy(dst, src, out_bytes);
        return dst;
    }
    for (int32_t y = 0; y < dh; ++y) {
        int32_t sy = (int32_t)(((int64_t)y * sh) / dh);
        if (sy >= sh) sy = sh - 1;
        const uint8_t *src_row = src + (size_t)sy * (size_t)sw * 4u;
        uint8_t *dst_row = dst + (size_t)y * (size_t)dw * 4u;
        for (int32_t x = 0; x < dw; ++x) {
            int32_t sx = (int32_t)(((int64_t)x * sw) / dw);
            if (sx >= sw) sx = sw - 1;
            memcpy(dst_row + (size_t)x * 4u, src_row + (size_t)sx * 4u, 4u);
        }
    }
    return dst;
}

void dm_decoded_media_free(DmDecodedMedia *media) {
    if (!media) {
        return;
    }
    if (media->frames) {
        for (size_t i = 0; i < media->frame_count; ++i) {
            free(media->frames[i].bgra);
        }
        free(media->frames);
    }
    memset(media, 0, sizeof(*media));
}

static bool decode_png_file(const char *path, int32_t max_dim, DmDecodedMedia *out) {
    FILE *fp = dm_fopen_utf8(path, "rb");
    if (!fp) {
        return false;
    }
    uint8_t sig[8];
    if (fread(sig, 1, 8, fp) != 8 || png_sig_cmp(sig, 0, 8) != 0) {
        fclose(fp);
        return false;
    }

    png_structp png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (!png_ptr) {
        fclose(fp);
        return false;
    }
    png_infop info_ptr = png_create_info_struct(png_ptr);
    if (!info_ptr) {
        png_destroy_read_struct(&png_ptr, NULL, NULL);
        fclose(fp);
        return false;
    }
    if (setjmp(png_jmpbuf(png_ptr))) {
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        fclose(fp);
        return false;
    }

    png_init_io(png_ptr, fp);
    png_set_sig_bytes(png_ptr, 8);
    png_read_info(png_ptr, info_ptr);

    png_uint_32 width = png_get_image_width(png_ptr, info_ptr);
    png_uint_32 height = png_get_image_height(png_ptr, info_ptr);
    png_byte color_type = png_get_color_type(png_ptr, info_ptr);
    png_byte bit_depth = png_get_bit_depth(png_ptr, info_ptr);

    if (bit_depth == 16) png_set_strip_16(png_ptr);
    if (color_type == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png_ptr);
    if (color_type == PNG_COLOR_TYPE_GRAY && bit_depth < 8) png_set_expand_gray_1_2_4_to_8(png_ptr);
    if (png_get_valid(png_ptr, info_ptr, PNG_INFO_tRNS)) png_set_tRNS_to_alpha(png_ptr);
    if (color_type == PNG_COLOR_TYPE_RGB || color_type == PNG_COLOR_TYPE_GRAY || color_type == PNG_COLOR_TYPE_PALETTE) {
        png_set_filler(png_ptr, 0xFF, PNG_FILLER_AFTER);
    }
    if (color_type == PNG_COLOR_TYPE_GRAY || color_type == PNG_COLOR_TYPE_GRAY_ALPHA) {
        png_set_gray_to_rgb(png_ptr);
    }
    png_set_bgr(png_ptr);
    png_read_update_info(png_ptr, info_ptr);

    size_t row_bytes = png_get_rowbytes(png_ptr, info_ptr);
    uint8_t *raw = (uint8_t *)malloc(row_bytes * height);
    png_bytep *rows = (png_bytep *)malloc(sizeof(png_bytep) * height);
    if (!raw || !rows) {
        free(raw);
        free(rows);
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        fclose(fp);
        return false;
    }
    for (png_uint_32 y = 0; y < height; ++y) {
        rows[y] = raw + (size_t)y * row_bytes;
    }
    png_read_image(png_ptr, rows);
    png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
    fclose(fp);
    free(rows);

    int32_t dw = 0, dh = 0;
    compute_scaled_dims((int32_t)width, (int32_t)height, max_dim, &dw, &dh);
    uint8_t *scaled = scale_bgra_bilinear(raw, (int32_t)width, (int32_t)height, dw, dh);
    free(raw);
    if (!scaled) {
        return false;
    }

    out->frames = (DmFrame *)calloc(1, sizeof(DmFrame));
    if (!out->frames) {
        free(scaled);
        return false;
    }
    out->kind = DM_MEDIA_PNG;
    out->source_width = (int32_t)width;
    out->source_height = (int32_t)height;
    out->duration_ms = 0;
    out->frame_count = 1;
    out->frames[0].bgra = scaled;
    out->frames[0].width = dw;
    out->frames[0].height = dh;
    out->frames[0].delay_ms = 0;
    dm_copy_str(out->codec_label, sizeof(out->codec_label), "libpng");
    return true;
}

static bool decode_webp_file(const char *path, int32_t max_dim, size_t max_frames, DmDecodedMedia *out) {
    uint8_t *file_bytes = NULL;
    size_t file_size = 0;
    if (!dm_read_entire_file(path, &file_bytes, &file_size)) {
        return false;
    }

    WebPData data;
    data.bytes = file_bytes;
    data.size = file_size;

    WebPAnimDecoderOptions opt;
    WebPAnimDecoderOptionsInit(&opt);
    opt.color_mode = MODE_BGRA;
    opt.use_threads = 1;

    WebPAnimDecoder *dec = WebPAnimDecoderNew(&data, &opt);
    if (!dec) {
        free(file_bytes);
        return false;
    }

    WebPAnimInfo info;
    if (!WebPAnimDecoderGetInfo(dec, &info) || info.canvas_width == 0 || info.canvas_height == 0) {
        WebPAnimDecoderDelete(dec);
        free(file_bytes);
        return false;
    }

    size_t limit = max_frames > 0 ? max_frames : DM_MAX_ANIM_FRAMES;
    if (info.frame_count < limit) {
        limit = info.frame_count > 0 ? info.frame_count : 1;
    }

    DmFrame *frames = (DmFrame *)calloc(limit, sizeof(DmFrame));
    if (!frames) {
        WebPAnimDecoderDelete(dec);
        free(file_bytes);
        return false;
    }

    int32_t dw = 0, dh = 0;
    compute_scaled_dims((int32_t)info.canvas_width, (int32_t)info.canvas_height, max_dim, &dw, &dh);

    int prev_ts = 0;
    size_t idx = 0;
    while (WebPAnimDecoderHasMoreFrames(dec) && idx < limit) {
        uint8_t *rgba_buf = NULL;
        int timestamp_ms = 0;
        if (!WebPAnimDecoderGetNext(dec, &rgba_buf, &timestamp_ms)) {
            break;
        }
        uint8_t *scaled = scale_bgra_bilinear(rgba_buf, (int32_t)info.canvas_width, (int32_t)info.canvas_height, dw, dh);
        if (!scaled) {
            break;
        }
        int32_t delay = timestamp_ms - prev_ts;
        if (delay <= 0) delay = 80;
        prev_ts = timestamp_ms;

        frames[idx].bgra = scaled;
        frames[idx].width = dw;
        frames[idx].height = dh;
        frames[idx].delay_ms = delay;
        ++idx;
    }

    WebPAnimDecoderDelete(dec);
    free(file_bytes);

    if (idx == 0) {
        free(frames);
        return false;
    }

    out->kind = DM_MEDIA_WEBP;
    out->source_width = (int32_t)info.canvas_width;
    out->source_height = (int32_t)info.canvas_height;
    out->duration_ms = prev_ts;
    out->frame_count = idx;
    out->frames = frames;
    dm_copy_str(out->codec_label, sizeof(out->codec_label), "libwebp");
    return true;
}

static int dm_gif_read_cb(GifFileType *gif, GifByteType *buf, int count) {
    FILE *fp = (FILE *)gif->UserData;
    if (!fp || count <= 0) {
        return 0;
    }
    return (int)fread(buf, 1, (size_t)count, fp);
}

static bool decode_gif_file(const char *path, int32_t max_dim, size_t max_frames, DmDecodedMedia *out) {
    FILE *fp = dm_fopen_utf8(path, "rb");
    if (!fp) {
        return false;
    }
    int gif_err = 0;
    GifFileType *gif = DGifOpen(fp, dm_gif_read_cb, &gif_err);
    if (!gif) {
        fclose(fp);
        return false;
    }
    if (DGifSlurp(gif) != GIF_OK || gif->SWidth <= 0 || gif->SHeight <= 0 || gif->ImageCount <= 0) {
        DGifCloseFile(gif, &gif_err);
        fclose(fp);
        return false;
    }

    int32_t cw = gif->SWidth;
    int32_t ch = gif->SHeight;
    size_t canvas_bytes = (size_t)cw * (size_t)ch * 4u;
    uint8_t *canvas = (uint8_t *)calloc(1, canvas_bytes);
    uint8_t *prev_canvas = (uint8_t *)calloc(1, canvas_bytes);
    if (!canvas || !prev_canvas) {
        free(canvas);
        free(prev_canvas);
        DGifCloseFile(gif, &gif_err);
        fclose(fp);
        return false;
    }

    size_t limit = max_frames > 0 ? max_frames : DM_MAX_ANIM_FRAMES;
    if ((size_t)gif->ImageCount < limit) {
        limit = (size_t)gif->ImageCount;
    }

    DmFrame *frames = (DmFrame *)calloc(limit, sizeof(DmFrame));
    if (!frames) {
        free(canvas);
        free(prev_canvas);
        DGifCloseFile(gif, &gif_err);
        fclose(fp);
        return false;
    }

    int32_t dw = 0, dh = 0;
    compute_scaled_dims(cw, ch, max_dim, &dw, &dh);

    int64_t total_ms = 0;
    size_t decoded_count = 0;

    for (size_t i = 0; i < limit; ++i) {
        const SavedImage *img = &gif->SavedImages[i];
        const GifImageDesc *desc = &img->ImageDesc;
        const ColorMapObject *cmap = desc->ColorMap ? desc->ColorMap : gif->SColorMap;

        GraphicsControlBlock gcb;
        memset(&gcb, 0, sizeof(gcb));
        gcb.TransparentColor = NO_TRANSPARENT_COLOR;
        gcb.DisposalMode = DISPOSAL_UNSPECIFIED;
        gcb.DelayTime = 8;
        DGifSavedExtensionToGCB(gif, (int)i, &gcb);

        if (gcb.DisposalMode == DISPOSE_PREVIOUS) {
            memcpy(prev_canvas, canvas, canvas_bytes);
        }

        if (cmap && img->RasterBits) {
            for (int row = 0; row < desc->Height; ++row) {
                int dy = desc->Top + row;
                if (dy < 0 || dy >= ch) continue;
                for (int col = 0; col < desc->Width; ++col) {
                    int dx = desc->Left + col;
                    if (dx < 0 || dx >= cw) continue;
                    GifByteType cidx = img->RasterBits[row * desc->Width + col];
                    if (gcb.TransparentColor != NO_TRANSPARENT_COLOR && (int)cidx == gcb.TransparentColor) {
                        continue;
                    }
                    if ((int)cidx < cmap->ColorCount) {
                        GifColorType c = cmap->Colors[cidx];
                        size_t off = ((size_t)dy * (size_t)cw + (size_t)dx) * 4u;
                        canvas[off + 0] = c.Blue;
                        canvas[off + 1] = c.Green;
                        canvas[off + 2] = c.Red;
                        canvas[off + 3] = 255;
                    }
                }
            }
        }

        uint8_t *scaled = scale_bgra_bilinear(canvas, cw, ch, dw, dh);
        if (!scaled) {
            break;
        }
        int32_t delay_ms = gcb.DelayTime > 0 ? gcb.DelayTime * 10 : 80;
        total_ms += delay_ms;

        frames[decoded_count].bgra = scaled;
        frames[decoded_count].width = dw;
        frames[decoded_count].height = dh;
        frames[decoded_count].delay_ms = delay_ms;
        ++decoded_count;

        if (gcb.DisposalMode == DISPOSE_BACKGROUND) {
            for (int row = 0; row < desc->Height; ++row) {
                int dy = desc->Top + row;
                if (dy < 0 || dy >= ch) continue;
                for (int col = 0; col < desc->Width; ++col) {
                    int dx = desc->Left + col;
                    if (dx < 0 || dx >= cw) continue;
                    size_t off = ((size_t)dy * (size_t)cw + (size_t)dx) * 4u;
                    memset(canvas + off, 0, 4u);
                }
            }
        } else if (gcb.DisposalMode == DISPOSE_PREVIOUS) {
            memcpy(canvas, prev_canvas, canvas_bytes);
        }
    }

    free(canvas);
    free(prev_canvas);
    DGifCloseFile(gif, &gif_err);
    fclose(fp);

    if (decoded_count == 0) {
        free(frames);
        return false;
    }

    out->kind = DM_MEDIA_GIF;
    out->source_width = cw;
    out->source_height = ch;
    out->duration_ms = total_ms;
    out->frame_count = decoded_count;
    out->frames = frames;
    dm_copy_str(out->codec_label, sizeof(out->codec_label), "giflib");
    return true;
}

static bool decode_ffmpeg_video(const char *path, int32_t max_dim, size_t max_frames, DmDecodedMedia *out) {
    AVFormatContext *fmt = NULL;
    if (avformat_open_input(&fmt, path, NULL, NULL) < 0) {
        return false;
    }
    if (avformat_find_stream_info(fmt, NULL) < 0) {
        avformat_close_input(&fmt);
        return false;
    }

    const AVCodec *codec = NULL;
    int stream_idx = av_find_best_stream(fmt, AVMEDIA_TYPE_VIDEO, -1, -1, &codec, 0);
    if (stream_idx < 0 || !codec) {
        avformat_close_input(&fmt);
        return false;
    }

    AVStream *stream = fmt->streams[stream_idx];
    AVCodecContext *ctx = avcodec_alloc_context3(codec);
    if (!ctx) {
        avformat_close_input(&fmt);
        return false;
    }
    if (avcodec_parameters_to_context(ctx, stream->codecpar) < 0 ||
        avcodec_open2(ctx, codec, NULL) < 0) {
        avcodec_free_context(&ctx);
        avformat_close_input(&fmt);
        return false;
    }

    int32_t sw = ctx->width > 0 ? ctx->width : 1;
    int32_t sh = ctx->height > 0 ? ctx->height : 1;
    int32_t dw = 0, dh = 0;
    compute_scaled_dims(sw, sh, max_dim, &dw, &dh);

    struct SwsContext *sws = sws_getContext(
        sw, sh, ctx->pix_fmt,
        dw, dh, AV_PIX_FMT_BGRA,
        SWS_BILINEAR, NULL, NULL, NULL
    );
    if (!sws) {
        avcodec_free_context(&ctx);
        avformat_close_input(&fmt);
        return false;
    }

    size_t limit = max_frames > 0 ? max_frames : 120;
    DmFrame *frames = (DmFrame *)calloc(limit, sizeof(DmFrame));
    AVPacket *pkt = av_packet_alloc();
    AVFrame *frm = av_frame_alloc();
    if (!frames || !pkt || !frm) {
        free(frames);
        av_packet_free(&pkt);
        av_frame_free(&frm);
        sws_freeContext(sws);
        avcodec_free_context(&ctx);
        avformat_close_input(&fmt);
        return false;
    }

    int32_t default_delay_ms = 33;
    if (stream->avg_frame_rate.num > 0 && stream->avg_frame_rate.den > 0) {
        double fps = av_q2d(stream->avg_frame_rate);
        if (fps > 1.0 && fps <= 120.0) {
            default_delay_ms = (int32_t)(1000.0 / fps);
        }
    }

    size_t count = 0;
    while (count < limit && av_read_frame(fmt, pkt) >= 0) {
        if (pkt->stream_index == stream_idx) {
            if (avcodec_send_packet(ctx, pkt) >= 0) {
                while (count < limit && avcodec_receive_frame(ctx, frm) >= 0) {
                    size_t bytes = (size_t)dw * (size_t)dh * 4u;
                    uint8_t *bgra = (uint8_t *)malloc(bytes);
                    if (!bgra) {
                        break;
                    }
                    uint8_t *dst_slices[4] = { bgra, NULL, NULL, NULL };
                    int dst_stride[4] = { dw * 4, 0, 0, 0 };
                    sws_scale(
                        sws,
                        (const uint8_t *const *)frm->data,
                        frm->linesize,
                        0,
                        sh,
                        dst_slices,
                        dst_stride
                    );
                    frames[count].bgra = bgra;
                    frames[count].width = dw;
                    frames[count].height = dh;
                    frames[count].delay_ms = default_delay_ms;
                    ++count;
                }
            }
        }
        av_packet_unref(pkt);
    }

    av_packet_free(&pkt);
    av_frame_free(&frm);
    sws_freeContext(sws);

    out->kind = DM_MEDIA_VIDEO;
    out->source_width = sw;
    out->source_height = sh;
    out->duration_ms = fmt->duration > 0 ? (fmt->duration / 1000) : (int64_t)count * default_delay_ms;
    out->frame_count = count;
    out->frames = frames;
    dm_copy_str(out->codec_label, sizeof(out->codec_label), codec->name ? codec->name : "ffmpeg");

    avcodec_free_context(&ctx);
    avformat_close_input(&fmt);

    if (count == 0) {
        dm_decoded_media_free(out);
        return false;
    }
    return true;
}

bool dm_decode_media_file(const char *file_path, int32_t max_dim, size_t max_frames, DmDecodedMedia *out_media) {
    if (!file_path || !*file_path || !out_media) {
        return false;
    }
    memset(out_media, 0, sizeof(*out_media));
    DmMediaKind kind = dm_detect_media_kind(file_path);
    switch (kind) {
        case DM_MEDIA_PNG:
            return decode_png_file(file_path, max_dim, out_media);
        case DM_MEDIA_WEBP:
            return decode_webp_file(file_path, max_dim, max_frames, out_media);
        case DM_MEDIA_GIF:
            return decode_gif_file(file_path, max_dim, max_frames, out_media);
        case DM_MEDIA_VIDEO:
            return decode_ffmpeg_video(file_path, max_dim, max_frames, out_media);
        default:
            return false;
    }
}

bool dm_decode_thumbnail(const char *file_path, int32_t thumb_max_dim, uint8_t **out_bgra, int32_t *out_w, int32_t *out_h) {
    if (!out_bgra || !out_w || !out_h) {
        return false;
    }
    *out_bgra = NULL;
    *out_w = 0;
    *out_h = 0;

    DmDecodedMedia media;
    if (!dm_decode_media_file(file_path, thumb_max_dim, 1, &media) || media.frame_count == 0) {
        dm_decoded_media_free(&media);
        return false;
    }
    *out_bgra = media.frames[0].bgra;
    *out_w = media.frames[0].width;
    *out_h = media.frames[0].height;
    media.frames[0].bgra = NULL;
    dm_decoded_media_free(&media);
    return *out_bgra != NULL;
}

typedef struct DmThumbHeader {
    uint8_t magic[4];
    int32_t width;
    int32_t height;
} DmThumbHeader;

bool dm_save_thumb_cache_file(const char *cache_file_path, const uint8_t *bgra, int32_t width, int32_t height, int64_t *out_bytes_written) {
    if (!cache_file_path || !bgra || width <= 0 || height <= 0) {
        return false;
    }
    FILE *fp = dm_fopen_utf8(cache_file_path, "wb");
    if (!fp) {
        return false;
    }
    DmThumbHeader hdr;
    hdr.magic[0] = 'D';
    hdr.magic[1] = 'M';
    hdr.magic[2] = 'T';
    hdr.magic[3] = 'H';
    hdr.width = width;
    hdr.height = height;

    size_t pixel_bytes = (size_t)width * (size_t)height * 4u;
    bool ok = (fwrite(&hdr, sizeof(hdr), 1, fp) == 1) &&
              (fwrite(bgra, 1, pixel_bytes, fp) == pixel_bytes);
    fclose(fp);
    if (ok && out_bytes_written) {
        *out_bytes_written = (int64_t)(sizeof(hdr) + pixel_bytes);
    }
    return ok;
}

bool dm_load_thumb_cache_file(const char *cache_file_path, uint8_t **out_bgra, int32_t *out_w, int32_t *out_h) {
    if (!cache_file_path || !out_bgra || !out_w || !out_h) {
        return false;
    }
    *out_bgra = NULL;
    *out_w = 0;
    *out_h = 0;

    FILE *fp = dm_fopen_utf8(cache_file_path, "rb");
    if (!fp) {
        return false;
    }
    DmThumbHeader hdr;
    if (fread(&hdr, sizeof(hdr), 1, fp) != 1 ||
        hdr.magic[0] != 'D' || hdr.magic[1] != 'M' || hdr.magic[2] != 'T' || hdr.magic[3] != 'H' ||
        hdr.width <= 0 || hdr.height <= 0 || hdr.width > 2048 || hdr.height > 2048) {
        fclose(fp);
        return false;
    }
    size_t pixel_bytes = (size_t)hdr.width * (size_t)hdr.height * 4u;
    uint8_t *buf = (uint8_t *)malloc(pixel_bytes);
    if (!buf) {
        fclose(fp);
        return false;
    }
    size_t got = fread(buf, 1, pixel_bytes, fp);
    fclose(fp);
    if (got != pixel_bytes) {
        free(buf);
        return false;
    }
    *out_bgra = buf;
    *out_w = hdr.width;
    *out_h = hdr.height;
    return true;
}
