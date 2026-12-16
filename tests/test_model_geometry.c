#include "dm_model_anim.h"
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

static bool render_fixture_ex(const char *path, DmModelDiagInfo *out_diag) {
    uint8_t *bgra = NULL;
    int32_t width = 0, height = 0;
    char error[256] = "";
    DmModelDiagInfo local_diag;
    memset(&local_diag, 0, sizeof(local_diag));
    bool ok = dm_model_parse_and_render_ex(
        path, 128, DM_MODEL_BG_DARK, &bgra, &width, &height, &local_diag, error, sizeof(error));
    if (out_diag) *out_diag = local_diag;
    if (!ok) {
        fprintf(stderr, "Model render failed for %s: %s\n", path, error);
        free(bgra);
        return false;
    }
    bool valid = bgra != NULL && width == 128 && height == 128;
    if (valid) {
        size_t pixels = (size_t)width * (size_t)height;
        size_t non_uniform = 0;
        uint8_t r0 = bgra[2], g0 = bgra[1], b0 = bgra[0];
        for (size_t i = 0; i < pixels; ++i) {
            const uint8_t *p = bgra + i * 4u;
            if (p[0] != b0 || p[1] != g0 || p[2] != r0) {
                ++non_uniform;
            }
        }
        valid = non_uniform > 16;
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

static void write_float_be(FILE *fp, float value) {
    uint32_t bits = 0;
    memcpy(&bits, &value, sizeof(bits));
    uint8_t b[4] = {
        (uint8_t)((bits >> 24) & 0xffu),
        (uint8_t)((bits >> 16) & 0xffu),
        (uint8_t)((bits >> 8) & 0xffu),
        (uint8_t)(bits & 0xffu)
    };
    fwrite(b, 1, sizeof(b), fp);
}

static void write_u32_le(FILE *fp, uint32_t v) {
    uint8_t b[4] = {
        (uint8_t)(v & 0xffu),
        (uint8_t)((v >> 8) & 0xffu),
        (uint8_t)((v >> 16) & 0xffu),
        (uint8_t)((v >> 24) & 0xffu)
    };
    fwrite(b, 1, sizeof(b), fp);
}

static void write_u32_be(FILE *fp, uint32_t v) {
    uint8_t b[4] = {
        (uint8_t)((v >> 24) & 0xffu),
        (uint8_t)((v >> 16) & 0xffu),
        (uint8_t)((v >> 8) & 0xffu),
        (uint8_t)(v & 0xffu)
    };
    fwrite(b, 1, sizeof(b), fp);
}

static void b64_encode(const uint8_t *in, size_t len, char *out, size_t out_cap) {
    static const char tbl[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t j = 0;
    for (size_t i = 0; i < len && j + 5 < out_cap; i += 3) {
        uint32_t n = ((uint32_t)in[i]) << 16;
        if (i + 1 < len) n |= ((uint32_t)in[i + 1]) << 8;
        if (i + 2 < len) n |= ((uint32_t)in[i + 2]);
        out[j++] = tbl[(n >> 18) & 63u];
        out[j++] = tbl[(n >> 12) & 63u];
        out[j++] = (i + 1 < len) ? tbl[(n >> 6) & 63u] : '=';
        out[j++] = (i + 2 < len) ? tbl[n & 63u] : '=';
    }
    out[j] = '\0';
}

static bool write_gltf_fixture(const char *path, int mode, const char *req_ext) {
    static const float verts[12] = {
        -1.0f, -1.0f, 0.0f,
         1.0f, -1.0f, 0.0f,
        -1.0f,  1.0f, 0.0f,
         1.0f,  1.0f, 0.0f
    };
    char b64[128];
    b64_encode((const uint8_t *)verts, sizeof(verts), b64, sizeof(b64));
    FILE *fp = fopen(path, "wb");
    if (!fp) return false;
    fprintf(fp,
        "{\n"
        "  \"asset\": { \"version\": \"2.0\" },\n");
    if (req_ext) {
        /*
         * Keep a valid ordinary POSITION accessor so cgltf can parse the
         * fixture, while also attaching the required compression extension
         * to the primitive. The opaque extension payload is never decoded:
         * the built-in reader must reject the required extension first.
         */
        uint8_t fixture_bytes[49] = {0};
        char fixture_b64[128];
        memcpy(fixture_bytes, verts, sizeof(verts));
        b64_encode(fixture_bytes, sizeof(fixture_bytes), fixture_b64, sizeof(fixture_b64));
        fprintf(fp,
            "  \"extensionsUsed\": [ \"%s\" ],\n"
            "  \"extensionsRequired\": [ \"%s\" ],\n"
            "  \"buffers\": [ { \"byteLength\": 49, \"uri\": \"data:application/octet-stream;base64,%s\" } ],\n"
            "  \"bufferViews\": ["
            "{ \"buffer\": 0, \"byteOffset\": 0, \"byteLength\": 48 },"
            "{ \"buffer\": 0, \"byteOffset\": 48, \"byteLength\": 1 } ],\n"
            "  \"accessors\": [ { \"bufferView\": 0, \"componentType\": 5126, \"count\": 4, \"type\": \"VEC3\" } ],\n"
            "  \"meshes\": [ { \"primitives\": [ { \"mode\": 4, \"attributes\": { \"POSITION\": 0 },"
            "\"extensions\": { \"%s\": { \"bufferView\": 1, \"attributes\": { \"POSITION\": 0 } } } } ] } ],\n"
            "  \"nodes\": [ { \"mesh\": 0 } ],\n"
            "  \"scenes\": [ { \"nodes\": [ 0 ] } ],\n"
            "  \"scene\": 0\n"
            "}\n",
            req_ext, req_ext, fixture_b64, req_ext);
        fclose(fp);
        return true;
    }
    fprintf(fp,
        "  \"buffers\": [ { \"byteLength\": 48, \"uri\": \"data:application/octet-stream;base64,%s\" } ],\n"
        "  \"bufferViews\": [ { \"buffer\": 0, \"byteOffset\": 0, \"byteLength\": 48 } ],\n"
        "  \"accessors\": [ { \"bufferView\": 0, \"componentType\": 5126, \"count\": 4, \"type\": \"VEC3\", \"min\": [-1,-1,0], \"max\": [1,1,0] } ],\n"
        "  \"meshes\": [ { \"primitives\": [ { \"attributes\": { \"POSITION\": 0 }, \"mode\": %d } ] } ],\n"
        "  \"nodes\": [ { \"mesh\": 0, \"translation\": [0.5, 0.0, 0.0] } ],\n"
        "  \"scenes\": [ { \"nodes\": [ 0 ] } ],\n"
        "  \"scene\": 0\n"
        "}\n",
        b64, mode);
    fclose(fp);
    return true;
}

int main(void) {
    char ascii_stl[128], binary_stl[128], ascii_ply[128], bin_le_ply[128], bin_be_ply[128], pts_ply[128];
    char gltf_strip[128], gltf_fan[128], gltf_lines[128], gltf_points[128], gltf_draco[128];
    char bvh_single[128], bvh_multi[128], ma_approx[128], corrupt_glb[128];
    make_path(ascii_stl, sizeof(ascii_stl), "stl");
    make_path(binary_stl, sizeof(binary_stl), "bin.stl");
    make_path(ascii_ply, sizeof(ascii_ply), "ply");
    make_path(bin_le_ply, sizeof(bin_le_ply), "le.ply");
    make_path(bin_be_ply, sizeof(bin_be_ply), "be.ply");
    make_path(pts_ply, sizeof(pts_ply), "pts.ply");
    make_path(gltf_strip, sizeof(gltf_strip), "strip.gltf");
    make_path(gltf_fan, sizeof(gltf_fan), "fan.gltf");
    make_path(gltf_lines, sizeof(gltf_lines), "lines.gltf");
    make_path(gltf_points, sizeof(gltf_points), "pts.gltf");
    make_path(gltf_draco, sizeof(gltf_draco), "draco.gltf");
    make_path(bvh_single, sizeof(bvh_single), "single.bvh");
    make_path(bvh_multi, sizeof(bvh_multi), "multi.bvh");
    make_path(ma_approx, sizeof(ma_approx), "ma");
    make_path(corrupt_glb, sizeof(corrupt_glb), "corrupt.glb");

    DM_CHECK(dm_is_model_ext("sample.glb"));
    DM_CHECK(dm_is_model_ext("sample.FBX"));
    DM_CHECK(dm_is_model_ext("sample.stl"));
    DM_CHECK(dm_is_model_ext("sample.PLY"));
    DM_CHECK(dm_is_model_ext("sample.3ds"));
    DM_CHECK(dm_is_model_ext("sample.3mf"));
    DM_CHECK(dm_is_model_ext("sample.dae"));
    DM_CHECK(dm_is_model_ext("sample.usd"));
    DM_CHECK(dm_is_model_ext("sample.usdz"));
    DM_CHECK(dm_is_model_ext("sample.bvh"));
    DM_CHECK(dm_is_model_ext("sample.ma"));
    DM_CHECK(dm_is_model_ext("sample.LWO"));

    /* Cache key separation + URI traversal rejection */
    char key_a[128], key_b[128], key_pose1[128], key_pose2[128];
    dm_model_make_cache_filename_ex("C:\\Assets\\hero.fbx", false, DM_MODEL_RENDER_BUILTIN, DM_MODEL_THUMB_MESH_STUDIO, 0, 0, key_a, sizeof(key_a));
    dm_model_make_cache_filename_ex("C:\\Assets\\hero.fbx", false, DM_MODEL_RENDER_BLENDER, DM_MODEL_THUMB_MESH_STUDIO, 0, 0, key_b, sizeof(key_b));
    dm_model_make_cache_filename_ex("C:\\Assets\\hero.fbx", false, DM_MODEL_RENDER_BUILTIN, DM_MODEL_THUMB_ACTION_POSE, 1, 250, key_pose1, sizeof(key_pose1));
    dm_model_make_cache_filename_ex("C:\\Assets\\hero.fbx", false, DM_MODEL_RENDER_BUILTIN, DM_MODEL_THUMB_ACTION_POSE, 1, 750, key_pose2, sizeof(key_pose2));
    DM_CHECK(strcmp(key_a, key_b) != 0);
    DM_CHECK(strcmp(key_pose1, key_pose2) != 0);
    DM_CHECK(!dm_model_is_uri_safe("C:\\Assets", "https://evil.example.com/tex.png"));
    DM_CHECK(!dm_model_is_uri_safe("C:\\Assets", "..\\..\\secret.bin"));
    DM_CHECK(dm_model_is_uri_safe("C:\\Assets", "textures/albedo.png"));

    /* 1. STL ASCII + binary */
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
    DM_CHECK(render_fixture_ex(ascii_stl, NULL));

    fp = fopen(binary_stl, "wb");
    DM_CHECK(fp != NULL);
    uint8_t header[84] = {0};
    memcpy(header, "Dynamic Media binary STL fixture", 32);
    header[80] = 1;
    DM_CHECK(fwrite(header, 1, sizeof(header), fp) == sizeof(header));
    uint8_t record[12] = {0};
    DM_CHECK(fwrite(record, 1, sizeof(record), fp) == sizeof(record));
    write_float_le(fp, -1.0f); write_float_le(fp, -1.0f); write_float_le(fp, 0.0f);
    write_float_le(fp,  1.0f); write_float_le(fp, -1.0f); write_float_le(fp, 0.0f);
    write_float_le(fp,  0.0f); write_float_le(fp,  1.0f); write_float_le(fp, 0.0f);
    uint8_t attribute[2] = {0};
    DM_CHECK(fwrite(attribute, 1, sizeof(attribute), fp) == sizeof(attribute));
    fclose(fp);
    DM_CHECK(render_fixture_ex(binary_stl, NULL));

    /* 2. PLY ASCII, binary little-endian, binary big-endian, and points-only */
    fp = fopen(ascii_ply, "wb");
    DM_CHECK(fp != NULL);
    fputs(
        "ply\n"
        "format ascii 1.0\n"
        "element vertex 4\n"
        "property float x\nproperty float y\nproperty float z\n"
        "element face 1\n"
        "property list uchar int vertex_indices\n"
        "end_header\n"
        "-1 -1 0\n1 -1 0\n1 1 0\n-1 1 0\n4 0 1 2 3\n",
        fp);
    fclose(fp);
    DM_CHECK(render_fixture_ex(ascii_ply, NULL));

    fp = fopen(bin_le_ply, "wb");
    DM_CHECK(fp != NULL);
    fputs(
        "ply\n"
        "format binary_little_endian 1.0\n"
        "element vertex 3\n"
        "property float x\nproperty float y\nproperty float z\n"
        "element face 1\n"
        "property list uchar uint vertex_indices\n"
        "end_header\n",
        fp);
    write_float_le(fp, -1.0f); write_float_le(fp, -1.0f); write_float_le(fp, 0.0f);
    write_float_le(fp,  1.0f); write_float_le(fp, -1.0f); write_float_le(fp, 0.0f);
    write_float_le(fp,  0.0f); write_float_le(fp,  1.0f); write_float_le(fp, 0.0f);
    fputc(3, fp);
    write_u32_le(fp, 0); write_u32_le(fp, 1); write_u32_le(fp, 2);
    fclose(fp);
    DM_CHECK(render_fixture_ex(bin_le_ply, NULL));

    fp = fopen(bin_be_ply, "wb");
    DM_CHECK(fp != NULL);
    fputs(
        "ply\n"
        "format binary_big_endian 1.0\n"
        "element vertex 3\n"
        "property float x\nproperty float y\nproperty float z\n"
        "element face 1\n"
        "property list uchar uint vertex_indices\n"
        "end_header\n",
        fp);
    write_float_be(fp, -1.0f); write_float_be(fp, -1.0f); write_float_be(fp, 0.0f);
    write_float_be(fp,  1.0f); write_float_be(fp, -1.0f); write_float_be(fp, 0.0f);
    write_float_be(fp,  0.0f); write_float_be(fp,  1.0f); write_float_be(fp, 0.0f);
    fputc(3, fp);
    write_u32_be(fp, 0); write_u32_be(fp, 1); write_u32_be(fp, 2);
    fclose(fp);
    DM_CHECK(render_fixture_ex(bin_be_ply, NULL));

    fp = fopen(pts_ply, "wb");
    DM_CHECK(fp != NULL);
    fputs(
        "ply\nformat ascii 1.0\n"
        "element vertex 4\nproperty float x\nproperty float y\nproperty float z\n"
        "end_header\n"
        "-1 -1 0\n1 -1 0\n1 1 0\n-1 1 0\n",
        fp);
    fclose(fp);
    DmModelDiagInfo pts_diag;
    DM_CHECK(render_fixture_ex(pts_ply, &pts_diag));
    DM_CHECK(pts_diag.fallback_tier == DM_MODEL_FALLBACK_POINTS);

    /* 3. glTF primitive modes + required Draco-only primitive rejection diagnostics */
    DM_CHECK(write_gltf_fixture(gltf_strip, 5, NULL));
    DM_CHECK(write_gltf_fixture(gltf_fan, 6, NULL));
    DM_CHECK(write_gltf_fixture(gltf_lines, 1, NULL));
    DM_CHECK(write_gltf_fixture(gltf_points, 0, NULL));
    DM_CHECK(write_gltf_fixture(gltf_draco, 4, "KHR_draco_mesh_compression"));
    DmModelDiagInfo d_strip, d_fan, d_lines, d_points, d_draco;
    DM_CHECK(render_fixture_ex(gltf_strip, &d_strip) && d_strip.triangle_count >= 2);
    DM_CHECK(render_fixture_ex(gltf_fan, &d_fan) && d_fan.triangle_count >= 2);
    DM_CHECK(render_fixture_ex(gltf_lines, &d_lines) && d_lines.fallback_tier == DM_MODEL_FALLBACK_LINES_WIRE);
    DM_CHECK(render_fixture_ex(gltf_points, &d_points) && d_points.fallback_tier == DM_MODEL_FALLBACK_POINTS);
    DM_CHECK(!render_fixture_ex(gltf_draco, &d_draco));
    DM_CHECK(strstr(d_draco.failure_reason, "Draco") != NULL);
    DM_CHECK(strstr(d_draco.extensions_required, "KHR_draco_mesh_compression") != NULL);

    /* 4. BVH single-root & multi-root skeleton inspection, FK pose movement, and rasterizer */
    fp = fopen(bvh_single, "wb");
    DM_CHECK(fp != NULL);
    fputs(
        "HIERARCHY\n"
        "ROOT Hips\n{\n"
        "  OFFSET 0.0 0.0 0.0\n"
        "  CHANNELS 6 Xposition Yposition Zposition Zrotation Xrotation Yrotation\n"
        "  JOINT Spine\n  {\n"
        "    OFFSET 0.0 10.0 0.0\n"
        "    CHANNELS 3 Zrotation Xrotation Yrotation\n"
        "    End Site\n    {\n      OFFSET 0.0 10.0 0.0\n    }\n"
        "  }\n}\n"
        "MOTION\nFrames: 3\nFrame Time: 0.25\n"
        "0 0 0 0 0 0 0 0 0\n"
        "5 0 0 0 0 45 0 0 0\n"
        "10 0 0 0 0 90 0 0 0\n",
        fp);
    fclose(fp);
    DmModelSkeletonInfo bvh_info;
    DM_CHECK(dm_model_anim_inspect(bvh_single, &bvh_info));
    DM_CHECK(bvh_info.valid && bvh_info.has_skeleton && !bvh_info.has_mesh && !bvh_info.bvh_multi_root);
    DM_CHECK(bvh_info.bone_count >= 3 && bvh_info.clip_count == 1);
    DmModelPoseEval p0, p1;
    DM_CHECK(dm_model_anim_evaluate_pose(bvh_single, 0, 0, &p0, NULL, 0));
    DM_CHECK(dm_model_anim_evaluate_pose(bvh_single, 0, 500, &p1, NULL, 0));
    DM_CHECK(fabsf(p1.joints[0].pos[0] - p0.joints[0].pos[0]) > 1.0f);
    DmModelDiagInfo bvh_diag;
    DM_CHECK(render_fixture_ex(bvh_single, &bvh_diag) && bvh_diag.thumb_kind == DM_MODEL_THUMB_SKELETON_REST);

    fp = fopen(bvh_multi, "wb");
    DM_CHECK(fp != NULL);
    fputs(
        "HIERARCHY\n"
        "ROOT HipA\n{\n  OFFSET 0 0 0\n  CHANNELS 3 Xposition Yposition Zposition\n"
        "  End Site\n  {\n    OFFSET 0 5 0\n  }\n}\n"
        "ROOT HipB\n{\n  OFFSET 5 0 0\n  CHANNELS 3 Xposition Yposition Zposition\n"
        "  End Site\n  {\n    OFFSET 0 5 0\n  }\n}\n"
        "MOTION\nFrames: 1\nFrame Time: 0.0333\n0 0 0 5 0 0\n",
        fp);
    fclose(fp);
    DM_CHECK(dm_model_anim_inspect(bvh_multi, &bvh_info));
    DM_CHECK(bvh_info.valid && bvh_info.bvh_multi_root && bvh_info.bone_count == 4);

    /* 5. Maya ASCII (.ma): safe zero-eval MEL ignoring + primitive approx + corrupted GLB non-caching */
    fp = fopen(ma_approx, "wb");
    DM_CHECK(fp != NULL);
    fputs(
        "//Maya ASCII 2024 scene\n"
        "requires maya \"2024\";\n"
        "createNode script -n \"evilScript\";\n"
        "  setAttr \".b\" -type \"string\" \"python(\\\"import os; os.system('calc')\\\")\";\n"
        "createNode polyCube -n \"pCube1\";\n"
        "  setAttr \".w\" 2.0;\n",
        fp);
    fclose(fp);
    DmModelDiagInfo ma_diag;
    DM_CHECK(render_fixture_ex(ma_approx, &ma_diag));
    DM_CHECK(ma_diag.approximate && ma_diag.thumb_kind == DM_MODEL_THUMB_APPROXIMATE);

    fp = fopen(corrupt_glb, "wb");
    DM_CHECK(fp != NULL);
    fputs("NOT_A_VALID_GLB_FILE", fp);
    fclose(fp);
    DM_CHECK(!render_fixture_ex(corrupt_glb, NULL));

    /* 6. Rotated & non-uniformly scaled glTF node bounds (requires 8-corner AABB transform) */
    char gltf_rot[128];
    make_path(gltf_rot, sizeof(gltf_rot), "rot.gltf");
    {
        static const float rverts[12] = {
            -1.0f, -2.0f, -0.5f,
             1.0f, -2.0f,  0.5f,
            -1.0f,  2.0f,  0.5f,
             1.0f,  2.0f, -0.5f
        };
        char b64r[128];
        b64_encode((const uint8_t *)rverts, sizeof(rverts), b64r, sizeof(b64r));
        fp = fopen(gltf_rot, "wb");
        DM_CHECK(fp != NULL);
        fprintf(fp,
            "{\n"
            "  \"asset\": { \"version\": \"2.0\" },\n"
            "  \"buffers\": [ { \"byteLength\": 48, \"uri\": \"data:application/octet-stream;base64,%s\" } ],\n"
            "  \"bufferViews\": [ { \"buffer\": 0, \"byteOffset\": 0, \"byteLength\": 48 } ],\n"
            "  \"accessors\": [ { \"bufferView\": 0, \"componentType\": 5126, \"count\": 4, \"type\": \"VEC3\", \"min\": [-1,-2,-0.5], \"max\": [1,2,0.5] } ],\n"
            "  \"meshes\": [ { \"primitives\": [ { \"attributes\": { \"POSITION\": 0 }, \"mode\": 5 } ] } ],\n"
            "  \"nodes\": [ { \"mesh\": 0, \"rotation\": [0.0, 0.0, 0.3826834, 0.9238795], \"scale\": [-1.0, 2.0, 1.0] } ],\n"
            "  \"scenes\": [ { \"nodes\": [ 0 ] } ],\n"
            "  \"scene\": 0\n"
            "}\n",
            b64r);
        fclose(fp);
        DmModelDiagInfo d_rot;
        DM_CHECK(render_fixture_ex(gltf_rot, &d_rot) && d_rot.triangle_count >= 2);
        remove(gltf_rot);
    }

    remove(ascii_stl); remove(binary_stl); remove(ascii_ply);
    remove(bin_le_ply); remove(bin_be_ply); remove(pts_ply);
    remove(gltf_strip); remove(gltf_fan); remove(gltf_lines);
    remove(gltf_points); remove(gltf_draco); remove(bvh_single);
    remove(bvh_multi); remove(ma_approx); remove(corrupt_glb);
    puts("PASS: Geometry-first glTF/PLY/STL, BVH single/multi-root FK, .ma approx, URI safety, and cache separation.");
    return 0;
}