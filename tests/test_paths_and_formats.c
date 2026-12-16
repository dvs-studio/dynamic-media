#include "dm_paths.h"
#include "dm_shell_thumbs.h"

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

static void make_temp_file_path(const char *name, char *out, size_t cap) {
#ifdef _WIN32
    char tmp[DM_MAX_PATH];
    DWORD n = GetTempPathA(sizeof(tmp), tmp);
    if (n == 0 || n >= sizeof(tmp)) {
        snprintf(out, cap, "%s", name);
        return;
    }
    snprintf(out, cap, "%sdm_test_%lu_%s", tmp, (unsigned long)GetCurrentProcessId(), name);
#else
    snprintf(out, cap, "/tmp/dm_test_%s", name);
#endif
}

static void write_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)((v >> 24) & 0xFFu);
    p[1] = (uint8_t)((v >> 16) & 0xFFu);
    p[2] = (uint8_t)((v >> 8) & 0xFFu);
    p[3] = (uint8_t)(v & 0xFFu);
}

static bool write_probe_png_file(const char *path, bool include_actl, uint32_t num_frames) {
    FILE *fp = fopen(path, "wb");
    if (!fp) return false;
    static const uint8_t kSig[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
    fwrite(kSig, 1, 8, fp);

    /* Minimal IHDR chunk (CRC zeroed since probe inspects chunk types/lengths) */
    uint8_t ihdr[25];
    memset(ihdr, 0, sizeof(ihdr));
    write_be32(ihdr, 13);
    memcpy(ihdr + 4, "IHDR", 4);
    write_be32(ihdr + 8, 4);
    write_be32(ihdr + 12, 4);
    ihdr[16] = 8;
    ihdr[17] = 6;
    fwrite(ihdr, 1, sizeof(ihdr), fp);

    if (include_actl) {
        uint8_t actl[20];
        memset(actl, 0, sizeof(actl));
        write_be32(actl, 8);
        memcpy(actl + 4, "acTL", 4);
        write_be32(actl + 8, num_frames);
        write_be32(actl + 12, 0);
        fwrite(actl, 1, sizeof(actl), fp);
    }

    uint8_t idat[16];
    memset(idat, 0, sizeof(idat));
    write_be32(idat, 4);
    memcpy(idat + 4, "IDAT", 4);
    fwrite(idat, 1, sizeof(idat), fp);

    uint8_t iend[12];
    memset(iend, 0, sizeof(iend));
    memcpy(iend + 4, "IEND", 4);
    fwrite(iend, 1, sizeof(iend), fp);

    fclose(fp);
    return true;
}

int main(void) {
    /* Exhaustive video candidate extensions */
    static const char *const kVideoFiles[] = {
        "a.mp4", "b.MOV", "c.mkv", "d.webm", "e.avi", "f.m4v", "g.wmv", "h.flv",
        "i.mpg", "j.mpeg", "k.m2v", "k2.mpe", "k3.mpv", "l.ts", "m.mts", "n.m2ts",
        "n2.m2t", "o.3gp", "p.3g2", "q.ogv", "r.vob", "s.asf", "t.rm", "u.rmvb",
        "v.divx", "w.f4v", "x.mxf", "y.nut", "z.y4m"
    };
    for (size_t i = 0; i < sizeof(kVideoFiles) / sizeof(kVideoFiles[0]); ++i) {
        DM_CHECK(dm_is_video_candidate_ext(kVideoFiles[i]));
        DM_CHECK(dm_detect_media_kind(kVideoFiles[i]) == DM_MEDIA_VIDEO);
    }

    /* Non-video exclusions */
    static const char *const kNonVideos[] = {
        "track.mp3", "voice.wav", "album.flac", "photo.jpg", "frame.bmp", "plate.tiff", "notes.txt", "noext", ""
    };
    for (size_t i = 0; i < sizeof(kNonVideos) / sizeof(kNonVideos[0]); ++i) {
        DM_CHECK(!dm_is_video_candidate_ext(kNonVideos[i]));
    }

    /* Audio extensions */
    static const char *const kAudioFiles[] = {
        "a.mp3", "b.WAV", "c.flac", "d.ogg", "e.opus", "f.aac", "g.m4a", "h.wma", "i.aiff", "j.aif"
    };
    for (size_t i = 0; i < sizeof(kAudioFiles) / sizeof(kAudioFiles[0]); ++i) {
        DM_CHECK(dm_is_audio_ext(kAudioFiles[i]));
        DM_CHECK(dm_detect_media_kind(kAudioFiles[i]) == DM_MEDIA_AUDIO);
    }

    DM_CHECK(dm_detect_media_kind("anim.gif") == DM_MEDIA_GIF);
    DM_CHECK(dm_detect_media_kind("sprite.WEBP") == DM_MEDIA_WEBP);
    DM_CHECK(dm_detect_media_kind("frame.png") == DM_MEDIA_PNG);
    DM_CHECK(dm_detect_media_kind("loop.apng") == DM_MEDIA_APNG);
    DM_CHECK(dm_detect_media_kind("photo.jpg") == DM_MEDIA_JPEG);
    DM_CHECK(dm_detect_media_kind("photo.JPEG") == DM_MEDIA_JPEG);
    DM_CHECK(dm_detect_media_kind("sprite.bmp") == DM_MEDIA_BMP);
    DM_CHECK(dm_detect_media_kind("plate.tif") == DM_MEDIA_TIFF);
    DM_CHECK(dm_detect_media_kind("plate.TIFF") == DM_MEDIA_TIFF);
    DM_CHECK(dm_detect_media_kind("notes.txt") == DM_MEDIA_UNKNOWN);
    DM_CHECK(dm_detect_media_kind("") == DM_MEDIA_UNKNOWN);

    DM_CHECK(dm_is_animatable_kind(DM_MEDIA_VIDEO));
    DM_CHECK(dm_is_animatable_kind(DM_MEDIA_GIF));
    DM_CHECK(dm_is_animatable_kind(DM_MEDIA_WEBP));
    DM_CHECK(dm_is_animatable_kind(DM_MEDIA_APNG));
    DM_CHECK(!dm_is_animatable_kind(DM_MEDIA_PNG));
    DM_CHECK(!dm_is_animatable_kind(DM_MEDIA_JPEG));
    DM_CHECK(!dm_is_animatable_kind(DM_MEDIA_BMP));
    DM_CHECK(!dm_is_animatable_kind(DM_MEDIA_TIFF));
    DM_CHECK(!dm_is_animatable_kind(DM_MEDIA_AUDIO));
    DM_CHECK(!dm_is_animatable_kind(DM_MEDIA_FOLDER));
    DM_CHECK(!dm_is_animatable_kind(DM_MEDIA_UNKNOWN));

    DM_CHECK(dm_is_still_image_kind(DM_MEDIA_PNG));
    DM_CHECK(dm_is_still_image_kind(DM_MEDIA_JPEG));
    DM_CHECK(dm_is_still_image_kind(DM_MEDIA_BMP));
    DM_CHECK(dm_is_still_image_kind(DM_MEDIA_TIFF));
    DM_CHECK(!dm_is_still_image_kind(DM_MEDIA_VIDEO));
    DM_CHECK(!dm_is_still_image_kind(DM_MEDIA_AUDIO));

    DM_CHECK(dm_is_audio_kind(DM_MEDIA_AUDIO));
    DM_CHECK(!dm_is_audio_kind(DM_MEDIA_VIDEO));

    DM_CHECK(strcmp(dm_media_kind_label(DM_MEDIA_VIDEO), "VIDEO") == 0);
    DM_CHECK(strcmp(dm_media_kind_label(DM_MEDIA_WEBP), "WEBP") == 0);
    DM_CHECK(strcmp(dm_media_kind_label(DM_MEDIA_APNG), "APNG") == 0);
    DM_CHECK(strcmp(dm_media_kind_label(DM_MEDIA_JPEG), "JPEG") == 0);
    DM_CHECK(strcmp(dm_media_kind_label(DM_MEDIA_BMP), "BMP") == 0);
    DM_CHECK(strcmp(dm_media_kind_label(DM_MEDIA_TIFF), "TIFF") == 0);
    DM_CHECK(strcmp(dm_media_kind_label(DM_MEDIA_AUDIO), "AUDIO") == 0);
    DM_CHECK(strcmp(dm_media_kind_label(DM_MEDIA_FOLDER), "FOLDER") == 0);

    DM_CHECK(dm_is_xcache_dir_name(".Xcache"));
    DM_CHECK(dm_is_xcache_dir_name(".xcache"));
    DM_CHECK(dm_is_xcache_dir_name(".XCACHE"));
    DM_CHECK(!dm_is_xcache_dir_name("xcache"));
    DM_CHECK(!dm_is_xcache_dir_name(".git"));

    /* Still PNG vs APNG header probe */
    char still_png[DM_MAX_PATH];
    char anim_apng[DM_MAX_PATH];
    char one_apng[DM_MAX_PATH];
    make_temp_file_path("probe_still.png", still_png, sizeof(still_png));
    make_temp_file_path("probe_anim.png", anim_apng, sizeof(anim_apng));
    make_temp_file_path("probe_one.png", one_apng, sizeof(one_apng));

    DM_CHECK(write_probe_png_file(still_png, false, 0));
    DM_CHECK(write_probe_png_file(anim_apng, true, 3));
    DM_CHECK(write_probe_png_file(one_apng, true, 1));

    DM_CHECK(!dm_probe_png_is_apng(still_png));
    DM_CHECK(dm_probe_png_is_apng(anim_apng));
    DM_CHECK(!dm_probe_png_is_apng(one_apng));

    remove(still_png);
    remove(anim_apng);
    remove(one_apng);

    /* Path normalization, parent resolution, absolute detection, case-insensitive search */
    char norm[DM_MAX_PATH];
    DM_CHECK(dm_normalize_path("\"C:/Assets/Renders/\"", norm, sizeof(norm)));
#ifdef _WIN32
    DM_CHECK(strcmp(norm, "C:\\Assets\\Renders") == 0);
#else
    DM_CHECK(strcmp(norm, "C:/Assets/Renders") == 0);
#endif

    char folder_xcache[DM_MAX_PATH];
    DM_CHECK(dm_resolve_folder_xcache_root("C:/Assets/Renders/", folder_xcache, sizeof(folder_xcache)));
#ifdef _WIN32
    DM_CHECK(strcmp(folder_xcache, "C:\\Assets\\Renders\\.Xcache") == 0);
#else
    DM_CHECK(strcmp(folder_xcache, "C:/Assets/Renders/.Xcache") == 0);
#endif

    char base[DM_MAX_PATH];
    DM_CHECK(dm_path_basename(norm, base, sizeof(base)));
    DM_CHECK(strcmp(base, "Renders") == 0);

    char parent[DM_MAX_PATH];
    DM_CHECK(dm_path_parent(norm, parent, sizeof(parent)));
#ifdef _WIN32
    DM_CHECK(strcmp(parent, "C:\\Assets") == 0);
    DM_CHECK(dm_path_parent(parent, parent, sizeof(parent)));
    DM_CHECK(strcmp(parent, "C:\\") == 0);
    DM_CHECK(!dm_path_parent(parent, parent, sizeof(parent)));
#else
    DM_CHECK(strcmp(parent, "C:/Assets") == 0);
#endif

    DM_CHECK(dm_path_is_absolute("C:\\Assets\\clip.mp4"));
    DM_CHECK(dm_path_is_absolute("D:\\"));
    DM_CHECK(dm_path_is_absolute("\\\\server\\share\\clip.mp4"));
    DM_CHECK(!dm_path_is_absolute("\\\\"));
    DM_CHECK(!dm_path_is_absolute("\\\\server"));
    DM_CHECK(!dm_path_is_absolute("\\\\server\\"));
#ifndef _WIN32
    /* POSIX-rooted paths are platform-specific; Windows expectations are covered above. */
    DM_CHECK(dm_path_is_absolute("/tmp/clip.mp4"));
#endif
    DM_CHECK(!dm_path_is_absolute("Assets\\clip.mp4"));
    DM_CHECK(!dm_path_is_absolute(""));

    DM_CHECK(dm_str_contains_ci("Hero_Shot_FINAL.MOV", "final"));
    DM_CHECK(!dm_str_contains_ci("Hero_Shot.MOV", "alpha"));

    char joined[DM_MAX_PATH];
    DM_CHECK(dm_path_join(norm, "hero.webp", joined, sizeof(joined)));

    char thumb_a[64];
    char thumb_b[64];
    DM_CHECK(dm_make_thumb_filename("C:/Assets/Hero.png", thumb_a, sizeof(thumb_a)));
    DM_CHECK(dm_make_thumb_filename("C:/Assets/Hero.png", thumb_b, sizeof(thumb_b)));
    DM_CHECK(strcmp(thumb_a, thumb_b) == 0);
    DM_CHECK(strstr(thumb_a, ".dmthumb") != NULL);

    /* 3D model extensions & dm_classify_file_kind (Other Files mode vs Media-only) */
    static const char *const kModelFiles[] = {
        "prop.glb", "scene.glTF", "rig.FBX", "mesh.obj",
        "cad.stl", "scan.ply", "legacy.3ds", "print.3mf",
        "collada.dae", "stage.usd", "bundle.usdz", "mocap.bvh", "scene.ma", "scene.lwo"
    };
    for (size_t i = 0; i < sizeof(kModelFiles) / sizeof(kModelFiles[0]); ++i) {
        DM_CHECK(dm_is_model_ext(kModelFiles[i]));
        DM_CHECK(dm_detect_media_kind(kModelFiles[i]) == DM_MEDIA_MODEL);
        DM_CHECK(dm_classify_file_kind(kModelFiles[i], false) == DM_MEDIA_MODEL);
        DM_CHECK(dm_classify_file_kind(kModelFiles[i], true) == DM_MEDIA_MODEL);
    }
    DM_CHECK(dm_is_model_kind(DM_MEDIA_MODEL));
    DM_CHECK(!dm_is_animatable_kind(DM_MEDIA_MODEL));
    DM_CHECK(!dm_is_still_image_kind(DM_MEDIA_MODEL));
    DM_CHECK(strcmp(dm_media_kind_label(DM_MEDIA_MODEL), "3D") == 0);

    DmShellThumbResult shell_probe;
    DM_CHECK(!dm_shell_thumbs_extract_thumbnail_only("missing_nonexistent_model.fbx", 256, &shell_probe));
    dm_shell_thumb_result_free(&shell_probe);

    DM_CHECK(dm_classify_file_kind("notes.txt", false) == DM_MEDIA_UNKNOWN);
    DM_CHECK(dm_classify_file_kind("notes.txt", true) == DM_MEDIA_OTHER);
    DM_CHECK(dm_classify_file_kind("archive.zip", true) == DM_MEDIA_OTHER);
    DM_CHECK(dm_classify_file_kind("Thumbs.db", true) == DM_MEDIA_UNKNOWN);
    DM_CHECK(dm_classify_file_kind("desktop.ini", true) == DM_MEDIA_UNKNOWN);
    DM_CHECK(dm_classify_file_kind(".Xcache", true) == DM_MEDIA_UNKNOWN);
    DM_CHECK(dm_is_other_kind(DM_MEDIA_OTHER));
    DM_CHECK(strcmp(dm_media_kind_label(DM_MEDIA_OTHER), "OTHER") == 0);

    char ext_lbl[16];
    dm_shell_extract_extension_label("C:\\Assets\\hero.glb", ext_lbl, sizeof(ext_lbl));
    DM_CHECK(strcmp(ext_lbl, "GLB") == 0);
    dm_shell_extract_extension_label("C:\\Assets\\README", ext_lbl, sizeof(ext_lbl));
    DM_CHECK(strcmp(ext_lbl, "FILE") == 0);
    dm_shell_extract_extension_label("C:\\Assets\\spec.tar.gz", ext_lbl, sizeof(ext_lbl));
    DM_CHECK(strcmp(ext_lbl, "GZ") == 0);

    /* dm_path_extension contract */
    char pext[16];
    DM_CHECK(dm_path_extension("C:\\Assets\\hero.glb", pext, sizeof(pext)));
    DM_CHECK(strcmp(pext, ".glb") == 0);
    DM_CHECK(dm_path_extension("C:/Assets/scene.glTF", pext, sizeof(pext)));
    DM_CHECK(strcmp(pext, ".glTF") == 0);
    DM_CHECK(dm_path_extension("rig.FBX", pext, sizeof(pext)));
    DM_CHECK(strcmp(pext, ".FBX") == 0);
    DM_CHECK(dm_path_extension("mesh.obj", pext, sizeof(pext)));
    DM_CHECK(strcmp(pext, ".obj") == 0);
    DM_CHECK(dm_path_extension("C:\\v1.2\\dir.bak\\hero.glb", pext, sizeof(pext)));
    DM_CHECK(strcmp(pext, ".glb") == 0);
    DM_CHECK(!dm_path_extension("C:\\v1.2\\dir.bak\\README", pext, sizeof(pext)));
    DM_CHECK(pext[0] == '\0');
    DM_CHECK(!dm_path_extension("C:\\Assets\\.gitignore", pext, sizeof(pext)));
    DM_CHECK(pext[0] == '\0');
    DM_CHECK(!dm_path_extension(".git", pext, sizeof(pext)));
    DM_CHECK(pext[0] == '\0');
    DM_CHECK(!dm_path_extension("trailing.", pext, sizeof(pext)));
    DM_CHECK(pext[0] == '\0');
    DM_CHECK(!dm_path_extension("C:\\v1.2\\dir\\", pext, sizeof(pext)));
    DM_CHECK(pext[0] == '\0');
    DM_CHECK(!dm_path_extension("C:\\", pext, sizeof(pext)));
    DM_CHECK(!dm_path_extension("", pext, sizeof(pext)));
    DM_CHECK(!dm_path_extension(NULL, pext, sizeof(pext)));
    char tiny_ext[4];
    DM_CHECK(!dm_path_extension("scene.gltf", tiny_ext, sizeof(tiny_ext)));
    DM_CHECK(tiny_ext[0] == '\0');

    /* Shared UTF-8 fopen helper roundtrip */
    char utf8_tmp[DM_MAX_PATH];
    make_temp_file_path("utf8_\xc3\xa9.txt", utf8_tmp, sizeof(utf8_tmp));
    FILE *wfp = dm_fopen_utf8(utf8_tmp, "wb");
    DM_CHECK(wfp != NULL);
    fwrite("ok", 1, 2, wfp);
    fclose(wfp);
    FILE *rfp = dm_fopen_utf8(utf8_tmp, "rb");
    DM_CHECK(rfp != NULL);
    char rbuf[4] = { 0 };
    DM_CHECK(fread(rbuf, 1, 2, rfp) == 2);
    DM_CHECK(strcmp(rbuf, "ok") == 0);
    fclose(rfp);
    remove(utf8_tmp);
    DM_CHECK(dm_fopen_utf8(NULL, "rb") == NULL);
    DM_CHECK(dm_fopen_utf8("", "rb") == NULL);

    printf("test_paths_and_formats: PASSED\n");
    return 0;
}
