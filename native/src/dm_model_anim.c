#include "dm_model_anim.h"
#include "dm_paths.h"

#include "cgltf.h"
#include "ufbx.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#endif

#ifndef DM_PI_F
#define DM_PI_F 3.14159265358979323846f
#endif

#define DM_BVH_MAX_FILE_BYTES (32u * 1024u * 1024u)
#define DM_ANIM_MAX_MODEL_BYTES (128u * 1024u * 1024u)
#define DM_BVH_MAX_DEPTH 64

static bool anim_file_size(const char *path, int64_t *out_size) {
    if (out_size) *out_size = 0;
    if (!path || !*path) return false;
#ifdef _WIN32
    wchar_t wp[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wp, DM_MAX_PATH) <= 0) return false;
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExW(wp, GetFileExInfoStandard, &fad)) return false;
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

static bool anim_uri_is_safe(const char *uri) {
    if (!uri || !*uri) return false;
    if (strstr(uri, "://") != NULL) return false;
    if (strncmp(uri, "data:", 5) == 0) return true;
    if (uri[0] == '/' || uri[0] == '\\') return false;
    if (strlen(uri) >= 2 && uri[1] == ':') return false;
    const char *p = uri;
    while (*p) {
        if ((p[0] == '.' && p[1] == '.') &&
            (p == uri || p[-1] == '/' || p[-1] == '\\') &&
            (p[2] == '\0' || p[2] == '/' || p[2] == '\\')) {
            return false;
        }
        ++p;
    }
    return true;
}

static void expand_bounds(DmModelPoseEval *pose, const float p[3]) {
    if (!pose || !isfinite(p[0]) || !isfinite(p[1]) || !isfinite(p[2])) return;
    if (!pose->has_bounds) {
        pose->min_v[0] = pose->max_v[0] = p[0];
        pose->min_v[1] = pose->max_v[1] = p[1];
        pose->min_v[2] = pose->max_v[2] = p[2];
        pose->has_bounds = true;
    } else {
        for (int i = 0; i < 3; ++i) {
            if (p[i] < pose->min_v[i]) pose->min_v[i] = p[i];
            if (p[i] > pose->max_v[i]) pose->max_v[i] = p[i];
        }
    }
}

void dm_model_format_capability_summary(
    bool has_mesh,
    bool has_skeleton,
    uint32_t bone_count,
    uint32_t clip_count,
    char *out_buf,
    size_t out_cap
) {
    if (!out_buf || out_cap == 0) return;
    if (has_skeleton) {
        snprintf(out_buf, out_cap, "Mesh: %s | Skeleton: %u bones | Clips: %u",
                 has_mesh ? "Yes" : "No",
                 (unsigned)bone_count,
                 (unsigned)clip_count);
    } else {
        snprintf(out_buf, out_cap, "Mesh: %s | Skeleton: None | Clips: 0",
                 has_mesh ? "Yes" : "No");
    }
}

/* =========================== Matrix Helpers (row-major 4x4) =========================== */

static void mat4_ident(float m[16]) {
    memset(m, 0, 16 * sizeof(float));
    m[0] = m[5] = m[10] = m[15] = 1.0f;
}

static void mat4_mul(const float a[16], const float b[16], float out[16]) {
    float r[16];
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            r[row * 4 + col] =
                a[row * 4 + 0] * b[0 * 4 + col] +
                a[row * 4 + 1] * b[1 * 4 + col] +
                a[row * 4 + 2] * b[2 * 4 + col] +
                a[row * 4 + 3] * b[3 * 4 + col];
        }
    }
    memcpy(out, r, sizeof(r));
}

static void mat4_rot_axis(int axis, float deg, float out[16]) {
    mat4_ident(out);
    float rad = deg * (DM_PI_F / 180.0f);
    float c = cosf(rad);
    float s = sinf(rad);
    if (axis == 0) {
        out[5] = c; out[6] = -s;
        out[9] = s; out[10] = c;
    } else if (axis == 1) {
        out[0] = c; out[2] = s;
        out[8] = -s; out[10] = c;
    } else {
        out[0] = c; out[1] = -s;
        out[4] = s; out[5] = c;
    }
}

/* =================================== BVH Reader & FK =================================== */

typedef enum DmBvhChannel {
    DM_BVH_NONE = 0,
    DM_BVH_XPOS,
    DM_BVH_YPOS,
    DM_BVH_ZPOS,
    DM_BVH_XROT,
    DM_BVH_YROT,
    DM_BVH_ZROT
} DmBvhChannel;

typedef struct DmBvhJoint {
    int32_t parent_index;
    bool is_root;
    bool is_end_site;
    float offset[3];
    uint8_t channel_count;
    DmBvhChannel channels[6];
    size_t motion_offset;
    char name[64];
} DmBvhJoint;

typedef struct DmBvhData {
    uint32_t joint_count;
    uint32_t root_count;
    DmBvhJoint joints[DM_ANIM_MAX_BONES];
    size_t total_channels;
    int32_t frame_count;
    float frame_time;
    float *motion_values; /* frame_count * total_channels */
} DmBvhData;

static void bvh_data_free(DmBvhData *bvh) {
    if (!bvh) return;
    free(bvh->motion_values);
    memset(bvh, 0, sizeof(*bvh));
}

typedef struct DmTextScanner {
    const char *buf;
    size_t len;
    size_t pos;
} DmTextScanner;

static bool bvh_next_token(DmTextScanner *sc, char *out, size_t out_cap) {
    if (!sc || !sc->buf || !out || out_cap < 2) return false;
    while (sc->pos < sc->len && isspace((unsigned char)sc->buf[sc->pos])) {
        sc->pos++;
    }
    if (sc->pos >= sc->len) return false;
    size_t n = 0;
    while (sc->pos < sc->len && !isspace((unsigned char)sc->buf[sc->pos])) {
        if (n + 1 < out_cap) {
            out[n++] = sc->buf[sc->pos];
        }
        sc->pos++;
    }
    out[n] = '\0';
    return n > 0;
}

static bool bvh_next_float(DmTextScanner *sc, float *out) {
    char tok[64];
    if (!bvh_next_token(sc, tok, sizeof(tok))) return false;
    char *end = NULL;
    float v = strtof(tok, &end);
    if (!end || end == tok || *end != '\0' || !isfinite(v)) return false;
    *out = v;
    return true;
}

static bool bvh_next_int(DmTextScanner *sc, int32_t *out) {
    char tok[64];
    if (!bvh_next_token(sc, tok, sizeof(tok))) return false;
    char *end = NULL;
    long v = strtol(tok, &end, 10);
    if (!end || end == tok || *end != '\0') return false;
    *out = (int32_t)v;
    return true;
}

static DmBvhChannel bvh_parse_channel_name(const char *name) {
    if (!name) return DM_BVH_NONE;
    if (dm_strcasecmp_ascii(name, "Xposition") == 0) return DM_BVH_XPOS;
    if (dm_strcasecmp_ascii(name, "Yposition") == 0) return DM_BVH_YPOS;
    if (dm_strcasecmp_ascii(name, "Zposition") == 0) return DM_BVH_ZPOS;
    if (dm_strcasecmp_ascii(name, "Xrotation") == 0) return DM_BVH_XROT;
    if (dm_strcasecmp_ascii(name, "Yrotation") == 0) return DM_BVH_YROT;
    if (dm_strcasecmp_ascii(name, "Zrotation") == 0) return DM_BVH_ZROT;
    return DM_BVH_NONE;
}

static bool bvh_parse_block(
    DmTextScanner *sc,
    DmBvhData *bvh,
    int32_t parent_idx,
    bool is_root,
    bool is_end_site,
    const char *joint_name,
    int depth,
    char *err,
    size_t err_cap
) {
    if (depth > DM_BVH_MAX_DEPTH) {
        dm_copy_str(err, err_cap, "BVH hierarchy exceeds max depth (64)");
        return false;
    }
    if (bvh->joint_count >= DM_ANIM_MAX_BONES) {
        dm_copy_str(err, err_cap, "BVH skeleton exceeds max joints (256)");
        return false;
    }
    char brace[64];
    if (!bvh_next_token(sc, brace, sizeof(brace)) || strcmp(brace, "{") != 0) {
        dm_copy_str(err, err_cap, "BVH missing opening '{' for joint");
        return false;
    }

    int32_t idx = (int32_t)bvh->joint_count++;
    DmBvhJoint *j = &bvh->joints[idx];
    memset(j, 0, sizeof(*j));
    j->parent_index = parent_idx;
    j->is_root = is_root;
    j->is_end_site = is_end_site;
    dm_copy_str(j->name, sizeof(j->name), joint_name ? joint_name : "Joint");

    bool saw_offset = false;
    char tok[128];
    while (bvh_next_token(sc, tok, sizeof(tok))) {
        if (strcmp(tok, "}") == 0) {
            if (!saw_offset) {
                dm_copy_str(err, err_cap, "BVH joint missing OFFSET");
                return false;
            }
            return true;
        }
        if (strcmp(tok, "OFFSET") == 0) {
            if (!bvh_next_float(sc, &j->offset[0]) ||
                !bvh_next_float(sc, &j->offset[1]) ||
                !bvh_next_float(sc, &j->offset[2])) {
                dm_copy_str(err, err_cap, "BVH invalid OFFSET coordinates");
                return false;
            }
            saw_offset = true;
        } else if (strcmp(tok, "CHANNELS") == 0) {
            if (is_end_site) {
                dm_copy_str(err, err_cap, "BVH End Site cannot declare CHANNELS");
                return false;
            }
            int32_t nc = 0;
            if (!bvh_next_int(sc, &nc) || nc < 0 || nc > 6) {
                dm_copy_str(err, err_cap, "BVH invalid CHANNELS count");
                return false;
            }
            j->channel_count = (uint8_t)nc;
            j->motion_offset = bvh->total_channels;
            bvh->total_channels += (size_t)nc;
            for (int32_t ci = 0; ci < nc; ++ci) {
                char cname[64];
                if (!bvh_next_token(sc, cname, sizeof(cname))) {
                    dm_copy_str(err, err_cap, "BVH truncated channel declaration");
                    return false;
                }
                DmBvhChannel ch = bvh_parse_channel_name(cname);
                if (ch == DM_BVH_NONE) {
                    dm_copy_str(err, err_cap, "BVH unknown channel name");
                    return false;
                }
                j->channels[ci] = ch;
            }
        } else if (strcmp(tok, "JOINT") == 0) {
            if (is_end_site) {
                dm_copy_str(err, err_cap, "BVH End Site cannot contain child JOINT");
                return false;
            }
            char child_name[64];
            if (!bvh_next_token(sc, child_name, sizeof(child_name))) {
                dm_copy_str(err, err_cap, "BVH truncated JOINT name");
                return false;
            }
            if (!bvh_parse_block(sc, bvh, idx, false, false, child_name, depth + 1, err, err_cap)) {
                return false;
            }
        } else if (strcmp(tok, "End") == 0) {
            char site_tok[64];
            if (!bvh_next_token(sc, site_tok, sizeof(site_tok)) || strcmp(site_tok, "Site") != 0) {
                dm_copy_str(err, err_cap, "BVH expected 'Site' after 'End'");
                return false;
            }
            char es_name[64];
            snprintf(es_name, sizeof(es_name), "%.55s_End", j->name);
            if (!bvh_parse_block(sc, bvh, idx, false, true, es_name, depth + 1, err, err_cap)) {
                return false;
            }
        } else {
            dm_copy_str(err, err_cap, "BVH unexpected hierarchy token");
            return false;
        }
    }

    dm_copy_str(err, err_cap, "BVH unexpected EOF inside HIERARCHY");
    return false;
}

static bool bvh_parse_file(const char *path, bool load_motion, DmBvhData *out_bvh, char *err, size_t err_cap) {
    memset(out_bvh, 0, sizeof(*out_bvh));
    if (err && err_cap) err[0] = '\0';

    int64_t fsz = 0;
    if (!anim_file_size(path, &fsz) || fsz <= 0 || (uint64_t)fsz > DM_BVH_MAX_FILE_BYTES) {
        if (err) dm_copy_str(err, err_cap, "BVH file missing or exceeds 32 MB limit");
        return false;
    }

    FILE *fp = dm_fopen_utf8(path, "rb");
    if (!fp) {
        if (err) dm_copy_str(err, err_cap, "Cannot open BVH file");
        return false;
    }

    char *buf = (char *)malloc((size_t)fsz + 1u);
    if (!buf) {
        fclose(fp);
        if (err) dm_copy_str(err, err_cap, "Out of memory reading BVH");
        return false;
    }
    size_t got = fread(buf, 1, (size_t)fsz, fp);
    fclose(fp);
    if (got != (size_t)fsz) {
        free(buf);
        if (err) dm_copy_str(err, err_cap, "Short read on BVH file");
        return false;
    }
    buf[got] = '\0';

    DmTextScanner sc = { buf, got, 0 };
    char tok[128];
    if (!bvh_next_token(&sc, tok, sizeof(tok)) || strcmp(tok, "HIERARCHY") != 0) {
        free(buf);
        if (err) dm_copy_str(err, err_cap, "BVH missing HIERARCHY header");
        return false;
    }

    bool saw_motion = false;
    while (bvh_next_token(&sc, tok, sizeof(tok))) {
        if (strcmp(tok, "ROOT") == 0) {
            char rname[64];
            if (!bvh_next_token(&sc, rname, sizeof(rname))) {
                if (err) dm_copy_str(err, err_cap, "BVH truncated ROOT name");
                free(buf);
                bvh_data_free(out_bvh);
                return false;
            }
            out_bvh->root_count++;
            if (!bvh_parse_block(&sc, out_bvh, -1, true, false, rname, 0, err, err_cap)) {
                free(buf);
                bvh_data_free(out_bvh);
                return false;
            }
        } else if (strcmp(tok, "MOTION") == 0) {
            saw_motion = true;
            break;
        } else {
            if (err) dm_copy_str(err, err_cap, "BVH expected ROOT or MOTION");
            free(buf);
            bvh_data_free(out_bvh);
            return false;
        }
    }

    if (out_bvh->joint_count == 0 || out_bvh->root_count == 0) {
        free(buf);
        bvh_data_free(out_bvh);
        if (err) dm_copy_str(err, err_cap, "BVH contains no skeleton roots/joints");
        return false;
    }

    if (saw_motion) {
        char t0[64], t1[64];
        int32_t fcnt = 0;
        if (!bvh_next_token(&sc, t0, sizeof(t0)) || strcmp(t0, "Frames:") != 0 ||
            !bvh_next_int(&sc, &fcnt) || fcnt < 0 || fcnt > DM_ANIM_MAX_BVH_FRAMES) {
            free(buf);
            bvh_data_free(out_bvh);
            if (err) dm_copy_str(err, err_cap, "BVH invalid or oversized Frames count");
            return false;
        }
        float ftime = 0.0f;
        if (!bvh_next_token(&sc, t0, sizeof(t0)) || strcmp(t0, "Frame") != 0 ||
            !bvh_next_token(&sc, t1, sizeof(t1)) || strcmp(t1, "Time:") != 0 ||
            !bvh_next_float(&sc, &ftime) || ftime <= 0.0f || ftime > 10.0f) {
            free(buf);
            bvh_data_free(out_bvh);
            if (err) dm_copy_str(err, err_cap, "BVH invalid Frame Time");
            return false;
        }
        out_bvh->frame_count = fcnt;
        out_bvh->frame_time = ftime;

        if (load_motion && fcnt > 0 && out_bvh->total_channels > 0) {
            size_t total_floats = (size_t)fcnt * out_bvh->total_channels;
            out_bvh->motion_values = (float *)malloc(total_floats * sizeof(float));
            if (!out_bvh->motion_values) {
                free(buf);
                bvh_data_free(out_bvh);
                if (err) dm_copy_str(err, err_cap, "Out of memory allocating BVH frames");
                return false;
            }
            for (size_t k = 0; k < total_floats; ++k) {
                if (!bvh_next_float(&sc, &out_bvh->motion_values[k])) {
                    free(buf);
                    bvh_data_free(out_bvh);
                    if (err) dm_copy_str(err, err_cap, "BVH motion frame data truncated or corrupt");
                    return false;
                }
            }
        }
    }

    free(buf);
    return true;
}

static void bvh_evaluate_pose_internal(const DmBvhData *bvh, bool rest_only, int64_t time_ms, DmModelPoseEval *out_pose) {
    memset(out_pose, 0, sizeof(*out_pose));
    if (!bvh || bvh->joint_count == 0) return;

    float worlds[DM_ANIM_MAX_BONES][16];
    int32_t frame_idx = 0;
    const float *frame_row = NULL;
    if (!rest_only && bvh->frame_count > 0 && bvh->motion_values && bvh->total_channels > 0 && bvh->frame_time > 0.0f) {
        double sec = (double)(time_ms > 0 ? time_ms : 0) / 1000.0;
        int32_t raw_f = (int32_t)floor(sec / (double)bvh->frame_time);
        frame_idx = raw_f % bvh->frame_count;
        if (frame_idx < 0) frame_idx = 0;
        frame_row = bvh->motion_values + (size_t)frame_idx * bvh->total_channels;
    }

    out_pose->joint_count = bvh->joint_count;
    out_pose->eval_time_ms = time_ms;
    for (uint32_t i = 0; i < bvh->joint_count; ++i) {
        const DmBvhJoint *j = &bvh->joints[i];
        float local[16];
        mat4_ident(local);

        float tx = j->offset[0];
        float ty = j->offset[1];
        float tz = j->offset[2];

        float rot[16];
        mat4_ident(rot);

        if (frame_row && !j->is_end_site) {
            for (uint8_t c = 0; c < j->channel_count; ++c) {
                float val = frame_row[j->motion_offset + c];
                switch (j->channels[c]) {
                    case DM_BVH_XPOS: tx = j->offset[0] + val; break;
                    case DM_BVH_YPOS: ty = j->offset[1] + val; break;
                    case DM_BVH_ZPOS: tz = j->offset[2] + val; break;
                    case DM_BVH_XROT: { float r[16]; mat4_rot_axis(0, val, r); mat4_mul(rot, r, rot); break; }
                    case DM_BVH_YROT: { float r[16]; mat4_rot_axis(1, val, r); mat4_mul(rot, r, rot); break; }
                    case DM_BVH_ZROT: { float r[16]; mat4_rot_axis(2, val, r); mat4_mul(rot, r, rot); break; }
                    default: break;
                }
            }
        }

        local[0] = rot[0]; local[1] = rot[1]; local[2]  = rot[2];  local[3]  = tx;
        local[4] = rot[4]; local[5] = rot[5]; local[6]  = rot[6];  local[7]  = ty;
        local[8] = rot[8]; local[9] = rot[9]; local[10] = rot[10]; local[11] = tz;

        if (j->parent_index >= 0 && (uint32_t)j->parent_index < i) {
            mat4_mul(worlds[j->parent_index], local, worlds[i]);
        } else {
            memcpy(worlds[i], local, sizeof(local));
        }

        DmModelPoseJoint *pj = &out_pose->joints[i];
        pj->parent_index = j->parent_index;
        pj->is_root = j->is_root;
        pj->pos[0] = worlds[i][3];
        pj->pos[1] = worlds[i][7];
        pj->pos[2] = worlds[i][11];
        expand_bounds(out_pose, pj->pos);
    }
    out_pose->valid = out_pose->has_bounds && out_pose->joint_count > 0;
}

/* =================================== glTF Helpers =================================== */

static int find_cgltf_node_index(const cgltf_data *data, const cgltf_node *node) {
    if (!data || !node || !data->nodes) return -1;
    if (node >= data->nodes && node < data->nodes + data->nodes_count) {
        return (int)(node - data->nodes);
    }
    return -1;
}

static void quat_normalize(float q[4]) {
    float l = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (l > 1e-8f) {
        q[0] /= l; q[1] /= l; q[2] /= l; q[3] /= l;
    } else {
        q[0] = q[1] = q[2] = 0.0f; q[3] = 1.0f;
    }
}

static void quat_nlerp(const float a[4], const float b[4], float t, float out[4]) {
    float dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    float s = (dot < 0.0f) ? -1.0f : 1.0f;
    for (int i = 0; i < 4; ++i) {
        out[i] = a[i] * (1.0f - t) + (b[i] * s) * t;
    }
    quat_normalize(out);
}

static void trs_to_mat4(const float t[3], const float q[4], const float s[3], float m[16]) {
    float x = q[0], y = q[1], z = q[2], w = q[3];
    float xx = x * x, yy = y * y, zz = z * z;
    float xy = x * y, xz = x * z, yz = y * z;
    float wx = w * x, wy = w * y, wz = w * z;

    m[0]  = (1.0f - 2.0f * (yy + zz)) * s[0];
    m[1]  = 2.0f * (xy - wz) * s[1];
    m[2]  = 2.0f * (xz + wy) * s[2];
    m[3]  = t[0];

    m[4]  = 2.0f * (xy + wz) * s[0];
    m[5]  = (1.0f - 2.0f * (xx + zz)) * s[1];
    m[6]  = 2.0f * (yz - wx) * s[2];
    m[7]  = t[1];

    m[8]  = 2.0f * (xz - wy) * s[0];
    m[9]  = 2.0f * (yz + wx) * s[1];
    m[10] = (1.0f - 2.0f * (xx + yy)) * s[2];
    m[11] = t[2];

    m[12] = 0.0f; m[13] = 0.0f; m[14] = 0.0f; m[15] = 1.0f;
}

static void sample_gltf_sampler(const cgltf_animation_sampler *samp, float t_sec, cgltf_size num_comp, float *out_vals) {
    if (!samp || !samp->input || !samp->output || samp->input->count == 0) return;
    cgltf_size n = samp->input->count;
    float t0 = 0.0f, tn = 0.0f;
    cgltf_accessor_read_float(samp->input, 0, &t0, 1);
    cgltf_accessor_read_float(samp->input, n - 1, &tn, 1);

    if (n == 1 || t_sec <= t0) {
        cgltf_size idx = (samp->interpolation == cgltf_interpolation_type_cubic_spline) ? 1 : 0;
        cgltf_accessor_read_float(samp->output, idx, out_vals, num_comp);
        return;
    }
    if (t_sec >= tn) {
        cgltf_size idx = (samp->interpolation == cgltf_interpolation_type_cubic_spline) ? (n - 1) * 3 + 1 : (n - 1);
        cgltf_accessor_read_float(samp->output, idx, out_vals, num_comp);
        return;
    }

    cgltf_size lo = 0, hi = n - 1;
    while (lo + 1 < hi) {
        cgltf_size mid = (lo + hi) / 2;
        float tm = 0.0f;
        cgltf_accessor_read_float(samp->input, mid, &tm, 1);
        if (tm <= t_sec) lo = mid;
        else hi = mid;
    }

    float t_a = 0.0f, t_b = 0.0f;
    cgltf_accessor_read_float(samp->input, lo, &t_a, 1);
    cgltf_accessor_read_float(samp->input, lo + 1, &t_b, 1);
    float dt = t_b - t_a;
    float alpha = (dt > 1e-6f) ? ((t_sec - t_a) / dt) : 0.0f;
    if (alpha < 0.0f) alpha = 0.0f;
    if (alpha > 1.0f) alpha = 1.0f;

    if (samp->interpolation == cgltf_interpolation_type_step) {
        cgltf_accessor_read_float(samp->output, lo, out_vals, num_comp);
        return;
    }

    float va[4] = { 0, 0, 0, 1 }, vb[4] = { 0, 0, 0, 1 };
    if (samp->interpolation == cgltf_interpolation_type_cubic_spline) {
        cgltf_accessor_read_float(samp->output, lo * 3 + 1, va, num_comp);
        cgltf_accessor_read_float(samp->output, (lo + 1) * 3 + 1, vb, num_comp);
    } else {
        cgltf_accessor_read_float(samp->output, lo, va, num_comp);
        cgltf_accessor_read_float(samp->output, lo + 1, vb, num_comp);
    }

    if (num_comp == 4) {
        quat_nlerp(va, vb, alpha, out_vals);
    } else {
        for (cgltf_size k = 0; k < num_comp; ++k) {
            out_vals[k] = va[k] * (1.0f - alpha) + vb[k] * alpha;
        }
    }
}

static bool load_gltf_checked(const char *path, cgltf_data **out_data, char *err, size_t err_cap) {
    *out_data = NULL;
    cgltf_options opts;
    memset(&opts, 0, sizeof(opts));
    cgltf_data *data = NULL;
    if (cgltf_parse_file(&opts, path, &data) != cgltf_result_success || !data) {
        if (err) dm_copy_str(err, err_cap, "glTF parse failed");
        return false;
    }
    for (cgltf_size bi = 0; bi < data->buffers_count; ++bi) {
        if (data->buffers[bi].uri && !anim_uri_is_safe(data->buffers[bi].uri)) {
            cgltf_free(data);
            if (err) dm_copy_str(err, err_cap, "glTF unsafe buffer URI rejected");
            return false;
        }
    }
    if (cgltf_load_buffers(&opts, data, path) != cgltf_result_success) {
        cgltf_free(data);
        if (err) dm_copy_str(err, err_cap, "glTF buffer load failed");
        return false;
    }
    if (cgltf_validate(data) != cgltf_result_success) {
        cgltf_free(data);
        if (err) dm_copy_str(err, err_cap, "glTF validation failed");
        return false;
    }
    *out_data = data;
    return true;
}

static void inspect_gltf(const char *path, DmModelSkeletonInfo *info) {
    dm_copy_str(info->importer, sizeof(info->importer), "cgltf");
    cgltf_data *data = NULL;
    if (!load_gltf_checked(path, &data, info->error_reason, sizeof(info->error_reason))) {
        info->valid = false;
        return;
    }
    info->has_mesh = data->meshes_count > 0;
    info->mesh_count = (uint32_t)data->meshes_count;

    if (data->skins_count > 0 && data->skins[0].joints_count > 0) {
        const cgltf_skin *skin = &data->skins[0];
        uint32_t cap = (uint32_t)(skin->joints_count < DM_ANIM_MAX_BONES ? skin->joints_count : DM_ANIM_MAX_BONES);
        int node_to_bone[DM_ANIM_MAX_BONES];
        uint32_t node_indices[DM_ANIM_MAX_BONES];
        for (uint32_t i = 0; i < cap; ++i) {
            node_to_bone[i] = find_cgltf_node_index(data, skin->joints[i]);
            node_indices[i] = (uint32_t)node_to_bone[i];
        }
        (void)node_indices;

        info->has_skeleton = true;
        info->bone_count = cap;
        for (uint32_t i = 0; i < cap; ++i) {
            const cgltf_node *jn = skin->joints[i];
            DmModelBone *b = &info->bones[i];
            b->parent_index = -1;
            if (jn && jn->parent) {
                int pnode = find_cgltf_node_index(data, jn->parent);
                for (uint32_t k = 0; k < cap; ++k) {
                    if (node_to_bone[k] == pnode) {
                        b->parent_index = (int32_t)k;
                        break;
                    }
                }
            }
            b->is_root = (b->parent_index < 0);
            if (jn) {
                float xform[16];
                cgltf_node_transform_world(jn, xform);
                b->rest_pos[0] = xform[12];
                b->rest_pos[1] = xform[13];
                b->rest_pos[2] = xform[14];
                if (jn->name && jn->name[0]) {
                    dm_copy_str(b->name, sizeof(b->name), jn->name);
                } else {
                    snprintf(b->name, sizeof(b->name), "Joint_%u", (unsigned)i);
                }
            }
        }
    }

    uint32_t clip_cap = (uint32_t)(data->animations_count < DM_ANIM_MAX_CLIPS ? data->animations_count : DM_ANIM_MAX_CLIPS);
    info->clip_count = clip_cap;
    for (uint32_t ai = 0; ai < clip_cap; ++ai) {
        const cgltf_animation *anim = &data->animations[ai];
        DmModelClip *c = &info->clips[ai];
        c->index = (int32_t)ai;
        c->fps = 24.0f;
        float max_t = 0.0f;
        for (cgltf_size si = 0; si < anim->samplers_count; ++si) {
            const cgltf_accessor *inp = anim->samplers[si].input;
            if (inp && inp->count > 0) {
                float tv = 0.0f;
                cgltf_accessor_read_float(inp, inp->count - 1, &tv, 1);
                if (isfinite(tv) && tv > max_t) max_t = tv;
            }
        }
        c->duration_ms = (int64_t)llround((double)max_t * 1000.0);
        c->frame_count = (int32_t)(c->duration_ms > 0 ? (max_t * 24.0f + 1.0f) : 1);
        if (anim->name && anim->name[0]) {
            dm_copy_str(c->name, sizeof(c->name), anim->name);
        } else {
            snprintf(c->name, sizeof(c->name), "Action_%u", (unsigned)(ai + 1));
        }
    }

    info->valid = true;
    cgltf_free(data);
}

static bool evaluate_gltf_pose(
    const char *path,
    int32_t clip_index,
    int64_t time_ms,
    DmModelPoseEval *out_pose,
    char *err,
    size_t err_cap
) {
    cgltf_data *data = NULL;
    if (!load_gltf_checked(path, &data, err, err_cap)) {
        return false;
    }
    if (data->skins_count == 0 || data->skins[0].joints_count == 0 || data->nodes_count == 0) {
        cgltf_free(data);
        if (err) dm_copy_str(err, err_cap, "glTF file contains no skin joints");
        return false;
    }

    size_t n_nodes = (size_t)data->nodes_count;
    float (*loc_t)[3] = (float (*)[3])calloc(n_nodes, sizeof(float[3]));
    float (*loc_r)[4] = (float (*)[4])calloc(n_nodes, sizeof(float[4]));
    float (*loc_s)[3] = (float (*)[3])calloc(n_nodes, sizeof(float[3]));
    float (*world_m)[16] = (float (*)[16])calloc(n_nodes, sizeof(float[16]));
    bool *has_custom_mat = (bool *)calloc(n_nodes, sizeof(bool));
    bool *computed = (bool *)calloc(n_nodes, sizeof(bool));
    if (!loc_t || !loc_r || !loc_s || !world_m || !has_custom_mat || !computed) {
        free(loc_t); free(loc_r); free(loc_s); free(world_m); free(has_custom_mat); free(computed);
        cgltf_free(data);
        return false;
    }

    for (size_t ni = 0; ni < n_nodes; ++ni) {
        const cgltf_node *n = &data->nodes[ni];
        if (n->has_translation) memcpy(loc_t[ni], n->translation, 12);
        if (n->has_rotation) {
            memcpy(loc_r[ni], n->rotation, 16);
        } else {
            loc_r[ni][3] = 1.0f;
        }
        if (n->has_scale) {
            memcpy(loc_s[ni], n->scale, 12);
        } else {
            loc_s[ni][0] = loc_s[ni][1] = loc_s[ni][2] = 1.0f;
        }
        if (n->has_matrix && !n->has_translation && !n->has_rotation && !n->has_scale) {
            has_custom_mat[ni] = true;
            /* cgltf column-major -> row-major */
            for (int r = 0; r < 4; ++r) {
                for (int c = 0; c < 4; ++c) {
                    world_m[ni][r * 4 + c] = n->matrix[c * 4 + r];
                }
            }
        }
    }

    if (clip_index >= 0 && (cgltf_size)clip_index < data->animations_count) {
        const cgltf_animation *anim = &data->animations[clip_index];
        float t_sec = (float)((double)(time_ms > 0 ? time_ms : 0) / 1000.0);
        float max_t = 0.0f;
        for (cgltf_size si = 0; si < anim->samplers_count; ++si) {
            const cgltf_accessor *inp = anim->samplers[si].input;
            if (inp && inp->count > 0) {
                float tv = 0.0f;
                cgltf_accessor_read_float(inp, inp->count - 1, &tv, 1);
                if (isfinite(tv) && tv > max_t) max_t = tv;
            }
        }
        if (max_t > 1e-4f && t_sec > max_t) {
            t_sec = fmodf(t_sec, max_t);
        }
        for (cgltf_size ci = 0; ci < anim->channels_count; ++ci) {
            const cgltf_animation_channel *ch = &anim->channels[ci];
            if (!ch->target_node || !ch->sampler) continue;
            int idx = find_cgltf_node_index(data, ch->target_node);
            if (idx < 0 || (size_t)idx >= n_nodes) continue;
            has_custom_mat[idx] = false;
            if (ch->target_path == cgltf_animation_path_type_translation) {
                sample_gltf_sampler(ch->sampler, t_sec, 3, loc_t[idx]);
            } else if (ch->target_path == cgltf_animation_path_type_rotation) {
                sample_gltf_sampler(ch->sampler, t_sec, 4, loc_r[idx]);
                quat_normalize(loc_r[idx]);
            } else if (ch->target_path == cgltf_animation_path_type_scale) {
                sample_gltf_sampler(ch->sampler, t_sec, 3, loc_s[idx]);
            }
        }
    }

    /* Iterative bounded hierarchy accumulation */
    for (int pass = 0; pass < DM_BVH_MAX_DEPTH; ++pass) {
        bool progress = false;
        for (size_t ni = 0; ni < n_nodes; ++ni) {
            if (computed[ni]) continue;
            const cgltf_node *n = &data->nodes[ni];
            int p_idx = n->parent ? find_cgltf_node_index(data, n->parent) : -1;
            if (p_idx >= 0 && !computed[p_idx]) continue;

            float local[16];
            if (has_custom_mat[ni]) {
                memcpy(local, world_m[ni], sizeof(local));
            } else {
                trs_to_mat4(loc_t[ni], loc_r[ni], loc_s[ni], local);
            }
            if (p_idx >= 0) {
                mat4_mul(world_m[p_idx], local, world_m[ni]);
            } else {
                memcpy(world_m[ni], local, sizeof(local));
            }
            computed[ni] = true;
            progress = true;
        }
        if (!progress) break;
    }

    const cgltf_skin *skin = &data->skins[0];
    uint32_t jcap = (uint32_t)(skin->joints_count < DM_ANIM_MAX_BONES ? skin->joints_count : DM_ANIM_MAX_BONES);
    int joint_nodes[DM_ANIM_MAX_BONES];
    for (uint32_t i = 0; i < jcap; ++i) {
        joint_nodes[i] = find_cgltf_node_index(data, skin->joints[i]);
    }

    memset(out_pose, 0, sizeof(*out_pose));
    out_pose->joint_count = jcap;
    out_pose->eval_time_ms = time_ms;
    for (uint32_t i = 0; i < jcap; ++i) {
        int ni = joint_nodes[i];
        int p_node = (skin->joints[i] && skin->joints[i]->parent) ? find_cgltf_node_index(data, skin->joints[i]->parent) : -1;
        int32_t parent_bone = -1;
        if (p_node >= 0) {
            for (uint32_t k = 0; k < jcap; ++k) {
                if (joint_nodes[k] == p_node) {
                    parent_bone = (int32_t)k;
                    break;
                }
            }
        }
        DmModelPoseJoint *pj = &out_pose->joints[i];
        pj->parent_index = parent_bone;
        pj->is_root = (parent_bone < 0);
        if (ni >= 0 && computed[ni]) {
            pj->pos[0] = world_m[ni][3];
            pj->pos[1] = world_m[ni][7];
            pj->pos[2] = world_m[ni][11];
        }
        expand_bounds(out_pose, pj->pos);
    }
    out_pose->valid = out_pose->has_bounds && out_pose->joint_count > 0;

    free(loc_t); free(loc_r); free(loc_s); free(world_m); free(has_custom_mat); free(computed);
    cgltf_free(data);
    return out_pose->valid;
}

/* =================================== FBX (ufbx) =================================== */

static uint32_t collect_fbx_bones(const ufbx_scene *scene, const ufbx_node *out_nodes[DM_ANIM_MAX_BONES]) {
    uint32_t count = 0;
    if (!scene) return 0;
    for (size_t ni = 0; ni < scene->nodes.count && count < DM_ANIM_MAX_BONES; ++ni) {
        const ufbx_node *n = scene->nodes.data[ni];
        if (!n || !n->bone) continue;
        out_nodes[count++] = n;
    }
    return count;
}

static int32_t find_fbx_bone_parent(const ufbx_node * const nodes[DM_ANIM_MAX_BONES], uint32_t count, const ufbx_node *target) {
    if (!target || !target->parent) return -1;
    for (uint32_t i = 0; i < count; ++i) {
        if (nodes[i] == target->parent) return (int32_t)i;
    }
    return -1;
}

static void inspect_fbx(const char *path, DmModelSkeletonInfo *info) {
    dm_copy_str(info->importer, sizeof(info->importer), "ufbx");
    ufbx_load_opts opts;
    memset(&opts, 0, sizeof(opts));
    opts.temp_allocator.memory_limit = 64u * 1024u * 1024u;
    opts.result_allocator.memory_limit = 64u * 1024u * 1024u;
    opts.load_external_files = false;
    opts.ignore_missing_external_files = true;
    opts.target_axes = ufbx_axes_right_handed_y_up;
    opts.target_unit_meters = 1.0f;

    ufbx_error uerr;
    ufbx_scene *scene = ufbx_load_file(path, &opts, &uerr);
    if (!scene) {
        dm_copy_str(info->error_reason, sizeof(info->error_reason),
                    uerr.description.data[0] ? uerr.description.data : "FBX load error");
        info->valid = false;
        return;
    }

    info->has_mesh = scene->meshes.count > 0;
    info->mesh_count = (uint32_t)scene->meshes.count;

    const ufbx_node *bnodes[DM_ANIM_MAX_BONES];
    uint32_t bcount = collect_fbx_bones(scene, bnodes);
    info->bone_count = bcount;
    info->has_skeleton = (bcount > 0 || scene->skin_deformers.count > 0);

    for (uint32_t i = 0; i < bcount; ++i) {
        const ufbx_node *n = bnodes[i];
        DmModelBone *b = &info->bones[i];
        b->parent_index = find_fbx_bone_parent(bnodes, bcount, n);
        b->is_root = (b->parent_index < 0);
        b->rest_pos[0] = (float)n->node_to_world.m03;
        b->rest_pos[1] = (float)n->node_to_world.m13;
        b->rest_pos[2] = (float)n->node_to_world.m23;
        if (n->name.data && n->name.length > 0) {
            dm_copy_str(b->name, sizeof(b->name), n->name.data);
        } else {
            snprintf(b->name, sizeof(b->name), "Bone_%u", (unsigned)i);
        }
    }

    uint32_t acap = (uint32_t)(scene->anim_stacks.count < DM_ANIM_MAX_CLIPS ? scene->anim_stacks.count : DM_ANIM_MAX_CLIPS);
    info->clip_count = acap;
    for (uint32_t ai = 0; ai < acap; ++ai) {
        const ufbx_anim_stack *st = scene->anim_stacks.data[ai];
        DmModelClip *c = &info->clips[ai];
        c->index = (int32_t)ai;
        c->fps = 24.0f;
        double dur_s = (st->time_end > st->time_begin) ? (st->time_end - st->time_begin) : 0.0;
        c->duration_ms = (int64_t)llround(dur_s * 1000.0);
        c->frame_count = (int32_t)(dur_s > 0.0 ? (dur_s * 24.0 + 1.0) : 1);
        if (st->name.data && st->name.length > 0) {
            dm_copy_str(c->name, sizeof(c->name), st->name.data);
        } else {
            snprintf(c->name, sizeof(c->name), "Take_%u", (unsigned)(ai + 1));
        }
    }

    info->valid = true;
    ufbx_free_scene(scene);
}

static bool evaluate_fbx_pose(
    const char *path,
    int32_t clip_index,
    int64_t time_ms,
    DmModelPoseEval *out_pose,
    char *err,
    size_t err_cap
) {
    ufbx_load_opts opts;
    memset(&opts, 0, sizeof(opts));
    opts.temp_allocator.memory_limit = 64u * 1024u * 1024u;
    opts.result_allocator.memory_limit = 64u * 1024u * 1024u;
    opts.load_external_files = false;
    opts.ignore_missing_external_files = true;
    opts.target_axes = ufbx_axes_right_handed_y_up;
    opts.target_unit_meters = 1.0f;

    ufbx_error uerr;
    ufbx_scene *scene = ufbx_load_file(path, &opts, &uerr);
    if (!scene) {
        if (err) dm_copy_str(err, err_cap, uerr.description.data[0] ? uerr.description.data : "FBX load error");
        return false;
    }

    const ufbx_scene *active_scene = scene;
    ufbx_scene *eval_scene = NULL;
    if (clip_index >= 0 && (size_t)clip_index < scene->anim_stacks.count) {
        const ufbx_anim_stack *st = scene->anim_stacks.data[clip_index];
        double dur = st->time_end - st->time_begin;
        double eval_t = st->time_begin;
        if (dur > 1e-6) {
            double off = (double)(time_ms > 0 ? time_ms : 0) / 1000.0;
            eval_t = st->time_begin + fmod(off, dur);
        }
        ufbx_evaluate_opts eopts;
        memset(&eopts, 0, sizeof(eopts));
        eval_scene = ufbx_evaluate_scene(scene, st->anim, eval_t, &eopts, NULL);
        if (eval_scene) {
            active_scene = eval_scene;
        }
    }

    const ufbx_node *bnodes[DM_ANIM_MAX_BONES];
    uint32_t bcount = collect_fbx_bones(active_scene, bnodes);
    if (bcount == 0) {
        if (eval_scene) ufbx_free_scene(eval_scene);
        ufbx_free_scene(scene);
        if (err) dm_copy_str(err, err_cap, "FBX file contains no skeleton bones");
        return false;
    }

    memset(out_pose, 0, sizeof(*out_pose));
    out_pose->joint_count = bcount;
    out_pose->eval_time_ms = time_ms;
    for (uint32_t i = 0; i < bcount; ++i) {
        const ufbx_node *n = bnodes[i];
        DmModelPoseJoint *pj = &out_pose->joints[i];
        pj->parent_index = find_fbx_bone_parent(bnodes, bcount, n);
        pj->is_root = (pj->parent_index < 0);
        pj->pos[0] = (float)n->node_to_world.m03;
        pj->pos[1] = (float)n->node_to_world.m13;
        pj->pos[2] = (float)n->node_to_world.m23;
        expand_bounds(out_pose, pj->pos);
    }
    out_pose->valid = out_pose->has_bounds && out_pose->joint_count > 0;

    if (eval_scene) ufbx_free_scene(eval_scene);
    ufbx_free_scene(scene);
    return out_pose->valid;
}

/* =================================== Public Inspection / Eval =================================== */

bool dm_model_anim_inspect(const char *model_path, DmModelSkeletonInfo *out_info) {
    if (!out_info) return false;
    memset(out_info, 0, sizeof(*out_info));
    if (!model_path || !*model_path) return false;

    int64_t fsz = 0;
    if (!anim_file_size(model_path, &fsz) || fsz <= 0 || (uint64_t)fsz > DM_ANIM_MAX_MODEL_BYTES) {
        dm_copy_str(out_info->error_reason, sizeof(out_info->error_reason), "File missing or outside size limit");
        return false;
    }

    char ext[16] = "";
    dm_path_extension(model_path, ext, sizeof(ext));

    if (dm_strcasecmp_ascii(ext, ".bvh") == 0) {
        dm_copy_str(out_info->importer, sizeof(out_info->importer), "bvh");
        DmBvhData bvh;
        if (!bvh_parse_file(model_path, false, &bvh, out_info->error_reason, sizeof(out_info->error_reason))) {
            return false;
        }
        out_info->has_mesh = false;
        out_info->has_skeleton = true;
        out_info->bvh_multi_root = (bvh.root_count > 1u);
        out_info->bone_count = bvh.joint_count;
        DmModelPoseEval rest;
        bvh_evaluate_pose_internal(&bvh, true, 0, &rest);
        for (uint32_t i = 0; i < bvh.joint_count; ++i) {
            out_info->bones[i].parent_index = bvh.joints[i].parent_index;
            out_info->bones[i].is_root = bvh.joints[i].is_root;
            memcpy(out_info->bones[i].rest_pos, rest.joints[i].pos, 12);
            dm_copy_str(out_info->bones[i].name, sizeof(out_info->bones[i].name), bvh.joints[i].name);
        }
        if (bvh.frame_count > 0 && bvh.frame_time > 0.0f) {
            out_info->clip_count = 1;
            out_info->clips[0].index = 0;
            out_info->clips[0].frame_count = bvh.frame_count;
            out_info->clips[0].fps = 1.0f / bvh.frame_time;
            out_info->clips[0].duration_ms = (int64_t)llround((double)bvh.frame_count * (double)bvh.frame_time * 1000.0);
            dm_copy_str(out_info->clips[0].name, sizeof(out_info->clips[0].name), "BVH Motion");
        }
        bvh_data_free(&bvh);
        out_info->valid = true;
        return true;
    }

    if (dm_strcasecmp_ascii(ext, ".fbx") == 0) {
        inspect_fbx(model_path, out_info);
        return out_info->valid;
    }

    if (dm_strcasecmp_ascii(ext, ".glb") == 0 || dm_strcasecmp_ascii(ext, ".gltf") == 0) {
        inspect_gltf(model_path, out_info);
        return out_info->valid;
    }

    out_info->has_mesh = true;
    out_info->valid = true;
    dm_copy_str(out_info->importer, sizeof(out_info->importer), "static");
    return true;
}

bool dm_model_anim_evaluate_pose(
    const char *model_path,
    int32_t clip_index,
    int64_t time_ms,
    DmModelPoseEval *out_pose,
    char *out_err,
    size_t err_cap
) {
    if (out_pose) memset(out_pose, 0, sizeof(*out_pose));
    if (out_err && err_cap) out_err[0] = '\0';
    if (!model_path || !*model_path || !out_pose) return false;

    char ext[16] = "";
    dm_path_extension(model_path, ext, sizeof(ext));

    if (dm_strcasecmp_ascii(ext, ".bvh") == 0) {
        DmBvhData bvh;
        if (!bvh_parse_file(model_path, clip_index >= 0, &bvh, out_err, err_cap)) {
            return false;
        }
        bvh_evaluate_pose_internal(&bvh, clip_index < 0, time_ms, out_pose);
        bvh_data_free(&bvh);
        return out_pose->valid;
    }
    if (dm_strcasecmp_ascii(ext, ".fbx") == 0) {
        return evaluate_fbx_pose(model_path, clip_index, time_ms, out_pose, out_err, err_cap);
    }
    if (dm_strcasecmp_ascii(ext, ".glb") == 0 || dm_strcasecmp_ascii(ext, ".gltf") == 0) {
        return evaluate_gltf_pose(model_path, clip_index, time_ms, out_pose, out_err, err_cap);
    }
    if (out_err) dm_copy_str(out_err, err_cap, "Format has no bone evaluation path");
    return false;
}

/* =================================== Skeleton Studio Rasterizer =================================== */

static uint8_t anim_clamp_u8(float x) {
    if (x <= 0.0f) return 0u;
    if (x >= 255.0f) return 255u;
    return (uint8_t)(x + 0.5f);
}

static void anim_vec3_norm(float v[3]) {
    float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l > 1e-8f) {
        v[0] /= l; v[1] /= l; v[2] /= l;
    }
}

static void anim_vec3_cross(const float a[3], const float b[3], float out[3]) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

static bool anim_project(
    const float pt[3],
    float cx, float cy, float cz, float inv_radius,
    const float right[3], const float up[3], const float cam_dir[3],
    float cam_dist, float fov_scale, float pan_x, float pan_y, int32_t w, int32_t h,
    float *out_sx, float *out_sy, float *out_sz
) {
    float vx = (pt[0] - cx) * inv_radius;
    float vy = (pt[1] - cy) * inv_radius;
    float vz = (pt[2] - cz) * inv_radius;
    float cr = vx * right[0] + vy * right[1] + vz * right[2];
    float cu = vx * up[0]    + vy * up[1]    + vz * up[2];
    float cd = vx * cam_dir[0] + vy * cam_dir[1] + vz * cam_dir[2];
    float depth = cam_dist - cd;
    if (depth <= 0.12f) return false;
    float ndc_x = (cr / depth) * fov_scale + pan_x;
    float ndc_y = (cu / depth) * fov_scale + pan_y;
    *out_sx = (0.5f + 0.5f * ndc_x) * (float)w;
    *out_sy = (0.5f - 0.5f * ndc_y) * (float)h;
    *out_sz = depth;
    return true;
}

static void anim_zbuf_disc(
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

static void anim_zbuf_line(
    uint8_t *bgra,
    float *zbuf,
    int32_t w,
    int32_t h,
    float x0, float y0, float z0,
    float x1, float y1, float z1,
    float thick0, float thick1,
    uint8_t r, uint8_t g, uint8_t b
) {
    float dx = x1 - x0;
    float dy = y1 - y0;
    float steps = fmaxf(fabsf(dx), fabsf(dy));
    if (!isfinite(steps)) return;
    int nsteps = (int)ceilf(steps);
    if (nsteps < 1) nsteps = 1;
    if (nsteps > 4096) nsteps = 4096;
    for (int i = 0; i <= nsteps; ++i) {
        float t = (float)i / (float)nsteps;
        float x = x0 + dx * t;
        float y = y0 + dy * t;
        float z = z0 + (z1 - z0) * t;
        float rpx = thick0 + (thick1 - thick0) * t;
        anim_zbuf_disc(bgra, zbuf, w, h, x, y, z, rpx, r, g, b);
    }
}

bool dm_model_anim_rasterize_pose(
    const DmModelPoseEval *pose,
    int32_t size_px,
    int32_t bg_style,
    float yaw_offset_rad,
    float pitch_offset_rad,
    float zoom_scale,
    float pan_x,
    float pan_y,
    uint8_t **out_bgra
) {
    if (!pose || !pose->valid || !pose->has_bounds || pose->joint_count == 0 || size_px < 48 || !out_bgra) {
        return false;
    }
    int32_t w = size_px;
    int32_t h = size_px;
    size_t npx = (size_t)w * (size_t)h;
    uint8_t *bgra = (uint8_t *)calloc(npx, 4u);
    float *zbuf = (float *)malloc(npx * sizeof(float));
    if (!bgra || !zbuf) {
        free(bgra); free(zbuf);
        return false;
    }
    for (size_t i = 0; i < npx; ++i) zbuf[i] = 1e30f;

    float cx = 0.5f * (pose->min_v[0] + pose->max_v[0]);
    float cy = 0.5f * (pose->min_v[1] + pose->max_v[1]);
    float cz = 0.5f * (pose->min_v[2] + pose->max_v[2]);
    float dx = pose->max_v[0] - pose->min_v[0];
    float dy = pose->max_v[1] - pose->min_v[1];
    float dz = pose->max_v[2] - pose->min_v[2];
    float radius = 0.5f * sqrtf(dx * dx + dy * dy + dz * dz);
    if (!isfinite(radius) || radius < 1e-4f) radius = 1.0f;
    float inv_radius = 1.0f / radius;

    float yaw = 0.65f + yaw_offset_rad;
    float pitch = 0.36f + pitch_offset_rad;
    if (pitch > 1.35f) pitch = 1.35f;
    if (pitch < -1.35f) pitch = -1.35f;
    float cp = cosf(pitch);
    float cam_dir[3] = { sinf(yaw) * cp, sinf(pitch), cosf(yaw) * cp };
    anim_vec3_norm(cam_dir);
    float world_up[3] = { 0.0f, 1.0f, 0.0f };
    float right[3], up[3];
    anim_vec3_cross(world_up, cam_dir, right);
    anim_vec3_norm(right);
    anim_vec3_cross(cam_dir, right, up);
    anim_vec3_norm(up);

    float zf = (zoom_scale > 0.2f && zoom_scale < 8.0f) ? zoom_scale : 1.0f;
    float cam_dist = 3.05f;
    float fov_scale = 2.05f * zf;

    /* Ground grid reference lines at min_v[1] */
    float floor_y = pose->min_v[1];
    uint8_t gr = (bg_style == 2) ? 145u : 68u;
    uint8_t gg = (bg_style == 2) ? 150u : 76u;
    uint8_t gb = (bg_style == 2) ? 160u : 90u;
    for (int g = -3; g <= 3; ++g) {
        float off = (float)g * (radius * 0.45f);
        float span = radius * 1.35f;
        float a0[3] = { cx + off, floor_y, cz - span };
        float a1[3] = { cx + off, floor_y, cz + span };
        float b0[3] = { cx - span, floor_y, cz + off };
        float b1[3] = { cx + span, floor_y, cz + off };
        float sx0, sy0, sz0, sx1, sy1, sz1;
        if (anim_project(a0, cx, cy, cz, inv_radius, right, up, cam_dir, cam_dist, fov_scale, pan_x, pan_y, w, h, &sx0, &sy0, &sz0) &&
            anim_project(a1, cx, cy, cz, inv_radius, right, up, cam_dir, cam_dist, fov_scale, pan_x, pan_y, w, h, &sx1, &sy1, &sz1)) {
            anim_zbuf_line(bgra, zbuf, w, h, sx0, sy0, sz0 + 0.05f, sx1, sy1, sz1 + 0.05f, 0.8f, 0.8f, gr, gg, gb);
        }
        if (anim_project(b0, cx, cy, cz, inv_radius, right, up, cam_dir, cam_dist, fov_scale, pan_x, pan_y, w, h, &sx0, &sy0, &sz0) &&
            anim_project(b1, cx, cy, cz, inv_radius, right, up, cam_dir, cam_dist, fov_scale, pan_x, pan_y, w, h, &sx1, &sy1, &sz1)) {
            anim_zbuf_line(bgra, zbuf, w, h, sx0, sy0, sz0 + 0.05f, sx1, sy1, sz1 + 0.05f, 0.8f, 0.8f, gr, gg, gb);
        }
    }

    float base_thick = fmaxf(1.6f, (float)size_px / 135.0f);
    for (uint32_t i = 0; i < pose->joint_count; ++i) {
        const DmModelPoseJoint *j = &pose->joints[i];
        float sx, sy, sz;
        if (!anim_project(j->pos, cx, cy, cz, inv_radius, right, up, cam_dir,
                          cam_dist, fov_scale, pan_x, pan_y, w, h, &sx, &sy, &sz)) {
            continue;
        }
        if (j->parent_index >= 0 && (uint32_t)j->parent_index < pose->joint_count) {
            const DmModelPoseJoint *p = &pose->joints[j->parent_index];
            float px, py, pz;
            if (anim_project(p->pos, cx, cy, cz, inv_radius, right, up, cam_dir,
                             cam_dist, fov_scale, pan_x, pan_y, w, h, &px, &py, &pz)) {
                anim_zbuf_line(bgra, zbuf, w, h, px, py, pz, sx, sy, sz,
                               base_thick * 1.45f, base_thick * 0.72f,
                               88u, 188u, 246u);
            }
        }
    }

    float joint_rad = fmaxf(2.4f, (float)size_px / 95.0f);
    for (uint32_t i = 0; i < pose->joint_count; ++i) {
        const DmModelPoseJoint *j = &pose->joints[i];
        float sx, sy, sz;
        if (!anim_project(j->pos, cx, cy, cz, inv_radius, right, up, cam_dir,
                          cam_dist, fov_scale, pan_x, pan_y, w, h, &sx, &sy, &sz)) {
            continue;
        }
        if (j->is_root) {
            anim_zbuf_disc(bgra, zbuf, w, h, sx, sy, sz - 0.01f, joint_rad * 1.55f, 250u, 178u, 64u);
        } else {
            anim_zbuf_disc(bgra, zbuf, w, h, sx, sy, sz - 0.008f, joint_rad, 226u, 244u, 255u);
        }
    }

    (void)anim_clamp_u8;
    free(zbuf);
    *out_bgra = bgra;
    return true;
}
