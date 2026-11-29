#include "dm_decoder.h"
#include "dm_paths.h"

#include <gif_lib.h>
#include <libavcodec/avcodec.h>
#include <png.h>
#include <webp/decode.h>

#include <stdio.h>
#include <stdlib.h>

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

int main(void) {
    DM_CHECK(avcodec_version() != 0);
    DM_CHECK(WebPGetDecoderVersion() != 0);
    DM_CHECK(png_access_version_number() != 0);
    DM_CHECK(GIFLIB_MAJOR >= 5);

    char tmp_png[DM_MAX_PATH];
#ifdef _WIN32
    char tmp_dir[DM_MAX_PATH];
    GetTempPathA(sizeof(tmp_dir), tmp_dir);
    snprintf(tmp_png, sizeof(tmp_png), "%sdm_smoke_%lu.png", tmp_dir, (unsigned long)GetCurrentProcessId());
#else
    snprintf(tmp_png, sizeof(tmp_png), "/tmp/dm_smoke.png");
#endif

    DM_CHECK(write_test_png(tmp_png));

    DmDecodedMedia media;
    DM_CHECK(dm_decode_media_file(tmp_png, 256, 1, &media));
    DM_CHECK(media.kind == DM_MEDIA_PNG);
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
    printf("test_decoder_smoke: PASSED\n");
    return 0;
}
