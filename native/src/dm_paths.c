#include "dm_paths.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

FILE *dm_fopen_utf8(const char *path, const char *mode) {
    if (!path || !*path || !mode || !*mode) {
        return NULL;
    }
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

void dm_copy_str(char *dst, size_t dst_cap, const char *src) {
    if (!dst || dst_cap == 0) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t len = strlen(src);
    if (len >= dst_cap) {
        len = dst_cap - 1;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

int dm_strcasecmp_ascii(const char *a, const char *b) {
    if (!a && !b) return 0;
    if (!a) return -1;
    if (!b) return 1;
    while (*a && *b) {
        unsigned char ca = (unsigned char)tolower((unsigned char)*a);
        unsigned char cb = (unsigned char)tolower((unsigned char)*b);
        if (ca != cb) {
            return (int)ca - (int)cb;
        }
        ++a;
        ++b;
    }
    return (int)(unsigned char)tolower((unsigned char)*a) -
           (int)(unsigned char)tolower((unsigned char)*b);
}

bool dm_str_contains_ci(const char *haystack, const char *needle) {
    if (!needle || !*needle) return true;
    if (!haystack) return false;
    size_t nlen = strlen(needle);
    for (const char *p = haystack; *p; ++p) {
        size_t i = 0;
        while (i < nlen && p[i] &&
               tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) {
            ++i;
        }
        if (i == nlen) {
            return true;
        }
    }
    return false;
}

bool dm_is_video_candidate_ext(const char *path) {
    if (!path || !*path) {
        return false;
    }
    const char *dot = strrchr(path, '.');
    if (!dot || dot[1] == '\0') {
        return false;
    }
    const char *ext = dot + 1;
    static const char *const kVideoExts[] = {
        "mp4", "m4v", "mov", "mkv", "webm", "avi",
        "mpg", "mpeg", "mpe", "mpv", "m2v",
        "ts", "mts", "m2ts", "m2t",
        "3gp", "3g2", "flv", "f4v",
        "wmv", "asf", "ogv", "vob", "mxf", "divx", "rm", "rmvb",
        "nut", "y4m"
    };
    for (size_t i = 0; i < sizeof(kVideoExts) / sizeof(kVideoExts[0]); ++i) {
        if (dm_strcasecmp_ascii(ext, kVideoExts[i]) == 0) {
            return true;
        }
    }
    return false;
}

bool dm_is_audio_ext(const char *path) {
    if (!path || !*path) {
        return false;
    }
    const char *dot = strrchr(path, '.');
    if (!dot || dot[1] == '\0') {
        return false;
    }
    const char *ext = dot + 1;
    static const char *const kAudioExts[] = {
        "mp3", "wav", "flac", "ogg", "opus",
        "aac", "m4a", "wma", "aiff", "aif"
    };
    for (size_t i = 0; i < sizeof(kAudioExts) / sizeof(kAudioExts[0]); ++i) {
        if (dm_strcasecmp_ascii(ext, kAudioExts[i]) == 0) {
            return true;
        }
    }
    return false;
}

bool dm_is_model_ext(const char *path) {
    if (!path || !*path) {
        return false;
    }
    const char *dot = strrchr(path, '.');
    if (!dot || dot[1] == '\0') {
        return false;
    }
    const char *ext = dot + 1;
    static const char *const kModelExts[] = {
        "glb", "gltf", "fbx", "obj", "stl", "ply", "lwo",
        "3ds", "3mf", "dae", "usd", "usdz", "bvh", "ma"
    };
    for (size_t i = 0; i < sizeof(kModelExts) / sizeof(kModelExts[0]); ++i) {
        if (dm_strcasecmp_ascii(ext, kModelExts[i]) == 0) {
            return true;
        }
    }
    return false;
}

static uint32_t read_be32(const uint8_t b[4]) {
    return ((uint32_t)b[0] << 24) |
           ((uint32_t)b[1] << 16) |
           ((uint32_t)b[2] << 8) |
           (uint32_t)b[3];
}

bool dm_probe_png_is_apng(const char *path) {
    if (!path || !*path) {
        return false;
    }
    FILE *fp = dm_fopen_utf8(path, "rb");
    if (!fp) {
        return false;
    }
    static const uint8_t kPngSig[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
    uint8_t sig[8];
    if (fread(sig, 1, 8, fp) != 8 || memcmp(sig, kPngSig, 8) != 0) {
        fclose(fp);
        return false;
    }

    bool is_apng = false;
    uint8_t hdr[8];
    while (fread(hdr, 1, 8, fp) == 8) {
        uint32_t chunk_len = read_be32(hdr);
        const uint8_t *tag = hdr + 4;
        if (memcmp(tag, "acTL", 4) == 0) {
            if (chunk_len >= 8) {
                uint8_t actl[8];
                if (fread(actl, 1, 8, fp) == 8) {
                    uint32_t num_frames = read_be32(actl);
                    if (num_frames > 1) {
                        is_apng = true;
                    }
                }
            }
            break;
        }
        if (memcmp(tag, "IDAT", 4) == 0 || memcmp(tag, "IEND", 4) == 0) {
            break;
        }
        if (chunk_len > 64u * 1024u * 1024u) {
            break;
        }
        if (fseek(fp, (long)chunk_len + 4L, SEEK_CUR) != 0) {
            break;
        }
    }

    fclose(fp);
    return is_apng;
}

DmMediaKind dm_detect_media_kind(const char *path) {
    if (!path || !*path) {
        return DM_MEDIA_UNKNOWN;
    }
    const char *dot = strrchr(path, '.');
    if (!dot || dot[1] == '\0') {
        return DM_MEDIA_UNKNOWN;
    }
    const char *ext = dot + 1;
    if (dm_strcasecmp_ascii(ext, "gif") == 0) {
        return DM_MEDIA_GIF;
    }
    if (dm_strcasecmp_ascii(ext, "webp") == 0) {
        return DM_MEDIA_WEBP;
    }
    if (dm_strcasecmp_ascii(ext, "apng") == 0) {
        return DM_MEDIA_APNG;
    }
    if (dm_strcasecmp_ascii(ext, "png") == 0) {
        return DM_MEDIA_PNG;
    }
    if (dm_strcasecmp_ascii(ext, "jpg") == 0 || dm_strcasecmp_ascii(ext, "jpeg") == 0) {
        return DM_MEDIA_JPEG;
    }
    if (dm_strcasecmp_ascii(ext, "bmp") == 0) {
        return DM_MEDIA_BMP;
    }
    if (dm_strcasecmp_ascii(ext, "tif") == 0 || dm_strcasecmp_ascii(ext, "tiff") == 0) {
        return DM_MEDIA_TIFF;
    }
    if (dm_is_audio_ext(path)) {
        return DM_MEDIA_AUDIO;
    }
    if (dm_is_video_candidate_ext(path)) {
        return DM_MEDIA_VIDEO;
    }
    if (dm_is_model_ext(path)) {
        return DM_MEDIA_MODEL;
    }
    return DM_MEDIA_UNKNOWN;
}

DmMediaKind dm_classify_file_kind(const char *path, bool include_other_files) {
    if (!path || !*path) {
        return DM_MEDIA_UNKNOWN;
    }
    DmMediaKind k = dm_detect_media_kind(path);
    if (k != DM_MEDIA_UNKNOWN) {
        return k;
    }
    if (!include_other_files) {
        return DM_MEDIA_UNKNOWN;
    }
    char base[DM_MAX_PATH];
    if (!dm_path_basename(path, base, sizeof(base)) || !base[0]) {
        return DM_MEDIA_UNKNOWN;
    }
    if (dm_is_xcache_dir_name(base) ||
        dm_strcasecmp_ascii(base, "Thumbs.db") == 0 ||
        dm_strcasecmp_ascii(base, "desktop.ini") == 0) {
        return DM_MEDIA_UNKNOWN;
    }
    return DM_MEDIA_OTHER;
}

bool dm_is_animatable_kind(DmMediaKind kind) {
    return kind == DM_MEDIA_VIDEO ||
           kind == DM_MEDIA_GIF ||
           kind == DM_MEDIA_WEBP ||
           kind == DM_MEDIA_APNG;
}

bool dm_is_still_image_kind(DmMediaKind kind) {
    return kind == DM_MEDIA_PNG ||
           kind == DM_MEDIA_JPEG ||
           kind == DM_MEDIA_BMP ||
           kind == DM_MEDIA_TIFF;
}

bool dm_is_audio_kind(DmMediaKind kind) {
    return kind == DM_MEDIA_AUDIO;
}

bool dm_is_model_kind(DmMediaKind kind) {
    return kind == DM_MEDIA_MODEL;
}

bool dm_is_other_kind(DmMediaKind kind) {
    return kind == DM_MEDIA_OTHER;
}

const char *dm_media_kind_label(DmMediaKind kind) {
    switch (kind) {
        case DM_MEDIA_VIDEO:  return "VIDEO";
        case DM_MEDIA_GIF:    return "GIF";
        case DM_MEDIA_WEBP:   return "WEBP";
        case DM_MEDIA_PNG:    return "PNG";
        case DM_MEDIA_APNG:   return "APNG";
        case DM_MEDIA_FOLDER: return "FOLDER";
        case DM_MEDIA_JPEG:   return "JPEG";
        case DM_MEDIA_BMP:    return "BMP";
        case DM_MEDIA_TIFF:   return "TIFF";
        case DM_MEDIA_AUDIO:  return "AUDIO";
        case DM_MEDIA_MODEL:  return "3D";
        case DM_MEDIA_OTHER:  return "OTHER";
        default:              return "OTHER";
    }
}

bool dm_normalize_path(const char *input, char *out, size_t out_cap) {
    if (!input || !*input || !out || out_cap < 2) {
        return false;
    }
    char temp[DM_MAX_PATH];
    dm_copy_str(temp, sizeof(temp), input);

    size_t len = strlen(temp);
    if (len >= 2 && temp[0] == '"' && temp[len - 1] == '"') {
        memmove(temp, temp + 1, len - 2);
        temp[len - 2] = '\0';
        len -= 2;
    }

#ifdef _WIN32
    for (size_t i = 0; i < len; ++i) {
        if (temp[i] == '/') {
            temp[i] = '\\';
        }
    }
    while (len > 3 && temp[len - 1] == '\\') {
        temp[--len] = '\0';
    }
    if (len == 2 && isalpha((unsigned char)temp[0]) && temp[1] == ':') {
        if (len + 1 < sizeof(temp)) {
            temp[len++] = '\\';
            temp[len] = '\0';
        }
    }
#else
    for (size_t i = 0; i < len; ++i) {
        if (temp[i] == '\\') {
            temp[i] = '/';
        }
    }
    while (len > 1 && temp[len - 1] == '/') {
        temp[--len] = '\0';
    }
#endif

    if (len >= out_cap) {
        return false;
    }
    dm_copy_str(out, out_cap, temp);
    return true;
}

bool dm_path_basename(const char *path, char *out, size_t out_cap) {
    if (!path || !*path || !out || out_cap == 0) {
        return false;
    }
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(path, norm, sizeof(norm))) {
        return false;
    }
    const char *last_fwd = strrchr(norm, '/');
    const char *last_bck = strrchr(norm, '\\');
    const char *sep = last_fwd > last_bck ? last_fwd : last_bck;
    const char *name = sep ? (sep + 1) : norm;
    if (!*name) {
        name = norm;
    }
    dm_copy_str(out, out_cap, name);
    return true;
}

bool dm_path_extension(const char *path, char *out, size_t out_cap) {
    if (out && out_cap > 0) {
        out[0] = '\0';
    }
    if (!path || !*path || !out || out_cap < 2) {
        return false;
    }
    size_t plen = strlen(path);
    if (path[plen - 1] == '/' || path[plen - 1] == '\\') {
        return false;
    }
    char base[DM_MAX_PATH];
    if (!dm_path_basename(path, base, sizeof(base)) || !base[0]) {
        return false;
    }
    const char *dot = strrchr(base, '.');
    if (!dot || dot == base || dot[1] == '\0') {
        return false;
    }
    size_t ext_len = strlen(dot);
    if (ext_len >= out_cap) {
        return false;
    }
    memcpy(out, dot, ext_len + 1);
    return true;
}

bool dm_path_parent(const char *path, char *out, size_t out_cap) {
    if (!path || !*path || !out || out_cap == 0) {
        return false;
    }
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(path, norm, sizeof(norm))) {
        return false;
    }
    size_t len = strlen(norm);
#ifdef _WIN32
    if (len == 3 && isalpha((unsigned char)norm[0]) && norm[1] == ':' && norm[2] == '\\') {
        return false;
    }
    if (len > 2 && norm[0] == '\\' && norm[1] == '\\') {
        char *sep = strrchr(norm, '\\');
        if (!sep || sep <= norm + 1) {
            return false;
        }
        /* Keep \\server\share root intact */
        char *second_sep = strchr(norm + 2, '\\');
        if (second_sep == sep) {
            return false;
        }
        *sep = '\0';
        dm_copy_str(out, out_cap, norm);
        return true;
    }
    char *sep = strrchr(norm, '\\');
    if (!sep) {
        return false;
    }
    if (sep == norm + 2 && norm[1] == ':') {
        norm[3] = '\0';
    } else {
        *sep = '\0';
    }
    dm_copy_str(out, out_cap, norm);
    return true;
#else
    if (len == 1 && norm[0] == '/') {
        return false;
    }
    char *sep = strrchr(norm, '/');
    if (!sep) {
        return false;
    }
    if (sep == norm) {
        norm[1] = '\0';
    } else {
        *sep = '\0';
    }
    dm_copy_str(out, out_cap, norm);
    return true;
#endif
}

bool dm_path_join(const char *base, const char *leaf, char *out, size_t out_cap) {
    if (!base || !leaf || !out || out_cap == 0) {
        return false;
    }
    size_t blen = strlen(base);
    if (blen == 0) {
        dm_copy_str(out, out_cap, leaf);
        return true;
    }
#ifdef _WIN32
    const char sep = '\\';
#else
    const char sep = '/';
#endif
    bool has_sep = (base[blen - 1] == '/' || base[blen - 1] == '\\');
    while (*leaf == '/' || *leaf == '\\') {
        ++leaf;
    }
    int written = has_sep
        ? snprintf(out, out_cap, "%s%s", base, leaf)
        : snprintf(out, out_cap, "%s%c%s", base, sep, leaf);
    return written > 0 && (size_t)written < out_cap;
}

bool dm_path_is_absolute(const char *path) {
    if (!path || !*path) return false;
    if (isalpha((unsigned char)path[0]) && path[1] == ':' &&
        (path[2] == '\\' || path[2] == '/')) {
        return true;
    }
    if ((path[0] == '\\' && path[1] == '\\') || (path[0] == '/' && path[1] == '/')) {
        const char *p = path + 2;
        if (*p == '\0' || *p == '\\' || *p == '/') {
            return false;
        }
        while (*p && *p != '\\' && *p != '/') {
            ++p;
        }
        if (*p != '\\' && *p != '/') {
            return false;
        }
        ++p;
        return (*p != '\0' && *p != '\\' && *p != '/');
    }
#ifdef _WIN32
    return false;
#else
    return path[0] == '/';
#endif
}

uint64_t dm_fnv1a_64(const char *text) {
    uint64_t hash = 14695981039346656037ULL;
    if (!text) {
        return hash;
    }
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p) {
        unsigned char c = *p;
#ifdef _WIN32
        c = (unsigned char)tolower(c);
#endif
        hash ^= (uint64_t)c;
        hash *= 1099511628211ULL;
    }
    return hash;
}

bool dm_make_thumb_filename(const char *source_path, char *out, size_t out_cap) {
    if (!source_path || !*source_path || !out || out_cap < 28) {
        return false;
    }
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(source_path, norm, sizeof(norm))) {
        return false;
    }
    uint64_t h = dm_fnv1a_64(norm);
    int n = snprintf(out, out_cap, "%016llx.dmthumb", (unsigned long long)h);
    return n > 0 && (size_t)n < out_cap;
}

bool dm_ensure_directory_tree(const char *dir_path) {
    if (!dir_path || !*dir_path) {
        return false;
    }
    char buf[DM_MAX_PATH];
    if (!dm_normalize_path(dir_path, buf, sizeof(buf))) {
        return false;
    }

    size_t len = strlen(buf);
    for (size_t i = 1; i <= len; ++i) {
        if (buf[i] == '/' || buf[i] == '\\' || buf[i] == '\0') {
            char saved = buf[i];
            buf[i] = '\0';
#ifdef _WIN32
            if (!(strlen(buf) == 2 && buf[1] == ':')) {
                wchar_t wbuf[DM_MAX_PATH];
                if (MultiByteToWideChar(CP_UTF8, 0, buf, -1, wbuf, DM_MAX_PATH) > 0) {
                    if (!CreateDirectoryW(wbuf, NULL)) {
                        DWORD err = GetLastError();
                        if (err != ERROR_ALREADY_EXISTS) {
                            return false;
                        }
                    }
                }
            }
#else
            if (strlen(buf) > 0) {
                if (mkdir(buf, 0755) != 0 && errno != EEXIST) {
                    return false;
                }
            }
#endif
            buf[i] = saved;
        }
    }
    return true;
}

bool dm_resolve_defaults_ini_path(char *out_path, size_t out_cap) {
    if (!out_path || out_cap < 32) {
        return false;
    }
#ifdef _WIN32
    wchar_t exe_w[DM_MAX_PATH];
    DWORD exe_len = GetModuleFileNameW(NULL, exe_w, DM_MAX_PATH);
    if (exe_len > 0 && exe_len < DM_MAX_PATH) {
        char exe_utf8[DM_MAX_PATH];
        if (WideCharToMultiByte(CP_UTF8, 0, exe_w, -1, exe_utf8, sizeof(exe_utf8), NULL, NULL) > 0) {
            char *slash = strrchr(exe_utf8, '\\');
            if (slash) {
                *slash = '\0';
                char res_dir[DM_MAX_PATH];
                if (dm_path_join(exe_utf8, "resources", res_dir, sizeof(res_dir))) {
                    return dm_path_join(res_dir, "defaults.ini", out_path, out_cap);
                }
            }
        }
    }
#endif
    dm_copy_str(out_path, out_cap, "resources/defaults.ini");
    return true;
}

bool dm_is_xcache_dir_name(const char *name) {
    if (!name || !*name) {
        return false;
    }
    return dm_strcasecmp_ascii(name, ".Xcache") == 0;
}

bool dm_resolve_folder_xcache_root(const char *folder_path, char *out_root, size_t out_cap) {
    if (!folder_path || !*folder_path || !out_root || out_cap < 16) {
        return false;
    }
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(folder_path, norm, sizeof(norm))) {
        return false;
    }
    return dm_path_join(norm, ".Xcache", out_root, out_cap);
}

bool dm_mark_dir_hidden(const char *dir_path) {
    if (!dir_path || !*dir_path) {
        return false;
    }
#ifdef _WIN32
    wchar_t wdir[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, dir_path, -1, wdir, DM_MAX_PATH) <= 0) {
        return false;
    }
    DWORD attrs = GetFileAttributesW(wdir);
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        return false;
    }
    if ((attrs & FILE_ATTRIBUTE_HIDDEN) == 0) {
        return SetFileAttributesW(wdir, attrs | FILE_ATTRIBUTE_HIDDEN) != 0;
    }
    return true;
#else
    return true;
#endif
}

bool dm_resolve_xcache_root(char *out_root, size_t out_cap) {
    if (!out_root || out_cap < 32) {
        return false;
    }
#ifdef _WIN32
    wchar_t exe_w[DM_MAX_PATH];
    DWORD exe_len = GetModuleFileNameW(NULL, exe_w, DM_MAX_PATH);
    if (exe_len > 0 && exe_len < DM_MAX_PATH) {
        char exe_utf8[DM_MAX_PATH];
        if (WideCharToMultiByte(CP_UTF8, 0, exe_w, -1, exe_utf8, sizeof(exe_utf8), NULL, NULL) > 0) {
            char *slash = strrchr(exe_utf8, '\\');
            if (slash) {
                *slash = '\0';
                char portable_flag[DM_MAX_PATH];
                if (dm_path_join(exe_utf8, "portable.flag", portable_flag, sizeof(portable_flag))) {
                    wchar_t flag_w[DM_MAX_PATH];
                    if (MultiByteToWideChar(CP_UTF8, 0, portable_flag, -1, flag_w, DM_MAX_PATH) > 0 &&
                        GetFileAttributesW(flag_w) != INVALID_FILE_ATTRIBUTES) {
                        return dm_path_join(exe_utf8, ".xcache", out_root, out_cap);
                    }
                }
            }
        }
    }

    wchar_t local_w[DM_MAX_PATH];
    DWORD env_len = GetEnvironmentVariableW(L"LOCALAPPDATA", local_w, DM_MAX_PATH);
    if (env_len > 0 && env_len < DM_MAX_PATH) {
        char local_utf8[DM_MAX_PATH];
        if (WideCharToMultiByte(CP_UTF8, 0, local_w, -1, local_utf8, sizeof(local_utf8), NULL, NULL) > 0) {
            char app_dir[DM_MAX_PATH];
            if (dm_path_join(local_utf8, "DynamicMedia", app_dir, sizeof(app_dir))) {
                return dm_path_join(app_dir, ".xcache", out_root, out_cap);
            }
        }
    }
    return dm_copy_str(out_root, out_cap, ".xcache"), true;
#else
    const char *home = getenv("HOME");
    if (home && *home) {
        char base[DM_MAX_PATH];
        if (dm_path_join(home, ".dynamic_media", base, sizeof(base))) {
            return dm_path_join(base, ".xcache", out_root, out_cap);
        }
    }
    dm_copy_str(out_root, out_cap, ".xcache");
    return true;
#endif
}
