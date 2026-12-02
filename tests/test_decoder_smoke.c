#include "dm_decoder.h"
#include "dm_model_thumb.h"
#include "dm_paths.h"
#include "dm_resampler.h"
#include "dm_seq_export.h"
#include "dm_video_cache.h"

#include <gif_lib.h>
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <png.h>
#include <webp/decode.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

#define DM_CHECK(cond)                                                          \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "CHECK FAILED (%s:%d): %s\n", __FILE__, __LINE__,   \
                    #cond);                                                     \
            return 1;                                                           \
        }                                                                       \
    } while (0)

static void make_tmp(const char *name, char *out, size_t cap) {
#ifdef _WIN32
    char tmp[DM_MAX_PATH];
    GetTempPathA(sizeof(tmp), tmp);
    snprintf(out, cap, "%sdm_smoke_%lu_%s", tmp, (unsigned long)GetCurrentProcessId(), name);
#else
    snprintf(out, cap, "/tmp/dm_smoke_%s", name);
#endif
}

static bool write_test_png(const char *path) {
    FILE *fp = fopen(path, "wb");
    if (!fp) return false;
    png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (!png) {
        fclose(fp);
        return false;
    }
    png_infop info = png_create_info_struct(png);
    if (!info) {
        png_destroy_write_struct(&png, NULL);
        fclose(fp);
        return false;
    }
    if (setjmp(png_jmpbuf(png))) {
        png_destroy_write_struct(&png, &info);
        fclose(fp);
        return false;
    }
    png_init_io(png, fp);
    png_set_IHDR(png, info, 4, 4, 8, PNG_COLOR_TYPE_RGBA, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png, info);

    uint8_t row[4 * 4] = {
        255, 0, 0, 255,
        0, 255, 0, 255,
        0, 0, 255, 255,
        255, 255, 255, 255
    };
    for (int y = 0; y < 4; ++y) {
        png_write_row(png, row);
    }
    png_write_end(png, NULL);
    png_destroy_write_struct(&png, &info);
    fclose(fp);
    return true;
}

/* Pure C17 CRC32 + stored-deflate APNG generator (2 frames, 2x2 RGBA) */
static void put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)((v >> 24) & 0xFFu);
    p[1] = (uint8_t)((v >> 16) & 0xFFu);
    p[2] = (uint8_t)((v >> 8) & 0xFFu);
    p[3] = (uint8_t)(v & 0xFFu);
}

static void put_be16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)((v >> 8) & 0xFFu);
    p[1] = (uint8_t)(v & 0xFFu);
}

static uint32_t crc32_bytes(const uint8_t *buf, size_t len) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        c ^= buf[i];
        for (int k = 0; k < 8; ++k) {
            c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        }
    }
    return c ^ 0xFFFFFFFFu;
}

static uint32_t adler32_bytes(const uint8_t *buf, size_t len) {
    uint32_t a = 1u, b = 0u;
    for (size_t i = 0; i < len; ++i) {
        a = (a + buf[i]) % 65521u;
        b = (b + a) % 65521u;
    }
    return (b << 16) | a;
}

static void write_png_chunk(FILE *fp, const char type[4], const uint8_t *data, uint32_t len) {
    uint8_t hdr[8];
    put_be32(hdr, len);
    memcpy(hdr + 4, type, 4);
    fwrite(hdr, 1, 8, fp);
    if (len > 0 && data) fwrite(data, 1, len, fp);

    uint8_t *crc_buf = (uint8_t *)malloc(4u + len);
    if (!crc_buf) return;
    memcpy(crc_buf, type, 4);
    if (len > 0 && data) memcpy(crc_buf + 4, data, len);
    uint32_t crc = crc32_bytes(crc_buf, 4u + len);
    free(crc_buf);

    uint8_t crc_be[4];
    put_be32(crc_be, crc);
    fwrite(crc_be, 1, 4, fp);
}

static void build_zlib_rgba_2x2(uint8_t r, uint8_t g, uint8_t b, uint8_t a, uint8_t out_z[29], size_t *out_len) {
    /* 2 rows * (1 filter byte + 2 * 4 RGBA bytes) = 18 raw bytes */
    uint8_t raw[18];
    for (int row = 0; row < 2; ++row) {
        uint8_t *rp = raw + row * 9;
        rp[0] = 0; /* Filter None */
        rp[1] = r; rp[2] = g; rp[3] = b; rp[4] = a;
        rp[5] = r; rp[6] = g; rp[7] = b; rp[8] = a;
    }
    out_z[0] = 0x78; /* CMF */
    out_z[1] = 0x01; /* FLG */
    out_z[2] = 0x01; /* BFINAL=1, BTYPE=00 (stored) */
    out_z[3] = 18; out_z[4] = 0;           /* LEN little endian */
    out_z[5] = (uint8_t)~18; out_z[6] = 0xFF; /* NLEN */
    memcpy(out_z + 7, raw, 18);
    put_be32(out_z + 25, adler32_bytes(raw, 18));
    *out_len = 29;
}

static bool write_test_apng(const char *path) {
    FILE *fp = fopen(path, "wb");
    if (!fp) return false;
    static const uint8_t kSig[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
    fwrite(kSig, 1, 8, fp);

    uint8_t ihdr[13] = { 0 };
    put_be32(ihdr, 2);
    put_be32(ihdr + 4, 2);
    ihdr[8] = 8; /* bit depth */
    ihdr[9] = 6; /* RGBA */
    write_png_chunk(fp, "IHDR", ihdr, 13);

    uint8_t actl[8];
    put_be32(actl, 2);     /* num_frames */
    put_be32(actl + 4, 0); /* num_plays = infinite */
    write_png_chunk(fp, "acTL", actl, 8);

    uint8_t fctl0[26] = { 0 };
    put_be32(fctl0, 0);      /* seq */
    put_be32(fctl0 + 4, 2);  /* w */
    put_be32(fctl0 + 8, 2);  /* h */
    put_be16(fctl0 + 20, 1); /* delay_num */
    put_be16(fctl0 + 22, 10);/* delay_den (100ms) */
    write_png_chunk(fp, "fcTL", fctl0, 26);

    uint8_t z0[29];
    size_t z0_len = 0;
    build_zlib_rgba_2x2(255, 0, 0, 255, z0, &z0_len);
    write_png_chunk(fp, "IDAT", z0, (uint32_t)z0_len);

    uint8_t fctl1[26] = { 0 };
    put_be32(fctl1, 1);      /* seq */
    put_be32(fctl1 + 4, 2);
    put_be32(fctl1 + 8, 2);
    put_be16(fctl1 + 20, 1);
    put_be16(fctl1 + 22, 10);
    write_png_chunk(fp, "fcTL", fctl1, 26);

    uint8_t fdat[33];
    put_be32(fdat, 2); /* seq */
    size_t z1_len = 0;
    build_zlib_rgba_2x2(0, 255, 0, 255, fdat + 4, &z1_len);
    write_png_chunk(fp, "fdAT", fdat, (uint32_t)(4 + z1_len));

    write_png_chunk(fp, "IEND", NULL, 0);
    fclose(fp);
    return true;
}

static bool write_test_gif_frames(const char *path, int frame_count) {
    int err = 0;
    GifFileType *gif = EGifOpenFileName(path, false, &err);
    if (!gif) return false;

    static const GifColorType kColors[4] = {
        { 255, 0, 0 },
        { 0, 255, 0 },
        { 0, 0, 255 },
        { 255, 255, 255 }
    };
    ColorMapObject *cmap = GifMakeMapObject(4, kColors);
    if (!cmap) {
        EGifCloseFile(gif, &err);
        return false;
    }

    bool ok = (EGifPutScreenDesc(gif, 2, 2, 2, 0, cmap) == GIF_OK);
    GifFreeMapObject(cmap);
    if (!ok) {
        EGifCloseFile(gif, &err);
        return false;
    }

    if (frame_count > 1) {
        static const unsigned char kLoopSub[3] = { 0x01, 0x00, 0x00 };
        if (EGifPutExtensionLeader(gif, APPLICATION_EXT_FUNC_CODE) != GIF_OK ||
            EGifPutExtensionBlock(gif, 11, "NETSCAPE2.0") != GIF_OK ||
            EGifPutExtensionBlock(gif, 3, kLoopSub) != GIF_OK ||
            EGifPutExtensionTrailer(gif) != GIF_OK) {
            EGifCloseFile(gif, &err);
            return false;
        }
    }

    for (int f = 0; f < frame_count; ++f) {
        GraphicsControlBlock gcb;
        memset(&gcb, 0, sizeof(gcb));
        gcb.DisposalMode = DISPOSE_DO_NOT;
        gcb.DelayTime = 10;
        gcb.TransparentColor = NO_TRANSPARENT_COLOR;
        unsigned char gce_bytes[4];
        EGifGCBToExtension(&gcb, gce_bytes);

        GifPixelType row0[2] = { (GifPixelType)(f % 4), (GifPixelType)(f % 4) };
        GifPixelType row1[2] = { (GifPixelType)(f % 4), (GifPixelType)(f % 4) };
        if (EGifPutExtension(gif, GRAPHICS_EXT_FUNC_CODE, 4, gce_bytes) != GIF_OK ||
            EGifPutImageDesc(gif, 0, 0, 2, 2, false, NULL) != GIF_OK ||
            EGifPutLine(gif, row0, 2) != GIF_OK ||
            EGifPutLine(gif, row1, 2) != GIF_OK) {
            EGifCloseFile(gif, &err);
            return false;
        }
    }

    return EGifCloseFile(gif, &err) == GIF_OK;
}

static bool write_bad_apng_truncated(const char *path) {
    FILE *fp = fopen(path, "wb");
    if (!fp) return false;
    static const uint8_t kSig[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
    fwrite(kSig, 1, 8, fp);

    uint8_t ihdr[13] = { 0 };
    put_be32(ihdr, 2);
    put_be32(ihdr + 4, 2);
    ihdr[8] = 8;
    ihdr[9] = 6;
    write_png_chunk(fp, "IHDR", ihdr, 13);

    uint8_t actl[8];
    put_be32(actl, 2);
    put_be32(actl + 4, 0);
    write_png_chunk(fp, "acTL", actl, 8);

    uint8_t fctl0[26] = { 0 };
    put_be32(fctl0, 0);
    put_be32(fctl0 + 4, 2);
    put_be32(fctl0 + 8, 2);
    put_be16(fctl0 + 20, 1);
    put_be16(fctl0 + 22, 10);
    write_png_chunk(fp, "fcTL", fctl0, 26);

    uint8_t z0[29];
    size_t z0_len = 0;
    build_zlib_rgba_2x2(255, 0, 0, 255, z0, &z0_len);
    write_png_chunk(fp, "IDAT", z0, (uint32_t)z0_len);

    /* Missing second frame fdAT + malformed truncated trailing bytes */
    static const uint8_t junk[8] = { 0x00, 0x00, 0x00, 0x40, 'f', 'd', 'A', 'T' };
    fwrite(junk, 1, sizeof(junk), fp);
    fclose(fp);
    return true;
}

static bool write_test_bmp_2x2(const char *path) {
    /* 2x2 bottom-up 24-bit BGR BMP: row pitch padded to 8 bytes */
    uint8_t bmp[14 + 40 + 16];
    memset(bmp, 0, sizeof(bmp));
    bmp[0] = 'B'; bmp[1] = 'M';
    bmp[2] = sizeof(bmp);
    bmp[10] = 54; /* pixel offset */
    bmp[14] = 40; /* BITMAPINFOHEADER */
    bmp[18] = 2;  /* width = 2 */
    bmp[22] = 2;  /* height = 2 */
    bmp[26] = 1;  /* planes */
    bmp[28] = 24; /* bpp */
    /* Row 0 (bottom): Blue (255,0,0), Green (0,255,0) */
    bmp[54] = 255; bmp[55] = 0;   bmp[56] = 0;
    bmp[57] = 0;   bmp[58] = 255; bmp[59] = 0;
    /* Row 1 (top): Red (0,0,255), White (255,255,255) */
    bmp[62] = 0;   bmp[63] = 0;   bmp[64] = 255;
    bmp[65] = 255; bmp[66] = 255; bmp[67] = 255;

    FILE *fp = fopen(path, "wb");
    if (!fp) return false;
    fwrite(bmp, 1, sizeof(bmp), fp);
    fclose(fp);
    return true;
}

static const uint8_t kTestJpg[226] = {
    0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 0x4A, 0x46, 0x49, 0x46, 0x00, 0x01, 0x02, 0x00, 0x00, 0x01,
    0x00, 0x01, 0x00, 0x00, 0xFF, 0xFE, 0x00, 0x11, 0x4C, 0x61, 0x76, 0x63, 0x35, 0x38, 0x2E, 0x31,
    0x33, 0x34, 0x2E, 0x31, 0x30, 0x30, 0x00, 0xFF, 0xDB, 0x00, 0x43, 0x00, 0x08, 0x04, 0x04, 0x04,
    0x04, 0x04, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06,
    0x06, 0x06, 0x06, 0x06, 0x06, 0x07, 0x07, 0x07, 0x08, 0x08, 0x08, 0x07, 0x07, 0x07, 0x06, 0x06,
    0x07, 0x07, 0x08, 0x08, 0x08, 0x08, 0x09, 0x09, 0x09, 0x08, 0x08, 0x08, 0x08, 0x09, 0x09, 0x0A,
    0x0A, 0x0A, 0x0C, 0x0C, 0x0B, 0x0B, 0x0E, 0x0E, 0x0E, 0x11, 0x11, 0x14, 0xFF, 0xC4, 0x00, 0x4C,
    0x00, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x06, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x06, 0x07, 0x10, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xC0, 0x00, 0x11, 0x08, 0x00,
    0x04, 0x00, 0x04, 0x03, 0x01, 0x22, 0x00, 0x02, 0x11, 0x00, 0x03, 0x11, 0x00, 0xFF, 0xDA, 0x00,
    0x0C, 0x03, 0x01, 0x00, 0x02, 0x11, 0x03, 0x11, 0x00, 0x3F, 0x00, 0x8B, 0x00, 0x51, 0x7F, 0x7F,
    0xFF, 0xD9
};

static const uint8_t kTestTif[231] = {
    0x49, 0x49, 0x2A, 0x00, 0x39, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE, 0x00, 0x00, 0xFE, 0x00, 0x00,
    0xFE, 0x00, 0x00, 0xFE, 0x08, 0x00, 0x08, 0x00, 0x08, 0x00, 0x48, 0x00, 0x00, 0x00, 0x01, 0x00,
    0x00, 0x00, 0x48, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x4C, 0x61, 0x76, 0x63, 0x35, 0x38,
    0x2E, 0x31, 0x33, 0x34, 0x2E, 0x31, 0x30, 0x30, 0x00, 0x0E, 0x00, 0xFE, 0x00, 0x04, 0x00, 0x01,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x04, 0x00, 0x01, 0x00, 0x00, 0x00, 0x02,
    0x00, 0x00, 0x00, 0x01, 0x01, 0x04, 0x00, 0x01, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02,
    0x01, 0x03, 0x00, 0x03, 0x00, 0x00, 0x00, 0x14, 0x00, 0x00, 0x00, 0x03, 0x01, 0x03, 0x00, 0x01,
    0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x06, 0x01, 0x03, 0x00, 0x01, 0x00, 0x00, 0x00, 0x02,
    0x00, 0x00, 0x00, 0x11, 0x01, 0x04, 0x00, 0x01, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x15,
    0x01, 0x03, 0x00, 0x01, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x16, 0x01, 0x04, 0x00, 0x01,
    0x00, 0x00, 0x00, 0x92, 0x04, 0x00, 0x00, 0x17, 0x01, 0x04, 0x00, 0x01, 0x00, 0x00, 0x00, 0x0C,
    0x00, 0x00, 0x00, 0x1A, 0x01, 0x05, 0x00, 0x01, 0x00, 0x00, 0x00, 0x1A, 0x00, 0x00, 0x00, 0x1B,
    0x01, 0x05, 0x00, 0x01, 0x00, 0x00, 0x00, 0x22, 0x00, 0x00, 0x00, 0x28, 0x01, 0x03, 0x00, 0x01,
    0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x31, 0x01, 0x02, 0x00, 0x0F, 0x00, 0x00, 0x00, 0x2A,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

static bool write_bytes_file(const char *path, const uint8_t *buf, size_t len) {
    FILE *fp = fopen(path, "wb");
    if (!fp) return false;
    bool ok = (fwrite(buf, 1, len, fp) == len);
    fclose(fp);
    return ok;
}

static void put_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void put_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static bool write_test_wav_pcm(const char *path) {
    /* 16 kHz mono 16-bit PCM, 8000 samples (500 ms) with varying envelope */
    const uint32_t sr = 16000;
    const uint32_t nsamples = 8000;
    const uint32_t data_bytes = nsamples * 2u;
    uint8_t hdr[44];
    memcpy(hdr, "RIFF", 4);
    put_le32(hdr + 4, 36u + data_bytes);
    memcpy(hdr + 8, "WAVE", 4);
    memcpy(hdr + 12, "fmt ", 4);
    put_le32(hdr + 16, 16u);
    put_le16(hdr + 20, 1u); /* PCM */
    put_le16(hdr + 22, 1u); /* mono */
    put_le32(hdr + 24, sr);
    put_le32(hdr + 28, sr * 2u);
    put_le16(hdr + 32, 2u);
    put_le16(hdr + 34, 16u);
    memcpy(hdr + 36, "data", 4);
    put_le32(hdr + 40, data_bytes);

    FILE *fp = fopen(path, "wb");
    if (!fp) return false;
    fwrite(hdr, 1, sizeof(hdr), fp);
    for (uint32_t i = 0; i < nsamples; ++i) {
        int32_t amp = (i < 4000u) ? 24000 : 4000;
        int16_t s = ((i % 32u) < 16u) ? (int16_t)amp : (int16_t)(-amp);
        uint8_t le[2];
        put_le16(le, (uint16_t)s);
        fwrite(le, 1, 2, fp);
    }
    fclose(fp);
    return true;
}

int main(void) {
    DM_CHECK(avcodec_version() != 0);
    DM_CHECK(WebPGetDecoderVersion() != 0);
    DM_CHECK(png_access_version_number() != 0);
    DM_CHECK(GIFLIB_MAJOR >= 5);

    const AVInputFormat *apng_demuxer = av_find_input_format("apng");
    const AVCodec *apng_decoder = avcodec_find_decoder(AV_CODEC_ID_APNG);
    fprintf(stderr, "FFmpeg APNG support: demuxer=%s decoder=%s\n",
            apng_demuxer ? apng_demuxer->name : "MISSING",
            apng_decoder ? apng_decoder->name : "MISSING");
    DM_CHECK(apng_demuxer != NULL);
    DM_CHECK(apng_decoder != NULL);

    char vers[512];
    dm_decoder_format_versions(vers, sizeof(vers));
    DM_CHECK(strstr(vers, "libavcodec") != NULL);

    /* 1. Still PNG decode + 1-frame thumbnail */
    char tmp_png[DM_MAX_PATH];
    make_tmp("still.png", tmp_png, sizeof(tmp_png));
    DM_CHECK(write_test_png(tmp_png));

    DmDecodedMedia media;
    DM_CHECK(dm_decode_media_file(tmp_png, 256, 1, &media));
    DM_CHECK(media.kind == DM_MEDIA_PNG);
    DM_CHECK(!media.is_animated);
    DM_CHECK(media.source_width == 4 && media.source_height == 4);
    DM_CHECK(media.frame_count == 1);
    DM_CHECK(media.frames[0].bgra != NULL);
    dm_decoded_media_free(&media);

    uint8_t *thumb = NULL;
    int32_t tw = 0, th = 0;
    DM_CHECK(dm_decode_thumbnail(tmp_png, 64, &thumb, &tw, &th));
    DM_CHECK(thumb != NULL && tw == 4 && th == 4);
    free(thumb);

    DM_CHECK(dm_decode_still_preview(tmp_png, DM_SELECTED_STILL_DEFAULT_DIM, &media));
    DM_CHECK(media.kind == DM_MEDIA_PNG && media.frame_count == 1 && !media.is_animated);
    dm_decoded_media_free(&media);
    remove(tmp_png);

    /* 2. Multi-frame APNG decode + FFmpeg diagnostic check + gallery preview + 1-frame poster */
    char tmp_apng[DM_MAX_PATH];
    make_tmp("anim.apng", tmp_apng, sizeof(tmp_apng));
    DM_CHECK(write_test_apng(tmp_apng));
    DM_CHECK(dm_probe_png_is_apng(tmp_apng));

    DmDecoderDiag diag;
    bool diag_ok = dm_decoder_diagnose_ffmpeg(tmp_apng, &diag);
    fprintf(stderr,
            "APNG diag: diag_ok=%d actl=%d frames=%u plays=%u open=%d info=%d dec=%d(%s) copen=%d pkt=%d frm=%d fmt=%s scodec=%s count=%zu pts=[%lld,%lld] err=%s\n",
            diag_ok ? 1 : 0,
            diag.actl_found ? 1 : 0,
            (unsigned)diag.actl_num_frames,
            (unsigned)diag.actl_num_plays,
            diag.open_ok ? 1 : 0,
            diag.stream_info_ok ? 1 : 0,
            diag.decoder_found ? 1 : 0,
            diag.decoder_name,
            diag.codec_open_ok ? 1 : 0,
            diag.packet_read_ok ? 1 : 0,
            diag.frame_receive_ok ? 1 : 0,
            diag.input_format,
            diag.stream_codec_name,
            diag.decoded_frames,
            (long long)diag.first_pts_ms,
            (long long)diag.second_pts_ms,
            diag.last_error);
    DM_CHECK(diag_ok);
    DM_CHECK(diag.decoded_frames == 2);

    DM_CHECK(dm_decode_gallery_preview(tmp_apng, 320, 15, 5000, &media));
    fprintf(stderr, "APNG gallery result: kind=%d frame_count=%zu is_animated=%d loop=%d codec=%s\n",
            (int)media.kind, media.frame_count, media.is_animated ? 1 : 0, media.loop_count, media.codec_label);
    DM_CHECK(media.kind == DM_MEDIA_APNG);
    DM_CHECK(media.is_animated);
    DM_CHECK(media.frame_count == 2);
    DM_CHECK(media.loop_count == 0);
    DM_CHECK(media.frames[0].delay_ms > 0);
    DM_CHECK(media.frames[1].pts_ms > media.frames[0].pts_ms);
    /* Frame 0 is red (B=0,G=0,R=255), frame 1 is green (B=0,G=255,R=0) in BGRA */
    DM_CHECK(media.frames[0].bgra[2] == 255 && media.frames[0].bgra[1] == 0);
    DM_CHECK(media.frames[1].bgra[1] == 255 && media.frames[1].bgra[2] == 0);
    dm_decoded_media_free(&media);

    /* Explicit 1-frame poster request preserves still poster behavior */
    DM_CHECK(dm_decode_media_file(tmp_apng, 64, 1, &media));
    DM_CHECK(media.kind == DM_MEDIA_APNG);
    DM_CHECK(!media.is_animated);
    DM_CHECK(media.frame_count == 1);
    dm_decoded_media_free(&media);
    remove(tmp_apng);

    /* Animated APNG saved with .png extension also decodes as animated */
    char tmp_apng_png[DM_MAX_PATH];
    make_tmp("anim_in_png.png", tmp_apng_png, sizeof(tmp_apng_png));
    DM_CHECK(write_test_apng(tmp_apng_png));
    DM_CHECK(dm_probe_png_is_apng(tmp_apng_png));
    DM_CHECK(dm_decode_gallery_preview(tmp_apng_png, 320, 15, 5000, &media));
    DM_CHECK(media.kind == DM_MEDIA_APNG);
    DM_CHECK(media.is_animated);
    DM_CHECK(media.frame_count == 2);
    dm_decoded_media_free(&media);
    remove(tmp_apng_png);

    /* Truncated/malformed APNG must NOT silently report success as fake poster gallery preview */
    char tmp_bad_apng[DM_MAX_PATH];
    make_tmp("truncated.apng", tmp_bad_apng, sizeof(tmp_bad_apng));
    DM_CHECK(write_bad_apng_truncated(tmp_bad_apng));
    DM_CHECK(dm_probe_png_is_apng(tmp_bad_apng));
    DM_CHECK(!dm_decode_gallery_preview(tmp_bad_apng, 320, 15, 5000, &media));
    remove(tmp_bad_apng);

    /* 3. GIF89a decode: 2-frame animated, 1-frame still, truncated & corrupt */
    char tmp_gif[DM_MAX_PATH];
    make_tmp("anim.gif", tmp_gif, sizeof(tmp_gif));
    DM_CHECK(write_test_gif_frames(tmp_gif, 2));
    DM_CHECK(dm_decode_gallery_preview(tmp_gif, 320, 15, 5000, &media));
    DM_CHECK(media.kind == DM_MEDIA_GIF);
    DM_CHECK(media.is_animated);
    DM_CHECK(media.frame_count == 2);
    DM_CHECK(media.loop_count == 0);
    DM_CHECK(media.frames[0].delay_ms > 0);
    DM_CHECK(media.frames[0].bgra[2] == 255 && media.frames[1].bgra[1] == 255);
    dm_decoded_media_free(&media);
    remove(tmp_gif);

    char tmp_still_gif[DM_MAX_PATH];
    make_tmp("still.gif", tmp_still_gif, sizeof(tmp_still_gif));
    DM_CHECK(write_test_gif_frames(tmp_still_gif, 1));
    DM_CHECK(dm_decode_gallery_preview(tmp_still_gif, 320, 15, 5000, &media));
    DM_CHECK(media.kind == DM_MEDIA_GIF);
    DM_CHECK(!media.is_animated);
    DM_CHECK(media.frame_count == 1);
    DM_CHECK(media.loop_count == -1);
    dm_decoded_media_free(&media);

    /* Truncated GIF regression check */
    FILE *tgfp = fopen(tmp_still_gif, "rb");
    DM_CHECK(tgfp != NULL);
    uint8_t gif_buf[256];
    size_t gif_len = fread(gif_buf, 1, sizeof(gif_buf), tgfp);
    fclose(tgfp);
    remove(tmp_still_gif);
    DM_CHECK(gif_len > 20);

    char tmp_trunc_gif[DM_MAX_PATH];
    make_tmp("trunc.gif", tmp_trunc_gif, sizeof(tmp_trunc_gif));
    FILE *tgo = fopen(tmp_trunc_gif, "wb");
    DM_CHECK(tgo != NULL);
    fwrite(gif_buf, 1, gif_len / 2, tgo);
    fclose(tgo);
    DM_CHECK(!dm_decode_gallery_preview(tmp_trunc_gif, 320, 15, 5000, &media));
    remove(tmp_trunc_gif);

    char tmp_bad_gif[DM_MAX_PATH];
    make_tmp("corrupt.gif", tmp_bad_gif, sizeof(tmp_bad_gif));
    FILE *bgfp = fopen(tmp_bad_gif, "wb");
    DM_CHECK(bgfp != NULL);
    fprintf(bgfp, "GIF89a_CORRUPT_HEADER_DATA");
    fclose(bgfp);
    DM_CHECK(!dm_decode_gallery_preview(tmp_bad_gif, 320, 15, 5000, &media));
    remove(tmp_bad_gif);

    /* 4. Negative corrupt / invalid video file handling */
    char tmp_bad[DM_MAX_PATH];
    make_tmp("corrupt.mp4", tmp_bad, sizeof(tmp_bad));
    FILE *bfp = fopen(tmp_bad, "wb");
    DM_CHECK(bfp != NULL);
    fprintf(bfp, "NOT_A_REAL_VIDEO_CONTAINER");
    fclose(bfp);

    DmVideoProbeInfo vinfo;
    DM_CHECK(!dm_probe_video_file(tmp_bad, &vinfo));
    DM_CHECK(!dm_decode_gallery_preview(tmp_bad, 320, 15, 5000, &media));
    remove(tmp_bad);

    /* 5. Still image formats: BMP, JPEG, TIFF (+ negative corrupt check) */
    char tmp_bmp[DM_MAX_PATH];
    make_tmp("still.bmp", tmp_bmp, sizeof(tmp_bmp));
    DM_CHECK(write_test_bmp_2x2(tmp_bmp));
    DM_CHECK(dm_decode_media_file(tmp_bmp, 256, 1, &media));
    DM_CHECK(media.kind == DM_MEDIA_BMP);
    DM_CHECK(!media.is_animated);
    DM_CHECK(media.duration_ms == 0);
    DM_CHECK(media.source_width == 2 && media.source_height == 2);
    DM_CHECK(media.frame_count == 1);
    dm_decoded_media_free(&media);
    thumb = NULL;
    DM_CHECK(dm_decode_thumbnail(tmp_bmp, 64, &thumb, &tw, &th));
    DM_CHECK(thumb != NULL && tw == 2 && th == 2);
    free(thumb);
    remove(tmp_bmp);

    char tmp_jpg[DM_MAX_PATH];
    make_tmp("still.jpg", tmp_jpg, sizeof(tmp_jpg));
    DM_CHECK(write_bytes_file(tmp_jpg, kTestJpg, sizeof(kTestJpg)));
    DM_CHECK(dm_decode_media_file(tmp_jpg, 256, 1, &media));
    DM_CHECK(media.kind == DM_MEDIA_JPEG);
    DM_CHECK(!media.is_animated);
    DM_CHECK(media.duration_ms == 0);
    DM_CHECK(media.source_width == 4 && media.source_height == 4);
    DM_CHECK(media.frame_count == 1);
    dm_decoded_media_free(&media);
    thumb = NULL;
    DM_CHECK(dm_decode_thumbnail(tmp_jpg, 64, &thumb, &tw, &th));
    DM_CHECK(thumb != NULL && tw == 4 && th == 4);
    free(thumb);
    remove(tmp_jpg);

    char tmp_bad_jpg[DM_MAX_PATH];
    make_tmp("corrupt.jpg", tmp_bad_jpg, sizeof(tmp_bad_jpg));
    DM_CHECK(write_bytes_file(tmp_bad_jpg, (const uint8_t *)"NOT_A_JPEG", 10));
    DM_CHECK(!dm_decode_media_file(tmp_bad_jpg, 256, 1, &media));
    remove(tmp_bad_jpg);

    char tmp_tif[DM_MAX_PATH];
    make_tmp("still.tif", tmp_tif, sizeof(tmp_tif));
    DM_CHECK(write_bytes_file(tmp_tif, kTestTif, sizeof(kTestTif)));
    DM_CHECK(dm_decode_media_file(tmp_tif, 256, 1, &media));
    DM_CHECK(media.kind == DM_MEDIA_TIFF);
    DM_CHECK(!media.is_animated);
    DM_CHECK(media.duration_ms == 0);
    DM_CHECK(media.source_width == 2 && media.source_height == 2);
    DM_CHECK(media.frame_count == 1);
    DM_CHECK(media.frames[0].bgra[0] >= 240 && media.frames[0].bgra[2] <= 20); /* Blue in BGRA */
    dm_decoded_media_free(&media);
    remove(tmp_tif);

    /* 6. Audio waveform analysis (in-memory only, no raster gallery preview) */
    char tmp_wav[DM_MAX_PATH];
    make_tmp("tone.wav", tmp_wav, sizeof(tmp_wav));
    DM_CHECK(write_test_wav_pcm(tmp_wav));
    DmAudioWaveform wave;
    DM_CHECK(dm_decode_audio_waveform(tmp_wav, &wave));
    DM_CHECK(wave.valid);
    DM_CHECK(wave.sample_rate == 16000);
    DM_CHECK(wave.channels == 1);
    DM_CHECK(wave.duration_ms >= 400);
    DM_CHECK(wave.peaks[2] > wave.peaks[DM_AUDIO_WAVEFORM_BINS - 2]); /* Loud first half vs quiet second half */
    DM_CHECK(!dm_decode_gallery_preview(tmp_wav, 320, 15, 5000, &media));
    remove(tmp_wav);

    /* 7. Transparent PNG compositing over dark backdrop (no cyan/transparent bleed) */
    char tmp_alpha_png[DM_MAX_PATH];
    make_tmp("alpha_clean.png", tmp_alpha_png, sizeof(tmp_alpha_png));
    {
        FILE *afp = fopen(tmp_alpha_png, "wb");
        DM_CHECK(afp != NULL);
        png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
        png_infop info = png ? png_create_info_struct(png) : NULL;
        DM_CHECK(png && info);
        DM_CHECK(setjmp(png_jmpbuf(png)) == 0);
        png_init_io(png, afp);
        png_set_IHDR(png, info, 2, 2, 8, PNG_COLOR_TYPE_RGBA, PNG_INTERLACE_NONE,
                     PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
        png_write_info(png, info);
        uint8_t r0[8] = { 0, 255, 255, 0,   255, 0, 0, 255 };
        uint8_t r1[8] = { 0, 255, 0, 0,     0, 0, 255, 255 };
        png_write_row(png, r0);
        png_write_row(png, r1);
        png_write_end(png, NULL);
        png_destroy_write_struct(&png, &info);
        fclose(afp);

        DM_CHECK(dm_decode_media_file(tmp_alpha_png, 64, 1, &media));
        DM_CHECK(media.frame_count == 1);
        uint8_t *comp = dm_composite_bgra_over_rgb(media.frames[0].bgra, 2, 2, 0x1E1E1Eu);
        DM_CHECK(comp != NULL);
        /* Pure transparent pixel with cyan RGB (0,255,255,0) becomes exact backdrop (0x1E,0x1E,0x1E) */
        DM_CHECK(comp[0] == 0x1E && comp[1] == 0x1E && comp[2] == 0x1E && comp[3] == 255);
        DM_CHECK(comp[4] == 0 && comp[5] == 0 && comp[6] == 255 && comp[7] == 255);
        free(comp);
        dm_decoded_media_free(&media);
        remove(tmp_alpha_png);
    }

    /* 8. Video cache compute dims, filename & FFmpeg encoder probe */
    int32_t vcw = 0, vch = 0;
    DM_CHECK(dm_video_cache_compute_encode_dims(1920, 1080, 240, &vcw, &vch));
    DM_CHECK(vcw == 240 && vch > 0 && (vcw % 2 == 0) && (vch % 2 == 0));
    DM_CHECK(dm_video_cache_compute_encode_dims(128, 72, 240, &vcw, &vch));
    DM_CHECK(vcw == 128 && vch == 72); /* no upscale */

    char vc_name[64];
    dm_video_cache_make_filename("C:\\Videos\\take_01.mp4", 8, 240, "h264", vc_name, sizeof(vc_name));
    DM_CHECK(strstr(vc_name, ".mkv") != NULL);

    DmVideoEncoderInfo encs[8];
    size_t enc_cnt = dm_video_cache_probe_encoders(encs, 8);
    fprintf(stderr, "Video cache detected FFmpeg encoders: %zu\n", enc_cnt);

    /* 9. 3D Model Thumbnail CPU Rasterizer (OBJ + GLB) + URI containment + .xpng atomic roundtrip */
    DM_CHECK(dm_model_is_uri_safe("C:\\Models", "textures/albedo.png"));
    DM_CHECK(!dm_model_is_uri_safe("C:\\Models", "https://evil.example/a.png"));
    DM_CHECK(!dm_model_is_uri_safe("C:\\Models", "../secret.bin"));

    char tmp_obj[DM_MAX_PATH];
    make_tmp("tri.obj", tmp_obj, sizeof(tmp_obj));
    {
        FILE *ofp = fopen(tmp_obj, "wb");
        DM_CHECK(ofp != NULL);
        fprintf(ofp, "v 0.0 0.0 0.0\nv 1.0 0.0 0.0\nv 0.0 1.0 0.0\nf 1 2 3\n");
        fclose(ofp);

        uint8_t *m_bgra = NULL;
        int32_t mw = 0, mh = 0;
        char merr[256] = "";
        DM_CHECK(dm_model_parse_and_render(tmp_obj, 128, DM_MODEL_BG_DARK, &m_bgra, &mw, &mh, merr, sizeof(merr)));
        DM_CHECK(m_bgra != NULL && mw == 128 && mh == 128);

        char tmp_xpng[DM_MAX_PATH];
        make_tmp("tri.xpng", tmp_xpng, sizeof(tmp_xpng));
        int64_t xbytes = 0;
        DM_CHECK(dm_model_write_xpng_atomic(tmp_xpng, m_bgra, mw, mh, &xbytes));
        DM_CHECK(xbytes > 0);
        free(m_bgra);

        uint8_t *r_bgra = NULL;
        int32_t rw = 0, rh = 0;
        DM_CHECK(dm_model_read_png_bgra(tmp_xpng, 0, &r_bgra, &rw, &rh));
        DM_CHECK(r_bgra != NULL && rw == 128 && rh == 128);
        free(r_bgra);
        remove(tmp_xpng);
        remove(tmp_obj);
    }

    char tmp_glb[DM_MAX_PATH];
    make_tmp("tri.glb", tmp_glb, sizeof(tmp_glb));
    {
        static const char kGlbJsonRaw[] =
            "{\"asset\":{\"version\":\"2.0\"},"
            "\"scenes\":[{\"nodes\":[0]}],\"scene\":0,"
            "\"nodes\":[{\"mesh\":0}],"
            "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0}}]}],"
            "\"buffers\":[{\"byteLength\":36}],"
            "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36,\"target\":34962}],"
            "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,1,0]}]}";
        size_t jlen = strlen(kGlbJsonRaw);
        size_t jpad = (jlen + 3u) & ~3u;
        uint32_t blen = 36u;
        uint32_t total = (uint32_t)(12u + 8u + jpad + 8u + blen);
        uint8_t *glb = (uint8_t *)calloc(1, total);
        DM_CHECK(glb != NULL);
        put_le32(glb + 0, 0x46546C67u); /* magic glTF */
        put_le32(glb + 4, 2u);          /* version 2 */
        put_le32(glb + 8, total);
        put_le32(glb + 12, (uint32_t)jpad);
        put_le32(glb + 16, 0x4E4F534Au); /* JSON */
        memcpy(glb + 20, kGlbJsonRaw, jlen);
        for (size_t k = jlen; k < jpad; ++k) glb[20 + k] = ' ';

        size_t bpos = 20u + jpad;
        put_le32(glb + bpos, blen);
        put_le32(glb + bpos + 4, 0x004E4942u); /* BIN */
        float verts[9] = { 0.0f, 0.0f, 0.0f,  1.0f, 0.0f, 0.0f,  0.0f, 1.0f, 0.0f };
        memcpy(glb + bpos + 8, verts, sizeof(verts));
        DM_CHECK(write_bytes_file(tmp_glb, glb, total));
        free(glb);

        uint8_t *g_bgra = NULL;
        int32_t gw = 0, gh = 0;
        char gerr[256] = "";
        DM_CHECK(dm_model_parse_and_render(tmp_glb, 128, DM_MODEL_BG_LIGHT, &g_bgra, &gw, &gh, gerr, sizeof(gerr)));
        DM_CHECK(g_bgra != NULL && gw == 128 && gh == 128);
        free(g_bgra);
        remove(tmp_glb);
    }

    /* 10. Image Sequence to Video Planner, Natural Sort, Gap/Mixed-Size Rules & Fit Rectangles */
    DM_CHECK(dm_seq_natural_cmp("shot_2.png", "shot_10.png") < 0);
    DM_CHECK(dm_seq_natural_cmp("SHOT_10.png", "shot_2.png") > 0);

    char esc_out[256];
    DM_CHECK(dm_seq_escape_concat_path("C:\\Media\\Bob's Clips\\f_01.png", esc_out, sizeof(esc_out)));
    DM_CHECK(strstr(esc_out, "\\\\") != NULL && strstr(esc_out, "'\\''") != NULL);

    char seq_p1[DM_MAX_PATH], seq_p2[DM_MAX_PATH], seq_p4[DM_MAX_PATH];
    make_tmp("seq_0001.png", seq_p1, sizeof(seq_p1));
    make_tmp("seq_0002.png", seq_p2, sizeof(seq_p2));
    make_tmp("seq_0004.png", seq_p4, sizeof(seq_p4));
    DM_CHECK(write_test_png(seq_p1));
    DM_CHECK(write_test_png(seq_p2));
    DM_CHECK(write_test_bmp_2x2(seq_p4)); /* intentionally different 2x2 size */

    DmMediaEntry seq_entries[3];
    memset(seq_entries, 0, sizeof(seq_entries));
    dm_copy_str(seq_entries[0].file_path, sizeof(seq_entries[0].file_path), seq_p1);
    dm_path_basename(seq_p1, seq_entries[0].file_name, sizeof(seq_entries[0].file_name));
    seq_entries[0].kind = DM_MEDIA_PNG;

    dm_copy_str(seq_entries[1].file_path, sizeof(seq_entries[1].file_path), seq_p4);
    dm_path_basename(seq_p4, seq_entries[1].file_name, sizeof(seq_entries[1].file_name));
    seq_entries[1].kind = DM_MEDIA_BMP;

    dm_copy_str(seq_entries[2].file_path, sizeof(seq_entries[2].file_path), seq_p2);
    dm_path_basename(seq_p2, seq_entries[2].file_name, sizeof(seq_entries[2].file_name));
    seq_entries[2].kind = DM_MEDIA_PNG;

    size_t sel_idxs[3] = { 0, 1, 2 };
    DmSeqPlan splan;
    DM_CHECK(dm_seq_build_plan_from_selection(seq_entries, 3, sel_idxs, 3, false, &splan));
    DM_CHECK(splan.is_valid && splan.is_numbered_sequence && splan.item_count == 3);
    DM_CHECK(splan.gap_count == 1 && splan.gaps[0].start_frame == 3 && splan.gaps[0].end_frame == 3);
    DM_CHECK(dm_seq_inspect_frames(&splan));
    DM_CHECK(splan.has_mixed_sizes && splan.max_w == 4 && splan.min_w == 2);

    DmSeqExportCapabilities scaps;
    dm_seq_probe_capabilities(&scaps);
    DmSeqExportConfig scfg;
    dm_seq_default_config(&splan, &scaps, &scfg);
    char serr[256] = "";
    DM_CHECK(!dm_seq_validate_config(&splan, &scaps, &scfg, serr, sizeof(serr))); /* blocked by gap + mixed size */

    int32_t dx, dy, dw, dh, sx, sy, sw, sh;
    dm_seq_compute_fit_rect(1000, 500, 1000, 1000, DM_SEQ_FIT_CONTAIN, &dx, &dy, &dw, &dh, &sx, &sy, &sw, &sh);
    DM_CHECK(dx == 0 && dy == 250 && dw == 1000 && dh == 500);
    dm_seq_compute_fit_rect(1000, 500, 500, 500, DM_SEQ_FIT_COVER, &dx, &dy, &dw, &dh, &sx, &sy, &sw, &sh);
    DM_CHECK(dx == 0 && dy == 0 && dw == 500 && dh == 500 && sx == 250 && sw == 500 && sh == 500);

    dm_seq_plan_free(&splan);
    remove(seq_p1);
    remove(seq_p2);
    remove(seq_p4);

    printf("test_decoder_smoke: PASSED\n");
    return 0;
}
