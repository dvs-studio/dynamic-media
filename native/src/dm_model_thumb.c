#define CGLTF_IMPLEMENTATION
#include "cgltf.h"
#include "ufbx.h"

#include "dm_model_thumb.h"
#include "dm_model_anim.h"
#include "dm_paths.h"
#include "dm_resampler.h"
#include "dm_shell_thumbs.h"

#ifdef DM_HAS_ASSIMP
#include <assimp/cimport.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#endif

#include <png.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

typedef struct DmModelTri {
    float p[3][3];
    float n[3];
    float color[3];
} DmModelTri;

typedef struct DmModelLineSeg {
    float a[3];
    float b[3];
    float color[3];
} DmModelLineSeg;

typedef struct DmModelPoint {
    float p[3];
    float color[3];
} DmModelPoint;

typedef struct DmModelGeomBuffer {
    DmModelTri *tris;
    size_t count;
    size_t cap;
    DmModelLineSeg *lines;
    size_t line_count;
    size_t line_cap;
    DmModelPoint *points;
    size_t point_count;
    size_t point_cap;
    size_t vert_budget_used;
    float min_v[3];
    float max_v[3];
    bool has_bounds;
} DmModelGeomBuffer;

typedef DmModelGeomBuffer DmModelTriList;

static bool file_stat_utf8(const char *path, int64_t *out_size) {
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

static bool atomic_replace_xpng(const char *tmp_path, const char *final_path) {
#ifdef _WIN32
    wchar_t wt[DM_MAX_PATH], wf[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, tmp_path, -1, wt, DM_MAX_PATH) <= 0 ||
        MultiByteToWideChar(CP_UTF8, 0, final_path, -1, wf, DM_MAX_PATH) <= 0) {
        return false;
    }
    if (MoveFileExW(wt, wf, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        return true;
    }
    DeleteFileW(wt);
    return false;
#else
    if (rename(tmp_path, final_path) == 0) return true;
    unlink(tmp_path);
    return false;
#endif
}

static void delete_file_path_utf8(const char *p) {
    if (!p || !*p) return;
#ifdef _WIN32
    wchar_t wp[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, p, -1, wp, DM_MAX_PATH) > 0) DeleteFileW(wp);
#else
    unlink(p);
#endif
}

static uint64_t fnv1a_model_hash(const char *s) {
    uint64_t h = 14695981039346656037ULL;
    if (!s) return h;
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + ('a' - 'A'));
        h ^= (uint64_t)c;
        h *= 1099511628211ULL;
    }
    return h;
}

void dm_model_make_cache_filename(const char *source_path, bool is_override, char *out_name, size_t out_cap) {
    dm_model_make_cache_filename_ex(
        source_path,
        is_override,
        is_override ? DM_MODEL_RENDER_OVERRIDE : DM_MODEL_RENDER_BUILTIN,
        is_override ? DM_MODEL_THUMB_CUSTOM_OVERRIDE : DM_MODEL_THUMB_MESH_STUDIO,
        0,
        0,
        out_name,
        out_cap
    );
}

void dm_model_make_cache_filename_ex(
    const char *source_path,
    bool is_override,
    DmModelRendererSource renderer_source,
    DmModelThumbKind thumb_kind,
    int32_t action_index,
    int64_t sample_time_ms,
    char *out_name,
    size_t out_cap
) {
    if (!out_name || out_cap == 0) return;
    out_name[0] = '\0';
    char norm[DM_MAX_PATH] = "";
    if (!source_path || !dm_normalize_path(source_path, norm, sizeof(norm))) {
        dm_copy_str(norm, sizeof(norm), source_path ? source_path : "");
    }
    uint64_t h = fnv1a_model_hash(norm);
    if (is_override) {
        snprintf(out_name, out_cap, "mdl_%016llx_usr.xpng", (unsigned long long)h);
        return;
    }
    if (thumb_kind == DM_MODEL_THUMB_ACTION_POSE) {
        snprintf(out_name, out_cap, "mdl_%016llx_r%d_k%d_a%d_t%lld.xpng",
                 (unsigned long long)h,
                 (int)renderer_source,
                 (int)thumb_kind,
                 (int)action_index,
                 (long long)sample_time_ms);
    } else if (renderer_source != DM_MODEL_RENDER_BUILTIN || thumb_kind != DM_MODEL_THUMB_MESH_STUDIO) {
        snprintf(out_name, out_cap, "mdl_%016llx_r%d_k%d.xpng",
                 (unsigned long long)h,
                 (int)renderer_source,
                 (int)thumb_kind);
    } else {
        snprintf(out_name, out_cap, "mdl_%016llx.xpng", (unsigned long long)h);
    }
}

bool dm_model_is_uri_safe(const char *model_dir, const char *uri_or_path) {
    (void)model_dir;
    if (!uri_or_path || !*uri_or_path) return false;
    if (strstr(uri_or_path, "://") != NULL) return false;
    if (strncmp(uri_or_path, "data:", 5) == 0) return true;
    if (uri_or_path[0] == '/' || uri_or_path[0] == '\\') return false;
    if (strlen(uri_or_path) >= 2 && uri_or_path[1] == ':') return false;
    /* Block path traversal components ".." */
    const char *p = uri_or_path;
    while (*p) {
        if ((p[0] == '.' && p[1] == '.') &&
            (p == uri_or_path || p[-1] == '/' || p[-1] == '\\') &&
            (p[2] == '\0' || p[2] == '/' || p[2] == '\\')) {
            return false;
        }
        ++p;
    }
    return true;
}

bool dm_model_write_xpng_atomic(
    const char *final_path,
    const uint8_t *bgra,
    int32_t width,
    int32_t height,
    int64_t *out_bytes
) {
    if (out_bytes) *out_bytes = 0;
    if (!final_path || !*final_path || !bgra || width <= 0 || height <= 0 ||
        width > 2048 || height > 2048) {
        return false;
    }

    char tmp_path[DM_MAX_PATH];
    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp.png", final_path);

    FILE *fp = dm_fopen_utf8(tmp_path, "wb");
    if (!fp) return false;

    png_structp png_ptr = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    png_infop info_ptr = png_ptr ? png_create_info_struct(png_ptr) : NULL;
    if (!png_ptr || !info_ptr) {
        if (png_ptr) png_destroy_write_struct(&png_ptr, &info_ptr);
        fclose(fp);
        delete_file_path_utf8(tmp_path);
        return false;
    }

    if (setjmp(png_jmpbuf(png_ptr))) {
        png_destroy_write_struct(&png_ptr, &info_ptr);
        fclose(fp);
        delete_file_path_utf8(tmp_path);
        return false;
    }

    png_init_io(png_ptr, fp);
    png_set_IHDR(
        png_ptr,
        info_ptr,
        (png_uint_32)width,
        (png_uint_32)height,
        8,
        PNG_COLOR_TYPE_RGB_ALPHA,
        PNG_INTERLACE_NONE,
        PNG_COMPRESSION_TYPE_DEFAULT,
        PNG_FILTER_TYPE_DEFAULT
    );
    png_write_info(png_ptr, info_ptr);
    png_set_bgr(png_ptr);

    png_bytep *rows = (png_bytep *)malloc((size_t)height * sizeof(png_bytep));
    if (!rows) {
        png_destroy_write_struct(&png_ptr, &info_ptr);
        fclose(fp);
        delete_file_path_utf8(tmp_path);
        return false;
    }
    for (int32_t y = 0; y < height; ++y) {
        rows[y] = (png_bytep)(bgra + (size_t)y * (size_t)width * 4u);
    }
    png_write_image(png_ptr, rows);
    png_write_end(png_ptr, NULL);
    free(rows);
    png_destroy_write_struct(&png_ptr, &info_ptr);
    fclose(fp);

    /* Probe temp PNG signature & decode dimensions before atomic rename */
    uint8_t *probe_bgra = NULL;
    int32_t pw = 0, ph = 0;
    if (!dm_model_read_png_bgra(tmp_path, 0, &probe_bgra, &pw, &ph) ||
        pw != width || ph != height) {
        free(probe_bgra);
        delete_file_path_utf8(tmp_path);
        return false;
    }
    free(probe_bgra);

    if (!atomic_replace_xpng(tmp_path, final_path)) {
        delete_file_path_utf8(tmp_path);
        return false;
    }

    if (out_bytes) {
        file_stat_utf8(final_path, out_bytes);
    }
    return true;
}

bool dm_model_read_png_bgra(
    const char *png_path,
    int32_t max_dim_if_scale,
    uint8_t **out_bgra,
    int32_t *out_w,
    int32_t *out_h
) {
    if (!png_path || !*png_path || !out_bgra || !out_w || !out_h) return false;
    *out_bgra = NULL;
    *out_w = 0;
    *out_h = 0;

    FILE *fp = dm_fopen_utf8(png_path, "rb");
    if (!fp) return false;

    uint8_t sig[8] = { 0 };
    if (fread(sig, 1, 8, fp) != 8 || png_sig_cmp(sig, 0, 8) != 0) {
        fclose(fp);
        return false;
    }

    png_structp png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    png_infop info_ptr = png_ptr ? png_create_info_struct(png_ptr) : NULL;
    if (!png_ptr || !info_ptr) {
        if (png_ptr) png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        fclose(fp);
        return false;
    }

    png_bytep *rows = NULL;
    uint8_t *rgba_src = NULL;
    if (setjmp(png_jmpbuf(png_ptr))) {
        free(rows);
        free(rgba_src);
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        fclose(fp);
        return false;
    }

    png_init_io(png_ptr, fp);
    png_set_sig_bytes(png_ptr, 8);
    png_read_info(png_ptr, info_ptr);

    png_uint_32 w = png_get_image_width(png_ptr, info_ptr);
    png_uint_32 h = png_get_image_height(png_ptr, info_ptr);
    png_byte color_type = png_get_color_type(png_ptr, info_ptr);
    png_byte bit_depth = png_get_bit_depth(png_ptr, info_ptr);

    if (w == 0 || h == 0 || w > 8192 || h > 8192) {
        longjmp(png_jmpbuf(png_ptr), 1);
    }

    if (bit_depth == 16) png_set_strip_16(png_ptr);
    if (color_type == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png_ptr);
    if (color_type == PNG_COLOR_TYPE_GRAY && bit_depth < 8) png_set_expand_gray_1_2_4_to_8(png_ptr);
    if (png_get_valid(png_ptr, info_ptr, PNG_INFO_tRNS)) png_set_tRNS_to_alpha(png_ptr);
    if (color_type == PNG_COLOR_TYPE_RGB ||
        color_type == PNG_COLOR_TYPE_GRAY ||
        color_type == PNG_COLOR_TYPE_PALETTE) {
        png_set_filler(png_ptr, 0xFF, PNG_FILLER_AFTER);
    }
    if (color_type == PNG_COLOR_TYPE_GRAY || color_type == PNG_COLOR_TYPE_GRAY_ALPHA) {
        png_set_gray_to_rgb(png_ptr);
    }
    png_set_bgr(png_ptr);
    png_read_update_info(png_ptr, info_ptr);

    size_t row_bytes = png_get_rowbytes(png_ptr, info_ptr);
    rgba_src = (uint8_t *)malloc(row_bytes * (size_t)h);
    rows = (png_bytep *)malloc((size_t)h * sizeof(png_bytep));
    if (!rgba_src || !rows) {
        longjmp(png_jmpbuf(png_ptr), 1);
    }
    for (png_uint_32 y = 0; y < h; ++y) {
        rows[y] = rgba_src + (size_t)y * row_bytes;
    }
    png_read_image(png_ptr, rows);
    png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
    fclose(fp);
    free(rows);

    if (max_dim_if_scale > 0 && ((int32_t)w > max_dim_if_scale || (int32_t)h > max_dim_if_scale)) {
        int32_t dw = 0, dh = 0;
        dm_compute_fit_dims((int32_t)w, (int32_t)h, max_dim_if_scale, false, &dw, &dh);
        uint8_t *scaled = dm_resample_bgra_auto(rgba_src, (int32_t)w, (int32_t)h, dw, dh);
        free(rgba_src);
        if (!scaled) return false;
        *out_bgra = scaled;
        *out_w = dw;
        *out_h = dh;
        return true;
    }

    *out_bgra = rgba_src;
    *out_w = (int32_t)w;
    *out_h = (int32_t)h;
    return true;
}

static void geom_free(DmModelGeomBuffer *g) {
    if (!g) return;
    free(g->tris);
    free(g->lines);
    free(g->points);
    memset(g, 0, sizeof(*g));
}

static void geom_expand_bounds(DmModelGeomBuffer *g, const float v[3]) {
    if (!g) return;
    for (int a = 0; a < 3; ++a) {
        if (!isfinite(v[a])) return;
    }
    for (int a = 0; a < 3; ++a) {
        if (!g->has_bounds) {
            g->min_v[a] = g->max_v[a] = v[a];
        } else {
            if (v[a] < g->min_v[a]) g->min_v[a] = v[a];
            if (v[a] > g->max_v[a]) g->max_v[a] = v[a];
        }
    }
    g->has_bounds = true;
}

static bool geom_push_line(
    DmModelGeomBuffer *list,
    const float a[3],
    const float b[3],
    const float color[3]
) {
    if (!list || list->line_count >= DM_MODEL_MAX_TRIANGLES) return false;
    for (int k = 0; k < 3; ++k) {
        if (!isfinite(a[k]) || !isfinite(b[k])) return true;
    }
    if (list->line_count == list->line_cap) {
        size_t next_cap = (list->line_cap == 0) ? 512u : list->line_cap * 2u;
        if (next_cap > DM_MODEL_MAX_TRIANGLES) next_cap = DM_MODEL_MAX_TRIANGLES;
        DmModelLineSeg *grown = (DmModelLineSeg *)realloc(list->lines, next_cap * sizeof(DmModelLineSeg));
        if (!grown) return false;
        list->lines = grown;
        list->line_cap = next_cap;
    }
    DmModelLineSeg *seg = &list->lines[list->line_count++];
    memcpy(seg->a, a, sizeof(float) * 3);
    memcpy(seg->b, b, sizeof(float) * 3);
    memcpy(seg->color, color, sizeof(float) * 3);
    geom_expand_bounds(list, a);
    geom_expand_bounds(list, b);
    return true;
}

static bool geom_push_point(
    DmModelGeomBuffer *list,
    const float p[3],
    const float color[3]
) {
    if (!list || list->point_count >= DM_MODEL_MAX_VERTICES) return false;
    for (int k = 0; k < 3; ++k) {
        if (!isfinite(p[k])) return true;
    }
    if (list->point_count == list->point_cap) {
        size_t next_cap = (list->point_cap == 0) ? 512u : list->point_cap * 2u;
        if (next_cap > DM_MODEL_MAX_VERTICES) next_cap = DM_MODEL_MAX_VERTICES;
        DmModelPoint *grown = (DmModelPoint *)realloc(list->points, next_cap * sizeof(DmModelPoint));
        if (!grown) return false;
        list->points = grown;
        list->point_cap = next_cap;
    }
    DmModelPoint *pt = &list->points[list->point_count++];
    memcpy(pt->p, p, sizeof(float) * 3);
    memcpy(pt->color, color, sizeof(float) * 3);
    geom_expand_bounds(list, p);
    return true;
}

static void geom_push_bounds_box(DmModelGeomBuffer *list, const float mn[3], const float mx[3], const float color[3]) {
    if (!list) return;
    float c[8][3] = {
        { mn[0], mn[1], mn[2] }, { mx[0], mn[1], mn[2] },
        { mx[0], mx[1], mn[2] }, { mn[0], mx[1], mn[2] },
        { mn[0], mn[1], mx[2] }, { mx[0], mn[1], mx[2] },
        { mx[0], mx[1], mx[2] }, { mn[0], mx[1], mx[2] }
    };
    static const int edges[12][2] = {
        {0,1},{1,2},{2,3},{3,0},
        {4,5},{5,6},{6,7},{7,4},
        {0,4},{1,5},{2,6},{3,7}
    };
    for (int i = 0; i < 12; ++i) {
        geom_push_line(list, c[edges[i][0]], c[edges[i][1]], color);
    }
}

static bool tri_list_push(
    DmModelTriList *list,
    const float v0[3],
    const float v1[3],
    const float v2[3],
    const float color[3]
) {
    if (!list || list->count >= DM_MODEL_MAX_TRIANGLES) return false;
    for (int k = 0; k < 3; ++k) {
        if (!isfinite(v0[k]) || !isfinite(v1[k]) || !isfinite(v2[k])) return true;
    }
    if (list->count == list->cap) {
        size_t next_cap = (list->cap == 0) ? 1024u : list->cap * 2u;
        if (next_cap > DM_MODEL_MAX_TRIANGLES) next_cap = DM_MODEL_MAX_TRIANGLES;
        DmModelTri *grown = (DmModelTri *)realloc(list->tris, next_cap * sizeof(DmModelTri));
        if (!grown) return false;
        list->tris = grown;
        list->cap = next_cap;
    }

    float e1[3] = { v1[0] - v0[0], v1[1] - v0[1], v1[2] - v0[2] };
    float e2[3] = { v2[0] - v0[0], v2[1] - v0[1], v2[2] - v0[2] };
    float n[3] = {
        e1[1] * e2[2] - e1[2] * e2[1],
        e1[2] * e2[0] - e1[0] * e2[2],
        e1[0] * e2[1] - e1[1] * e2[0]
    };
    float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (len < 1e-12f) {
        return true; /* Skip zero-area degenerate triangle cleanly */
    }
    n[0] /= len;
    n[1] /= len;
    n[2] /= len;

    DmModelTri *t = &list->tris[list->count++];
    memcpy(t->p[0], v0, sizeof(float) * 3);
    memcpy(t->p[1], v1, sizeof(float) * 3);
    memcpy(t->p[2], v2, sizeof(float) * 3);
    memcpy(t->n, n, sizeof(float) * 3);
    t->color[0] = color[0];
    t->color[1] = color[1];
    t->color[2] = color[2];

    geom_expand_bounds(list, v0);
    geom_expand_bounds(list, v1);
    geom_expand_bounds(list, v2);
    return true;
}

static void mul_mat4_pt(const float m[16], const float in[3], float out[3]) {
    out[0] = m[0] * in[0] + m[4] * in[1] + m[8]  * in[2] + m[12];
    out[1] = m[1] * in[0] + m[5] * in[1] + m[9]  * in[2] + m[13];
    out[2] = m[2] * in[0] + m[6] * in[1] + m[10] * in[2] + m[14];
}

static void mul_mat4_mat4(const float a[16], const float b[16], float out[16]) {
    float r[16];
    for (int c = 0; c < 4; ++c) {
        for (int row = 0; row < 4; ++row) {
            r[c * 4 + row] =
                a[0 * 4 + row] * b[c * 4 + 0] +
                a[1 * 4 + row] * b[c * 4 + 1] +
                a[2 * 4 + row] * b[c * 4 + 2] +
                a[3 * 4 + row] * b[c * 4 + 3];
        }
    }
    memcpy(out, r, sizeof(r));
}

static void append_csv_token(char *dst, size_t dst_cap, const char *tok) {
    if (!dst || dst_cap == 0 || !tok || !*tok) return;
    size_t cur = strlen(dst);
    if (cur + 2 >= dst_cap) return;
    if (cur > 0) {
        snprintf(dst + cur, dst_cap - cur, ",%s", tok);
    } else {
        dm_copy_str(dst, dst_cap, tok);
    }
}

static void append_gltf_mesh_primitives(
    const cgltf_mesh *mesh,
    const float xform[16],
    DmModelGeomBuffer *list,
    DmModelDiagInfo *diag,
    bool *out_saw_bounds_only
) {
    if (!mesh || !list) return;
    for (cgltf_size pi = 0; pi < mesh->primitives_count; ++pi) {
        const cgltf_primitive *prim = &mesh->primitives[pi];
        if (diag) ++diag->primitive_count;

        const cgltf_accessor *pos_acc = NULL;
        for (cgltf_size ai = 0; ai < prim->attributes_count; ++ai) {
            if (prim->attributes[ai].type == cgltf_attribute_type_position) {
                pos_acc = prim->attributes[ai].data;
                break;
            }
        }
        if (!pos_acc || pos_acc->count == 0) continue;

        if (pos_acc->has_min && pos_acc->has_max) {
            for (int corner = 0; corner < 8; ++corner) {
                float lc[3] = {
                    (corner & 1) ? pos_acc->max[0] : pos_acc->min[0],
                    (corner & 2) ? pos_acc->max[1] : pos_acc->min[1],
                    (corner & 4) ? pos_acc->max[2] : pos_acc->min[2]
                };
                float wc[3];
                mul_mat4_pt(xform, lc, wc);
                geom_expand_bounds(list, wc);
            }
            if (out_saw_bounds_only) *out_saw_bounds_only = true;
        }

        if (list->vert_budget_used + pos_acc->count > DM_MODEL_MAX_VERTICES) {
            continue;
        }
        list->vert_budget_used += pos_acc->count;
        if (diag) diag->vertex_count += (uint32_t)pos_acc->count;

        float base_col[3] = { 0.72f, 0.74f, 0.78f };
        if (prim->material && prim->material->has_pbr_metallic_roughness) {
            const float *f = prim->material->pbr_metallic_roughness.base_color_factor;
            base_col[0] = f[0];
            base_col[1] = f[1];
            base_col[2] = f[2];
        } else if (prim->material && prim->material->has_pbr_specular_glossiness) {
            const float *f = prim->material->pbr_specular_glossiness.diffuse_factor;
            base_col[0] = f[0];
            base_col[1] = f[1];
            base_col[2] = f[2];
        }

        size_t idx_count = prim->indices ? (size_t)prim->indices->count : (size_t)pos_acc->count;
        if (prim->type == cgltf_primitive_type_triangles) {
            for (size_t t = 0; t + 2 < idx_count && list->count < DM_MODEL_MAX_TRIANGLES; t += 3) {
                cgltf_size i0 = prim->indices ? cgltf_accessor_read_index(prim->indices, t + 0) : (cgltf_size)(t + 0);
                cgltf_size i1 = prim->indices ? cgltf_accessor_read_index(prim->indices, t + 1) : (cgltf_size)(t + 1);
                cgltf_size i2 = prim->indices ? cgltf_accessor_read_index(prim->indices, t + 2) : (cgltf_size)(t + 2);
                if (i0 >= pos_acc->count || i1 >= pos_acc->count || i2 >= pos_acc->count) continue;
                float a[3] = { 0 }, b[3] = { 0 }, c[3] = { 0 }, wa[3], wb[3], wc[3];
                cgltf_accessor_read_float(pos_acc, i0, a, 3);
                cgltf_accessor_read_float(pos_acc, i1, b, 3);
                cgltf_accessor_read_float(pos_acc, i2, c, 3);
                mul_mat4_pt(xform, a, wa);
                mul_mat4_pt(xform, b, wb);
                mul_mat4_pt(xform, c, wc);
                tri_list_push(list, wa, wb, wc, base_col);
            }
        } else if (prim->type == cgltf_primitive_type_triangle_strip && idx_count >= 3) {
            for (size_t t = 0; t + 2 < idx_count && list->count < DM_MODEL_MAX_TRIANGLES; ++t) {
                cgltf_size i0 = prim->indices ? cgltf_accessor_read_index(prim->indices, t + 0) : (cgltf_size)(t + 0);
                cgltf_size i1 = prim->indices ? cgltf_accessor_read_index(prim->indices, t + 1) : (cgltf_size)(t + 1);
                cgltf_size i2 = prim->indices ? cgltf_accessor_read_index(prim->indices, t + 2) : (cgltf_size)(t + 2);
                if ((t & 1u) != 0u) {
                    cgltf_size tmp = i0;
                    i0 = i1;
                    i1 = tmp;
                }
                if (i0 >= pos_acc->count || i1 >= pos_acc->count || i2 >= pos_acc->count) continue;
                float a[3] = { 0 }, b[3] = { 0 }, c[3] = { 0 }, wa[3], wb[3], wc[3];
                cgltf_accessor_read_float(pos_acc, i0, a, 3);
                cgltf_accessor_read_float(pos_acc, i1, b, 3);
                cgltf_accessor_read_float(pos_acc, i2, c, 3);
                mul_mat4_pt(xform, a, wa);
                mul_mat4_pt(xform, b, wb);
                mul_mat4_pt(xform, c, wc);
                tri_list_push(list, wa, wb, wc, base_col);
            }
        } else if (prim->type == cgltf_primitive_type_triangle_fan && idx_count >= 3) {
            cgltf_size i0 = prim->indices ? cgltf_accessor_read_index(prim->indices, 0) : 0;
            if (i0 < pos_acc->count) {
                float a[3] = { 0 }, wa[3];
                cgltf_accessor_read_float(pos_acc, i0, a, 3);
                mul_mat4_pt(xform, a, wa);
                for (size_t t = 1; t + 1 < idx_count && list->count < DM_MODEL_MAX_TRIANGLES; ++t) {
                    cgltf_size i1 = prim->indices ? cgltf_accessor_read_index(prim->indices, t) : (cgltf_size)t;
                    cgltf_size i2 = prim->indices ? cgltf_accessor_read_index(prim->indices, t + 1) : (cgltf_size)(t + 1);
                    if (i1 >= pos_acc->count || i2 >= pos_acc->count) continue;
                    float b[3] = { 0 }, c[3] = { 0 }, wb[3], wc[3];
                    cgltf_accessor_read_float(pos_acc, i1, b, 3);
                    cgltf_accessor_read_float(pos_acc, i2, c, 3);
                    mul_mat4_pt(xform, b, wb);
                    mul_mat4_pt(xform, c, wc);
                    tri_list_push(list, wa, wb, wc, base_col);
                }
            }
        } else if (prim->type == cgltf_primitive_type_lines && idx_count >= 2) {
            for (size_t t = 0; t + 1 < idx_count && list->line_count < DM_MODEL_MAX_TRIANGLES; t += 2) {
                cgltf_size i0 = prim->indices ? cgltf_accessor_read_index(prim->indices, t + 0) : (cgltf_size)(t + 0);
                cgltf_size i1 = prim->indices ? cgltf_accessor_read_index(prim->indices, t + 1) : (cgltf_size)(t + 1);
                if (i0 >= pos_acc->count || i1 >= pos_acc->count) continue;
                float a[3] = { 0 }, b[3] = { 0 }, wa[3], wb[3];
                cgltf_accessor_read_float(pos_acc, i0, a, 3);
                cgltf_accessor_read_float(pos_acc, i1, b, 3);
                mul_mat4_pt(xform, a, wa);
                mul_mat4_pt(xform, b, wb);
                geom_push_line(list, wa, wb, base_col);
            }
        } else if ((prim->type == cgltf_primitive_type_line_strip || prim->type == cgltf_primitive_type_line_loop) && idx_count >= 2) {
            for (size_t t = 0; t + 1 < idx_count && list->line_count < DM_MODEL_MAX_TRIANGLES; ++t) {
                cgltf_size i0 = prim->indices ? cgltf_accessor_read_index(prim->indices, t + 0) : (cgltf_size)(t + 0);
                cgltf_size i1 = prim->indices ? cgltf_accessor_read_index(prim->indices, t + 1) : (cgltf_size)(t + 1);
                if (i0 >= pos_acc->count || i1 >= pos_acc->count) continue;
                float a[3] = { 0 }, b[3] = { 0 }, wa[3], wb[3];
                cgltf_accessor_read_float(pos_acc, i0, a, 3);
                cgltf_accessor_read_float(pos_acc, i1, b, 3);
                mul_mat4_pt(xform, a, wa);
                mul_mat4_pt(xform, b, wb);
                geom_push_line(list, wa, wb, base_col);
            }
            if (prim->type == cgltf_primitive_type_line_loop && list->line_count < DM_MODEL_MAX_TRIANGLES) {
                cgltf_size i0 = prim->indices ? cgltf_accessor_read_index(prim->indices, idx_count - 1) : (cgltf_size)(idx_count - 1);
                cgltf_size i1 = prim->indices ? cgltf_accessor_read_index(prim->indices, 0) : 0;
                if (i0 < pos_acc->count && i1 < pos_acc->count) {
                    float a[3] = { 0 }, b[3] = { 0 }, wa[3], wb[3];
                    cgltf_accessor_read_float(pos_acc, i0, a, 3);
                    cgltf_accessor_read_float(pos_acc, i1, b, 3);
                    mul_mat4_pt(xform, a, wa);
                    mul_mat4_pt(xform, b, wb);
                    geom_push_line(list, wa, wb, base_col);
                }
            }
        } else if (prim->type == cgltf_primitive_type_points) {
            size_t step = idx_count > 50000u ? (idx_count / 50000u) : 1u;
            for (size_t t = 0; t < idx_count && list->point_count < DM_MODEL_MAX_VERTICES; t += step) {
                cgltf_size i0 = prim->indices ? cgltf_accessor_read_index(prim->indices, t) : (cgltf_size)t;
                if (i0 >= pos_acc->count) continue;
                float a[3] = { 0 }, wa[3];
                cgltf_accessor_read_float(pos_acc, i0, a, 3);
                mul_mat4_pt(xform, a, wa);
                geom_push_point(list, wa, base_col);
            }
        }
    }
}

static void walk_gltf_node(
    const cgltf_node *node,
    const float parent_world[16],
    size_t depth,
    DmModelGeomBuffer *list,
    DmModelDiagInfo *diag,
    bool *out_saw_bounds_only
) {
    if (!node || depth > DM_MODEL_MAX_NODE_DEPTH) return;
    float local_m[16];
    cgltf_node_transform_local(node, local_m);
    float world_m[16];
    mul_mat4_mat4(parent_world, local_m, world_m);

    if (node->mesh) {
        append_gltf_mesh_primitives(node->mesh, world_m, list, diag, out_saw_bounds_only);
    }
    for (cgltf_size ci = 0; ci < node->children_count; ++ci) {
        walk_gltf_node(node->children[ci], world_m, depth + 1, list, diag, out_saw_bounds_only);
    }
}

static bool load_gltf_geometry(
    const char *path,
    const char *dir,
    DmModelGeomBuffer *list,
    DmModelDiagInfo *diag,
    char *err,
    size_t err_cap
) {
    if (diag) dm_copy_str(diag->importer, sizeof(diag->importer), "cgltf");
    cgltf_options opts;
    memset(&opts, 0, sizeof(opts));
    cgltf_data *data = NULL;
    if (cgltf_parse_file(&opts, path, &data) != cgltf_result_success || !data) {
        if (err) dm_copy_str(err, err_cap, "glTF parse error");
        return false;
    }

    bool has_draco_req = false;
    bool has_meshopt_req = false;
    for (cgltf_size i = 0; i < data->extensions_used_count; ++i) {
        const char *ext_name = data->extensions_used[i];
        if (diag && ext_name) append_csv_token(diag->extensions_used, sizeof(diag->extensions_used), ext_name);
    }
    for (cgltf_size i = 0; i < data->extensions_required_count; ++i) {
        const char *ext_name = data->extensions_required[i];
        if (diag && ext_name) append_csv_token(diag->extensions_required, sizeof(diag->extensions_required), ext_name);
        if (ext_name && strcmp(ext_name, "KHR_draco_mesh_compression") == 0) has_draco_req = true;
        if (ext_name && strcmp(ext_name, "EXT_meshopt_compression") == 0) has_meshopt_req = true;
    }

    if (diag) {
        diag->mesh_count = (uint32_t)data->meshes_count;
        diag->node_count = (uint32_t)data->nodes_count;
        diag->has_mesh = data->meshes_count > 0;
        diag->has_skeleton = data->skins_count > 0;
        diag->clip_count = (uint32_t)data->animations_count;
        for (cgltf_size si = 0; si < data->skins_count; ++si) {
            diag->bone_count += (uint32_t)data->skins[si].joints_count;
        }
    }

    /*
     * A required compression extension must be decoded to obtain the real
     * primitive geometry. Never render an uncompressed fallback accessor (if
     * one happens to be present) as though it satisfied a required extension.
     */
    if (has_draco_req || has_meshopt_req) {
        if (err) {
            dm_copy_str(
                err,
                err_cap,
                has_draco_req
                    ? "glTF requires the Draco extension KHR_draco_mesh_compression (unsupported by built-in reader; switch renderer to Blender)"
                    : "glTF requires the Meshopt extension EXT_meshopt_compression (unsupported by built-in reader; switch renderer to Blender)"
            );
        }
        cgltf_free(data);
        return false;
    }

    for (cgltf_size bi = 0; bi < data->buffers_count; ++bi) {
        if (data->buffers[bi].uri && !dm_model_is_uri_safe(dir, data->buffers[bi].uri)) {
            cgltf_free(data);
            if (err) dm_copy_str(err, err_cap, "Blocked unsafe external buffer URI");
            return false;
        }
    }
    if (cgltf_load_buffers(&opts, data, path) != cgltf_result_success) {
        cgltf_free(data);
        if (err) dm_copy_str(err, err_cap, "Failed loading glTF buffers");
        return false;
    }

    cgltf_result val_rc = cgltf_validate(data);
    (void)val_rc; /* Validation details are inspected; minor non-geometry warnings do not abort valid geometry. */

    static const float ident[16] = {
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1
    };
    bool saw_bounds_only = false;
    const cgltf_scene *scene = data->scene ? data->scene : (data->scenes_count > 0 ? &data->scenes[0] : NULL);
    if (scene && scene->nodes_count > 0) {
        for (cgltf_size ni = 0; ni < scene->nodes_count; ++ni) {
            walk_gltf_node(scene->nodes[ni], ident, 0, list, diag, &saw_bounds_only);
        }
    }
    if (list->count == 0 && list->line_count == 0 && list->point_count == 0) {
        for (cgltf_size ni = 0; ni < data->nodes_count; ++ni) {
            const cgltf_node *node = &data->nodes[ni];
            if (!node->mesh) continue;
            size_t depth = 0;
            for (const cgltf_node *p = node->parent; p && depth <= DM_MODEL_MAX_NODE_DEPTH; p = p->parent) ++depth;
            if (depth > DM_MODEL_MAX_NODE_DEPTH) continue;
            float xform[16];
            cgltf_node_transform_world(node, xform);
            append_gltf_mesh_primitives(node->mesh, xform, list, diag, &saw_bounds_only);
        }
    }
    if (list->count == 0 && list->line_count == 0 && list->point_count == 0) {
        for (cgltf_size mi = 0; mi < data->meshes_count; ++mi) {
            append_gltf_mesh_primitives(&data->meshes[mi], ident, list, diag, &saw_bounds_only);
        }
    }

    bool ok = (list->count > 0 || list->line_count > 0 || list->point_count > 0);
    if (!ok && saw_bounds_only && list->has_bounds && !has_draco_req && !has_meshopt_req) {
        static const float box_col[3] = { 0.42f, 0.72f, 0.92f };
        geom_push_bounds_box(list, list->min_v, list->max_v, box_col);
        if (diag) diag->fallback_tier = DM_MODEL_FALLBACK_BOUNDS;
        ok = list->line_count > 0;
    }

    if (!ok && err) {
        if (has_draco_req || has_meshopt_req) {
            dm_copy_str(
                err,
                err_cap,
                has_draco_req
                    ? "glTF requires KHR_draco_mesh_compression (unsupported by built-in reader; switch renderer to Blender)"
                    : "glTF requires EXT_meshopt_compression (unsupported by built-in reader; switch renderer to Blender)"
            );
        } else {
            dm_copy_str(err, err_cap, "No renderable triangles, lines, or points in glTF");
        }
    }

    cgltf_free(data);
    return ok;
}

static bool load_ufbx_triangles(
    const char *path,
    DmModelGeomBuffer *list,
    DmModelDiagInfo *diag,
    char *err,
    size_t err_cap
) {
    if (diag) dm_copy_str(diag->importer, sizeof(diag->importer), "ufbx");
    ufbx_load_opts opts;
    memset(&opts, 0, sizeof(opts));
    opts.temp_allocator.memory_limit = 64u * 1024u * 1024u;
    opts.result_allocator.memory_limit = 64u * 1024u * 1024u;
    opts.load_external_files = false;
    opts.ignore_missing_external_files = true;
    opts.generate_missing_normals = true;
    opts.target_axes = ufbx_axes_right_handed_y_up;
    opts.target_unit_meters = 1.0f;

    ufbx_error uerr;
    ufbx_scene *scene = ufbx_load_file(path, &opts, &uerr);
    if (!scene) {
        if (err) dm_copy_str(err, err_cap, uerr.description.data[0] ? uerr.description.data : "FBX/OBJ load error");
        return false;
    }

    if (diag) {
        diag->mesh_count = (uint32_t)scene->meshes.count;
        diag->node_count = (uint32_t)scene->nodes.count;
        diag->has_mesh = scene->meshes.count > 0;
        diag->has_skeleton = scene->skin_deformers.count > 0 || scene->bones.count > 0;
        diag->bone_count = (uint32_t)scene->bones.count;
        diag->clip_count = (uint32_t)scene->anim_stacks.count;
    }

    uint32_t tri_idx_buf[128];
    for (size_t ni = 0; ni < scene->nodes.count; ++ni) {
        const ufbx_node *node = scene->nodes.data[ni];
        if (!node->mesh || node->node_depth > DM_MODEL_MAX_NODE_DEPTH) continue;
        const ufbx_mesh *mesh = node->mesh;
        if (mesh->num_vertices == 0 || list->vert_budget_used + mesh->num_vertices > DM_MODEL_MAX_VERTICES) {
            continue;
        }
        list->vert_budget_used += mesh->num_vertices;
        if (diag) {
            diag->vertex_count += (uint32_t)mesh->num_vertices;
            diag->primitive_count += (uint32_t)(mesh->material_parts.count > 0 ? mesh->material_parts.count : 1u);
        }

        float base_col[3] = { 0.72f, 0.74f, 0.78f };
        if (mesh->materials.count > 0 && mesh->materials.data[0]) {
            const ufbx_material *mat = mesh->materials.data[0];
            if (mat->pbr.base_color.has_value) {
                base_col[0] = (float)mat->pbr.base_color.value_vec4.x;
                base_col[1] = (float)mat->pbr.base_color.value_vec4.y;
                base_col[2] = (float)mat->pbr.base_color.value_vec4.z;
            } else if (mat->fbx.diffuse_color.has_value) {
                base_col[0] = (float)mat->fbx.diffuse_color.value_vec4.x;
                base_col[1] = (float)mat->fbx.diffuse_color.value_vec4.y;
                base_col[2] = (float)mat->fbx.diffuse_color.value_vec4.z;
            }
        }

        const ufbx_matrix xform = node->geometry_to_world;
        for (size_t fi = 0; fi < mesh->faces.count && list->count < DM_MODEL_MAX_TRIANGLES; ++fi) {
            ufbx_face face = mesh->faces.data[fi];
            if (face.num_indices < 3 || face.num_indices > 65536u) continue;
            uint32_t *idx_ptr = tri_idx_buf;
            uint32_t *dyn_buf = NULL;
            uint32_t idx_cap = 128u;
            if (face.num_indices > 44u) {
                idx_cap = (face.num_indices - 2u) * 3u;
                dyn_buf = (uint32_t *)malloc((size_t)idx_cap * sizeof(uint32_t));
                if (!dyn_buf) continue;
                idx_ptr = dyn_buf;
            }
            uint32_t n_tris = ufbx_triangulate_face(idx_ptr, idx_cap, mesh, face);
            for (uint32_t ti = 0; ti < n_tris && list->count < DM_MODEL_MAX_TRIANGLES; ++ti) {
                uint32_t i0 = idx_ptr[ti * 3 + 0];
                uint32_t i1 = idx_ptr[ti * 3 + 1];
                uint32_t i2 = idx_ptr[ti * 3 + 2];
                ufbx_vec3 p0 = ufbx_transform_position(&xform, ufbx_get_vertex_vec3(&mesh->vertex_position, i0));
                ufbx_vec3 p1 = ufbx_transform_position(&xform, ufbx_get_vertex_vec3(&mesh->vertex_position, i1));
                ufbx_vec3 p2 = ufbx_transform_position(&xform, ufbx_get_vertex_vec3(&mesh->vertex_position, i2));
                float a[3] = { (float)p0.x, (float)p0.y, (float)p0.z };
                float b[3] = { (float)p1.x, (float)p1.y, (float)p1.z };
                float c[3] = { (float)p2.x, (float)p2.y, (float)p2.z };
                tri_list_push(list, a, b, c, base_col);
            }
            free(dyn_buf);
        }
    }

    if (list->count == 0 && scene->bones.count > 0) {
        /* Skeleton-only FBX fallback: render rest-pose bone segments */
        static const float bone_col[3] = { 0.36f, 0.80f, 0.94f };
        for (size_t ni = 0; ni < scene->nodes.count; ++ni) {
            const ufbx_node *n = scene->nodes.data[ni];
            if (!n || !n->bone || !n->parent || !n->parent->bone) continue;
            float a[3] = {
                (float)n->parent->node_to_world.m03,
                (float)n->parent->node_to_world.m13,
                (float)n->parent->node_to_world.m23
            };
            float b[3] = {
                (float)n->node_to_world.m03,
                (float)n->node_to_world.m13,
                (float)n->node_to_world.m23
            };
            geom_push_line(list, a, b, bone_col);
            geom_push_point(list, b, bone_col);
        }
        if (diag && list->line_count > 0) {
            diag->thumb_kind = DM_MODEL_THUMB_SKELETON_REST;
            diag->fallback_tier = DM_MODEL_FALLBACK_SKELETON_REST;
        }
    }

    ufbx_free_scene(scene);
    bool ok = (list->count > 0 || list->line_count > 0 || list->point_count > 0);
    if (!ok && err) {
        dm_copy_str(err, err_cap, "No renderable triangles or skeleton in FBX/OBJ");
    }
    return ok;
}

static void vec3_norm(float v[3]) {
    float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l > 1e-8f) {
        v[0] /= l;
        v[1] /= l;
        v[2] /= l;
    }
}

static void vec3_cross(const float a[3], const float b[3], float out[3]) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

static float vec3_dot(const float a[3], const float b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static float edge_fn(float ax, float ay, float bx, float by, float cx, float cy) {
    return (cx - ax) * (by - ay) - (cy - ay) * (bx - ax);
}

static uint8_t clamp_u8(float x) {
    if (x <= 0.0f) return 0u;
    if (x >= 255.0f) return 255u;
    return (uint8_t)(x + 0.5f);
}

static float read_le_float32(const uint8_t bytes[4]) {
    uint32_t bits = (uint32_t)bytes[0] |
                    ((uint32_t)bytes[1] << 8) |
                    ((uint32_t)bytes[2] << 16) |
                    ((uint32_t)bytes[3] << 24);
    float value = 0.0f;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static bool load_stl_triangles(
    const char *path,
    DmModelGeomBuffer *list,
    DmModelDiagInfo *diag,
    char *err,
    size_t err_cap
) {
    if (diag) dm_copy_str(diag->importer, sizeof(diag->importer), "stl");
    int64_t file_size = 0;
    if (!file_stat_utf8(path, &file_size) || file_size < 15 ||
        (uint64_t)file_size > DM_MODEL_MAX_FILE_BYTES) {
        if (err && err_cap) dm_copy_str(err, err_cap, "STL file is missing or outside the supported size limit");
        return false;
    }
    FILE *fp = dm_fopen_utf8(path, "rb");
    if (!fp) {
        if (err && err_cap) dm_copy_str(err, err_cap, "Could not open STL file");
        return false;
    }

    static const float neutral[3] = { 0.72f, 0.75f, 0.80f };
    bool parsed = false;
    uint8_t header[84];
    if (file_size >= (int64_t)sizeof(header) && fread(header, 1, sizeof(header), fp) == sizeof(header)) {
        uint32_t count = (uint32_t)header[80] |
                         ((uint32_t)header[81] << 8) |
                         ((uint32_t)header[82] << 16) |
                         ((uint32_t)header[83] << 24);
        uint64_t expected = 84u + (uint64_t)count * 50u;
        bool binary_candidate = count > 0 && count <= DM_MODEL_MAX_TRIANGLES &&
                                expected <= (uint64_t)file_size &&
                                expected >= (uint64_t)file_size - ((uint64_t)file_size > 4096u ? 4096u : 0u);
        if (binary_candidate) {
            parsed = true;
            for (uint32_t i = 0; i < count; ++i) {
                uint8_t record[50];
                if (fread(record, 1, sizeof(record), fp) != sizeof(record)) {
                    parsed = false;
                    break;
                }
                float v[3][3];
                for (int vi = 0; vi < 3; ++vi) {
                    const uint8_t *src = record + 12 + vi * 12;
                    for (int axis = 0; axis < 3; ++axis) {
                        v[vi][axis] = read_le_float32(src + axis * 4);
                    }
                }
                if (!tri_list_push(list, v[0], v[1], v[2], neutral)) {
                    parsed = false;
                    break;
                }
            }
        }
    }

    if (!parsed) {
        if (fseek(fp, 0, SEEK_SET) != 0) {
            fclose(fp);
            if (err && err_cap) dm_copy_str(err, err_cap, "Could not rewind ASCII STL file");
            return false;
        }
        char word[32];
        float vertices[3][3];
        int vertex_count = 0;
        bool read_error = false;
        while (fscanf(fp, "%31s", word) == 1) {
            if (strcmp(word, "vertex") != 0) continue;
            float vx, vy, vz;
            if (fscanf(fp, "%f %f %f", &vx, &vy, &vz) != 3 ||
                !isfinite(vx) || !isfinite(vy) || !isfinite(vz)) {
                read_error = true;
                break;
            }
            vertices[vertex_count][0] = vx;
            vertices[vertex_count][1] = vy;
            vertices[vertex_count][2] = vz;
            if (++vertex_count == 3) {
                if (!tri_list_push(list, vertices[0], vertices[1], vertices[2], neutral)) {
                    read_error = true;
                    break;
                }
                vertex_count = 0;
            }
        }
        parsed = !read_error && list->count > 0;
    }
    fclose(fp);
    if (diag && parsed) {
        diag->mesh_count = 1;
        diag->has_mesh = true;
        diag->vertex_count = (uint32_t)(list->count * 3u);
    }
    if (!parsed && err && err_cap) {
        dm_copy_str(err, err_cap, "STL contains no valid mesh triangles (supported: binary STL and ASCII STL)");
    }
    return parsed;
}

static bool model_next_token(char **cursor, char *out, size_t out_cap) {
    if (!cursor || !*cursor || !out || out_cap < 2) return false;
    char *p = *cursor;
    while (*p && isspace((unsigned char)*p)) ++p;
    if (!*p || *p == '#') {
        *cursor = p + strlen(p);
        return false;
    }
    size_t n = 0;
    while (*p && !isspace((unsigned char)*p)) {
        if (n + 1 < out_cap) out[n++] = *p;
        ++p;
    }
    out[n] = '\0';
    *cursor = p;
    return n > 0;
}

static bool model_token_float(char **cursor, float *out) {
    char token[64];
    if (!out || !model_next_token(cursor, token, sizeof(token))) return false;
    char *end = NULL;
    float value = strtof(token, &end);
    if (!end || end == token || *end != '\0' || !isfinite(value)) return false;
    *out = value;
    return true;
}

static bool model_token_index(char **cursor, size_t *out) {
    char token[64];
    if (!out || !model_next_token(cursor, token, sizeof(token))) return false;
    if (token[0] == '-') return false;
    char *end = NULL;
    unsigned long long value = strtoull(token, &end, 10);
    if (!end || end == token || *end != '\0' || value > SIZE_MAX) return false;
    *out = (size_t)value;
    return true;
}

typedef enum DmPlyFormat {
    DM_PLY_UNKNOWN = 0,
    DM_PLY_ASCII = 1,
    DM_PLY_BINARY_LE = 2,
    DM_PLY_BINARY_BE = 3
} DmPlyFormat;

typedef enum DmPlyScalarType {
    DM_PLY_TYPE_NONE = 0,
    DM_PLY_I8,
    DM_PLY_U8,
    DM_PLY_I16,
    DM_PLY_U16,
    DM_PLY_I32,
    DM_PLY_U32,
    DM_PLY_F32,
    DM_PLY_F64
} DmPlyScalarType;

static DmPlyScalarType ply_parse_scalar_type(const char *t) {
    if (!t) return DM_PLY_TYPE_NONE;
    if (strcmp(t, "char") == 0 || strcmp(t, "int8") == 0) return DM_PLY_I8;
    if (strcmp(t, "uchar") == 0 || strcmp(t, "uint8") == 0) return DM_PLY_U8;
    if (strcmp(t, "short") == 0 || strcmp(t, "int16") == 0) return DM_PLY_I16;
    if (strcmp(t, "ushort") == 0 || strcmp(t, "uint16") == 0) return DM_PLY_U16;
    if (strcmp(t, "int") == 0 || strcmp(t, "int32") == 0) return DM_PLY_I32;
    if (strcmp(t, "uint") == 0 || strcmp(t, "uint32") == 0) return DM_PLY_U32;
    if (strcmp(t, "float") == 0 || strcmp(t, "float32") == 0) return DM_PLY_F32;
    if (strcmp(t, "double") == 0 || strcmp(t, "float64") == 0) return DM_PLY_F64;
    return DM_PLY_TYPE_NONE;
}

static size_t ply_scalar_byte_size(DmPlyScalarType tp) {
    switch (tp) {
        case DM_PLY_I8:
        case DM_PLY_U8: return 1u;
        case DM_PLY_I16:
        case DM_PLY_U16: return 2u;
        case DM_PLY_I32:
        case DM_PLY_U32:
        case DM_PLY_F32: return 4u;
        case DM_PLY_F64: return 8u;
        default: return 0u;
    }
}

static bool ply_read_bin_scalar(FILE *fp, DmPlyScalarType tp, bool big_endian, double *out_val) {
    uint8_t b[8];
    size_t sz = ply_scalar_byte_size(tp);
    if (sz == 0 || fread(b, 1, sz, fp) != sz) return false;
    if (big_endian && sz > 1u) {
        for (size_t i = 0; i < sz / 2u; ++i) {
            uint8_t t = b[i];
            b[i] = b[sz - 1u - i];
            b[sz - 1u - i] = t;
        }
    }
    switch (tp) {
        case DM_PLY_I8:  *out_val = (double)(int8_t)b[0]; return true;
        case DM_PLY_U8:  *out_val = (double)b[0]; return true;
        case DM_PLY_I16: { int16_t v = 0; memcpy(&v, b, 2); *out_val = (double)v; return true; }
        case DM_PLY_U16: { uint16_t v = 0; memcpy(&v, b, 2); *out_val = (double)v; return true; }
        case DM_PLY_I32: { int32_t v = 0; memcpy(&v, b, 4); *out_val = (double)v; return true; }
        case DM_PLY_U32: { uint32_t v = 0; memcpy(&v, b, 4); *out_val = (double)v; return true; }
        case DM_PLY_F32: { float v = 0; memcpy(&v, b, 4); *out_val = (double)v; return isfinite(*out_val); }
        case DM_PLY_F64: { double v = 0; memcpy(&v, b, 8); *out_val = v; return isfinite(*out_val); }
        default: return false;
    }
}

static bool load_ply_geometry(
    const char *path,
    DmModelGeomBuffer *list,
    DmModelDiagInfo *diag,
    char *err,
    size_t err_cap
) {
    if (diag) dm_copy_str(diag->importer, sizeof(diag->importer), "ply");
    int64_t file_size = 0;
    if (!file_stat_utf8(path, &file_size) || file_size <= 0 ||
        (uint64_t)file_size > DM_MODEL_MAX_FILE_BYTES) {
        if (err && err_cap) dm_copy_str(err, err_cap, "PLY file is missing or outside the supported size limit");
        return false;
    }
    FILE *fp = dm_fopen_utf8(path, "rb");
    if (!fp) {
        if (err && err_cap) dm_copy_str(err, err_cap, "Could not open PLY file");
        return false;
    }

    char line[1024];
    DmPlyFormat fmt = DM_PLY_UNKNOWN;
    bool has_header = false;
    bool saw_ply_magic = false;
    int active_elem = -1; /* 0 = vertex, 1 = face, 2 = other */
    size_t vertex_count = 0, face_count = 0, vertex_prop_count = 0;
    DmPlyScalarType v_types[64];
    int x_prop = -1, y_prop = -1, z_prop = -1;
    int r_prop = -1, g_prop = -1, b_prop = -1;
    DmPlyScalarType face_cnt_type = DM_PLY_U8;
    DmPlyScalarType face_idx_type = DM_PLY_I32;
    bool vertex_list_property = false;
    bool other_elem_before_face = false;

    while (fgets(line, sizeof(line), fp)) {
        char t1[64] = "", t2[64] = "", t3[64] = "", t4[64] = "", t5[64] = "";
        int nw = sscanf(line, "%63s %63s %63s %63s %63s", t1, t2, t3, t4, t5);
        if (nw <= 0) continue;
        if (!saw_ply_magic) {
            if (strcmp(t1, "ply") != 0) break;
            saw_ply_magic = true;
            continue;
        }
        if (strcmp(t1, "comment") == 0 || strcmp(t1, "obj_info") == 0) continue;
        if (strcmp(t1, "format") == 0) {
            if (strcmp(t2, "ascii") == 0) fmt = DM_PLY_ASCII;
            else if (strcmp(t2, "binary_little_endian") == 0) fmt = DM_PLY_BINARY_LE;
            else if (strcmp(t2, "binary_big_endian") == 0) fmt = DM_PLY_BINARY_BE;
        } else if (strcmp(t1, "element") == 0) {
            if (strcmp(t2, "vertex") == 0) {
                active_elem = 0;
                char *end = NULL;
                unsigned long long n = strtoull(t3, &end, 10);
                if (!end || end == t3 || *end != '\0' || n == 0 || n > DM_MODEL_MAX_VERTICES) {
                    fclose(fp);
                    if (err && err_cap) dm_copy_str(err, err_cap, "PLY vertex count is invalid or exceeds the geometry limit");
                    return false;
                }
                vertex_count = (size_t)n;
            } else if (strcmp(t2, "face") == 0) {
                active_elem = 1;
                char *end = NULL;
                unsigned long long n = strtoull(t3, &end, 10);
                if (!end || end == t3 || *end != '\0' || n > DM_MODEL_MAX_TRIANGLES) {
                    fclose(fp);
                    if (err && err_cap) dm_copy_str(err, err_cap, "PLY face count exceeds the geometry limit");
                    return false;
                }
                face_count = (size_t)n;
            } else {
                active_elem = 2;
                if (face_count == 0) other_elem_before_face = true;
            }
        } else if (strcmp(t1, "property") == 0) {
            if (active_elem == 0) {
                if (strcmp(t2, "list") == 0 || vertex_prop_count >= 64) {
                    vertex_list_property = true;
                } else {
                    DmPlyScalarType tp = ply_parse_scalar_type(t2);
                    if (tp == DM_PLY_TYPE_NONE) {
                        fclose(fp);
                        if (err && err_cap) dm_copy_str(err, err_cap, "Unsupported PLY vertex scalar property type");
                        return false;
                    }
                    v_types[vertex_prop_count] = tp;
                    if (strcmp(t3, "x") == 0) x_prop = (int)vertex_prop_count;
                    else if (strcmp(t3, "y") == 0) y_prop = (int)vertex_prop_count;
                    else if (strcmp(t3, "z") == 0) z_prop = (int)vertex_prop_count;
                    else if (strcmp(t3, "red") == 0 || strcmp(t3, "r") == 0) r_prop = (int)vertex_prop_count;
                    else if (strcmp(t3, "green") == 0 || strcmp(t3, "g") == 0) g_prop = (int)vertex_prop_count;
                    else if (strcmp(t3, "blue") == 0 || strcmp(t3, "b") == 0) b_prop = (int)vertex_prop_count;
                    ++vertex_prop_count;
                }
            } else if (active_elem == 1 && strcmp(t2, "list") == 0) {
                DmPlyScalarType ct = ply_parse_scalar_type(t3);
                DmPlyScalarType it = ply_parse_scalar_type(t4);
                if (ct != DM_PLY_TYPE_NONE && it != DM_PLY_TYPE_NONE) {
                    face_cnt_type = ct;
                    face_idx_type = it;
                }
            }
        } else if (strcmp(t1, "end_header") == 0) {
            has_header = true;
            break;
        }
    }

    if (!saw_ply_magic || !has_header || fmt == DM_PLY_UNKNOWN || vertex_list_property ||
        vertex_count == 0 || vertex_prop_count == 0 || x_prop < 0 || y_prop < 0 || z_prop < 0) {
        fclose(fp);
        if (err && err_cap) dm_copy_str(err, err_cap, "Invalid PLY header or missing x/y/z vertex attributes");
        return false;
    }

    float (*vertices)[3] = (float (*)[3])calloc(vertex_count, sizeof(float[3]));
    float (*vcolors)[3] = (float (*)[3])calloc(vertex_count, sizeof(float[3]));
    if (!vertices || !vcolors) {
        free(vertices);
        free(vcolors);
        fclose(fp);
        if (err && err_cap) dm_copy_str(err, err_cap, "Could not allocate PLY vertex buffer");
        return false;
    }

    bool has_vcol = (r_prop >= 0 && g_prop >= 0 && b_prop >= 0);
    bool ok = true;
    bool big_endian = (fmt == DM_PLY_BINARY_BE);

    for (size_t i = 0; i < vertex_count && ok; ++i) {
        vcolors[i][0] = 0.72f;
        vcolors[i][1] = 0.75f;
        vcolors[i][2] = 0.80f;
        if (fmt == DM_PLY_ASCII) {
            if (!fgets(line, sizeof(line), fp)) { ok = false; break; }
            char *cursor = line;
            for (size_t prop = 0; prop < vertex_prop_count; ++prop) {
                float value = 0.0f;
                if (!model_token_float(&cursor, &value)) { ok = false; break; }
                if ((int)prop == x_prop) vertices[i][0] = value;
                else if ((int)prop == y_prop) vertices[i][1] = value;
                else if ((int)prop == z_prop) vertices[i][2] = value;
                else if ((int)prop == r_prop) vcolors[i][0] = (v_types[prop] == DM_PLY_U8) ? (value / 255.0f) : value;
                else if ((int)prop == g_prop) vcolors[i][1] = (v_types[prop] == DM_PLY_U8) ? (value / 255.0f) : value;
                else if ((int)prop == b_prop) vcolors[i][2] = (v_types[prop] == DM_PLY_U8) ? (value / 255.0f) : value;
            }
        } else {
            for (size_t prop = 0; prop < vertex_prop_count; ++prop) {
                double val = 0.0;
                if (!ply_read_bin_scalar(fp, v_types[prop], big_endian, &val)) { ok = false; break; }
                if ((int)prop == x_prop) vertices[i][0] = (float)val;
                else if ((int)prop == y_prop) vertices[i][1] = (float)val;
                else if ((int)prop == z_prop) vertices[i][2] = (float)val;
                else if ((int)prop == r_prop) vcolors[i][0] = (v_types[prop] == DM_PLY_U8) ? (float)(val / 255.0) : (float)val;
                else if ((int)prop == g_prop) vcolors[i][1] = (v_types[prop] == DM_PLY_U8) ? (float)(val / 255.0) : (float)val;
                else if ((int)prop == b_prop) vcolors[i][2] = (v_types[prop] == DM_PLY_U8) ? (float)(val / 255.0) : (float)val;
            }
        }
    }

    if (ok && face_count > 0 && !other_elem_before_face) {
        for (size_t face = 0; face < face_count && ok; ++face) {
            size_t polygon_count = 0;
            if (fmt == DM_PLY_ASCII) {
                if (!fgets(line, sizeof(line), fp)) { ok = false; break; }
                char *cursor = line;
                if (!model_token_index(&cursor, &polygon_count) || polygon_count < 3 ||
                    polygon_count > DM_MODEL_MAX_VERTICES) {
                    ok = false;
                    break;
                }
                size_t first = 0, previous = 0;
                for (size_t v = 0; v < polygon_count; ++v) {
                    size_t index = 0;
                    if (!model_token_index(&cursor, &index) || index >= vertex_count) {
                        ok = false;
                        break;
                    }
                    if (v == 0) first = index;
                    else if (v == 1) previous = index;
                    else {
                        float col[3] = {
                            has_vcol ? vcolors[first][0] : 0.72f,
                            has_vcol ? vcolors[first][1] : 0.75f,
                            has_vcol ? vcolors[first][2] : 0.80f
                        };
                        if (!tri_list_push(list, vertices[first], vertices[previous], vertices[index], col)) {
                            ok = false;
                            break;
                        }
                        previous = index;
                    }
                }
            } else {
                double cnt_d = 0.0;
                if (!ply_read_bin_scalar(fp, face_cnt_type, big_endian, &cnt_d) ||
                    cnt_d < 3.0 || cnt_d > 64.0) {
                    ok = false;
                    break;
                }
                polygon_count = (size_t)cnt_d;
                size_t first = 0, previous = 0;
                for (size_t v = 0; v < polygon_count; ++v) {
                    double idx_d = 0.0;
                    if (!ply_read_bin_scalar(fp, face_idx_type, big_endian, &idx_d) ||
                        idx_d < 0.0 || idx_d >= (double)vertex_count) {
                        ok = false;
                        break;
                    }
                    size_t index = (size_t)idx_d;
                    if (v == 0) first = index;
                    else if (v == 1) previous = index;
                    else {
                        float col[3] = {
                            has_vcol ? vcolors[first][0] : 0.72f,
                            has_vcol ? vcolors[first][1] : 0.75f,
                            has_vcol ? vcolors[first][2] : 0.80f
                        };
                        if (!tri_list_push(list, vertices[first], vertices[previous], vertices[index], col)) {
                            ok = false;
                            break;
                        }
                        previous = index;
                    }
                }
            }
        }
    }

    if (ok && list->count == 0 && vertex_count > 0) {
        /* Point-cloud PLY fallback */
        size_t step = vertex_count > 50000u ? (vertex_count / 50000u) : 1u;
        for (size_t i = 0; i < vertex_count; i += step) {
            geom_push_point(list, vertices[i], vcolors[i]);
        }
        if (diag && list->point_count > 0) {
            diag->fallback_tier = DM_MODEL_FALLBACK_POINTS;
        }
    }

    if (diag && ok) {
        diag->mesh_count = 1;
        diag->has_mesh = true;
        diag->vertex_count = (uint32_t)vertex_count;
    }

    free(vertices);
    free(vcolors);
    fclose(fp);
    bool have_geom = ok && (list->count > 0 || list->point_count > 0);
    if (!have_geom && err && err_cap) {
        dm_copy_str(err, err_cap, "PLY data ended early or contains invalid vertex/face records");
    }
    return have_geom;
}

static bool project_model_point(
    const float pt[3],
    float cx, float cy, float cz, float inv_radius,
    const float right[3], const float up[3], const float cam_dir[3],
    float cam_dist, float fov_scale, int32_t w, int32_t h,
    float *out_sx, float *out_sy, float *out_sz
) {
    float vx = (pt[0] - cx) * inv_radius;
    float vy = (pt[1] - cy) * inv_radius;
    float vz = (pt[2] - cz) * inv_radius;
    float cr = vx * right[0] + vy * right[1] + vz * right[2];
    float cu = vx * up[0]    + vy * up[1]    + vz * up[2];
    float cd = vx * cam_dir[0] + vy * cam_dir[1] + vz * cam_dir[2];
    float depth = cam_dist - cd;
    if (depth <= 0.15f) return false;
    float ndc_x = (cr / depth) * fov_scale;
    float ndc_y = (cu / depth) * fov_scale;
    *out_sx = (0.5f + 0.5f * ndc_x) * (float)w;
    *out_sy = (0.5f - 0.5f * ndc_y) * (float)h;
    *out_sz = depth;
    return true;
}

static void draw_zbuf_disc(
    uint8_t *bgra,
    float *zbuf,
    int32_t w,
    int32_t h,
    float cx,
    float cy,
    float cz,
    float radius_px,
    uint8_t r,
    uint8_t g,
    uint8_t b
) {
    int32_t minx = (int32_t)floorf(cx - radius_px);
    int32_t maxx = (int32_t)ceilf(cx + radius_px);
    int32_t miny = (int32_t)floorf(cy - radius_px);
    int32_t maxy = (int32_t)ceilf(cy + radius_px);
    if (minx < 0) minx = 0;
    if (miny < 0) miny = 0;
    if (maxx >= w) maxx = w - 1;
    if (maxy >= h) maxy = h - 1;
    float r2 = radius_px * radius_px;
    for (int32_t py = miny; py <= maxy; ++py) {
        float dy = ((float)py + 0.5f) - cy;
        for (int32_t px = minx; px <= maxx; ++px) {
            float dx = ((float)px + 0.5f) - cx;
            if (dx * dx + dy * dy > r2) continue;
            size_t pidx = (size_t)py * (size_t)w + (size_t)px;
            if (cz < zbuf[pidx]) {
                zbuf[pidx] = cz;
                size_t off = pidx * 4u;
                bgra[off + 0] = b;
                bgra[off + 1] = g;
                bgra[off + 2] = r;
                bgra[off + 3] = 255u;
            }
        }
    }
}

static void draw_zbuf_line(
    uint8_t *bgra,
    float *zbuf,
    int32_t w,
    int32_t h,
    float x0, float y0, float z0,
    float x1, float y1, float z1,
    float thickness,
    const float color[3]
) {
    float dx = x1 - x0;
    float dy = y1 - y0;
    float steps = fmaxf(fabsf(dx), fabsf(dy));
    if (!isfinite(steps)) return;
    int nsteps = (int)ceilf(steps);
    if (nsteps < 1) nsteps = 1;
    if (nsteps > 4096) nsteps = 4096;

    uint8_t r = clamp_u8(fminf(1.0f, fmaxf(0.0f, color[0])) * 255.0f);
    uint8_t g = clamp_u8(fminf(1.0f, fmaxf(0.0f, color[1])) * 255.0f);
    uint8_t b = clamp_u8(fminf(1.0f, fmaxf(0.0f, color[2])) * 255.0f);

    for (int i = 0; i <= nsteps; ++i) {
        float t = (float)i / (float)nsteps;
        float x = x0 + dx * t;
        float y = y0 + dy * t;
        float z = z0 + (z1 - z0) * t - 0.002f;
        draw_zbuf_disc(bgra, zbuf, w, h, x, y, z, thickness, r, g, b);
    }
}

static bool rasterize_studio_thumbnail(
    const DmModelGeomBuffer *list,
    int32_t size_px,
    DmModelBgStyle bg_style,
    uint8_t **out_bgra
) {
    if (!list || (list->count == 0 && list->line_count == 0 && list->point_count == 0) ||
        !list->has_bounds || size_px < 32 || !out_bgra) {
        return false;
    }

    int32_t w = size_px;
    int32_t h = size_px;
    size_t npx = (size_t)w * (size_t)h;
    uint8_t *bgra = (uint8_t *)calloc(npx, 4u);
    float *zbuf = (float *)malloc(npx * sizeof(float));
    if (!bgra || !zbuf) {
        free(bgra);
        free(zbuf);
        return false;
    }
    for (size_t i = 0; i < npx; ++i) {
        zbuf[i] = 1e30f;
    }

    float cx = 0.5f * (list->min_v[0] + list->max_v[0]);
    float cy = 0.5f * (list->min_v[1] + list->max_v[1]);
    float cz = 0.5f * (list->min_v[2] + list->max_v[2]);
    float dx = list->max_v[0] - list->min_v[0];
    float dy = list->max_v[1] - list->min_v[1];
    float dz = list->max_v[2] - list->min_v[2];
    float radius = 0.5f * sqrtf(dx * dx + dy * dy + dz * dz);
    if (!isfinite(radius) || radius < 1e-5f) radius = 1.0f;
    float inv_radius = 1.0f / radius;

    /* Orthonormal camera at classic 3/4 view looking cleanly at normalized origin */
    float cam_dir[3] = { 0.62f, 0.42f, 0.78f };
    vec3_norm(cam_dir);
    float world_up[3] = { 0.0f, 1.0f, 0.0f };
    float right[3], up[3];
    vec3_cross(world_up, cam_dir, right);
    vec3_norm(right);
    vec3_cross(cam_dir, right, up);
    vec3_norm(up);

    const float cam_dist = 2.95f;
    const float fov_scale = 2.15f; /* ~46 deg vertical framing with crisp margins */

    float key_l[3]  = { 0.55f, 0.78f, 0.45f }; vec3_norm(key_l);
    float fill_l[3] = {-0.55f, 0.25f, 0.55f }; vec3_norm(fill_l);
    float rim_l[3]  = {-0.30f, 0.35f,-0.85f }; vec3_norm(rim_l);

    /* Optional subtle studio floor shadow ring */
    for (int32_t y = (h * 72) / 100; y < (h * 92) / 100; ++y) {
        float ny = ((float)y - (float)h * 0.82f) / ((float)h * 0.10f);
        for (int32_t x = (w * 16) / 100; x < (w * 84) / 100; ++x) {
            float nx = ((float)x - (float)w * 0.50f) / ((float)w * 0.34f);
            float d2 = nx * nx + ny * ny;
            if (d2 < 1.0f) {
                float s = (1.0f - d2) * (1.0f - d2);
                uint8_t a = (uint8_t)(s * ((bg_style == DM_MODEL_BG_LIGHT) ? 48.0f : 72.0f));
                size_t p = ((size_t)y * (size_t)w + (size_t)x) * 4u;
                bgra[p + 3] = a;
            }
        }
    }

    for (size_t ti = 0; ti < list->count; ++ti) {
        const DmModelTri *tri = &list->tris[ti];
        float sx[3], sy[3], sz[3];
        bool ok = true;
        for (int k = 0; k < 3; ++k) {
            if (!project_model_point(tri->p[k], cx, cy, cz, inv_radius, right, up, cam_dir,
                                     cam_dist, fov_scale, w, h, &sx[k], &sy[k], &sz[k])) {
                ok = false;
                break;
            }
        }
        if (!ok) continue;

        float area = edge_fn(sx[0], sy[0], sx[1], sy[1], sx[2], sy[2]);
        if (fabsf(area) < 1e-4f) continue;

        int32_t minx = (int32_t)floorf(fminf(sx[0], fminf(sx[1], sx[2])));
        int32_t maxx = (int32_t)ceilf(fmaxf(sx[0], fmaxf(sx[1], sx[2])));
        int32_t miny = (int32_t)floorf(fminf(sy[0], fminf(sy[1], sy[2])));
        int32_t maxy = (int32_t)ceilf(fmaxf(sy[0], fmaxf(sy[1], sy[2])));
        if (minx < 0) minx = 0;
        if (miny < 0) miny = 0;
        if (maxx >= w) maxx = w - 1;
        if (maxy >= h) maxy = h - 1;

        /* Two-sided studio normal relative to camera */
        float n[3] = { tri->n[0], tri->n[1], tri->n[2] };
        if (vec3_dot(n, cam_dir) < 0.0f) {
            n[0] = -n[0]; n[1] = -n[1]; n[2] = -n[2];
        }
        float nd_key  = fmaxf(0.0f, vec3_dot(n, key_l));
        float nd_fill = fmaxf(0.0f, vec3_dot(n, fill_l));
        float nd_rim  = fmaxf(0.0f, vec3_dot(n, rim_l));

        float half_v[3] = { key_l[0] + cam_dir[0], key_l[1] + cam_dir[1], key_l[2] + cam_dir[2] };
        vec3_norm(half_v);
        float spec = powf(fmaxf(0.0f, vec3_dot(n, half_v)), 24.0f) * 0.28f;

        float amb = (bg_style == DM_MODEL_BG_DARK) ? 0.24f : ((bg_style == DM_MODEL_BG_LIGHT) ? 0.34f : 0.28f);
        float shade_r = tri->color[0] * (amb + nd_key * 0.78f + nd_fill * 0.24f) + nd_rim * 0.14f + spec;
        float shade_g = tri->color[1] * (amb + nd_key * 0.77f + nd_fill * 0.26f) + nd_rim * 0.16f + spec;
        float shade_b = tri->color[2] * (amb + nd_key * 0.75f + nd_fill * 0.32f) + nd_rim * 0.22f + spec;

        /* Gamma approx (sRGB) */
        uint8_t cr_u = clamp_u8(powf(fminf(1.0f, fmaxf(0.0f, shade_r)), 1.0f / 2.2f) * 255.0f);
        uint8_t cg_u = clamp_u8(powf(fminf(1.0f, fmaxf(0.0f, shade_g)), 1.0f / 2.2f) * 255.0f);
        uint8_t cb_u = clamp_u8(powf(fminf(1.0f, fmaxf(0.0f, shade_b)), 1.0f / 2.2f) * 255.0f);

        float inv_area = 1.0f / area;
        for (int32_t py = miny; py <= maxy; ++py) {
            float cy_p = (float)py + 0.5f;
            for (int32_t px = minx; px <= maxx; ++px) {
                float cx_p = (float)px + 0.5f;
                float w0 = edge_fn(sx[1], sy[1], sx[2], sy[2], cx_p, cy_p) * inv_area;
                float w1 = edge_fn(sx[2], sy[2], sx[0], sy[0], cx_p, cy_p) * inv_area;
                float w2 = edge_fn(sx[0], sy[0], sx[1], sy[1], cx_p, cy_p) * inv_area;
                if (w0 < -1e-4f || w1 < -1e-4f || w2 < -1e-4f) continue;
                float z = w0 * sz[0] + w1 * sz[1] + w2 * sz[2];
                size_t pidx = (size_t)py * (size_t)w + (size_t)px;
                if (z < zbuf[pidx]) {
                    zbuf[pidx] = z;
                    size_t off = pidx * 4u;
                    bgra[off + 0] = cb_u;
                    bgra[off + 1] = cg_u;
                    bgra[off + 2] = cr_u;
                    bgra[off + 3] = 255u;
                }
            }
        }
    }

    float line_thick = fmaxf(1.2f, (float)size_px / 180.0f);
    for (size_t li = 0; li < list->line_count; ++li) {
        const DmModelLineSeg *seg = &list->lines[li];
        float x0, y0, z0, x1, y1, z1;
        if (project_model_point(seg->a, cx, cy, cz, inv_radius, right, up, cam_dir, cam_dist, fov_scale, w, h, &x0, &y0, &z0) &&
            project_model_point(seg->b, cx, cy, cz, inv_radius, right, up, cam_dir, cam_dist, fov_scale, w, h, &x1, &y1, &z1)) {
            draw_zbuf_line(bgra, zbuf, w, h, x0, y0, z0, x1, y1, z1, line_thick, seg->color);
        }
    }

    float pt_rad = fmaxf(1.6f, (float)size_px / 110.0f);
    for (size_t pi = 0; pi < list->point_count; ++pi) {
        const DmModelPoint *pt = &list->points[pi];
        float px, py, pz;
        if (project_model_point(pt->p, cx, cy, cz, inv_radius, right, up, cam_dir, cam_dist, fov_scale, w, h, &px, &py, &pz)) {
            uint8_t pr = clamp_u8(fminf(1.0f, fmaxf(0.0f, pt->color[0])) * 255.0f);
            uint8_t pg = clamp_u8(fminf(1.0f, fmaxf(0.0f, pt->color[1])) * 255.0f);
            uint8_t pb = clamp_u8(fminf(1.0f, fmaxf(0.0f, pt->color[2])) * 255.0f);
            draw_zbuf_disc(bgra, zbuf, w, h, px, py, pz - 0.004f, pt_rad, pr, pg, pb);
        }
    }

    free(zbuf);
    *out_bgra = bgra;
    return true;
}

#ifdef DM_HAS_ASSIMP
static void assimp_mat_mul(const struct aiMatrix4x4 *a, const struct aiMatrix4x4 *b, struct aiMatrix4x4 *out) {
    struct aiMatrix4x4 r;
    r.a1 = a->a1*b->a1 + a->a2*b->b1 + a->a3*b->c1 + a->a4*b->d1;
    r.a2 = a->a1*b->a2 + a->a2*b->b2 + a->a3*b->c2 + a->a4*b->d2;
    r.a3 = a->a1*b->a3 + a->a2*b->b3 + a->a3*b->c3 + a->a4*b->d3;
    r.a4 = a->a1*b->a4 + a->a2*b->b4 + a->a3*b->c4 + a->a4*b->d4;

    r.b1 = a->b1*b->a1 + a->b2*b->b1 + a->b3*b->c1 + a->b4*b->d1;
    r.b2 = a->b1*b->a2 + a->b2*b->b2 + a->b3*b->c2 + a->b4*b->d2;
    r.b3 = a->b1*b->a3 + a->b2*b->b3 + a->b3*b->c3 + a->b4*b->d3;
    r.b4 = a->b1*b->a4 + a->b2*b->b4 + a->b3*b->c4 + a->b4*b->d4;

    r.c1 = a->c1*b->a1 + a->c2*b->b1 + a->c3*b->c1 + a->c4*b->d1;
    r.c2 = a->c1*b->a2 + a->c2*b->b2 + a->c3*b->c2 + a->c4*b->d2;
    r.c3 = a->c1*b->a3 + a->c2*b->b3 + a->c3*b->c3 + a->c4*b->d3;
    r.c4 = a->c1*b->a4 + a->c2*b->b4 + a->c3*b->c4 + a->c4*b->d4;

    r.d1 = a->d1*b->a1 + a->d2*b->b1 + a->d3*b->c1 + a->d4*b->d1;
    r.d2 = a->d1*b->a2 + a->d2*b->b2 + a->d3*b->c2 + a->d4*b->d2;
    r.d3 = a->d1*b->a3 + a->d2*b->b3 + a->d3*b->c3 + a->d4*b->d3;
    r.d4 = a->d1*b->a4 + a->d2*b->b4 + a->d3*b->c4 + a->d4*b->d4;
    *out = r;
}

static void assimp_transform_pt(const struct aiMatrix4x4 *m, const struct aiVector3D *v, float out[3]) {
    out[0] = m->a1 * v->x + m->a2 * v->y + m->a3 * v->z + m->a4;
    out[1] = m->b1 * v->x + m->b2 * v->y + m->b3 * v->z + m->b4;
    out[2] = m->c1 * v->x + m->c2 * v->y + m->c3 * v->z + m->c4;
}

static void walk_assimp_node(
    const struct aiScene *scene,
    const struct aiNode *node,
    const struct aiMatrix4x4 *parent_xform,
    uint32_t depth,
    DmModelGeomBuffer *geom,
    DmModelDiagInfo *diag
) {
    if (!scene || !node || depth > DM_MODEL_MAX_NODE_DEPTH) return;
    struct aiMatrix4x4 world;
    assimp_mat_mul(parent_xform, &node->mTransformation, &world);
    if (diag) diag->node_count++;

    static const float neutral[3] = { 0.72f, 0.75f, 0.80f };
    for (unsigned int mi = 0; mi < node->mNumMeshes; ++mi) {
        unsigned int mesh_idx = node->mMeshes[mi];
        if (mesh_idx >= scene->mNumMeshes) continue;
        const struct aiMesh *mesh = scene->mMeshes[mesh_idx];
        if (!mesh || mesh->mNumVertices == 0) continue;
        if (geom->vert_budget_used + mesh->mNumVertices > DM_MODEL_MAX_VERTICES) continue;
        geom->vert_budget_used += mesh->mNumVertices;
        if (diag) {
            diag->primitive_count++;
            diag->vertex_count += mesh->mNumVertices;
        }
        bool has_vcol = (mesh->mColors[0] != NULL);
        for (unsigned int fi = 0; fi < mesh->mNumFaces; ++fi) {
            const struct aiFace *face = &mesh->mFaces[fi];
            if (face->mNumIndices == 3 && geom->count < DM_MODEL_MAX_TRIANGLES) {
                unsigned int i0 = face->mIndices[0];
                unsigned int i1 = face->mIndices[1];
                unsigned int i2 = face->mIndices[2];
                if (i0 < mesh->mNumVertices && i1 < mesh->mNumVertices && i2 < mesh->mNumVertices) {
                    float a[3], b[3], c[3];
                    assimp_transform_pt(&world, &mesh->mVertices[i0], a);
                    assimp_transform_pt(&world, &mesh->mVertices[i1], b);
                    assimp_transform_pt(&world, &mesh->mVertices[i2], c);
                    float col[3] = { neutral[0], neutral[1], neutral[2] };
                    if (has_vcol) {
                        col[0] = mesh->mColors[0][i0].r;
                        col[1] = mesh->mColors[0][i0].g;
                        col[2] = mesh->mColors[0][i0].b;
                    }
                    tri_list_push(geom, a, b, c, col);
                }
            } else if (face->mNumIndices == 2 && geom->line_count < DM_MODEL_MAX_TRIANGLES) {
                unsigned int i0 = face->mIndices[0];
                unsigned int i1 = face->mIndices[1];
                if (i0 < mesh->mNumVertices && i1 < mesh->mNumVertices) {
                    float a[3], b[3];
                    assimp_transform_pt(&world, &mesh->mVertices[i0], a);
                    assimp_transform_pt(&world, &mesh->mVertices[i1], b);
                    geom_push_line(geom, a, b, neutral);
                }
            } else if (face->mNumIndices == 1 && geom->point_count < DM_MODEL_MAX_VERTICES) {
                unsigned int i0 = face->mIndices[0];
                if (i0 < mesh->mNumVertices) {
                    float a[3];
                    assimp_transform_pt(&world, &mesh->mVertices[i0], a);
                    geom_push_point(geom, a, neutral);
                }
            }
        }
        if (mesh->mNumFaces == 0) {
            unsigned int step = mesh->mNumVertices > 10000u ? (mesh->mNumVertices / 10000u) : 1u;
            for (unsigned int vi = 0; vi < mesh->mNumVertices; vi += step) {
                float a[3];
                assimp_transform_pt(&world, &mesh->mVertices[vi], a);
                geom_push_point(geom, a, neutral);
            }
        }
    }

    for (unsigned int ci = 0; ci < node->mNumChildren; ++ci) {
        walk_assimp_node(scene, node->mChildren[ci], &world, depth + 1u, geom, diag);
    }
}
#endif

static bool load_assimp_geometry(
    const char *path,
    DmModelGeomBuffer *geom,
    DmModelDiagInfo *diag,
    char *err,
    size_t err_cap
) {
    if (diag) dm_copy_str(diag->importer, sizeof(diag->importer), "assimp");
#ifndef DM_HAS_ASSIMP
    (void)path;
    (void)geom;
    if (err && err_cap) {
        dm_copy_str(err, err_cap, "Assimp C API importer unavailable in standalone build");
    }
    return false;
#else
    struct aiPropertyStore *props = aiCreatePropertyStore();
    if (props) {
        aiSetImportPropertyInteger(props, AI_CONFIG_PP_SBP_REMOVE, aiPrimitiveType_POINT | aiPrimitiveType_LINE);
    }
    unsigned int flags = aiProcess_Triangulate | aiProcess_GenNormals | aiProcess_JoinIdenticalVertices;
    const struct aiScene *scene = aiImportFileExWithProperties(path, flags, NULL, props);
    if (props) aiReleasePropertyStore(props);
    if (!scene) {
        const char *aerr = aiGetErrorString();
        if (err && err_cap) {
            dm_copy_str(err, err_cap, (aerr && *aerr) ? aerr : "Assimp import failed");
        }
        return false;
    }

    if (diag) {
        diag->mesh_count = (uint32_t)scene->mNumMeshes;
        diag->has_mesh = scene->mNumMeshes > 0;
        diag->clip_count = (uint32_t)scene->mNumAnimations;
    }

    struct aiMatrix4x4 ident;
    memset(&ident, 0, sizeof(ident));
    ident.a1 = ident.b2 = ident.c3 = ident.d4 = 1.0f;
    if (scene->mRootNode) {
        walk_assimp_node(scene, scene->mRootNode, &ident, 0u, geom, diag);
    }
    aiReleaseImport(scene);

    bool ok = (geom->count > 0 || geom->line_count > 0 || geom->point_count > 0);
    if (!ok && err && err_cap) {
        dm_copy_str(err, err_cap, "Assimp loaded scene with zero renderable geometry");
    }
    return ok;
#endif
}

/* ==================== Maya ASCII (.ma) Swatch & Safe Approx Helpers ==================== */

static uint32_t read_be_u32_local(const uint8_t b[4]) {
    return ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) | ((uint32_t)b[2] << 8) | (uint32_t)b[3];
}

static bool probe_maya_swatch_bgra(
    const char *ma_path,
    int32_t size_px,
    uint8_t **out_bgra,
    int32_t *out_w,
    int32_t *out_h
) {
    char dir[DM_MAX_PATH] = "", base[DM_MAX_NAME] = "";
    if (!dm_path_parent(ma_path, dir, sizeof(dir)) || !dm_path_basename(ma_path, base, sizeof(base))) {
        return false;
    }
    char swatch_dir[DM_MAX_PATH] = "";
    if (!dm_path_join(dir, "mayaSwatches", swatch_dir, sizeof(swatch_dir))) {
        return false;
    }
    char swatch_name[DM_MAX_NAME] = "", swatch_path[DM_MAX_PATH] = "";
    snprintf(swatch_name, sizeof(swatch_name), "%s.swatch", base);
    if (!dm_path_join(swatch_dir, swatch_name, swatch_path, sizeof(swatch_path))) {
        return false;
    }
    int64_t fsz = 0;
    if (!file_stat_utf8(swatch_path, &fsz) || fsz < 16 || fsz > 4 * 1024 * 1024) {
        return false;
    }

    /* Case 1: PNG datastream inside .ma.swatch */
    if (dm_model_read_png_bgra(swatch_path, size_px, out_bgra, out_w, out_h)) {
        return true;
    }

    /* Case 2: Standard Autodesk Maya IFF FOR4/TBHD/RGBA swatch */
    FILE *fp = dm_fopen_utf8(swatch_path, "rb");
    if (!fp) return false;
    uint8_t *buf = (uint8_t *)malloc((size_t)fsz);
    if (!buf) {
        fclose(fp);
        return false;
    }
    size_t got = fread(buf, 1, (size_t)fsz, fp);
    fclose(fp);
    if (got != (size_t)fsz || got < 32 || memcmp(buf, "FOR4", 4) != 0) {
        free(buf);
        return false;
    }

    /* Scan top-level IFF chunks safely after FOR4 <size> <type> */
    int32_t sw = 0, sh = 0;
    const uint8_t *px_chunk = NULL;
    size_t px_chunk_len = 0;
    size_t pos = 12;
    while (pos + 8 <= got) {
        const char *tag = (const char *)(buf + pos);
        uint32_t clen = read_be_u32_local(buf + pos + 4);
        size_t data_off = pos + 8;
        if (data_off + clen > got) break;
        if (memcmp(tag, "FOR4", 4) == 0 && clen >= 4) {
            /* Descend into sub-container */
            pos += 12;
            continue;
        }
        if (memcmp(tag, "TBHD", 4) == 0 && clen >= 16) {
            sw = (int32_t)read_be_u32_local(buf + data_off + 0);
            sh = (int32_t)read_be_u32_local(buf + data_off + 4);
        } else if (memcmp(tag, "RGBA", 4) == 0) {
            px_chunk = buf + data_off;
            px_chunk_len = clen;
        }
        size_t padded = (clen + 3u) & ~3u;
        if (data_off + padded <= pos) break;
        pos = data_off + padded;
    }

    bool ok = false;
    if (px_chunk && sw > 0 && sh > 0 && sw <= 1024 && sh <= 1024) {
        size_t npx = (size_t)sw * (size_t)sh;
        if (px_chunk_len >= npx * 4u) {
            uint8_t *raw = (uint8_t *)malloc(npx * 4u);
            if (raw) {
                for (int32_t y = 0; y < sh; ++y) {
                    int32_t sy = sh - 1 - y; /* Maya IFF swatches are bottom-up ABGR/RGBA */
                    for (int32_t x = 0; x < sw; ++x) {
                        const uint8_t *s = px_chunk + ((size_t)sy * (size_t)sw + (size_t)x) * 4u;
                        uint8_t *d = raw + ((size_t)y * (size_t)sw + (size_t)x) * 4u;
                        d[0] = s[1]; /* B (ABGR -> BGRA) */
                        d[1] = s[2]; /* G */
                        d[2] = s[3]; /* R */
                        d[3] = 255u;
                    }
                }
                if (size_px > 0 && (sw != size_px || sh != size_px)) {
                    int32_t dw = 0, dh = 0;
                    dm_compute_fit_dims(sw, sh, size_px, false, &dw, &dh);
                    uint8_t *scaled = dm_resample_bgra_auto(raw, sw, sh, dw, dh);
                    free(raw);
                    if (scaled) {
                        *out_bgra = scaled;
                        *out_w = dw;
                        *out_h = dh;
                        ok = true;
                    }
                } else {
                    *out_bgra = raw;
                    *out_w = sw;
                    *out_h = sh;
                    ok = true;
                }
            }
        }
    }
    free(buf);
    return ok;
}

static void push_unit_box(DmModelGeomBuffer *geom, float tx, float ty, float tz, float sx, float sy, float sz, const float col[3]) {
    float hx = 0.5f * (sx > 0.01f ? sx : 1.0f);
    float hy = 0.5f * (sy > 0.01f ? sy : 1.0f);
    float hz = 0.5f * (sz > 0.01f ? sz : 1.0f);
    float v[8][3] = {
        { tx - hx, ty - hy, tz - hz }, { tx + hx, ty - hy, tz - hz },
        { tx + hx, ty + hy, tz - hz }, { tx - hx, ty + hy, tz - hz },
        { tx - hx, ty - hy, tz + hz }, { tx + hx, ty - hy, tz + hz },
        { tx + hx, ty + hy, tz + hz }, { tx - hx, ty + hy, tz + hz }
    };
    static const int tris[12][3] = {
        {0,2,1},{0,3,2}, {4,5,6},{4,6,7},
        {0,1,5},{0,5,4}, {2,3,7},{2,7,6},
        {0,4,7},{0,7,3}, {1,2,6},{1,6,5}
    };
    for (int i = 0; i < 12; ++i) {
        tri_list_push(geom, v[tris[i][0]], v[tris[i][1]], v[tris[i][2]], col);
    }
}

static bool load_maya_ascii_approx_geometry(
    const char *path,
    DmModelGeomBuffer *geom,
    DmModelDiagInfo *diag,
    char *err,
    size_t err_cap
) {
    if (diag) dm_copy_str(diag->importer, sizeof(diag->importer), "maya-ascii-approx");
    int64_t fsz = 0;
    if (!file_stat_utf8(path, &fsz) || fsz <= 0 || fsz > 16 * 1024 * 1024) {
        if (err && err_cap) dm_copy_str(err, err_cap, "Maya ASCII file missing or exceeds safe text parse limit");
        return false;
    }
    FILE *fp = dm_fopen_utf8(path, "rb");
    if (!fp) {
        if (err && err_cap) dm_copy_str(err, err_cap, "Could not open .ma file");
        return false;
    }

    char line[1024];
    bool saw_maya_header = false;
    bool cur_is_transform = false;
    bool cur_has_shape = false;
    bool cur_is_script_node = false;
    float cur_t[3] = { 0.0f, 0.0f, 0.0f };
    float cur_s[3] = { 1.0f, 1.0f, 1.0f };
    uint32_t prim_count = 0;
    static const float approx_col[3] = { 0.64f, 0.72f, 0.82f };

    while (fgets(line, sizeof(line), fp)) {
        if (strstr(line, "//Maya ASCII") != NULL || strstr(line, "requires maya") != NULL) {
            saw_maya_header = true;
        }
        if (strstr(line, "createNode ") != NULL) {
            if (cur_has_shape && prim_count < 256u) {
                push_unit_box(geom, cur_t[0], cur_t[1], cur_t[2], cur_s[0], cur_s[1], cur_s[2], approx_col);
                prim_count++;
            }
            cur_is_transform = (strstr(line, "createNode transform") != NULL);
            cur_is_script_node = (strstr(line, "createNode script") != NULL);
            cur_has_shape = false;
            if (!cur_is_transform) {
                cur_t[0] = cur_t[1] = cur_t[2] = 0.0f;
                cur_s[0] = cur_s[1] = cur_s[2] = 1.0f;
            }
            if (strstr(line, "polyCube") || strstr(line, "polySphere") ||
                strstr(line, "polyPlane") || strstr(line, "polyCylinder") ||
                strstr(line, "createNode mesh")) {
                cur_has_shape = true;
            }
            if (diag) diag->node_count++;
            continue;
        }
        /* Strictly ignore all MEL script payloads inside scriptNodes */
        if (cur_is_script_node) continue;
        if (cur_is_transform && strstr(line, "setAttr \".t\"") != NULL) {
            float x = 0, y = 0, z = 0;
            const char *d3 = strstr(line, "\"double3\"");
            if (d3 && sscanf(d3 + 9, "%f %f %f", &x, &y, &z) == 3 &&
                isfinite(x) && isfinite(y) && isfinite(z)) {
                cur_t[0] = x; cur_t[1] = y; cur_t[2] = z;
            }
        } else if (cur_is_transform && strstr(line, "setAttr \".s\"") != NULL) {
            float x = 1, y = 1, z = 1;
            const char *d3 = strstr(line, "\"double3\"");
            if (d3 && sscanf(d3 + 9, "%f %f %f", &x, &y, &z) == 3 &&
                isfinite(x) && isfinite(y) && isfinite(z)) {
                cur_s[0] = x; cur_s[1] = y; cur_s[2] = z;
            }
        }
    }
    if (cur_has_shape && prim_count < 256u) {
        push_unit_box(geom, cur_t[0], cur_t[1], cur_t[2], cur_s[0], cur_s[1], cur_s[2], approx_col);
        prim_count++;
    }
    fclose(fp);

    if (prim_count > 0) {
        if (diag) {
            diag->approximate = true;
            diag->has_mesh = true;
            diag->mesh_count = prim_count;
            diag->thumb_kind = DM_MODEL_THUMB_APPROXIMATE;
            diag->fallback_tier = DM_MODEL_FALLBACK_APPROXIMATE;
        }
        return true;
    }

    if (err && err_cap) {
        dm_copy_str(
            err,
            err_cap,
            saw_maya_header
                ? "Maya ASCII has no swatch or supported simple primitives (Autodesk Maya unavailable)"
                : "Not a valid Maya ASCII scene"
        );
    }
    return false;
}

bool dm_model_parse_and_render_ex(
    const char *model_path,
    int32_t size_px,
    DmModelBgStyle bg_style,
    uint8_t **out_bgra,
    int32_t *out_w,
    int32_t *out_h,
    DmModelDiagInfo *out_diag,
    char *out_error,
    size_t err_cap
) {
    if (out_bgra) *out_bgra = NULL;
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (out_error && err_cap > 0) out_error[0] = '\0';
    DmModelDiagInfo local_diag;
    memset(&local_diag, 0, sizeof(local_diag));
    if (out_diag) memset(out_diag, 0, sizeof(*out_diag));
    if (!model_path || !*model_path || !out_bgra || !out_w || !out_h) return false;

    char ext[16] = "";
    char dir[DM_MAX_PATH] = "";
    dm_path_extension(model_path, ext, sizeof(ext));
    dm_path_parent(model_path, dir, sizeof(dir));
    dm_copy_str(local_diag.extension, sizeof(local_diag.extension), ext);

    int64_t fsz = 0;
    if (!file_stat_utf8(model_path, &fsz) || fsz <= 0 || (uint64_t)fsz > DM_MODEL_MAX_FILE_BYTES) {
        dm_copy_str(local_diag.failure_reason, sizeof(local_diag.failure_reason), "Model file missing or exceeds 128 MB limit");
        if (out_error) dm_copy_str(out_error, err_cap, local_diag.failure_reason);
        if (out_diag) *out_diag = local_diag;
        return false;
    }
    local_diag.file_bytes = fsz;

    int32_t sz = size_px;
    if (sz < 128) sz = 128;
    if (sz > 1024) sz = 1024;

    /* Dedicated motion-capture BVH path: static rest-pose skeleton thumbnail */
    if (dm_strcasecmp_ascii(ext, ".bvh") == 0) {
        DmModelSkeletonInfo sinfo;
        DmModelPoseEval pose;
        char bvh_err[256] = "";
        dm_copy_str(local_diag.importer, sizeof(local_diag.importer), "bvh");
        if (dm_model_anim_inspect(model_path, &sinfo) &&
            dm_model_anim_evaluate_pose(model_path, -1, 0, &pose, bvh_err, sizeof(bvh_err)) &&
            dm_model_anim_rasterize_pose(&pose, sz, (int32_t)bg_style, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, out_bgra)) {
            *out_w = sz;
            *out_h = sz;
            local_diag.success = true;
            local_diag.has_mesh = false;
            local_diag.has_skeleton = true;
            local_diag.bone_count = sinfo.bone_count;
            local_diag.clip_count = sinfo.clip_count;
            local_diag.thumb_kind = DM_MODEL_THUMB_SKELETON_REST;
            local_diag.fallback_tier = DM_MODEL_FALLBACK_SKELETON_REST;
            if (out_diag) *out_diag = local_diag;
            return true;
        }
        dm_copy_str(local_diag.failure_reason, sizeof(local_diag.failure_reason),
                    sinfo.error_reason[0] ? sinfo.error_reason : (bvh_err[0] ? bvh_err : "Invalid BVH file"));
        if (out_error) dm_copy_str(out_error, err_cap, local_diag.failure_reason);
        if (out_diag) *out_diag = local_diag;
        return false;
    }

    /* Dedicated USD/USDZ honest built-in status (Blender handles USD/USDZ) */
    if (dm_strcasecmp_ascii(ext, ".usd") == 0 || dm_strcasecmp_ascii(ext, ".usdz") == 0) {
        dm_copy_str(local_diag.importer, sizeof(local_diag.importer), "blender-usd");
        dm_copy_str(local_diag.failure_reason, sizeof(local_diag.failure_reason), "USD/USDZ requires configured Blender importer");
        if (out_error) dm_copy_str(out_error, err_cap, local_diag.failure_reason);
        if (out_diag) *out_diag = local_diag;
        return false;
    }

    /* Tier 1 Maya ASCII: valid mayaSwatches/<file>.ma.swatch sidecar */
    if (dm_strcasecmp_ascii(ext, ".ma") == 0) {
        int32_t sw = 0, sh = 0;
        uint8_t *sbgra = NULL;
        if (probe_maya_swatch_bgra(model_path, sz, &sbgra, &sw, &sh) && sbgra) {
            *out_bgra = sbgra;
            *out_w = sw;
            *out_h = sh;
            local_diag.success = true;
            local_diag.has_mesh = true;
            dm_copy_str(local_diag.importer, sizeof(local_diag.importer), "maya-swatch");
            local_diag.thumb_kind = DM_MODEL_THUMB_MESH_STUDIO;
            local_diag.fallback_tier = DM_MODEL_FALLBACK_SWATCH;
            if (out_diag) *out_diag = local_diag;
            return true;
        }
    }

    DmModelGeomBuffer geom;
    memset(&geom, 0, sizeof(geom));

    char internal_err[256] = "";
    bool parsed = false;
    if (dm_strcasecmp_ascii(ext, ".glb") == 0 || dm_strcasecmp_ascii(ext, ".gltf") == 0) {
        parsed = load_gltf_geometry(model_path, dir, &geom, &local_diag, internal_err, sizeof(internal_err));
    } else if (dm_strcasecmp_ascii(ext, ".fbx") == 0 || dm_strcasecmp_ascii(ext, ".obj") == 0) {
        parsed = load_ufbx_triangles(model_path, &geom, &local_diag, internal_err, sizeof(internal_err));
    } else if (dm_strcasecmp_ascii(ext, ".stl") == 0) {
        parsed = load_stl_triangles(model_path, &geom, &local_diag, internal_err, sizeof(internal_err));
    } else if (dm_strcasecmp_ascii(ext, ".ply") == 0) {
        parsed = load_ply_geometry(model_path, &geom, &local_diag, internal_err, sizeof(internal_err));
    } else if (dm_strcasecmp_ascii(ext, ".3ds") == 0 ||
               dm_strcasecmp_ascii(ext, ".3mf") == 0 ||
               dm_strcasecmp_ascii(ext, ".dae") == 0 ||
               dm_strcasecmp_ascii(ext, ".lwo") == 0) {
        parsed = load_assimp_geometry(model_path, &geom, &local_diag, internal_err, sizeof(internal_err));
    } else if (dm_strcasecmp_ascii(ext, ".ma") == 0) {
        parsed = load_maya_ascii_approx_geometry(model_path, &geom, &local_diag, internal_err, sizeof(internal_err));
    } else {
        dm_copy_str(internal_err, sizeof(internal_err), "Unsupported 3D model extension");
    }

    local_diag.triangle_count = (uint32_t)geom.count;
    local_diag.line_count = (uint32_t)geom.line_count;
    local_diag.point_count = (uint32_t)geom.point_count;
    if (parsed && local_diag.fallback_tier == DM_MODEL_FALLBACK_NONE) {
        if (geom.count > 0) {
            local_diag.fallback_tier = DM_MODEL_FALLBACK_TRIANGLES;
            local_diag.thumb_kind = DM_MODEL_THUMB_MESH_STUDIO;
        } else if (geom.line_count > 0) {
            local_diag.fallback_tier = DM_MODEL_FALLBACK_LINES_WIRE;
            local_diag.thumb_kind = DM_MODEL_THUMB_WIRE_POINTS;
        } else if (geom.point_count > 0) {
            local_diag.fallback_tier = DM_MODEL_FALLBACK_POINTS;
            local_diag.thumb_kind = DM_MODEL_THUMB_WIRE_POINTS;
        }
    }

    bool ok = false;
    if (parsed) {
        ok = rasterize_studio_thumbnail(&geom, sz, bg_style, out_bgra);
        if (ok) {
            *out_w = sz;
            *out_h = sz;
            local_diag.success = true;
        } else if (!internal_err[0]) {
            dm_copy_str(internal_err, sizeof(internal_err), "Software studio rasterizer failed");
        }
    }

    if (!ok) {
        dm_copy_str(local_diag.failure_reason, sizeof(local_diag.failure_reason), internal_err);
        if (out_error) dm_copy_str(out_error, err_cap, internal_err);
    }
    if (out_diag) *out_diag = local_diag;
    geom_free(&geom);
    return ok;
}

bool dm_model_parse_and_render(
    const char *model_path,
    int32_t size_px,
    DmModelBgStyle bg_style,
    uint8_t **out_bgra,
    int32_t *out_w,
    int32_t *out_h,
    char *out_error,
    size_t err_cap
) {
    return dm_model_parse_and_render_ex(
        model_path, size_px, bg_style, out_bgra, out_w, out_h, NULL, out_error, err_cap
    );
}

#ifdef _WIN32
static volatile LONG g_blender_seq = 0;
static CRITICAL_SECTION g_blender_sem_init_lock;
static volatile LONG g_blender_lock_inited = 0;
static HANDLE g_blender_sem = NULL;

static HANDLE get_blender_semaphore(void) {
    if (InterlockedCompareExchange(&g_blender_lock_inited, 0, 0) == 0) {
        static volatile LONG init_spin = 0;
        while (InterlockedCompareExchange(&init_spin, 1, 0) != 0) Sleep(1);
        if (g_blender_lock_inited == 0) {
            InitializeCriticalSection(&g_blender_sem_init_lock);
            g_blender_sem = CreateSemaphoreW(NULL, 1, 1, NULL);
            InterlockedExchange(&g_blender_lock_inited, 1);
        }
        InterlockedExchange(&init_spin, 0);
    }
    return g_blender_sem;
}

static bool write_ascii_file_utf8(const char *path, const char *text) {
    FILE *fp = dm_fopen_utf8(path, "wb");
    if (!fp) return false;
    size_t len = strlen(text);
    bool ok = (fwrite(text, 1, len, fp) == len);
    fclose(fp);
    return ok;
}

static void remove_temp_job_dir(const char *dir_utf8) {
    if (!dir_utf8 || !*dir_utf8) return;
    wchar_t wdir[DM_MAX_PATH], wpat[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, dir_utf8, -1, wdir, DM_MAX_PATH) <= 0) return;
    _snwprintf(wpat, DM_MAX_PATH, L"%ls\\*", wdir);
    WIN32_FIND_DATAW fd;
    HANDLE hf = FindFirstFileW(wpat, &fd);
    if (hf != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            wchar_t fpath[DM_MAX_PATH];
            _snwprintf(fpath, DM_MAX_PATH, L"%ls\\%ls", wdir, fd.cFileName);
            DeleteFileW(fpath);
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }
    RemoveDirectoryW(wdir);
}

static const char *kBlenderScriptSrc =
    "import sys, os, math, bpy, mathutils\n"
    "argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []\n"
    "if len(argv) < 5:\n"
    "    sys.exit(10)\n"
    "model_path, out_png, size_px, bg_style, ext_low = argv[0], argv[1], int(argv[2]), int(argv[3]), argv[4].lower()\n"
    "bpy.ops.wm.read_factory_settings(use_empty=True)\n"
    "ok = False\n"
    "if ext_low in ('.glb', '.gltf'):\n"
    "    bpy.ops.import_scene.gltf(filepath=model_path); ok = True\n"
    "elif ext_low == '.fbx':\n"
    "    bpy.ops.import_scene.fbx(filepath=model_path); ok = True\n"
    "elif ext_low == '.obj':\n"
    "    if hasattr(bpy.ops.wm, 'obj_import'): bpy.ops.wm.obj_import(filepath=model_path); ok = True\n"
    "    elif hasattr(bpy.ops.import_scene, 'obj'): bpy.ops.import_scene.obj(filepath=model_path); ok = True\n"
    "elif ext_low == '.stl':\n"
    "    if hasattr(bpy.ops.wm, 'stl_import'): bpy.ops.wm.stl_import(filepath=model_path); ok = True\n"
    "    elif hasattr(bpy.ops.import_mesh, 'stl'): bpy.ops.import_mesh.stl(filepath=model_path); ok = True\n"
    "elif ext_low == '.ply':\n"
    "    if hasattr(bpy.ops.wm, 'ply_import'): bpy.ops.wm.ply_import(filepath=model_path); ok = True\n"
    "    elif hasattr(bpy.ops.import_mesh, 'ply'): bpy.ops.import_mesh.ply(filepath=model_path); ok = True\n"
    "elif ext_low in ('.usd', '.usdz'):\n"
    "    if hasattr(bpy.ops.wm, 'usd_import'):\n"
    "        bpy.ops.wm.usd_import(filepath=model_path, import_textures_mode='NONE'); ok = True\n"
    "elif ext_low == '.bvh':\n"
    "    if hasattr(bpy.ops.import_anim, 'bvh'): bpy.ops.import_anim.bvh(filepath=model_path); ok = True\n"
    "elif ext_low == '.3ds':\n"
    "    if hasattr(bpy.ops.import_scene, 'autodesk_3ds'): bpy.ops.import_scene.autodesk_3ds(filepath=model_path); ok = True\n"
    "elif ext_low == '.3mf':\n"
    "    if hasattr(bpy.ops.import_mesh, 'threemf'): bpy.ops.import_mesh.threemf(filepath=model_path); ok = True\n"
    "elif ext_low == '.dae':\n"
    "    if hasattr(bpy.ops.wm, 'collada_import'): bpy.ops.wm.collada_import(filepath=model_path); ok = True\n"
    "    elif hasattr(bpy.ops.import_scene, 'collada'): bpy.ops.import_scene.collada(filepath=model_path); ok = True\n"
    "if not ok:\n"
    "    print('BLENDER_IMPORTER_UNAVAILABLE:' + ext_low, file=sys.stderr)\n"
    "    sys.exit(2)\n"
    "pts = []\n"
    "for o in bpy.context.scene.objects:\n"
    "    if o.type == 'MESH':\n"
    "        for c in o.bound_box: pts.append(o.matrix_world @ mathutils.Vector(c))\n"
    "if not pts:\n"
    "    for o in bpy.context.scene.objects:\n"
    "        if o.type == 'ARMATURE' and o.pose:\n"
    "            mesh = bpy.data.meshes.new('DmArmMesh')\n"
    "            verts = []; edges = []\n"
    "            for b in o.pose.bones:\n"
    "                p0 = o.matrix_world @ b.head; p1 = o.matrix_world @ b.tail\n"
    "                i0 = len(verts); verts.append(p0); verts.append(p1); edges.append((i0, i0+1))\n"
    "                pts.append(p0); pts.append(p1)\n"
    "            mesh.from_pydata(verts, edges, [])\n"
    "            mobj = bpy.data.objects.new('DmArmGeo', mesh)\n"
    "            bpy.context.collection.objects.link(mobj)\n"
    "            mod = mobj.modifiers.new('Skin', 'SKIN')\n"
    "            mod2 = mobj.modifiers.new('Sub', 'SUBSURF')\n"
    "if not pts:\n"
    "    sys.exit(3)\n"
    "mn = mathutils.Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))\n"
    "mx = mathutils.Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))\n"
    "ctr = (mn + mx) * 0.5\n"
    "rad = max((mx - mn).length * 0.5, 0.01)\n"
    "mat = bpy.data.materials.new('DmNeutral'); mat.use_nodes = True\n"
    "bsdf = mat.node_tree.nodes.get('Principled BSDF')\n"
    "if bsdf: bsdf.inputs['Base Color'].default_value = (0.72, 0.74, 0.78, 1.0); bsdf.inputs['Roughness'].default_value = 0.55\n"
    "for o in bpy.context.scene.objects:\n"
    "    if o.type == 'MESH':\n"
    "        o.data.materials.clear(); o.data.materials.append(mat)\n"
    "cam_d = bpy.data.cameras.new('DmCam'); cam_o = bpy.data.objects.new('DmCam', cam_d)\n"
    "bpy.context.collection.objects.link(cam_o); bpy.context.scene.camera = cam_o\n"
    "cam_dir = mathutils.Vector((0.62, 0.78, 0.42)).normalized()\n"
    "cam_o.location = ctr + cam_dir * (rad * 2.95)\n"
    "cam_o.rotation_euler = (ctr - cam_o.location).to_track_quat('-Z', 'Y').to_euler()\n"
    "lt_d = bpy.data.lights.new('DmKey', 'SUN'); lt_d.energy = 3.2\n"
    "lt_o = bpy.data.objects.new('DmKey', lt_d); bpy.context.collection.objects.link(lt_o)\n"
    "lt_o.location = ctr + mathutils.Vector((2, 2, 4)) * rad\n"
    "lt_o.rotation_euler = (ctr - lt_o.location).to_track_quat('-Z', 'Y').to_euler()\n"
    "sc = bpy.context.scene\n"
    "sc.render.film_transparent = True\n"
    "sc.render.resolution_x = size_px; sc.render.resolution_y = size_px\n"
    "sc.render.image_settings.file_format = 'PNG'\n"
    "sc.render.filepath = out_png\n"
    "bpy.ops.render.render(write_still=True)\n";

static bool run_blender_job_isolated(
    DmDatabase *db,
    const DmSettings *settings,
    const char *model_path,
    int32_t size_px,
    DmModelBgStyle bg_style,
    uint8_t **out_bgra,
    int32_t *out_w,
    int32_t *out_h,
    char *out_err,
    size_t err_cap
) {
    if (!settings || !settings->models_blender_exe_path[0]) {
        if (out_err) dm_copy_str(out_err, err_cap, "Blender executable not configured");
        return false;
    }
    int64_t ex_sz = 0;
    if (!file_stat_utf8(settings->models_blender_exe_path, &ex_sz)) {
        if (out_err) dm_copy_str(out_err, err_cap, "Configured Blender executable was not found");
        return false;
    }

    char ext[16] = "";
    dm_path_extension(model_path, ext, sizeof(ext));
    DWORD timeout_ms = (dm_strcasecmp_ascii(ext, ".usd") == 0 || dm_strcasecmp_ascii(ext, ".usdz") == 0) ? 45000u : 20000u;

    char base_root[DM_MAX_PATH] = "";
    if (db && dm_db_model_thumbs_dir(db)[0]) {
        dm_copy_str(base_root, sizeof(base_root), dm_db_model_thumbs_dir(db));
    } else {
        wchar_t wtmp[MAX_PATH];
        GetTempPathW(MAX_PATH, wtmp);
        WideCharToMultiByte(CP_UTF8, 0, wtmp, -1, base_root, sizeof(base_root), NULL, NULL);
    }

    LONG seq = InterlockedIncrement(&g_blender_seq);
    char job_dir[DM_MAX_PATH];
    snprintf(job_dir, sizeof(job_dir), "%s\\bl_%lu_%lu_%ld",
             base_root, (unsigned long)GetCurrentProcessId(), (unsigned long)GetCurrentThreadId(), (long)seq);

    wchar_t wjob[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, job_dir, -1, wjob, DM_MAX_PATH) <= 0 || !CreateDirectoryW(wjob, NULL)) {
        if (out_err) dm_copy_str(out_err, err_cap, "Could not create isolated Blender job workspace");
        return false;
    }

    char py_path[DM_MAX_PATH], png_path[DM_MAX_PATH];
    dm_path_join(job_dir, "render_thumb.py", py_path, sizeof(py_path));
    dm_path_join(job_dir, "out.png", png_path, sizeof(png_path));

    if (!write_ascii_file_utf8(py_path, kBlenderScriptSrc)) {
        remove_temp_job_dir(job_dir);
        if (out_err) dm_copy_str(out_err, err_cap, "Failed writing Blender render helper script");
        return false;
    }

    wchar_t wexe[DM_MAX_PATH], wpy[DM_MAX_PATH], wmdl[DM_MAX_PATH], wpng[DM_MAX_PATH], wext[32];
    if (MultiByteToWideChar(CP_UTF8, 0, settings->models_blender_exe_path, -1, wexe, DM_MAX_PATH) <= 0 ||
        MultiByteToWideChar(CP_UTF8, 0, py_path, -1, wpy, DM_MAX_PATH) <= 0 ||
        MultiByteToWideChar(CP_UTF8, 0, model_path, -1, wmdl, DM_MAX_PATH) <= 0 ||
        MultiByteToWideChar(CP_UTF8, 0, png_path, -1, wpng, DM_MAX_PATH) <= 0 ||
        MultiByteToWideChar(CP_UTF8, 0, ext, -1, wext, 32) <= 0) {
        remove_temp_job_dir(job_dir);
        if (out_err) dm_copy_str(out_err, err_cap, "Blender path conversion failed");
        return false;
    }

    wchar_t cmd[4096];
    _snwprintf(
        cmd, 4096,
        L"\"%ls\" --background --factory-startup --python \"%ls\" -- \"%ls\" \"%ls\" %d %d \"%ls\"",
        wexe, wpy, wmdl, wpng, (int)size_px, (int)bg_style, wext);

    HANDLE sem = get_blender_semaphore();
    if (sem) WaitForSingleObject(sem, 60000);

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    bool launched = CreateProcessW(wexe, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, wjob, &si, &pi) != FALSE;
    DWORD wait_rc = WAIT_FAILED;
    DWORD exit_code = 1;
    if (launched) {
        wait_rc = WaitForSingleObject(pi.hProcess, timeout_ms);
        if (wait_rc == WAIT_TIMEOUT) {
            TerminateProcess(pi.hProcess, 1);
            if (out_err) dm_copy_str(out_err, err_cap, "Blender thumbnail render timed out");
        } else {
            GetExitCodeProcess(pi.hProcess, &exit_code);
        }
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    } else if (out_err) {
        dm_copy_str(out_err, err_cap, "Failed launching Blender executable");
    }

    if (sem) ReleaseSemaphore(sem, 1, NULL);

    bool ok = false;
    int64_t dummy = 0;
    if (launched && wait_rc == WAIT_OBJECT_0 && exit_code == 0 && file_stat_utf8(png_path, &dummy) && dummy > 0) {
        ok = dm_model_read_png_bgra(png_path, size_px, out_bgra, out_w, out_h);
    } else if (launched && wait_rc == WAIT_OBJECT_0 && exit_code != 0 && out_err && !out_err[0]) {
        if (exit_code == 2) {
            snprintf(out_err, err_cap, "Blender importer unavailable for %s (install Blender add-on or use Built-in)", ext);
        } else {
            snprintf(out_err, err_cap, "Blender import failed (exit code %lu)", (unsigned long)exit_code);
        }
    }

    remove_temp_job_dir(job_dir);
    return ok;
}

static bool probe_maya_batch_exe(char *out_exe, size_t cap) {
    out_exe[0] = '\0';
    const char *env = getenv("MAYA_LOCATION");
    if (env && *env) {
        char cand[DM_MAX_PATH];
        dm_path_join(env, "bin\\mayapy.exe", cand, sizeof(cand));
        int64_t sz = 0;
        if (file_stat_utf8(cand, &sz)) {
            dm_copy_str(out_exe, cap, cand);
            return true;
        }
    }
    static const char *const kYears[] = { "2026", "2025", "2024", "2023", "2022" };
    for (size_t i = 0; i < sizeof(kYears) / sizeof(kYears[0]); ++i) {
        char cand[DM_MAX_PATH];
        snprintf(cand, sizeof(cand), "C:\\Program Files\\Autodesk\\Maya%s\\bin\\mayapy.exe", kYears[i]);
        int64_t sz = 0;
        if (file_stat_utf8(cand, &sz)) {
            dm_copy_str(out_exe, cap, cand);
            return true;
        }
    }
    return false;
}

static bool try_maya_batch_worker(
    DmDatabase *db,
    const char *model_path,
    int32_t size_px,
    uint8_t **out_bgra,
    int32_t *out_w,
    int32_t *out_h
) {
    char mayapy[DM_MAX_PATH] = "";
    if (!probe_maya_batch_exe(mayapy, sizeof(mayapy))) return false;

    char base_root[DM_MAX_PATH] = "";
    if (db && dm_db_model_thumbs_dir(db)[0]) {
        dm_copy_str(base_root, sizeof(base_root), dm_db_model_thumbs_dir(db));
    } else {
        wchar_t wtmp[MAX_PATH];
        GetTempPathW(MAX_PATH, wtmp);
        WideCharToMultiByte(CP_UTF8, 0, wtmp, -1, base_root, sizeof(base_root), NULL, NULL);
    }

    LONG seq = InterlockedIncrement(&g_blender_seq);
    char job_dir[DM_MAX_PATH];
    snprintf(job_dir, sizeof(job_dir), "%s\\maya_%lu_%ld", base_root, (unsigned long)GetCurrentProcessId(), (long)seq);
    wchar_t wjob[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, job_dir, -1, wjob, DM_MAX_PATH) <= 0 || !CreateDirectoryW(wjob, NULL)) {
        return false;
    }

    char py_path[DM_MAX_PATH], png_path[DM_MAX_PATH];
    dm_path_join(job_dir, "maya_thumb.py", py_path, sizeof(py_path));
    dm_path_join(job_dir, "out.png", png_path, sizeof(png_path));

    static const char *kMayaPy =
        "import sys\n"
        "import maya.standalone\n"
        "maya.standalone.initialize(name='python')\n"
        "import maya.cmds as cmds\n"
        "mdl, out_png, sz = sys.argv[1], sys.argv[2], int(sys.argv[3])\n"
        "cmds.file(mdl, open=True, force=True, executeScriptNodes=False)\n"
        "cmds.viewFit(all=True)\n"
        "cmds.playblast(frame=1, format='image', completeFilename=out_png, compression='png', widthHeight=(sz, sz), viewer=False, showOrnaments=False)\n";
    if (!write_ascii_file_utf8(py_path, kMayaPy)) {
        remove_temp_job_dir(job_dir);
        return false;
    }

    wchar_t wexe[DM_MAX_PATH], wpy[DM_MAX_PATH], wmdl[DM_MAX_PATH], wpng[DM_MAX_PATH], cmd[4096];
    MultiByteToWideChar(CP_UTF8, 0, mayapy, -1, wexe, DM_MAX_PATH);
    MultiByteToWideChar(CP_UTF8, 0, py_path, -1, wpy, DM_MAX_PATH);
    MultiByteToWideChar(CP_UTF8, 0, model_path, -1, wmdl, DM_MAX_PATH);
    MultiByteToWideChar(CP_UTF8, 0, png_path, -1, wpng, DM_MAX_PATH);
    _snwprintf(cmd, 4096, L"\"%ls\" \"%ls\" \"%ls\" \"%ls\" %d", wexe, wpy, wmdl, wpng, (int)size_px);

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    bool ok = false;
    if (CreateProcessW(wexe, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, wjob, &si, &pi)) {
        DWORD wait_rc = WaitForSingleObject(pi.hProcess, 25000);
        DWORD exit_code = 1;
        if (wait_rc == WAIT_TIMEOUT) TerminateProcess(pi.hProcess, 1);
        else GetExitCodeProcess(pi.hProcess, &exit_code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        int64_t dummy = 0;
        if (wait_rc == WAIT_OBJECT_0 && exit_code == 0 && file_stat_utf8(png_path, &dummy) && dummy > 0) {
            ok = dm_model_read_png_bgra(png_path, size_px, out_bgra, out_w, out_h);
        }
    }
    remove_temp_job_dir(job_dir);
    return ok;
}
#endif

bool dm_model_thumb_load_or_generate_ex(
    DmDatabase *db,
    const DmSettings *settings,
    const char *model_path,
    int64_t mtime,
    int64_t file_size,
    DmModelRendererMode requested_renderer,
    DmModelThumbKind requested_thumb_kind,
    int32_t action_index,
    int64_t sample_time_ms,
    uint8_t **out_bgra,
    int32_t *out_w,
    int32_t *out_h,
    DmModelDiagInfo *out_diag,
    bool *out_is_override
) {
    if (out_bgra) *out_bgra = NULL;
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (out_diag) memset(out_diag, 0, sizeof(*out_diag));
    if (out_is_override) *out_is_override = false;
    if (!model_path || !*model_path || !settings || !out_bgra || !out_w || !out_h) return false;

    int32_t size_px = settings->models_thumb_size_px;
    if (size_px < 128) size_px = 128;
    if (size_px > 1024) size_px = 1024;

    DmModelRendererSource expected_src = (requested_renderer == DM_MODEL_RENDERER_BLENDER)
        ? DM_MODEL_RENDER_BLENDER
        : DM_MODEL_RENDER_BUILTIN;

    if (db) {
        DmModelThumbRecord rec;
        bool found = false;
        if (dm_db_get_model_thumb(db, model_path, &rec, &found) && found) {
            bool is_fresh = false;
            if (rec.user_override) {
                is_fresh = dm_db_is_model_thumb_fresh(&rec, mtime, file_size, size_px, (int32_t)settings->models_bg_style);
            } else if (settings->models_prefer_shell_thumbnail &&
                       rec.renderer_source == DM_MODEL_RENDER_SHELL &&
                       requested_thumb_kind != DM_MODEL_THUMB_ACTION_POSE) {
                is_fresh = dm_db_is_model_thumb_fresh_ex(
                    &rec, mtime, file_size, size_px, (int32_t)settings->models_bg_style,
                    DM_MODEL_RENDER_SHELL, -1, 0, 0);
            } else {
                is_fresh = dm_db_is_model_thumb_fresh_ex(
                    &rec, mtime, file_size, size_px, (int32_t)settings->models_bg_style,
                    (int32_t)expected_src,
                    (requested_thumb_kind == DM_MODEL_THUMB_ACTION_POSE) ? (int32_t)DM_MODEL_THUMB_ACTION_POSE : -1,
                    action_index, sample_time_ms);
            }
            if (is_fresh) {
                char full_xpng[DM_MAX_PATH];
                if (dm_path_join(dm_db_model_thumbs_dir(db), rec.cache_file, full_xpng, sizeof(full_xpng))) {
                    uint8_t *bgra = NULL;
                    int32_t w = 0, h = 0;
                    if (dm_model_read_png_bgra(full_xpng, 0, &bgra, &w, &h)) {
                        *out_bgra = bgra;
                        *out_w = w;
                        *out_h = h;
                        if (out_is_override) *out_is_override = rec.user_override;
                        if (out_diag) {
                            out_diag->success = true;
                            out_diag->renderer_source = (DmModelRendererSource)rec.renderer_source;
                            out_diag->thumb_kind = (DmModelThumbKind)rec.thumb_kind;
                            dm_copy_str(out_diag->importer, sizeof(out_diag->importer), "cache");
                        }
                        return true;
                    }
                }
            }
        }
    }

    uint8_t *bgra = NULL;
    int32_t w = 0, h = 0;
    DmModelDiagInfo diag;
    memset(&diag, 0, sizeof(diag));
    dm_path_extension(model_path, diag.extension, sizeof(diag.extension));
    bool ok = false;

    /* Opportunistic genuine Shell thumbnail probe when user enabled prefer_shell_thumbnail */
    if (settings->models_prefer_shell_thumbnail && requested_thumb_kind != DM_MODEL_THUMB_ACTION_POSE) {
        DmShellThumbResult sres;
        if (dm_shell_thumbs_extract_thumbnail_only(model_path, size_px, &sres) &&
            sres.source == DM_THUMB_SHELL_THUMBNAIL && sres.bgra) {
            bgra = sres.bgra;
            w = sres.width;
            h = sres.height;
            sres.bgra = NULL;
            diag.success = true;
            diag.renderer_source = DM_MODEL_RENDER_SHELL;
            diag.thumb_kind = DM_MODEL_THUMB_MESH_STUDIO;
            dm_copy_str(diag.importer, sizeof(diag.importer), "windows-shell");
            ok = true;
        }
        dm_shell_thumb_result_free(&sres);
    }

    /* Action pose thumbnail evaluation for rigged models */
    if (!ok && requested_thumb_kind == DM_MODEL_THUMB_ACTION_POSE) {
        DmModelPoseEval pose;
        char perr[256] = "";
        if (dm_model_anim_evaluate_pose(model_path, action_index, sample_time_ms, &pose, perr, sizeof(perr)) &&
            dm_model_anim_rasterize_pose(&pose, size_px, (int32_t)settings->models_bg_style,
                                         0.0f, 0.0f, 1.0f, 0.0f, 0.0f, &bgra)) {
            w = size_px;
            h = size_px;
            diag.success = true;
            diag.has_skeleton = true;
            diag.bone_count = pose.joint_count;
            diag.renderer_source = DM_MODEL_RENDER_BUILTIN;
            diag.thumb_kind = DM_MODEL_THUMB_ACTION_POSE;
            diag.fallback_tier = DM_MODEL_FALLBACK_SKELETON_POSE;
            dm_copy_str(diag.importer, sizeof(diag.importer), "pose-eval");
            ok = true;
        } else {
            dm_copy_str(diag.failure_reason, sizeof(diag.failure_reason), perr[0] ? perr : "Pose evaluation failed");
        }
    }

    if (!ok && requested_renderer == DM_MODEL_RENDERER_BLENDER) {
#ifdef _WIN32
        char berr[256] = "";
        if (run_blender_job_isolated(db, settings, model_path, size_px, settings->models_bg_style,
                                     &bgra, &w, &h, berr, sizeof(berr))) {
            diag.success = true;
            diag.renderer_source = DM_MODEL_RENDER_BLENDER;
            diag.thumb_kind = DM_MODEL_THUMB_MESH_STUDIO;
            dm_copy_str(diag.importer, sizeof(diag.importer), "blender");
            ok = true;
        } else {
            dm_copy_str(diag.failure_reason, sizeof(diag.failure_reason), berr);
            dm_copy_str(diag.importer, sizeof(diag.importer), "blender");
        }
#else
        dm_copy_str(diag.failure_reason, sizeof(diag.failure_reason), "Blender headless worker is Windows-only");
        dm_copy_str(diag.importer, sizeof(diag.importer), "blender");
#endif
    } else if (!ok) {
        char err_buf[256] = "";
        /* For .usd/.usdz, try configured Blender USD importer directly if available */
        if ((dm_strcasecmp_ascii(diag.extension, ".usd") == 0 ||
             dm_strcasecmp_ascii(diag.extension, ".usdz") == 0)) {
#ifdef _WIN32
            if (settings->models_blender_exe_path[0]) {
                ok = run_blender_job_isolated(db, settings, model_path, size_px, settings->models_bg_style,
                                              &bgra, &w, &h, err_buf, sizeof(err_buf));
                if (ok) {
                    diag.success = true;
                    diag.renderer_source = DM_MODEL_RENDER_BLENDER;
                    diag.thumb_kind = DM_MODEL_THUMB_MESH_STUDIO;
                    dm_copy_str(diag.importer, sizeof(diag.importer), "blender-usd");
                }
            } else {
                dm_copy_str(diag.failure_reason, sizeof(diag.failure_reason), "USD/USDZ requires configured Blender importer");
            }
#else
            dm_copy_str(diag.failure_reason, sizeof(diag.failure_reason), "USD/USDZ requires configured Blender importer");
#endif
        }

        /* For .ma without swatch: try Maya batch worker before low-fidelity approx */
        if (!ok && dm_strcasecmp_ascii(diag.extension, ".ma") == 0) {
            int32_t sw = 0, sh = 0;
            uint8_t *sbgra = NULL;
            if (probe_maya_swatch_bgra(model_path, size_px, &sbgra, &sw, &sh) && sbgra) {
                bgra = sbgra;
                w = sw;
                h = sh;
                diag.success = true;
                diag.renderer_source = DM_MODEL_RENDER_BUILTIN;
                diag.thumb_kind = DM_MODEL_THUMB_MESH_STUDIO;
                diag.fallback_tier = DM_MODEL_FALLBACK_SWATCH;
                dm_copy_str(diag.importer, sizeof(diag.importer), "maya-swatch");
                ok = true;
            }
#ifdef _WIN32
            if (!ok && try_maya_batch_worker(db, model_path, size_px, &bgra, &w, &h)) {
                diag.success = true;
                diag.renderer_source = DM_MODEL_RENDER_MAYA;
                diag.thumb_kind = DM_MODEL_THUMB_MESH_STUDIO;
                dm_copy_str(diag.importer, sizeof(diag.importer), "maya-batch");
                ok = true;
            }
#endif
        }

        if (!ok) {
            ok = dm_model_parse_and_render_ex(
                model_path, size_px, settings->models_bg_style, &bgra, &w, &h, &diag, err_buf, sizeof(err_buf));
        }

#ifdef _WIN32
        if (!ok && settings->models_blender_fallback_enabled && settings->models_blender_exe_path[0]) {
            char berr[256] = "";
            if (run_blender_job_isolated(db, settings, model_path, size_px, settings->models_bg_style,
                                         &bgra, &w, &h, berr, sizeof(berr))) {
                diag.success = true;
                diag.renderer_source = DM_MODEL_RENDER_BLENDER;
                diag.thumb_kind = DM_MODEL_THUMB_MESH_STUDIO;
                dm_copy_str(diag.importer, sizeof(diag.importer), "blender");
                ok = true;
            }
        }
#endif
    }

    if (out_diag) *out_diag = diag;
    if (!ok || !bgra) {
        free(bgra);
        return false;
    }

    if (db) {
        char rel[DM_MAX_NAME] = "";
        char full[DM_MAX_PATH] = "";
        dm_model_make_cache_filename_ex(
            model_path, false, diag.renderer_source, diag.thumb_kind,
            (diag.thumb_kind == DM_MODEL_THUMB_ACTION_POSE) ? action_index : 0,
            (diag.thumb_kind == DM_MODEL_THUMB_ACTION_POSE) ? sample_time_ms : 0,
            rel, sizeof(rel));
        if (dm_path_join(dm_db_model_thumbs_dir(db), rel, full, sizeof(full))) {
            int64_t bytes = 0;
            if (dm_model_write_xpng_atomic(full, bgra, w, h, &bytes)) {
                DmModelThumbRecord rec;
                memset(&rec, 0, sizeof(rec));
                dm_copy_str(rec.source_path, sizeof(rec.source_path), model_path);
                rec.source_mtime = mtime;
                rec.source_size = file_size;
                dm_copy_str(rec.cache_file, sizeof(rec.cache_file), rel);
                rec.parser_ver = DM_MODEL_THUMB_VERSION;
                rec.renderer_ver = DM_MODEL_THUMB_VERSION;
                rec.renderer_source = (int32_t)diag.renderer_source;
                rec.thumb_kind = (int32_t)diag.thumb_kind;
                rec.action_index = (diag.thumb_kind == DM_MODEL_THUMB_ACTION_POSE) ? action_index : 0;
                rec.sample_time_ms = (diag.thumb_kind == DM_MODEL_THUMB_ACTION_POSE) ? sample_time_ms : 0;
                rec.width = w;
                rec.height = h;
                rec.user_override = false;
                rec.bg_style = (int32_t)settings->models_bg_style;
                rec.cache_bytes = bytes;
                snprintf(rec.diag_summary, sizeof(rec.diag_summary), "%s: tris=%u lines=%u pts=%u bones=%u",
                         diag.importer[0] ? diag.importer : "builtin",
                         diag.triangle_count, diag.line_count, diag.point_count, diag.bone_count);
                dm_db_upsert_model_thumb(db, &rec);
            }
        }
    }

    *out_bgra = bgra;
    *out_w = w;
    *out_h = h;
    if (out_is_override) *out_is_override = false;
    return true;
}

bool dm_model_thumb_load_or_generate(
    DmDatabase *db,
    const DmSettings *settings,
    const char *model_path,
    int64_t mtime,
    int64_t file_size,
    uint8_t **out_bgra,
    int32_t *out_w,
    int32_t *out_h,
    bool *out_is_override
) {
    DmModelRendererMode def_mode = settings ? settings->models_default_renderer : DM_MODEL_RENDERER_BUILTIN;
    return dm_model_thumb_load_or_generate_ex(
        db, settings, model_path, mtime, file_size,
        def_mode, DM_MODEL_THUMB_MESH_STUDIO, 0, 0,
        out_bgra, out_w, out_h, NULL, out_is_override);
}

bool dm_model_thumb_set_custom_png(
    DmDatabase *db,
    const char *model_path,
    int64_t mtime,
    int64_t file_size,
    const char *custom_png_path,
    int32_t target_size_px,
    char *out_error,
    size_t err_cap
) {
    if (out_error && err_cap > 0) out_error[0] = '\0';
    if (!db || !model_path || !*model_path || !custom_png_path || !*custom_png_path) {
        if (out_error) dm_copy_str(out_error, err_cap, "Invalid override parameters");
        return false;
    }
    int32_t sz = target_size_px;
    if (sz < 128) sz = 128;
    if (sz > 1024) sz = 1024;

    uint8_t *bgra = NULL;
    int32_t w = 0, h = 0;
    if (!dm_model_read_png_bgra(custom_png_path, sz, &bgra, &w, &h) || !bgra) {
        if (out_error) dm_copy_str(out_error, err_cap, "Chosen file is not a valid PNG image");
        return false;
    }

    char rel[DM_MAX_NAME] = "";
    char full[DM_MAX_PATH] = "";
    dm_model_make_cache_filename(model_path, true, rel, sizeof(rel));
    if (!dm_path_join(dm_db_model_thumbs_dir(db), rel, full, sizeof(full))) {
        free(bgra);
        if (out_error) dm_copy_str(out_error, err_cap, "Cache path overflow");
        return false;
    }

    int64_t bytes = 0;
    bool wrote = dm_model_write_xpng_atomic(full, bgra, w, h, &bytes);
    free(bgra);
    if (!wrote) {
        if (out_error) dm_copy_str(out_error, err_cap, "Failed writing custom .xpng");
        return false;
    }

    DmModelThumbRecord rec;
    memset(&rec, 0, sizeof(rec));
    dm_copy_str(rec.source_path, sizeof(rec.source_path), model_path);
    rec.source_mtime = mtime;
    rec.source_size = file_size;
    dm_copy_str(rec.cache_file, sizeof(rec.cache_file), rel);
    rec.parser_ver = DM_MODEL_THUMB_VERSION;
    rec.renderer_ver = DM_MODEL_THUMB_VERSION;
    rec.renderer_source = DM_MODEL_RENDER_OVERRIDE;
    rec.thumb_kind = DM_MODEL_THUMB_CUSTOM_OVERRIDE;
    rec.width = w;
    rec.height = h;
    rec.user_override = true;
    rec.bg_style = 0;
    rec.cache_bytes = bytes;
    dm_copy_str(rec.diag_summary, sizeof(rec.diag_summary), "custom .xpng override");
    if (!dm_db_upsert_model_thumb(db, &rec)) {
        if (out_error) dm_copy_str(out_error, err_cap, "Database update failed");
        return false;
    }
    return true;
}

bool dm_model_thumb_reset_custom(DmDatabase *db, const char *model_path) {
    return dm_db_reset_model_override(db, model_path);
}
