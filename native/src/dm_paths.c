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
    if (dm_strcasecmp_ascii(ext, "png") == 0) {
        return DM_MEDIA_PNG;
    }
    if (dm_strcasecmp_ascii(ext, "mp4") == 0 ||
        dm_strcasecmp_ascii(ext, "mov") == 0 ||
        dm_strcasecmp_ascii(ext, "mkv") == 0 ||
        dm_strcasecmp_ascii(ext, "webm") == 0 ||
        dm_strcasecmp_ascii(ext, "avi") == 0 ||
        dm_strcasecmp_ascii(ext, "m4v") == 0) {
        return DM_MEDIA_VIDEO;
    }
    return DM_MEDIA_UNKNOWN;
}

const char *dm_media_kind_label(DmMediaKind kind) {
    switch (kind) {
        case DM_MEDIA_VIDEO: return "VIDEO";
        case DM_MEDIA_GIF:   return "GIF";
        case DM_MEDIA_WEBP:  return "WEBP";
        case DM_MEDIA_PNG:   return "PNG";
        default:             return "OTHER";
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
