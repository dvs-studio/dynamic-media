#include "dm_decoder.h"
#include "dm_paths.h"
#include "dm_resampler.h"

#include <gif_lib.h>
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/error.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>
#include <png.h>
#include <sqlite3.h>
#include <webp/decode.h>
#include <webp/demux.h>

#include <math.h>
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

static uint32_t read_be32_local(const uint8_t b[4]) {
    return ((uint32_t)b[0] << 24) |
           ((uint32_t)b[1] << 16) |
           ((uint32_t)b[2] << 8) |
           (uint32_t)b[3];
}

static bool read_apng_actl(const char *path, uint32_t *out_num_frames, uint32_t *out_num_plays) {
    if (out_num_frames) *out_num_frames = 0;
    if (out_num_plays) *out_num_plays = 0;
    FILE *fp = dm_fopen_utf8(path, "rb");
    if (!fp) return false;
    static const uint8_t kPngSig[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
    uint8_t sig[8];
    if (fread(sig, 1, 8, fp) != 8 || memcmp(sig, kPngSig, 8) != 0) {
        fclose(fp);
        return false;
    }
    bool found = false;
    uint8_t hdr[8];
    while (fread(hdr, 1, 8, fp) == 8) {
        uint32_t len = read_be32_local(hdr);
        if (memcmp(hdr + 4, "acTL", 4) == 0) {
            if (len >= 8) {
                uint8_t actl[8];
                if (fread(actl, 1, 8, fp) == 8) {
                    if (out_num_frames) *out_num_frames = read_be32_local(actl);
                    if (out_num_plays) *out_num_plays = read_be32_local(actl + 4);
                    found = true;
                }
            }
            break;
        }
        if (memcmp(hdr + 4, "IDAT", 4) == 0 || memcmp(hdr + 4, "IEND", 4) == 0) {
            break;
        }
        if (len > 64u * 1024u * 1024u || fseek(fp, (long)len + 4L, SEEK_CUR) != 0) {
            break;
        }
    }
    fclose(fp);
    return found;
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

    uint8_t * volatile raw_ptr = NULL;
    png_bytep * volatile rows_ptr = NULL;

    if (setjmp(png_jmpbuf(png_ptr))) {
        free(raw_ptr);
        free(rows_ptr);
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

    if (width == 0 || height == 0 || width > 16384 || height > 16384 ||
        (uint64_t)width * (uint64_t)height > 64000000ULL) {
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        fclose(fp);
        return false;
    }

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
    if (row_bytes == 0 || row_bytes > (SIZE_MAX / (size_t)height)) {
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        fclose(fp);
        return false;
    }
    raw_ptr = (uint8_t *)malloc(row_bytes * (size_t)height);
    rows_ptr = (png_bytep *)malloc(sizeof(png_bytep) * (size_t)height);
    if (!raw_ptr || !rows_ptr) {
        free(raw_ptr);
        free(rows_ptr);
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        fclose(fp);
        return false;
    }
    for (png_uint_32 y = 0; y < height; ++y) {
        rows_ptr[y] = raw_ptr + (size_t)y * row_bytes;
    }
    png_read_image(png_ptr, rows_ptr);
    png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
    fclose(fp);
    free(rows_ptr);
    rows_ptr = NULL;

    int32_t dw = 0, dh = 0;
    dm_compute_fit_dims((int32_t)width, (int32_t)height, max_dim, false, &dw, &dh);
    uint8_t *scaled = dm_resample_bgra_auto(raw_ptr, (int32_t)width, (int32_t)height, dw, dh);
    free(raw_ptr);
    raw_ptr = NULL;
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
    out->loop_count = -1;
    out->is_animated = false;
    out->has_audio_stream = false;
    out->frame_count = 1;
    out->frames[0].bgra = scaled;
    out->frames[0].width = dw;
    out->frames[0].height = dh;
    out->frames[0].delay_ms = 0;
    out->frames[0].pts_ms = 0;
    dm_copy_str(out->codec_label, sizeof(out->codec_label), "libpng");
    return true;
}

static bool decode_webp_file(
    const char *path,
    int32_t max_dim,
    size_t max_frames,
    int32_t target_fps,
    int32_t max_duration_ms,
    DmDecodedMedia *out
) {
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
    if (!WebPAnimDecoderGetInfo(dec, &info) || info.canvas_width == 0 || info.canvas_height == 0 ||
        info.canvas_width > 16384 || info.canvas_height > 16384) {
        WebPAnimDecoderDelete(dec);
        free(file_bytes);
        return false;
    }

    size_t limit = max_frames > 0 ? max_frames : DM_MAX_ANIM_FRAMES;
    if (max_duration_ms > 0 && target_fps > 0) {
        size_t fps_cap = (size_t)(((int64_t)max_duration_ms * target_fps + 999) / 1000) + 2u;
        if (fps_cap < limit) limit = fps_cap;
    }
    if (info.frame_count > 0 && info.frame_count < limit) {
        limit = info.frame_count;
    }
    if (limit == 0) limit = 1;

    DmFrame *frames = (DmFrame *)calloc(limit, sizeof(DmFrame));
    if (!frames) {
        WebPAnimDecoderDelete(dec);
        free(file_bytes);
        return false;
    }

    int32_t dw = 0, dh = 0;
    dm_compute_fit_dims((int32_t)info.canvas_width, (int32_t)info.canvas_height, max_dim, false, &dw, &dh);

    int32_t min_step_ms = (target_fps > 0 && max_duration_ms > 0) ? (1000 / target_fps) : 0;
    int prev_ts = 0;
    int64_t last_kept_pts_ms = 0;
    size_t idx = 0;

    while (WebPAnimDecoderHasMoreFrames(dec)) {
        uint8_t *bgra_buf = NULL;
        int timestamp_ms = 0;
        if (!WebPAnimDecoderGetNext(dec, &bgra_buf, &timestamp_ms)) {
            break;
        }
        int32_t delay = timestamp_ms - prev_ts;
        if (delay <= 0) delay = 80;
        if (max_duration_ms > 0 && idx > 0 && prev_ts >= max_duration_ms) {
            break;
        }

        bool can_skip = (idx > 0 && min_step_ms > 0 &&
                         ((int64_t)prev_ts - last_kept_pts_ms) < (int64_t)min_step_ms);
        if (can_skip || idx >= limit) {
            if (idx > 0) {
                frames[idx - 1].delay_ms += delay;
            }
            prev_ts = timestamp_ms;
            if (idx >= limit) break;
            continue;
        }

        uint8_t *scaled = dm_resample_bgra_auto(bgra_buf, (int32_t)info.canvas_width, (int32_t)info.canvas_height, dw, dh);
        if (!scaled) {
            break;
        }
        frames[idx].bgra = scaled;
        frames[idx].width = dw;
        frames[idx].height = dh;
        frames[idx].delay_ms = delay;
        frames[idx].pts_ms = (int64_t)prev_ts;
        last_kept_pts_ms = (int64_t)prev_ts;
        prev_ts = timestamp_ms;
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
    out->is_animated = (info.frame_count > 1 && idx > 1);
    out->loop_count = out->is_animated ? (int32_t)info.loop_count : -1;
    out->has_audio_stream = false;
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

static int32_t extract_gif_loop_count(const GifFileType *gif) {
    if (!gif) return 1;
    for (int i = 0; i < gif->ExtensionBlockCount; ++i) {
        const ExtensionBlock *eb = &gif->ExtensionBlocks[i];
        if (eb->Function == APPLICATION_EXT_FUNC_CODE && eb->ByteCount >= 11 &&
            (memcmp(eb->Bytes, "NETSCAPE2.0", 11) == 0 || memcmp(eb->Bytes, "ANIMEXTS1.0", 11) == 0)) {
            if (i + 1 < gif->ExtensionBlockCount) {
                const ExtensionBlock *sub = &gif->ExtensionBlocks[i + 1];
                if (sub->ByteCount >= 3 && sub->Bytes[0] == 1) {
                    return (int32_t)(sub->Bytes[1] | (sub->Bytes[2] << 8));
                }
            }
        }
    }
    for (int f = 0; f < gif->ImageCount; ++f) {
        const SavedImage *img = &gif->SavedImages[f];
        for (int i = 0; i < img->ExtensionBlockCount; ++i) {
            const ExtensionBlock *eb = &img->ExtensionBlocks[i];
            if (eb->Function == APPLICATION_EXT_FUNC_CODE && eb->ByteCount >= 11 &&
                (memcmp(eb->Bytes, "NETSCAPE2.0", 11) == 0 || memcmp(eb->Bytes, "ANIMEXTS1.0", 11) == 0)) {
                if (i + 1 < img->ExtensionBlockCount) {
                    const ExtensionBlock *sub = &img->ExtensionBlocks[i + 1];
                    if (sub->ByteCount >= 3 && sub->Bytes[0] == 1) {
                        return (int32_t)(sub->Bytes[1] | (sub->Bytes[2] << 8));
                    }
                }
            }
        }
    }
    return 1;
}

static bool decode_gif_file(
    const char *path,
    int32_t max_dim,
    size_t max_frames,
    int32_t target_fps,
    int32_t max_duration_ms,
    DmDecodedMedia *out
) {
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
    if (cw <= 0 || ch <= 0 || cw > 16384 || ch > 16384 ||
        (uint64_t)cw * (uint64_t)ch > 32000000ULL) {
        DGifCloseFile(gif, &gif_err);
        fclose(fp);
        return false;
    }
    const int gif_image_count = gif->ImageCount;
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
    if (max_duration_ms > 0 && target_fps > 0) {
        size_t fps_cap = (size_t)(((int64_t)max_duration_ms * target_fps + 999) / 1000) + 2u;
        if (fps_cap < limit) limit = fps_cap;
    }
    if ((size_t)gif_image_count < limit) {
        limit = (size_t)gif_image_count;
    }
    if (limit == 0) limit = 1;

    DmFrame *frames = (DmFrame *)calloc(limit, sizeof(DmFrame));
    if (!frames) {
        free(canvas);
        free(prev_canvas);
        DGifCloseFile(gif, &gif_err);
        fclose(fp);
        return false;
    }

    int32_t dw = 0, dh = 0;
    dm_compute_fit_dims(cw, ch, max_dim, false, &dw, &dh);

    int32_t min_step_ms = (target_fps > 0 && max_duration_ms > 0) ? (1000 / target_fps) : 0;
    int64_t total_ms = 0;
    int64_t last_kept_pts_ms = 0;
    size_t decoded_count = 0;

    for (int i = 0; i < gif_image_count; ++i) {
        if (max_duration_ms > 0 && decoded_count > 0 && total_ms >= max_duration_ms) {
            break;
        }
        const SavedImage *img = &gif->SavedImages[i];
        const GifImageDesc *desc = &img->ImageDesc;
        const ColorMapObject *cmap = desc->ColorMap ? desc->ColorMap : gif->SColorMap;
        if (desc->Width <= 0 || desc->Height <= 0 || desc->Width > 16384 || desc->Height > 16384) {
            break;
        }

        GraphicsControlBlock gcb;
        memset(&gcb, 0, sizeof(gcb));
        gcb.TransparentColor = NO_TRANSPARENT_COLOR;
        gcb.DisposalMode = DISPOSAL_UNSPECIFIED;
        gcb.DelayTime = 8;
        DGifSavedExtensionToGCB(gif, i, &gcb);

        if (gcb.DisposalMode == DISPOSE_PREVIOUS) {
            memcpy(prev_canvas, canvas, canvas_bytes);
        }

        if (cmap && cmap->Colors && cmap->ColorCount > 0 && img->RasterBits) {
            size_t raster_count = (size_t)desc->Width * (size_t)desc->Height;
            for (int row = 0; row < desc->Height; ++row) {
                int dy = desc->Top + row;
                if (dy < 0 || dy >= ch) continue;
                for (int col = 0; col < desc->Width; ++col) {
                    int dx = desc->Left + col;
                    if (dx < 0 || dx >= cw) continue;
                    size_t ridx = (size_t)row * (size_t)desc->Width + (size_t)col;
                    if (ridx >= raster_count) continue;
                    GifByteType cidx = img->RasterBits[ridx];
                    if (gcb.TransparentColor != NO_TRANSPARENT_COLOR && (int)cidx == gcb.TransparentColor) {
                        continue;
                    }
                    if ((int)cidx >= 0 && (int)cidx < cmap->ColorCount) {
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

        int32_t delay_ms = gcb.DelayTime > 0 ? gcb.DelayTime * 10 : 80;
        bool should_keep = true;
        if (decoded_count >= limit) {
            should_keep = false;
        } else if (decoded_count > 0 && min_step_ms > 0 &&
                   (total_ms - last_kept_pts_ms) < (int64_t)min_step_ms) {
            should_keep = false;
        }

        if (should_keep) {
            uint8_t *scaled = dm_resample_bgra_auto(canvas, cw, ch, dw, dh);
            if (!scaled) {
                break;
            }
            frames[decoded_count].bgra = scaled;
            frames[decoded_count].width = dw;
            frames[decoded_count].height = dh;
            frames[decoded_count].delay_ms = delay_ms;
            frames[decoded_count].pts_ms = total_ms;
            last_kept_pts_ms = total_ms;
            ++decoded_count;
            if (max_frames == 1 && decoded_count >= 1) {
                total_ms += delay_ms;
                break;
            }
        } else if (decoded_count > 0) {
            frames[decoded_count - 1].delay_ms += delay_ms;
        }

        total_ms += delay_ms;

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

    int32_t loop_count = extract_gif_loop_count(gif);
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
    out->is_animated = (gif_image_count > 1 && decoded_count > 1);
    out->loop_count = out->is_animated ? loop_count : -1;
    out->has_audio_stream = false;
    out->frame_count = decoded_count;
    out->frames = frames;
    dm_copy_str(out->codec_label, sizeof(out->codec_label), "giflib");
    return true;
}

static int find_real_video_stream(AVFormatContext *fmt, const AVCodec **out_codec, bool *out_has_audio, bool allow_attached_picture) {
    if (out_codec) *out_codec = NULL;
    if (out_has_audio) *out_has_audio = false;
    if (!fmt) return -1;

    int best_idx = -1;
    const AVCodec *best_codec = NULL;

    for (unsigned i = 0; i < fmt->nb_streams; ++i) {
        AVStream *st = fmt->streams[i];
        if (!st || !st->codecpar) continue;
        if (st->codecpar->codec_type == AVMEDIA_TYPE_AUDIO) {
            if (out_has_audio) *out_has_audio = true;
            continue;
        }
        if (st->codecpar->codec_type == AVMEDIA_TYPE_VIDEO &&
            (allow_attached_picture || (st->disposition & AV_DISPOSITION_ATTACHED_PIC) == 0) &&
            best_idx < 0) {
            const AVCodec *c = avcodec_find_decoder(st->codecpar->codec_id);
            if (c) {
                best_idx = (int)i;
                best_codec = c;
            }
        }
    }

    if (best_idx < 0) {
        const AVCodec *fallback_c = NULL;
        int idx = av_find_best_stream(fmt, AVMEDIA_TYPE_VIDEO, -1, -1, &fallback_c, 0);
        if (idx >= 0 && fallback_c &&
            (allow_attached_picture || (fmt->streams[idx]->disposition & AV_DISPOSITION_ATTACHED_PIC) == 0)) {
            best_idx = idx;
            best_codec = fallback_c;
        }
    }

    if (out_codec) *out_codec = best_codec;
    return best_idx;
}

bool dm_probe_video_file(const char *file_path, DmVideoProbeInfo *out_info) {
    if (!file_path || !*file_path || !out_info) {
        return false;
    }
    memset(out_info, 0, sizeof(*out_info));

    AVFormatContext *fmt = NULL;
    if (avformat_open_input(&fmt, file_path, NULL, NULL) < 0) {
        return false;
    }
    if (avformat_find_stream_info(fmt, NULL) < 0) {
        avformat_close_input(&fmt);
        return false;
    }

    const AVCodec *codec = NULL;
    bool has_audio = false;
    int stream_idx = find_real_video_stream(fmt, &codec, &has_audio, false);
    out_info->has_audio_stream = has_audio;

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
    bool opened = (avcodec_parameters_to_context(ctx, stream->codecpar) >= 0 &&
                   avcodec_open2(ctx, codec, NULL) >= 0 &&
                   ctx->width > 0 && ctx->height > 0);
    if (opened) {
        out_info->is_decodable_video = true;
        out_info->width = ctx->width;
        out_info->height = ctx->height;
        out_info->duration_ms = fmt->duration > 0 ? (fmt->duration / 1000) : 0;
        dm_copy_str(out_info->codec_label, sizeof(out_info->codec_label), codec->name ? codec->name : "ffmpeg");
    }

    avcodec_free_context(&ctx);
    avformat_close_input(&fmt);
    return opened;
}

static void dm_log_apng_av_error(const char *stage, int error_code) {
    char error_text[AV_ERROR_MAX_STRING_SIZE] = { 0 };
    av_strerror(error_code, error_text, sizeof(error_text));
    fprintf(stderr, "APNG FFmpeg %s failed: %s (%d)\n", stage, error_text, error_code);
}

static enum AVPixelFormat normalize_sws_pix_fmt(enum AVPixelFormat fmt) {
    switch (fmt) {
        case AV_PIX_FMT_YUVJ420P: return AV_PIX_FMT_YUV420P;
        case AV_PIX_FMT_YUVJ422P: return AV_PIX_FMT_YUV422P;
        case AV_PIX_FMT_YUVJ444P: return AV_PIX_FMT_YUV444P;
        case AV_PIX_FMT_YUVJ440P: return AV_PIX_FMT_YUV440P;
        default: return fmt;
    }
}

static bool decode_ffmpeg_stream(
    const char *path,
    DmMediaKind target_kind,
    int32_t max_dim,
    size_t max_frames,
    int32_t target_fps,
    int32_t max_duration_ms,
    int32_t loop_count_hint,
    bool high_quality_still,
    DmDecodedMedia *out
) {
    AVFormatContext *fmt = NULL;
    int open_rc = avformat_open_input(&fmt, path, NULL, NULL);
    if (open_rc < 0) {
        if (target_kind == DM_MEDIA_APNG) dm_log_apng_av_error("open_input", open_rc);
        return false;
    }
    int info_rc = avformat_find_stream_info(fmt, NULL);
    if (info_rc < 0) {
        if (target_kind == DM_MEDIA_APNG) dm_log_apng_av_error("find_stream_info", info_rc);
        avformat_close_input(&fmt);
        return false;
    }

    const AVCodec *codec = NULL;
    bool has_audio = false;
    bool allow_attached = (target_kind != DM_MEDIA_VIDEO);
    int stream_idx = find_real_video_stream(fmt, &codec, &has_audio, allow_attached);
    if (stream_idx < 0 || !codec) {
        if (target_kind == DM_MEDIA_APNG) {
            fprintf(stderr, "APNG FFmpeg found no decodable video stream (demuxer=%s, stream_count=%u).\n",
                    (fmt->iformat && fmt->iformat->name) ? fmt->iformat->name : "unknown", fmt->nb_streams);
        }
        avformat_close_input(&fmt);
        return false;
    }

    /* Strictly silent video path: discard audio and every unrelated stream */
    for (unsigned i = 0; i < fmt->nb_streams; ++i) {
        if ((int)i != stream_idx) {
            fmt->streams[i]->discard = AVDISCARD_ALL;
        }
    }

    AVStream *stream = fmt->streams[stream_idx];
    AVCodecContext *ctx = avcodec_alloc_context3(codec);
    if (!ctx) {
        avformat_close_input(&fmt);
        return false;
    }
    int params_rc = avcodec_parameters_to_context(ctx, stream->codecpar);
    int codec_rc = params_rc < 0 ? params_rc : avcodec_open2(ctx, codec, NULL);
    if (params_rc < 0 || codec_rc < 0 || ctx->width <= 0 || ctx->height <= 0 ||
        ctx->width > 16384 || ctx->height > 16384 ||
        (uint64_t)ctx->width * (uint64_t)ctx->height > 64000000ULL) {
        if (target_kind == DM_MEDIA_APNG) {
            if (params_rc < 0) dm_log_apng_av_error("copy_codec_parameters", params_rc);
            else if (codec_rc < 0) dm_log_apng_av_error("open_decoder", codec_rc);
        }
        avcodec_free_context(&ctx);
        avformat_close_input(&fmt);
        return false;
    }

    int32_t sw = ctx->width;
    int32_t sh = ctx->height;
    int32_t dw = 0, dh = 0;
    dm_compute_fit_dims(sw, sh, max_dim, false, &dw, &dh);

    int sws_flags = high_quality_still
        ? (SWS_LANCZOS | SWS_ACCURATE_RND)
        : ((dw < sw || dh < sh) ? SWS_AREA : SWS_BICUBIC);

    enum AVPixelFormat active_src_fmt = normalize_sws_pix_fmt(ctx->pix_fmt);
    struct SwsContext *sws = sws_getContext(
        sw, sh, active_src_fmt,
        dw, dh, AV_PIX_FMT_BGRA,
        sws_flags, NULL, NULL, NULL
    );
    if (!sws) {
        avcodec_free_context(&ctx);
        avformat_close_input(&fmt);
        return false;
    }

    /* Aligned + tail-padded scratch buffer guarantees libswscale SIMD writes never overrun */
    int padded_stride = ((dw * 4 + 63) & ~63);
    size_t scratch_bytes = (size_t)padded_stride * (size_t)dh + 64u;
    uint8_t *scratch_buf = (uint8_t *)av_mallocz(scratch_bytes);
    if (!scratch_buf) {
        sws_freeContext(sws);
        avcodec_free_context(&ctx);
        avformat_close_input(&fmt);
        return false;
    }

    size_t limit = max_frames > 0 ? max_frames : 160;
    if (max_duration_ms > 0 && target_fps > 0) {
        size_t fps_cap = (size_t)(((int64_t)max_duration_ms * target_fps + 999) / 1000) + 4u;
        if (fps_cap < limit) {
            limit = fps_cap;
        }
    }
    if (limit == 0) limit = 1;

    DmFrame *frames = (DmFrame *)calloc(limit, sizeof(DmFrame));
    AVPacket *pkt = av_packet_alloc();
    AVFrame *frm = av_frame_alloc();
    if (!frames || !pkt || !frm) {
        free(frames);
        av_free(scratch_buf);
        av_packet_free(&pkt);
        av_frame_free(&frm);
        sws_freeContext(sws);
        avcodec_free_context(&ctx);
        avformat_close_input(&fmt);
        return false;
    }

    int32_t fallback_delay_ms = 33;
    if (stream->avg_frame_rate.num > 0 && stream->avg_frame_rate.den > 0) {
        double fps = av_q2d(stream->avg_frame_rate);
        if (fps >= 1.0 && fps <= 120.0) {
            fallback_delay_ms = (int32_t)(1000.0 / fps);
        }
    }
    int64_t min_step_ms = (target_fps > 0) ? (1000 / target_fps) : 0;

    size_t count = 0;
    bool has_base_pts = false;
    int64_t base_pts_ms = 0;
    int64_t last_kept_pts_ms = -1;
    bool stop_decoding = false;

    for (int pass = 0; pass < 2 && !stop_decoding && count < limit; ++pass) {
        while (!stop_decoding && count < limit) {
            int r = (pass == 0) ? av_read_frame(fmt, pkt) : AVERROR_EOF;
            if (pass == 0 && r < 0) {
                break;
            }
            if (pass == 0 && pkt->stream_index != stream_idx) {
                av_packet_unref(pkt);
                continue;
            }
            int send_rc = avcodec_send_packet(ctx, (pass == 0) ? pkt : NULL);
            if (pass == 0) {
                av_packet_unref(pkt);
            }
            if (send_rc < 0 && pass == 1) {
                break;
            }

            while (!stop_decoding && count < limit && avcodec_receive_frame(ctx, frm) >= 0) {
                if (frm->width <= 0 || frm->height <= 0 || frm->format == AV_PIX_FMT_NONE || frm->linesize[0] == 0) {
                    av_frame_unref(frm);
                    continue;
                }
                int64_t raw_pts = (frm->best_effort_timestamp != AV_NOPTS_VALUE)
                    ? frm->best_effort_timestamp
                    : frm->pts;
                int64_t pts_ms = 0;
                if (raw_pts != AV_NOPTS_VALUE && stream->time_base.den > 0) {
                    AVRational ms_tb = { 1, 1000 };
                    pts_ms = av_rescale_q(raw_pts, stream->time_base, ms_tb);
                    if (!has_base_pts) {
                        base_pts_ms = pts_ms;
                        has_base_pts = true;
                    }
                    pts_ms -= base_pts_ms;
                    if (pts_ms < 0) pts_ms = 0;
                } else {
                    pts_ms = (int64_t)count * fallback_delay_ms;
                }

                if (max_duration_ms > 0 && count > 0 && pts_ms > (int64_t)max_duration_ms) {
                    av_frame_unref(frm);
                    stop_decoding = true;
                    break;
                }

                if (count > 0 && min_step_ms > 0 && (pts_ms - last_kept_pts_ms) < min_step_ms) {
                    av_frame_unref(frm);
                    continue;
                }

                enum AVPixelFormat f_fmt = normalize_sws_pix_fmt((enum AVPixelFormat)frm->format);
                if (frm->width != sw || frm->height != sh || f_fmt != active_src_fmt) {
                    struct SwsContext *re_sws = sws_getCachedContext(
                        sws,
                        frm->width, frm->height, f_fmt,
                        dw, dh, AV_PIX_FMT_BGRA,
                        sws_flags, NULL, NULL, NULL
                    );
                    if (!re_sws) {
                        av_frame_unref(frm);
                        stop_decoding = true;
                        break;
                    }
                    sws = re_sws;
                    sw = frm->width;
                    sh = frm->height;
                    active_src_fmt = f_fmt;
                }

                size_t row_bytes = (size_t)dw * 4u;
                size_t bytes = row_bytes * (size_t)dh;
                uint8_t *bgra = (uint8_t *)malloc(bytes);
                if (!bgra) {
                    av_frame_unref(frm);
                    stop_decoding = true;
                    break;
                }
                uint8_t *dst_slices[4] = { scratch_buf, NULL, NULL, NULL };
                int dst_stride[4] = { padded_stride, 0, 0, 0 };
                int scaled_h = sws_scale(
                    sws,
                    (const uint8_t *const *)frm->data,
                    frm->linesize,
                    0,
                    sh,
                    dst_slices,
                    dst_stride
                );
                if (scaled_h <= 0) {
                    free(bgra);
                    av_frame_unref(frm);
                    continue;
                }
                for (int32_t y = 0; y < dh; ++y) {
                    memcpy(bgra + (size_t)y * row_bytes, scratch_buf + (size_t)y * (size_t)padded_stride, row_bytes);
                }
                frames[count].bgra = bgra;
                frames[count].width = dw;
                frames[count].height = dh;
                frames[count].pts_ms = pts_ms;
                frames[count].delay_ms = fallback_delay_ms;
                last_kept_pts_ms = pts_ms;
                ++count;
                av_frame_unref(frm);
            }
            if (pass == 1) {
                break;
            }
        }
    }

    av_free(scratch_buf);
    av_packet_free(&pkt);
    av_frame_free(&frm);
    sws_freeContext(sws);

    for (size_t i = 0; i < count; ++i) {
        if (i + 1 < count) {
            int64_t delta = frames[i + 1].pts_ms - frames[i].pts_ms;
            if (delta < 10) delta = fallback_delay_ms > 10 ? fallback_delay_ms : 16;
            if (delta > 2000) delta = 2000;
            frames[i].delay_ms = (int32_t)delta;
        } else if (count > 1) {
            frames[i].delay_ms = frames[i - 1].delay_ms;
        }
    }

    out->kind = target_kind;
    out->source_width = sw;
    out->source_height = sh;
    if (target_kind == DM_MEDIA_JPEG || target_kind == DM_MEDIA_BMP || target_kind == DM_MEDIA_TIFF) {
        out->duration_ms = 0;
        out->is_animated = false;
        out->loop_count = -1;
        out->has_audio_stream = false;
    } else {
        out->duration_ms = fmt->duration > 0 ? (fmt->duration / 1000)
            : (count > 0 ? frames[count - 1].pts_ms + frames[count - 1].delay_ms : 0);
        out->is_animated = (count > 1);
        out->loop_count = (target_kind == DM_MEDIA_APNG && out->is_animated) ? loop_count_hint : -1;
        out->has_audio_stream = (target_kind == DM_MEDIA_VIDEO) ? has_audio : false;
    }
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

bool dm_decoder_diagnose_ffmpeg(const char *file_path, DmDecoderDiag *out_diag) {
    if (!file_path || !*file_path || !out_diag) {
        return false;
    }
    memset(out_diag, 0, sizeof(*out_diag));
    out_diag->first_pts_ms = -1;
    out_diag->second_pts_ms = -1;

    uint32_t nf = 0, np = 0;
    if (read_apng_actl(file_path, &nf, &np)) {
        out_diag->actl_found = true;
        out_diag->actl_num_frames = nf;
        out_diag->actl_num_plays = np;
    }

    AVFormatContext *fmt = NULL;
    int rc = avformat_open_input(&fmt, file_path, NULL, NULL);
    if (rc < 0) {
        out_diag->last_ffmpeg_err = rc;
        av_strerror(rc, out_diag->last_error, sizeof(out_diag->last_error));
        return false;
    }
    out_diag->open_ok = true;
    if (fmt->iformat && fmt->iformat->name) {
        dm_copy_str(out_diag->input_format, sizeof(out_diag->input_format), fmt->iformat->name);
    }

    rc = avformat_find_stream_info(fmt, NULL);
    if (rc < 0) {
        out_diag->last_ffmpeg_err = rc;
        av_strerror(rc, out_diag->last_error, sizeof(out_diag->last_error));
        avformat_close_input(&fmt);
        return false;
    }
    out_diag->stream_info_ok = true;

    const AVCodec *codec = NULL;
    bool has_audio = false;
    int stream_idx = find_real_video_stream(fmt, &codec, &has_audio, true);
    if (stream_idx < 0) {
        dm_copy_str(out_diag->last_error, sizeof(out_diag->last_error), "No video stream found");
        avformat_close_input(&fmt);
        return false;
    }
    AVStream *st = fmt->streams[stream_idx];
    dm_copy_str(out_diag->stream_codec_name, sizeof(out_diag->stream_codec_name),
                avcodec_get_name(st->codecpar->codec_id));
    if (!codec) {
        dm_copy_str(out_diag->last_error, sizeof(out_diag->last_error), "Decoder not found for stream");
        avformat_close_input(&fmt);
        return false;
    }
    out_diag->decoder_found = true;
    dm_copy_str(out_diag->decoder_name, sizeof(out_diag->decoder_name), codec->name ? codec->name : "unknown");

    AVCodecContext *ctx = avcodec_alloc_context3(codec);
    if (!ctx) {
        dm_copy_str(out_diag->last_error, sizeof(out_diag->last_error), "Out of memory allocating codec context");
        avformat_close_input(&fmt);
        return false;
    }
    rc = avcodec_parameters_to_context(ctx, st->codecpar);
    if (rc >= 0) {
        rc = avcodec_open2(ctx, codec, NULL);
    }
    if (rc < 0) {
        out_diag->last_ffmpeg_err = rc;
        av_strerror(rc, out_diag->last_error, sizeof(out_diag->last_error));
        avcodec_free_context(&ctx);
        avformat_close_input(&fmt);
        return false;
    }
    out_diag->codec_open_ok = true;

    AVPacket *pkt = av_packet_alloc();
    AVFrame *frm = av_frame_alloc();
    if (!pkt || !frm) {
        av_packet_free(&pkt);
        av_frame_free(&frm);
        avcodec_free_context(&ctx);
        avformat_close_input(&fmt);
        return false;
    }

    int64_t base_pts_ms = 0;
    bool has_base = false;
    for (int pass = 0; pass < 2 && out_diag->decoded_frames < DM_MAX_ANIM_FRAMES; ++pass) {
        for (;;) {
            int rr = (pass == 0) ? av_read_frame(fmt, pkt) : AVERROR_EOF;
            if (pass == 0 && rr < 0) {
                break;
            }
            if (pass == 0) {
                out_diag->packet_read_ok = true;
                if (pkt->stream_index != stream_idx) {
                    av_packet_unref(pkt);
                    continue;
                }
            }
            int s_rc = avcodec_send_packet(ctx, (pass == 0) ? pkt : NULL);
            if (pass == 0) {
                av_packet_unref(pkt);
            }
            if (s_rc < 0 && pass == 1) {
                break;
            }
            while (avcodec_receive_frame(ctx, frm) >= 0) {
                out_diag->frame_receive_ok = true;
                int64_t raw_pts = (frm->best_effort_timestamp != AV_NOPTS_VALUE) ? frm->best_effort_timestamp : frm->pts;
                int64_t pts_ms = (int64_t)out_diag->decoded_frames * 33;
                if (raw_pts != AV_NOPTS_VALUE && st->time_base.den > 0) {
                    AVRational ms_tb = { 1, 1000 };
                    pts_ms = av_rescale_q(raw_pts, st->time_base, ms_tb);
                    if (!has_base) {
                        base_pts_ms = pts_ms;
                        has_base = true;
                    }
                    pts_ms -= base_pts_ms;
                    if (pts_ms < 0) pts_ms = 0;
                }
                if (out_diag->decoded_frames == 0) {
                    out_diag->first_pts_ms = pts_ms;
                } else if (out_diag->decoded_frames == 1) {
                    out_diag->second_pts_ms = pts_ms;
                }
                out_diag->decoded_frames++;
            }
            if (pass == 1) {
                break;
            }
        }
    }

    av_packet_free(&pkt);
    av_frame_free(&frm);
    avcodec_free_context(&ctx);
    avformat_close_input(&fmt);

    if (!out_diag->frame_receive_ok && !out_diag->last_error[0]) {
        dm_copy_str(out_diag->last_error, sizeof(out_diag->last_error), "No decoded frames produced");
    }
    return out_diag->frame_receive_ok && out_diag->decoded_frames > 0;
}

static bool decode_apng_or_png(
    const char *file_path,
    int32_t max_dim,
    size_t max_frames,
    int32_t target_fps,
    int32_t max_duration_ms,
    DmDecodedMedia *out_media
) {
    uint32_t num_frames = 0;
    uint32_t num_plays = 0;
    bool has_actl = read_apng_actl(file_path, &num_frames, &num_plays);
    if ((has_actl && num_frames > 1) && max_frames != 1) {
        if (decode_ffmpeg_stream(file_path, DM_MEDIA_APNG, max_dim, max_frames, target_fps, max_duration_ms, (int32_t)num_plays, false, out_media)) {
            if (out_media->frame_count > 1) {
                return true;
            }
            dm_decoded_media_free(out_media);
        }
        return false;
    }
    if (!decode_png_file(file_path, max_dim, out_media)) {
        return false;
    }
    if (has_actl && num_frames > 1) {
        out_media->kind = DM_MEDIA_APNG;
        out_media->is_animated = false;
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
        case DM_MEDIA_APNG:
            return decode_apng_or_png(file_path, max_dim, max_frames, 0, 0, out_media);
        case DM_MEDIA_WEBP:
            return decode_webp_file(file_path, max_dim, max_frames, 0, 0, out_media);
        case DM_MEDIA_GIF:
            return decode_gif_file(file_path, max_dim, max_frames, 0, 0, out_media);
        case DM_MEDIA_JPEG:
        case DM_MEDIA_BMP:
        case DM_MEDIA_TIFF:
            return decode_ffmpeg_stream(file_path, kind, max_dim, 1, 0, 0, -1, false, out_media);
        case DM_MEDIA_VIDEO:
            return decode_ffmpeg_stream(file_path, DM_MEDIA_VIDEO, max_dim, max_frames, 0, 0, -1, false, out_media);
        default:
            return false;
    }
}

bool dm_decode_gallery_preview(
    const char *file_path,
    int32_t max_dim,
    int32_t target_fps,
    int32_t max_duration_ms,
    DmDecodedMedia *out_media
) {
    if (!file_path || !*file_path || !out_media) {
        return false;
    }
    memset(out_media, 0, sizeof(*out_media));
    int32_t clamped_max_ms = max_duration_ms > 0 ? max_duration_ms : DM_GALLERY_PREVIEW_MAX_MS;
    if (clamped_max_ms > DM_GALLERY_PREVIEW_MAX_MS) {
        clamped_max_ms = DM_GALLERY_PREVIEW_MAX_MS;
    }
    if (max_dim <= 0) max_dim = DM_GALLERY_DEFAULT_MAX_DIM;
    if (target_fps <= 0) target_fps = DM_GALLERY_DEFAULT_FPS;

    DmMediaKind kind = dm_detect_media_kind(file_path);
    switch (kind) {
        case DM_MEDIA_PNG:
        case DM_MEDIA_APNG:
            return decode_apng_or_png(file_path, max_dim, DM_MAX_ANIM_FRAMES, target_fps, clamped_max_ms, out_media);
        case DM_MEDIA_WEBP:
            return decode_webp_file(file_path, max_dim, DM_MAX_ANIM_FRAMES, target_fps, clamped_max_ms, out_media);
        case DM_MEDIA_GIF:
            return decode_gif_file(file_path, max_dim, DM_MAX_ANIM_FRAMES, target_fps, clamped_max_ms, out_media);
        case DM_MEDIA_JPEG:
        case DM_MEDIA_BMP:
        case DM_MEDIA_TIFF:
            return decode_ffmpeg_stream(file_path, kind, max_dim, 1, 0, 0, -1, false, out_media);
        case DM_MEDIA_VIDEO:
            return decode_ffmpeg_stream(file_path, DM_MEDIA_VIDEO, max_dim, 160, target_fps, clamped_max_ms, -1, false, out_media);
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

bool dm_decode_still_preview(const char *file_path, int32_t max_dim, DmDecodedMedia *out_media) {
    if (!file_path || !*file_path || !out_media) {
        return false;
    }
    memset(out_media, 0, sizeof(*out_media));
    int32_t cap_dim = max_dim > 0 ? max_dim : DM_SELECTED_STILL_DEFAULT_DIM;
    if (cap_dim < 256) cap_dim = 256;
    if (cap_dim > DM_SELECTED_STILL_MAX_DIM) cap_dim = DM_SELECTED_STILL_MAX_DIM;

    DmMediaKind kind = dm_detect_media_kind(file_path);
    switch (kind) {
        case DM_MEDIA_PNG:
            return decode_png_file(file_path, cap_dim, out_media);
        case DM_MEDIA_JPEG:
        case DM_MEDIA_BMP:
        case DM_MEDIA_TIFF:
            return decode_ffmpeg_stream(file_path, kind, cap_dim, 1, 0, 0, -1, true, out_media);
        default:
            return false;
    }
}

static float audio_frame_peak_norm(const AVFrame *frm, int channels) {
    if (!frm || frm->nb_samples <= 0 || channels <= 0) {
        return 0.0f;
    }
    enum AVSampleFormat base_fmt = av_get_packed_sample_fmt((enum AVSampleFormat)frm->format);
    int is_planar = av_sample_fmt_is_planar((enum AVSampleFormat)frm->format);
    int n_planes = is_planar ? channels : 1;
    int stride_samples = is_planar ? 1 : channels;
    int total_in_plane = frm->nb_samples * stride_samples;
    int step = total_in_plane > 256 ? (total_in_plane / 256) : 1;
    float peak = 0.0f;

    for (int p = 0; p < n_planes; ++p) {
        const uint8_t *buf = frm->data[p];
        if (!buf) continue;
        for (int i = 0; i < total_in_plane; i += step) {
            float v = 0.0f;
            switch (base_fmt) {
                case AV_SAMPLE_FMT_U8: {
                    int s = (int)buf[i] - 128;
                    v = fabsf((float)s / 128.0f);
                    break;
                }
                case AV_SAMPLE_FMT_S16: {
                    const int16_t *sp = (const int16_t *)buf;
                    v = fabsf((float)sp[i] / 32768.0f);
                    break;
                }
                case AV_SAMPLE_FMT_S32: {
                    const int32_t *sp = (const int32_t *)buf;
                    v = (float)(fabs((double)sp[i]) / 2147483648.0);
                    break;
                }
                case AV_SAMPLE_FMT_FLT: {
                    const float *sp = (const float *)buf;
                    v = fabsf(sp[i]);
                    break;
                }
                case AV_SAMPLE_FMT_DBL: {
                    const double *sp = (const double *)buf;
                    v = (float)fabs(sp[i]);
                    break;
                }
                default:
                    break;
            }
            if (v > 1.0f) v = 1.0f;
            if (v > peak) peak = v;
        }
    }
    return peak;
}

bool dm_decode_audio_waveform(const char *file_path, DmAudioWaveform *out_wave) {
    if (!file_path || !*file_path || !out_wave) {
        return false;
    }
    memset(out_wave, 0, sizeof(*out_wave));

    AVFormatContext *fmt = NULL;
    if (avformat_open_input(&fmt, file_path, NULL, NULL) < 0) {
        return false;
    }
    if (avformat_find_stream_info(fmt, NULL) < 0) {
        avformat_close_input(&fmt);
        return false;
    }

    const AVCodec *codec = NULL;
    int stream_idx = av_find_best_stream(fmt, AVMEDIA_TYPE_AUDIO, -1, -1, &codec, 0);
    if (stream_idx < 0 || !codec) {
        avformat_close_input(&fmt);
        return false;
    }

    for (unsigned i = 0; i < fmt->nb_streams; ++i) {
        if ((int)i != stream_idx) {
            fmt->streams[i]->discard = AVDISCARD_ALL;
        }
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

#if LIBAVUTIL_VERSION_MAJOR >= 58
    int channels = ctx->ch_layout.nb_channels;
#else
    int channels = ctx->channels;
#endif
    if (channels <= 0) channels = 1;
    int32_t sample_rate = ctx->sample_rate > 0 ? ctx->sample_rate : 44100;

    enum { DM_WAVE_CHUNK_CAP = 2048 };
    float *chunk_peaks = (float *)calloc(DM_WAVE_CHUNK_CAP, sizeof(float));
    AVPacket *pkt = av_packet_alloc();
    AVFrame *frm = av_frame_alloc();
    if (!chunk_peaks || !pkt || !frm) {
        free(chunk_peaks);
        av_packet_free(&pkt);
        av_frame_free(&frm);
        avcodec_free_context(&ctx);
        avformat_close_input(&fmt);
        return false;
    }

    size_t chunk_count = 0;
    size_t packets_read = 0;
    int64_t total_samples = 0;
    float accum_peak = 0.0f;
    size_t accum_frames = 0;
    const size_t max_packets = 4096;

    for (int pass = 0; pass < 2; ++pass) {
        while (packets_read < max_packets) {
            int rr = (pass == 0) ? av_read_frame(fmt, pkt) : AVERROR_EOF;
            if (pass == 0 && rr < 0) {
                break;
            }
            if (pass == 0) {
                if (pkt->stream_index != stream_idx) {
                    av_packet_unref(pkt);
                    continue;
                }
                ++packets_read;
            }
            int s_rc = avcodec_send_packet(ctx, (pass == 0) ? pkt : NULL);
            if (pass == 0) {
                av_packet_unref(pkt);
            }
            if (s_rc < 0 && pass == 1) {
                break;
            }
            while (avcodec_receive_frame(ctx, frm) >= 0) {
                total_samples += frm->nb_samples;
                float p = audio_frame_peak_norm(frm, channels);
                if (p > accum_peak) accum_peak = p;
                ++accum_frames;
                if (chunk_count < DM_WAVE_CHUNK_CAP) {
                    chunk_peaks[chunk_count++] = p;
                } else {
                    size_t slot = chunk_count % DM_WAVE_CHUNK_CAP;
                    if (p > chunk_peaks[slot]) chunk_peaks[slot] = p;
                    ++chunk_count;
                }
            }
            if (pass == 1) {
                break;
            }
        }
    }

    size_t used_chunks = chunk_count < DM_WAVE_CHUNK_CAP ? chunk_count : DM_WAVE_CHUNK_CAP;
    float global_max = 0.001f;
    for (size_t i = 0; i < used_chunks; ++i) {
        if (chunk_peaks[i] > global_max) {
            global_max = chunk_peaks[i];
        }
    }

    if (used_chunks > 0) {
        for (size_t b = 0; b < DM_AUDIO_WAVEFORM_BINS; ++b) {
            size_t start = (b * used_chunks) / DM_AUDIO_WAVEFORM_BINS;
            size_t end = ((b + 1u) * used_chunks) / DM_AUDIO_WAVEFORM_BINS;
            if (end <= start) end = start + 1u;
            if (end > used_chunks) end = used_chunks;
            float bin_peak = 0.0f;
            for (size_t j = start; j < end; ++j) {
                if (chunk_peaks[j] > bin_peak) bin_peak = chunk_peaks[j];
            }
            float norm = (accum_peak > 0.002f) ? (bin_peak / global_max) : 0.0f;
            if (norm > 1.0f) norm = 1.0f;
            int val = (int)(norm * 239.0f) + 16;
            if (accum_peak <= 0.002f) val = 12;
            if (val > 255) val = 255;
            out_wave->peaks[b] = (uint8_t)val;
        }
    }

    int64_t calc_dur_ms = (total_samples > 0 && sample_rate > 0)
        ? (total_samples * 1000LL) / (int64_t)sample_rate
        : 0;
    out_wave->duration_ms = (fmt->duration > 0) ? (fmt->duration / 1000) : calc_dur_ms;
    out_wave->sample_rate = sample_rate;
    out_wave->channels = channels;
    dm_copy_str(out_wave->codec_label, sizeof(out_wave->codec_label), codec->name ? codec->name : "audio");
    out_wave->valid = (used_chunks > 0 || accum_frames > 0);

    free(chunk_peaks);
    av_packet_free(&pkt);
    av_frame_free(&frm);
    avcodec_free_context(&ctx);
    avformat_close_input(&fmt);
    return out_wave->valid;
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

void dm_decoder_format_versions(char *out_buf, size_t out_cap) {
    if (!out_buf || out_cap == 0) return;
    unsigned avc = avcodec_version();
    unsigned avf = avformat_version();
    int wv = WebPGetDecoderVersion();
    png_uint_32 pv = png_access_version_number();
    snprintf(
        out_buf,
        out_cap,
        "libavcodec %u.%u.%u  |  libavformat %u.%u.%u  |  libwebp %d.%d.%d  |  giflib %d.%d  |  libpng %lu.%lu.%lu  |  sqlite %s",
        (avc >> 16) & 0xFFu, (avc >> 8) & 0xFFu, avc & 0xFFu,
        (avf >> 16) & 0xFFu, (avf >> 8) & 0xFFu, avf & 0xFFu,
        (wv >> 16) & 0xFF, (wv >> 8) & 0xFF, wv & 0xFF,
        GIFLIB_MAJOR, GIFLIB_MINOR,
        (unsigned long)(pv / 10000), (unsigned long)((pv / 100) % 100), (unsigned long)(pv % 100),
        sqlite3_libversion()
    );
}
