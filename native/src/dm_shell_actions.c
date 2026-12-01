#include "dm_shell_actions.h"

#include "dm_paths.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static bool dm_ascii_stristr(const char *hay, const char *needle) {
    if (!hay || !needle || !needle[0]) {
        return false;
    }
    size_t nlen = strlen(needle);
    for (const char *p = hay; *p; p++) {
        size_t i = 0;
        while (i < nlen && p[i] &&
               tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) {
            i++;
        }
        if (i == nlen) {
            return true;
        }
    }
    return false;
}

bool dm_shell_is_cache_internal_path(const char *utf8_path) {
    if (!utf8_path || !utf8_path[0]) {
        return false;
    }
    if (dm_ascii_stristr(utf8_path, "\\.xcache\\") ||
        dm_ascii_stristr(utf8_path, "/.xcache/") ||
        dm_ascii_stristr(utf8_path, "\\.xcache") ||
        dm_ascii_stristr(utf8_path, "/.xcache") ||
        dm_ascii_stristr(utf8_path, "thumbs.db") ||
        dm_ascii_stristr(utf8_path, "cache.sqlite")) {
        return true;
    }
    return false;
}

#ifdef _WIN32

#include <shellapi.h>
#include <shlobj.h>

bool dm_shell_reveal_wide_in_explorer(const wchar_t *wpath, char *out_status, size_t status_cap) {
    if (out_status && status_cap > 0) out_status[0] = '\0';
    if (!wpath || !wpath[0]) {
        if (out_status && status_cap > 0) snprintf(out_status, status_cap, "No path selected to reveal.");
        return false;
    }

    char utf8[DM_MAX_PATH];
    WideCharToMultiByte(CP_UTF8, 0, wpath, -1, utf8, DM_MAX_PATH, NULL, NULL);
    if (dm_shell_is_cache_internal_path(utf8)) {
        if (out_status && status_cap > 0) {
            snprintf(out_status, status_cap, "Refused to reveal internal cache path.");
        }
        return false;
    }

    DWORD attrs = GetFileAttributesW(wpath);
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        if (out_status && status_cap > 0) {
            snprintf(out_status, status_cap, "File or folder no longer exists on disk.");
        }
        return false;
    }

    if ((attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        HINSTANCE hi = ShellExecuteW(NULL, L"open", wpath, NULL, NULL, SW_SHOWNORMAL);
        bool ok = ((INT_PTR)hi > 32);
        if (out_status && status_cap > 0) {
            snprintf(out_status, status_cap, "%s",
                     ok ? "Opened folder in File Explorer." : "Could not open folder in File Explorer.");
        }
        return ok;
    }

    PIDLIST_ABSOLUTE pidl = NULL;
    SFGAOF sfgao = 0;
    HRESULT hr = SHParseDisplayName(wpath, NULL, &pidl, 0, &sfgao);
    if (SUCCEEDED(hr) && pidl) {
        HRESULT sh_hr = SHOpenFolderAndSelectItems(pidl, 0, NULL, 0);
        ILFree(pidl);
        if (SUCCEEDED(sh_hr)) {
            if (out_status && status_cap > 0) {
                snprintf(out_status, status_cap, "Revealed file in File Explorer.");
            }
            return true;
        }
    }

    /* Fallback using Explorer /select, argument */
    wchar_t args[MAX_PATH * 2 + 16];
    _snwprintf_s(args, sizeof(args) / sizeof(args[0]), _TRUNCATE, L"/select,\"%ls\"", wpath);
    HINSTANCE hi = ShellExecuteW(NULL, L"open", L"explorer.exe", args, NULL, SW_SHOWNORMAL);
    bool ok = ((INT_PTR)hi > 32);
    if (out_status && status_cap > 0) {
        snprintf(out_status, status_cap, "%s",
                 ok ? "Revealed file in File Explorer." : "Could not launch File Explorer.");
    }
    return ok;
}

bool dm_shell_reveal_path_in_explorer(const char *utf8_path, char *out_status, size_t status_cap) {
    if (!utf8_path || !utf8_path[0]) {
        if (out_status && status_cap > 0) snprintf(out_status, status_cap, "No path selected to reveal.");
        return false;
    }
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(utf8_path, norm, sizeof(norm))) {
        snprintf(norm, sizeof(norm), "%s", utf8_path);
    }
    wchar_t wpath[MAX_PATH * 2];
    int n = MultiByteToWideChar(CP_UTF8, 0, norm, -1, wpath, (int)(sizeof(wpath) / sizeof(wpath[0])));
    if (n <= 0) {
        if (out_status && status_cap > 0) snprintf(out_status, status_cap, "Invalid path encoding.");
        return false;
    }
    return dm_shell_reveal_wide_in_explorer(wpath, out_status, status_cap);
}

#else

bool dm_shell_reveal_path_in_explorer(const char *utf8_path, char *out_status, size_t status_cap) {
    if (!utf8_path || !utf8_path[0]) {
        if (out_status && status_cap > 0) snprintf(out_status, status_cap, "No path selected to reveal.");
        return false;
    }
    if (dm_shell_is_cache_internal_path(utf8_path)) {
        if (out_status && status_cap > 0) snprintf(out_status, status_cap, "Refused to reveal internal cache path.");
        return false;
    }
    if (out_status && status_cap > 0) {
        snprintf(out_status, status_cap, "File Explorer reveal is available on Windows.");
    }
    return false;
}

#endif
