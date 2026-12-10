#define CGLTF_IMPLEMENTATION
#include "cgltf.h"
#include "ufbx.h"

#include "dm_model_thumb.h"
#include "dm_paths.h"
#include "dm_resampler.h"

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

typedef struct DmModelTriList {
    DmModelTri *tris;
    size_t count;
    size_t cap;
    size_t vert_budget_used;
    float min_v[3];
    float max_v[3];
    bool has_bounds;
} DmModelTriList;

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
    if (!out_name || out_cap == 0) return;
    out_name[0] = '\0';
    char norm[DM_MAX_PATH] = "";
    if (!source_path || !dm_normalize_path(source_path, norm, sizeof(norm))) {
        dm_copy_str(norm, sizeof(norm), source_path ? source_path : "");
    }
    uint64_t h = fnv1a_model_hash(norm);
    snprintf(out_name, out_cap, "mdl_%016llx%s.xpng",
             (unsigned long long)h,
             is_override ? "_usr" : "");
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

    const float *vs[3] = { v0, v1, v2 };
    for (int vi = 0; vi < 3; ++vi) {
        for (int a = 0; a < 3; ++a) {
            if (!list->has_bounds) {
                list->min_v[a] = list->max_v[a] = vs[vi][a];
            } else {
                if (vs[vi][a] < list->min_v[a]) list->min_v[a] = vs[vi][a];
                if (vs[vi][a] > list->max_v[a]) list->max_v[a] = vs[vi][a];
            }
        }
        list->has_bounds = true;
    }
    return true;
}

static void mul_mat4_pt(const float m[16], const float in[3], float out[3]) {
    out[0] = m[0] * in[0] + m[4] * in[1] + m[8]  * in[2] + m[12];
    out[1] = m[1] * in[0] + m[5] * in[1] + m[9]  * in[2] + m[13];
    out[2] = m[2] * in[0] + m[6] * in[1] + m[10] * in[2] + m[14];
}

static bool load_gltf_triangles(const char *path, const char *dir, DmModelTriList *list, char *err, size_t err_cap) {
    cgltf_options opts;
    memset(&opts, 0, sizeof(opts));
    cgltf_data *data = NULL;
    if (cgltf_parse_file(&opts, path, &data) != cgltf_result_success || !data) {
        if (err) dm_copy_str(err, err_cap, "glTF parse error");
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

    for (cgltf_size ni = 0; ni < data->nodes_count; ++ni) {
        const cgltf_node *node = &data->nodes[ni];
        if (!node->mesh) continue;
        size_t depth = 0;
        for (const cgltf_node *p = node->parent; p && depth <= DM_MODEL_MAX_NODE_DEPTH; p = p->parent) {
            ++depth;
        }
        if (depth > DM_MODEL_MAX_NODE_DEPTH) continue;

        float xform[16];
        cgltf_node_transform_world(node, xform);

        for (cgltf_size pi = 0; pi < node->mesh->primitives_count; ++pi) {
            const cgltf_primitive *prim = &node->mesh->primitives[pi];
            if (prim->type != cgltf_primitive_type_triangles) continue;

            const cgltf_accessor *pos_acc = NULL;
            for (cgltf_size ai = 0; ai < prim->attributes_count; ++ai) {
                if (prim->attributes[ai].type == cgltf_attribute_type_position) {
                    pos_acc = prim->attributes[ai].data;
                    break;
                }
            }
            if (!pos_acc || pos_acc->count == 0 ||
                list->vert_budget_used + pos_acc->count > DM_MODEL_MAX_VERTICES) {
                continue;
            }
            list->vert_budget_used += pos_acc->count;

            float base_col[3] = { 0.72f, 0.74f, 0.78f };
            if (prim->material && prim->material->has_pbr_metallic_roughness) {
                const float *f = prim->material->pbr_metallic_roughness.base_color_factor;
                base_col[0] = f[0];
                base_col[1] = f[1];
                base_col[2] = f[2];
            }

            size_t idx_count = prim->indices ? (size_t)prim->indices->count : (size_t)pos_acc->count;
            for (size_t t = 0; t + 2 < idx_count && list->count < DM_MODEL_MAX_TRIANGLES; t += 3) {
                cgltf_size i0 = prim->indices ? cgltf_accessor_read_index(prim->indices, t + 0) : (cgltf_size)(t + 0);
                cgltf_size i1 = prim->indices ? cgltf_accessor_read_index(prim->indices, t + 1) : (cgltf_size)(t + 1);
                cgltf_size i2 = prim->indices ? cgltf_accessor_read_index(prim->indices, t + 2) : (cgltf_size)(t + 2);
                if (i0 >= pos_acc->count || i1 >= pos_acc->count || i2 >= pos_acc->count) continue;

                float a[3] = { 0 }, b[3] = { 0 }, c[3] = { 0 };
                cgltf_accessor_read_float(pos_acc, i0, a, 3);
                cgltf_accessor_read_float(pos_acc, i1, b, 3);
                cgltf_accessor_read_float(pos_acc, i2, c, 3);
                float wa[3], wb[3], wc[3];
                mul_mat4_pt(xform, a, wa);
                mul_mat4_pt(xform, b, wb);
                mul_mat4_pt(xform, c, wc);
                tri_list_push(list, wa, wb, wc, base_col);
            }
        }
    }

    cgltf_free(data);
    if (list->count == 0 && err) {
        dm_copy_str(err, err_cap, "No renderable triangles in glTF");
    }
    return list->count > 0;
}

static bool load_ufbx_triangles(const char *path, DmModelTriList *list, char *err, size_t err_cap) {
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

    uint32_t tri_idx_buf[128];
    for (size_t ni = 0; ni < scene->nodes.count; ++ni) {
        const ufbx_node *node = scene->nodes.data[ni];
        if (!node->mesh || node->node_depth > DM_MODEL_MAX_NODE_DEPTH) continue;
        const ufbx_mesh *mesh = node->mesh;
        if (mesh->num_vertices == 0 || list->vert_budget_used + mesh->num_vertices > DM_MODEL_MAX_VERTICES) {
            continue;
        }
        list->vert_budget_used += mesh->num_vertices;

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
            if (face.num_indices < 3 || face.num_indices > 44) continue;
            uint32_t n_tris = ufbx_triangulate_face(tri_idx_buf, 128, mesh, face);
            for (uint32_t ti = 0; ti < n_tris && list->count < DM_MODEL_MAX_TRIANGLES; ++ti) {
                uint32_t i0 = tri_idx_buf[ti * 3 + 0];
                uint32_t i1 = tri_idx_buf[ti * 3 + 1];
                uint32_t i2 = tri_idx_buf[ti * 3 + 2];
                ufbx_vec3 p0 = ufbx_transform_position(&xform, ufbx_get_vertex_vec3(&mesh->vertex_position, i0));
                ufbx_vec3 p1 = ufbx_transform_position(&xform, ufbx_get_vertex_vec3(&mesh->vertex_position, i1));
                ufbx_vec3 p2 = ufbx_transform_position(&xform, ufbx_get_vertex_vec3(&mesh->vertex_position, i2));
                float a[3] = { (float)p0.x, (float)p0.y, (float)p0.z };
                float b[3] = { (float)p1.x, (float)p1.y, (float)p1.z };
                float c[3] = { (float)p2.x, (float)p2.y, (float)p2.z };
                tri_list_push(list, a, b, c, base_col);
            }
        }
    }

    ufbx_free_scene(scene);
    if (list->count == 0 && err) {
        dm_copy_str(err, err_cap, "No renderable triangles in FBX/OBJ");
    }
    return list->count > 0;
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

static bool load_stl_triangles(const char *path, DmModelTriList *list, char *err, size_t err_cap) {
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

static bool load_ascii_ply_triangles(const char *path, DmModelTriList *list, char *err, size_t err_cap) {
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
    bool is_ascii = false, has_header = false, in_vertex = false;
    size_t vertex_count = 0, face_count = 0, vertex_prop_count = 0;
    int x_prop = -1, y_prop = -1, z_prop = -1;
    bool vertex_list_property = false;

    while (fgets(line, sizeof(line), fp)) {
        char first[64] = "", second[64] = "", third[64] = "";
        if (sscanf(line, "%63s %63s %63s", first, second, third) <= 0) continue;
        if (strcmp(first, "format") == 0) {
            is_ascii = (strcmp(second, "ascii") == 0);
        } else if (strcmp(first, "element") == 0) {
            in_vertex = (strcmp(second, "vertex") == 0);
            if (in_vertex) {
                char *end = NULL;
                unsigned long long n = strtoull(third, &end, 10);
                if (!end || end == third || *end != '\0' || n < 3 || n > DM_MODEL_MAX_VERTICES) {
                    fclose(fp);
                    if (err && err_cap) dm_copy_str(err, err_cap, "PLY vertex count is invalid or exceeds the geometry limit");
                    return false;
                }
                vertex_count = (size_t)n;
            } else if (strcmp(second, "face") == 0) {
                char *end = NULL;
                unsigned long long n = strtoull(third, &end, 10);
                if (!end || end == third || *end != '\0' || n > DM_MODEL_MAX_TRIANGLES) {
                    fclose(fp);
                    if (err && err_cap) dm_copy_str(err, err_cap, "PLY face count exceeds the geometry limit");
                    return false;
                }
                face_count = (size_t)n;
            }
        } else if (strcmp(first, "property") == 0 && in_vertex) {
            if (strcmp(second, "list") == 0) {
                vertex_list_property = true;
            } else {
                if (strcmp(third, "x") == 0) x_prop = (int)vertex_prop_count;
                else if (strcmp(third, "y") == 0) y_prop = (int)vertex_prop_count;
                else if (strcmp(third, "z") == 0) z_prop = (int)vertex_prop_count;
                ++vertex_prop_count;
            }
        } else if (strcmp(first, "end_header") == 0) {
            has_header = true;
            break;
        }
    }

    if (!has_header || !is_ascii || vertex_list_property ||
        vertex_count < 3 || face_count == 0 ||
        vertex_prop_count == 0 || x_prop < 0 || y_prop < 0 || z_prop < 0 ||
        vertex_prop_count > 64) {
        fclose(fp);
        if (err && err_cap) dm_copy_str(err, err_cap, "Only ASCII PLY with scalar x/y/z vertex properties and polygon faces is supported");
        return false;
    }

    float (*vertices)[3] = (float (*)[3])calloc(vertex_count, sizeof(float[3]));
    if (!vertices) {
        fclose(fp);
        if (err && err_cap) dm_copy_str(err, err_cap, "Could not allocate PLY vertex buffer");
        return false;
    }

    bool ok = true;
    for (size_t i = 0; i < vertex_count && ok; ++i) {
        if (!fgets(line, sizeof(line), fp)) { ok = false; break; }
        char *cursor = line;
        for (size_t prop = 0; prop < vertex_prop_count; ++prop) {
            float value = 0.0f;
            if (!model_token_float(&cursor, &value)) { ok = false; break; }
            if ((int)prop == x_prop) vertices[i][0] = value;
            else if ((int)prop == y_prop) vertices[i][1] = value;
            else if ((int)prop == z_prop) vertices[i][2] = value;
        }
    }

    static const float neutral[3] = { 0.72f, 0.75f, 0.80f };
    for (size_t face = 0; face < face_count && ok; ++face) {
        if (!fgets(line, sizeof(line), fp)) { ok = false; break; }
        char *cursor = line;
        size_t polygon_count = 0;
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
                if (!tri_list_push(list, vertices[first], vertices[previous], vertices[index], neutral)) {
                    ok = false;
                    break;
                }
                previous = index;
            }
        }
    }

    free(vertices);
    fclose(fp);
    if (!ok || list->count == 0) {
        if (err && err_cap) dm_copy_str(err, err_cap, "PLY data ended early or contains invalid polygon indices");
        return false;
    }
    return true;
}

static bool rasterize_studio_thumbnail(
    const DmModelTriList *list,
    int32_t size_px,
    DmModelBgStyle bg_style,
    uint8_t **out_bgra
) {
    if (!list || list->count == 0 || !list->has_bounds || size_px < 32 || !out_bgra) {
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
            float vx = (tri->p[k][0] - cx) / radius;
            float vy = (tri->p[k][1] - cy) / radius;
            float vz = (tri->p[k][2] - cz) / radius;
            float cr = vx * right[0] + vy * right[1] + vz * right[2];
            float cu = vx * up[0]    + vy * up[1]    + vz * up[2];
            float cd = vx * cam_dir[0] + vy * cam_dir[1] + vz * cam_dir[2];
            float depth = cam_dist - cd;
            if (depth <= 0.15f) {
                ok = false;
                break;
            }
            float ndc_x = (cr / depth) * fov_scale;
            float ndc_y = (cu / depth) * fov_scale;
            sx[k] = (0.5f + 0.5f * ndc_x) * (float)w;
            sy[k] = (0.5f - 0.5f * ndc_y) * (float)h;
            sz[k] = depth;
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

    free(zbuf);
    *out_bgra = bgra;
    return true;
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
    if (out_bgra) *out_bgra = NULL;
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (out_error && err_cap > 0) out_error[0] = '\0';
    if (!model_path || !*model_path || !out_bgra || !out_w || !out_h) return false;

    int64_t fsz = 0;
    if (!file_stat_utf8(model_path, &fsz) || fsz <= 0 || (uint64_t)fsz > DM_MODEL_MAX_FILE_BYTES) {
        if (out_error) dm_copy_str(out_error, err_cap, "Model file missing or exceeds 128 MB limit");
        return false;
    }

    int32_t sz = size_px;
    if (sz < 128) sz = 128;
    if (sz > 1024) sz = 1024;

    char ext[16] = "";
    char dir[DM_MAX_PATH] = "";
    dm_path_extension(model_path, ext, sizeof(ext));
    dm_path_parent(model_path, dir, sizeof(dir));

    DmModelTriList list;
    memset(&list, 0, sizeof(list));

    bool parsed = false;
    if (dm_strcasecmp_ascii(ext, ".glb") == 0 || dm_strcasecmp_ascii(ext, ".gltf") == 0) {
        parsed = load_gltf_triangles(model_path, dir, &list, out_error, err_cap);
    } else if (dm_strcasecmp_ascii(ext, ".fbx") == 0 || dm_strcasecmp_ascii(ext, ".obj") == 0) {
        parsed = load_ufbx_triangles(model_path, &list, out_error, err_cap);
    } else if (dm_strcasecmp_ascii(ext, ".stl") == 0) {
        parsed = load_stl_triangles(model_path, &list, out_error, err_cap);
    } else if (dm_strcasecmp_ascii(ext, ".ply") == 0) {
        parsed = load_ascii_ply_triangles(model_path, &list, out_error, err_cap);
    } else {
        if (out_error) dm_copy_str(out_error, err_cap, "Unsupported 3D model extension");
    }

    bool ok = false;
    if (parsed) {
        ok = rasterize_studio_thumbnail(&list, sz, bg_style, out_bgra);
        if (ok) {
            *out_w = sz;
            *out_h = sz;
        }
    }
    free(list.tris);
    return ok;
}

#ifdef _WIN32
static bool try_blender_fallback(
    const DmSettings *settings,
    const char *model_path,
    int32_t size_px,
    const char *tmp_png_path
) {
    if (!settings || !settings->models_blender_fallback_enabled || !settings->models_blender_exe_path[0]) {
        return false;
    }
    int64_t ex_sz = 0;
    if (!file_stat_utf8(settings->models_blender_exe_path, &ex_sz)) {
        return false;
    }
    wchar_t wexe[DM_MAX_PATH], wmdl[DM_MAX_PATH], wout[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, settings->models_blender_exe_path, -1, wexe, DM_MAX_PATH) <= 0 ||
        MultiByteToWideChar(CP_UTF8, 0, model_path, -1, wmdl, DM_MAX_PATH) <= 0 ||
        MultiByteToWideChar(CP_UTF8, 0, tmp_png_path, -1, wout, DM_MAX_PATH) <= 0) {
        return false;
    }

    wchar_t py_expr[1024];
    _snwprintf(
        py_expr,
        1024,
        L"import bpy; bpy.ops.wm.read_factory_settings(use_empty=True); "
        L"p=r'%ls'; l=p.lower(); "
        L"(bpy.ops.import_scene.gltf(filepath=p) if l.endswith(('.glb','.gltf')) "
        L"else (bpy.ops.import_scene.fbx(filepath=p) if l.endswith('.fbx') else bpy.ops.wm.obj_import(filepath=p))); "
        L"s=bpy.context.scene; s.render.resolution_x=%d; s.render.resolution_y=%d; "
        L"s.render.image_settings.file_format='PNG'; s.render.filepath=r'%ls'; bpy.ops.render.render(write_still=True)",
        wmdl, (int)size_px, (int)size_px, wout);

    wchar_t cmd[2048];
    _snwprintf(cmd, 2048, L"\"%ls\" --background --python-expr \"%ls\"", wexe, py_expr);

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    if (!CreateProcessW(wexe, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        return false;
    }
    DWORD wait_rc = WaitForSingleObject(pi.hProcess, 15000);
    DWORD exit_code = 1;
    if (wait_rc == WAIT_TIMEOUT) {
        TerminateProcess(pi.hProcess, 1);
    } else {
        GetExitCodeProcess(pi.hProcess, &exit_code);
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    int64_t dummy = 0;
    return (wait_rc == WAIT_OBJECT_0 && exit_code == 0 && file_stat_utf8(tmp_png_path, &dummy) && dummy > 0);
}
#endif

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
    if (out_bgra) *out_bgra = NULL;
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (out_is_override) *out_is_override = false;
    if (!model_path || !*model_path || !settings || !out_bgra || !out_w || !out_h) return false;

    int32_t size_px = settings->models_thumb_size_px;
    if (size_px < 128) size_px = 128;
    if (size_px > 1024) size_px = 1024;

    if (db) {
        DmModelThumbRecord rec;
        bool found = false;
        if (dm_db_get_model_thumb(db, model_path, &rec, &found) && found &&
            dm_db_is_model_thumb_fresh(&rec, mtime, file_size, size_px, (int32_t)settings->models_bg_style)) {
            char full_xpng[DM_MAX_PATH];
            if (dm_path_join(dm_db_model_thumbs_dir(db), rec.cache_file, full_xpng, sizeof(full_xpng))) {
                uint8_t *bgra = NULL;
                int32_t w = 0, h = 0;
                if (dm_model_read_png_bgra(full_xpng, 0, &bgra, &w, &h)) {
                    *out_bgra = bgra;
                    *out_w = w;
                    *out_h = h;
                    if (out_is_override) *out_is_override = rec.user_override;
                    return true;
                }
            }
        }
    }

    uint8_t *bgra = NULL;
    int32_t w = 0, h = 0;
    char err_buf[128] = "";
    bool ok = dm_model_parse_and_render(model_path, size_px, settings->models_bg_style, &bgra, &w, &h, err_buf, sizeof(err_buf));

#ifdef _WIN32
    if (!ok && db && settings->models_blender_fallback_enabled) {
        char tmp_b[DM_MAX_PATH];
        snprintf(tmp_b, sizeof(tmp_b), "%s\\blender_tmp_%lu.png", dm_db_model_thumbs_dir(db), (unsigned long)GetCurrentThreadId());
        if (try_blender_fallback(settings, model_path, size_px, tmp_b)) {
            ok = dm_model_read_png_bgra(tmp_b, size_px, &bgra, &w, &h);
        }
        delete_file_path_utf8(tmp_b);
    }
#endif

    if (!ok || !bgra) {
        return false;
    }

    if (db) {
        char rel[DM_MAX_NAME] = "";
        char full[DM_MAX_PATH] = "";
        dm_model_make_cache_filename(model_path, false, rel, sizeof(rel));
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
                rec.width = w;
                rec.height = h;
                rec.user_override = false;
                rec.bg_style = (int32_t)settings->models_bg_style;
                rec.cache_bytes = bytes;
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
    rec.width = w;
    rec.height = h;
    rec.user_override = true;
    rec.bg_style = 0;
    rec.cache_bytes = bytes;
    if (!dm_db_upsert_model_thumb(db, &rec)) {
        if (out_error) dm_copy_str(out_error, err_cap, "Database update failed");
        return false;
    }
    return true;
}

bool dm_model_thumb_reset_custom(DmDatabase *db, const char *model_path) {
    return dm_db_reset_model_override(db, model_path);
}
