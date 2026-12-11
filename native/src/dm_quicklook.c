#include "dm_quicklook.h"
#include "dm_paths.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

static bool append_char(char *out, size_t out_cap, size_t *pos, char ch) {
    if (*pos + 1 >= out_cap) {
        return false;
    }
    out[(*pos)++] = ch;
    out[*pos] = '\0';
    return true;
}

bool dm_quicklook_quote_arg(const char *arg, char *out, size_t out_cap) {
    if (!arg || !out || out_cap < 4) {
        return false;
    }
    size_t pos = 0;
    out[0] = '\0';
    if (!append_char(out, out_cap, &pos, '"')) return false;

    for (const char *p = arg; *p; ++p) {
        size_t backslashes = 0;
        while (*p == '\\') {
            ++backslashes;
            ++p;
        }
        if (*p == '\0') {
            for (size_t i = 0; i < backslashes * 2; ++i) {
                if (!append_char(out, out_cap, &pos, '\\')) return false;
            }
            break;
        } else if (*p == '"') {
            for (size_t i = 0; i < backslashes * 2 + 1; ++i) {
                if (!append_char(out, out_cap, &pos, '\\')) return false;
            }
            if (!append_char(out, out_cap, &pos, '"')) return false;
        } else {
            for (size_t i = 0; i < backslashes; ++i) {
                if (!append_char(out, out_cap, &pos, '\\')) return false;
            }
            if (!append_char(out, out_cap, &pos, *p)) return false;
        }
    }

    if (!append_char(out, out_cap, &pos, '"')) return false;
    return true;
}

bool dm_quicklook_resolve_method(
    const DmSettings *settings,
    DmQuickLookMethod *out_method,
    char *out_exe_path,
    size_t exe_cap
) {
    if (!settings || !out_method || !out_exe_path || exe_cap == 0) {
        return false;
    }
    out_exe_path[0] = '\0';
    *out_method = DM_QL_METHOD_AUTO;

    if (!settings->quicklook_enabled) {
        return false;
    }

    bool has_bridge = settings->quicklook_bridge_path[0] != '\0';
    bool has_exe = settings->quicklook_exe_path[0] != '\0';

    if (settings->quicklook_method == DM_QL_METHOD_BRIDGE) {
        if (!has_bridge) return false;
        *out_method = DM_QL_METHOD_BRIDGE;
        dm_copy_str(out_exe_path, exe_cap, settings->quicklook_bridge_path);
        return true;
    }
    if (settings->quicklook_method == DM_QL_METHOD_EXE) {
        if (!has_exe) return false;
        *out_method = DM_QL_METHOD_EXE;
        dm_copy_str(out_exe_path, exe_cap, settings->quicklook_exe_path);
        return true;
    }

    /* Automatic: prefer the main QuickLook host so every installed format plugin
       gets the same generic path handoff. Bridge is a fallback for older installs. */
    if (has_exe) {
        *out_method = DM_QL_METHOD_EXE;
        dm_copy_str(out_exe_path, exe_cap, settings->quicklook_exe_path);
        return true;
    }
    if (has_bridge) {
        *out_method = DM_QL_METHOD_BRIDGE;
        dm_copy_str(out_exe_path, exe_cap, settings->quicklook_bridge_path);
        return true;
    }
    return false;
}

bool dm_quicklook_build_command_line(
    DmQuickLookMethod method,
    const char *exe_path,
    const char *target_file_path,
    char *out_cmdline,
    size_t out_cap
) {
    (void)method;
    if (!exe_path || !*exe_path || !target_file_path || !*target_file_path || !out_cmdline || out_cap < 16) {
        return false;
    }
    if (!dm_path_is_absolute(target_file_path)) {
        return false;
    }
    char qexe[DM_MAX_PATH * 2];
    char qtarget[DM_MAX_PATH * 2];
    if (!dm_quicklook_quote_arg(exe_path, qexe, sizeof(qexe)) ||
        !dm_quicklook_quote_arg(target_file_path, qtarget, sizeof(qtarget))) {
        return false;
    }
    int n = snprintf(out_cmdline, out_cap, "%s %s", qexe, qtarget);
    return n > 0 && (size_t)n < out_cap;
}

#ifdef _WIN32

static bool win_file_exists_utf8(const char *path) {
    if (!path || !*path) return false;
    wchar_t w[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, w, DM_MAX_PATH) <= 0) {
        return false;
    }
    DWORD attr = GetFileAttributesW(w);
    return (attr != INVALID_FILE_ATTRIBUTES) && ((attr & FILE_ATTRIBUTE_DIRECTORY) == 0);
}

static bool try_env_subpath(const wchar_t *env_var, const wchar_t *rel, char *out_utf8, size_t out_cap) {
    wchar_t base[DM_MAX_PATH];
    DWORD len = GetEnvironmentVariableW(env_var, base, DM_MAX_PATH);
    if (len == 0 || len >= DM_MAX_PATH) return false;
    wchar_t full[DM_MAX_PATH];
    _snwprintf(full, DM_MAX_PATH, L"%ls\\%ls", base, rel);
    full[DM_MAX_PATH - 1] = L'\0';
    DWORD attr = GetFileAttributesW(full);
    if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        WideCharToMultiByte(CP_UTF8, 0, full, -1, out_utf8, (int)out_cap, NULL, NULL);
        return out_utf8[0] != '\0';
    }
    return false;
}

static bool try_search_path(const wchar_t *name, char *out_utf8, size_t out_cap) {
    wchar_t found[DM_MAX_PATH];
    DWORD n = SearchPathW(NULL, name, NULL, DM_MAX_PATH, found, NULL);
    if (n > 0 && n < DM_MAX_PATH) {
        WideCharToMultiByte(CP_UTF8, 0, found, -1, out_utf8, (int)out_cap, NULL, NULL);
        return out_utf8[0] != '\0';
    }
    return false;
}

bool dm_quicklook_auto_detect(
    char *out_ql_exe,
    size_t ql_cap,
    char *out_bridge_exe,
    size_t bridge_cap
) {
    bool found_any = false;
    if (out_ql_exe && ql_cap > 0) {
        out_ql_exe[0] = '\0';
        if (try_env_subpath(L"LOCALAPPDATA", L"Programs\\QuickLook\\QuickLook.exe", out_ql_exe, ql_cap) ||
            try_env_subpath(L"ProgramFiles", L"QuickLook\\QuickLook.exe", out_ql_exe, ql_cap) ||
            try_env_subpath(L"ProgramFiles(x86)", L"QuickLook\\QuickLook.exe", out_ql_exe, ql_cap) ||
            try_search_path(L"QuickLook.exe", out_ql_exe, ql_cap)) {
            found_any = true;
        }
    }
    if (out_bridge_exe && bridge_cap > 0) {
        out_bridge_exe[0] = '\0';
        if (try_env_subpath(L"LOCALAPPDATA", L"Programs\\QuickLook\\QuickLook.Plugin\\QuickLook.Plugin.Bridge\\Bridge.exe", out_bridge_exe, bridge_cap) ||
            try_env_subpath(L"LOCALAPPDATA", L"Programs\\QuickLook\\Bridge.exe", out_bridge_exe, bridge_cap) ||
            try_env_subpath(L"ProgramFiles", L"QuickLook\\Bridge.exe", out_bridge_exe, bridge_cap) ||
            try_search_path(L"Bridge.exe", out_bridge_exe, bridge_cap)) {
            found_any = true;
        }
    }
    return found_any;
}

bool dm_quicklook_launch_file(
    const DmSettings *settings,
    const char *target_file_path,
    uint64_t now_tick_ms,
    uint64_t *in_out_last_launch_ms,
    char *out_status,
    size_t status_cap
) {
    if (!settings || !settings->quicklook_enabled) {
        if (out_status) dm_copy_str(out_status, status_cap, "QuickLook Spacebar handoff is disabled in Settings.");
        return false;
    }
    if (!target_file_path || !*target_file_path || !dm_path_is_absolute(target_file_path)) {
        if (out_status) dm_copy_str(out_status, status_cap, "Select a file with a valid full path to preview.");
        return false;
    }
    if (!win_file_exists_utf8(target_file_path)) {
        if (out_status) dm_copy_str(out_status, status_cap, "Selected file does not exist or is a folder.");
        return false;
    }

    DmQuickLookMethod method = DM_QL_METHOD_AUTO;
    char exe_path[DM_MAX_PATH];
    if (!dm_quicklook_resolve_method(settings, &method, exe_path, sizeof(exe_path))) {
        if (out_status) dm_copy_str(out_status, status_cap, "QuickLook is not configured. Open Settings > QuickLook Integration.");
        return false;
    }
    if (!win_file_exists_utf8(exe_path)) {
        if (out_status) snprintf(out_status, status_cap, "Configured QuickLook executable not found: %s", exe_path);
        return false;
    }

    uint64_t cooldown = (method == DM_QL_METHOD_BRIDGE) ? 180ULL : 350ULL;
    if (in_out_last_launch_ms && *in_out_last_launch_ms > 0 &&
        now_tick_ms >= *in_out_last_launch_ms &&
        (now_tick_ms - *in_out_last_launch_ms) < cooldown) {
        return false;
    }

    char cmdline_utf8[DM_MAX_PATH * 4];
    if (!dm_quicklook_build_command_line(method, exe_path, target_file_path, cmdline_utf8, sizeof(cmdline_utf8))) {
        if (out_status) dm_copy_str(out_status, status_cap, "Failed to quote QuickLook arguments.");
        return false;
    }

    wchar_t wexe[DM_MAX_PATH];
    wchar_t wcmd[DM_MAX_PATH * 4];
    if (MultiByteToWideChar(CP_UTF8, 0, exe_path, -1, wexe, DM_MAX_PATH) <= 0 ||
        MultiByteToWideChar(CP_UTF8, 0, cmdline_utf8, -1, wcmd, DM_MAX_PATH * 4) <= 0) {
        if (out_status) dm_copy_str(out_status, status_cap, "Failed to encode QuickLook Unicode arguments.");
        return false;
    }

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);

    if (!CreateProcessW(wexe, wcmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        DWORD err = GetLastError();
        if (out_status) snprintf(out_status, status_cap, "QuickLook launch failed (Win32 error %lu).", (unsigned long)err);
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    if (in_out_last_launch_ms) {
        *in_out_last_launch_ms = now_tick_ms;
    }
    if (out_status) {
        snprintf(out_status, status_cap, "Opened in QuickLook (%s)",
                 method == DM_QL_METHOD_BRIDGE ? "Bridge" : "QuickLook.exe");
    }
    return true;
}

#else

bool dm_quicklook_auto_detect(char *out_ql_exe, size_t ql_cap, char *out_bridge_exe, size_t bridge_cap) {
    if (out_ql_exe && ql_cap > 0) out_ql_exe[0] = '\0';
    if (out_bridge_exe && bridge_cap > 0) out_bridge_exe[0] = '\0';
    return false;
}

bool dm_quicklook_launch_file(
    const DmSettings *settings,
    const char *target_file_path,
    uint64_t now_tick_ms,
    uint64_t *in_out_last_launch_ms,
    char *out_status,
    size_t status_cap
) {
    (void)settings;
    (void)target_file_path;
    (void)now_tick_ms;
    (void)in_out_last_launch_ms;
    if (out_status) dm_copy_str(out_status, status_cap, "QuickLook process launch requires Windows.");
    return false;
}

#endif
