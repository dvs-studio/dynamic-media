#include "dm_model_thumb.h"
#include "dm_paths.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
static unsigned long test_pid(void) { return (unsigned long)GetCurrentProcessId(); }
#else
#include <unistd.h>
static unsigned long test_pid(void) { return (unsigned long)getpid(); }
#endif

#define DM_CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "CHECK FAILED (%s:%d): %s\n", __FILE__, __LINE__, #cond); \
        return 1; \
    } \
} while (0)

static void make_path(char *out, size_t cap, const char *ext) {
    snprintf(out, cap, "dm_model_geometry_%lu.%s", test_pid(), ext);
}

static bool render_fixture(const char *path) {
    uint8_t *bgra = NULL;
    int32_t width = 0, height = 0;
    char error[256] = "";
    bool ok = dm_model_parse_and_render(
        path, 128, DM_MODEL_BG_DARK, &bgra, &width, &height, error, sizeof(error));
    if (!ok) {
        fprintf(stderr, "Model render failed for %s: %s\n", path, error);
        free(bgra);
        return false;
    }
    bool valid = bgra != NULL && width == 128 && height == 128;
    if (valid) {
        size_t pixels = (size_t)width * (size_t)height;
        size_t coloured = 0;
        for (size_t i = 0; i < pixels; ++i) {
            const uint8_t *p = bgra + i * 4u;
            if (p[0] != p[1] || p[1] != p[2]) ++coloured;
        }
        /* A visible mesh contributes rasterized pixels, even when it has no textures. */
        valid = coloured > 0;
    }
    free(bgra);
    return valid;
}

static void write_float_le(FILE *fp, float value) {
    uint32_t bits = 0;
    memcpy(&bits, &value, sizeof(bits));
    uint8_t b[4] = {
        (uint8_t)(bits & 0xffu),
        (uint8_t)((bits >> 8) & 0xffu),
        (uint8_t)((bits >> 16) & 0xffu),
        (uint8_t)((bits >> 24) & 0xffu)
    };
    fwrite(b, 1, sizeof(b), fp);
}

int main(void) {
    char ascii_stl[128], binary_stl[128], ascii_ply[128];
    make_path(ascii_stl, sizeof(ascii_stl), "stl");
    make_path(binary_stl, sizeof(binary_stl), "bin.stl");
    make_path(ascii_ply, sizeof(ascii_ply), "ply");

    DM_CHECK(dm_is_model_ext("sample.glb"));
    DM_CHECK(dm_is_model_ext("sample.FBX"));
    DM_CHECK(dm_is_model_ext("sample.stl"));
    DM_CHECK(dm_is_model_ext("sample.PLY"));

    FILE *fp = fopen(ascii_stl, "wb");
    DM_CHECK(fp != NULL);
    fputs(
        "solid geometry_only\n"
        " facet normal 0 0 1\n"
        "  outer loop\n"
        "   vertex -1 -1 0\n"
        "   vertex 1 -1 0\n"
        "   vertex 0 1 0\n"
        "  endloop\n"
        " endfacet\n"
        "endsolid geometry_only\n",
        fp);
    fclose(fp);
    DM_CHECK(render_fixture(ascii_stl));

    fp = fopen(binary_stl, "wb");
    DM_CHECK(fp != NULL);
    uint8_t header[84] = {0};
    memcpy(header, "Dynamic Media binary STL fixture", 32);
    header[80] = 1;
    DM_CHECK(fwrite(header, 1, sizeof(header), fp) == sizeof(header));
    uint8_t record[12] = {0}; /* normal */
    DM_CHECK(fwrite(record, 1, sizeof(record), fp) == sizeof(record));
    write_float_le(fp, -1.0f); write_float_le(fp, -1.0f); write_float_le(fp, 0.0f);
    write_float_le(fp,  1.0f); write_float_le(fp, -1.0f); write_float_le(fp, 0.0f);
    write_float_le(fp,  0.0f); write_float_le(fp,  1.0f); write_float_le(fp, 0.0f);
    uint8_t attribute[2] = {0};
    DM_CHECK(fwrite(attribute, 1, sizeof(attribute), fp) == sizeof(attribute));
    fclose(fp);
    DM_CHECK(render_fixture(binary_stl));

    fp = fopen(ascii_ply, "wb");
    DM_CHECK(fp != NULL);
    fputs(
        "ply\n"
        "format ascii 1.0\n"
        "comment geometry-only mesh: no texture or material records\n"
        "element vertex 4\n"
        "property float x\n"
        "property float y\n"
        "property float z\n"
        "element face 1\n"
        "property list uchar int vertex_indices\n"
        "end_header\n"
        "-1 -1 0\n"
        "1 -1 0\n"
        "1 1 0\n"
        "-1 1 0\n"
        "4 0 1 2 3\n",
        fp);
    fclose(fp);
    DM_CHECK(render_fixture(ascii_ply));

    remove(ascii_stl);
    remove(binary_stl);
    remove(ascii_ply);
    puts("PASS: GLB/FBX legacy model classification plus ASCII STL, binary STL and ASCII PLY geometry-only thumbnails.");
    return 0;
}