#include "dm_decoder.h"
#include "dm_paths.h"

#include <gif_lib.h>
#include <libavcodec/avcodec.h>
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

static bool write_test_gif(const char *path) {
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

    static const unsigned char kLoopSub[3] = { 0x01, 0x00, 0x00 };
    if (EGifPutExtensionLeader(gif, APPLICATION_EXT_FUNC_CODE) != GIF_OK ||
        EGifPutExtensionBlock(gif, 11, "NETSCAPE2.0") != GIF_OK ||
        EGifPutExtensionBlock(gif, 3, kLoopSub) != GIF_OK ||
        EGifPutExtensionTrailer(gif) != GIF_OK) {
        EGifCloseFile(gif, &err);
        return false;
    }

    for (int f = 0; f < 2; ++f) {
        GraphicsControlBlock gcb;
        memset(&gcb, 0, sizeof(gcb));
        gcb.DisposalMode = DISPOSE_DO_NOT;
        gcb.DelayTime = 10;
        gcb.TransparentColor = NO_TRANSPARENT_COLOR;
        unsigned char gce_bytes[4];
        EGifGCBToExtension(&gcb, gce_bytes);

        GifPixelType row0[2] = { (GifPixelType)f, (GifPixelType)f };
        GifPixelType row1[2] = { (GifPixelType)f, (GifPixelType)f };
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

int main(void) {
    DM_CHECK(avcodec_version() != 0);
    DM_CHECK(WebPGetDecoderVersion() != 0);
    DM_CHECK(png_access_version_number() != 0);
    DM_CHECK(GIFLIB_MAJOR >= 5);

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
    remove(tmp_png);

    /* 2. Multi-frame APNG decode + gallery preview */
    char tmp_apng[DM_MAX_PATH];
    make_tmp("anim.apng", tmp_apng, sizeof(tmp_apng));
    DM_CHECK(write_test_apng(tmp_apng));
    DM_CHECK(dm_probe_png_is_apng(tmp_apng));

    DM_CHECK(dm_decode_gallery_preview(tmp_apng, 320, 15, 5000, &media));
    DM_CHECK(media.kind == DM_MEDIA_APNG);
    DM_CHECK(media.is_animated);
    DM_CHECK(media.frame_count == 2);
    DM_CHECK(media.loop_count == 0);
    dm_decoded_media_free(&media);
    remove(tmp_apng);

    /* 3. Multi-frame GIF89a decode + loop_count + gallery preview */
    char tmp_gif[DM_MAX_PATH];
    make_tmp("anim.gif", tmp_gif, sizeof(tmp_gif));
    DM_CHECK(write_test_gif(tmp_gif));
    DM_CHECK(dm_decode_gallery_preview(tmp_gif, 320, 15, 5000, &media));
    DM_CHECK(media.kind == DM_MEDIA_GIF);
    DM_CHECK(media.is_animated);
    DM_CHECK(media.frame_count == 2);
    DM_CHECK(media.loop_count == 0);
    dm_decoded_media_free(&media);
    remove(tmp_gif);

    /* 4. Negative corrupt / invalid file handling */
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

    printf("test_decoder_smoke: PASSED\n");
    return 0;
}
