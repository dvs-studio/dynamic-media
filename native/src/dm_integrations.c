#include "dm_integrations.h"
#include "dm_paths.h"
#include "dm_quicklook.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif

static bool is_drive_root_path(const char *norm) {
    if (!norm) return false;
    size_t len = strlen(norm);
    return len == 3 && isalpha((unsigned char)norm[0]) && norm[1] == ':' &&
           (norm[2] == '\\' || norm[2] == '/');
}

bool dm_browse_build_args(const char *target_path, char *out_args, size_t out_cap) {
    if (!target_path || !*target_path || !out_args || out_cap < 16) {
        return false;
    }
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(target_path, norm, sizeof(norm)) || !dm_path_is_absolute(norm)) {
        return false;
    }
    char quoted[DM_MAX_PATH * 2];
    if (!dm_quicklook_quote_arg(norm, quoted, sizeof(quoted))) {
        return false;
    }
    int n = is_drive_root_path(norm)
        ? snprintf(out_args, out_cap, "%s", quoted)
        : snprintf(out_args, out_cap, "/select,%s", quoted);
    return n > 0 && (size_t)n < out_cap;
}

static bool parse_seq_filename(
    const char *file_name,
    char *out_stem,
    size_t stem_cap,
    char *out_ext,
    size_t ext_cap,
    int32_t *out_frame_num,
    int *out_digit_width
) {
    if (!file_name || !*file_name || !out_stem || !out_ext || !out_frame_num || !out_digit_width) {
        return false;
    }
    const char *dot = strrchr(file_name, '.');
    if (!dot || dot == file_name || dot[1] == '\0') {
        return false;
    }
    dm_copy_str(out_ext, ext_cap, dot);

    const char *p = dot;
    while (p > file_name && isdigit((unsigned char)p[-1])) {
        --p;
    }
    int width = (int)(dot - p);
    if (width <= 0 || width > 9) {
        return false;
    }

    char num_buf[16];
    memcpy(num_buf, p, (size_t)width);
    num_buf[width] = '\0';
    char *end = NULL;
    long val = strtol(num_buf, &end, 10);
    if (!end || *end != '\0' || val < 0 || val > 100000000L) {
        return false;
    }

    size_t stem_len = (size_t)(p - file_name);
    if (stem_len >= stem_cap) {
        stem_len = stem_cap - 1;
    }
    if (stem_len > 0) {
        memcpy(out_stem, file_name, stem_len);
    }
    out_stem[stem_len] = '\0';
    *out_frame_num = (int32_t)val;
    *out_digit_width = width;
    return true;
}

bool dm_djv_detect_image_sequence(
    const DmMediaEntry *entries,
    size_t count,
    size_t selected_idx,
    DmImageSequenceInfo *out_info
) {
    if (!out_info) {
        return false;
    }
    memset(out_info, 0, sizeof(*out_info));
    if (!entries || selected_idx >= count) {
        return false;
    }

    const DmMediaEntry *sel = &entries[selected_idx];
    if (!dm_is_still_image_kind(sel->kind)) {
        return false;
    }
    dm_copy_str(out_info->first_file_path, sizeof(out_info->first_file_path), sel->file_path);
    dm_copy_str(out_info->pattern_path, sizeof(out_info->pattern_path), sel->file_path);
    out_info->frame_count = 1;

    char sel_parent[DM_MAX_PATH];
    if (!dm_path_parent(sel->file_path, sel_parent, sizeof(sel_parent))) {
        sel_parent[0] = '\0';
    }

    char stem[DM_MAX_NAME];
    char ext[32];
    int32_t sel_num = 0;
    int digit_width = 0;
    if (!parse_seq_filename(sel->file_name, stem, sizeof(stem), ext, sizeof(ext), &sel_num, &digit_width)) {
        return false;
    }

    int32_t min_frame = sel_num;
    int32_t max_frame = sel_num;
    size_t matched = 0;
    char min_file[DM_MAX_PATH];
    dm_copy_str(min_file, sizeof(min_file), sel->file_path);

    for (size_t i = 0; i < count; ++i) {
        const DmMediaEntry *cand = &entries[i];
        if (!dm_is_still_image_kind(cand->kind)) {
            continue;
        }
        char cand_parent[DM_MAX_PATH];
        if (!dm_path_parent(cand->file_path, cand_parent, sizeof(cand_parent))) {
            cand_parent[0] = '\0';
        }
#ifdef _WIN32
        if (dm_strcasecmp_ascii(sel_parent, cand_parent) != 0) {
            continue;
        }
#else
        if (strcmp(sel_parent, cand_parent) != 0) {
            continue;
        }
#endif
        char cstem[DM_MAX_NAME];
        char cext[32];
        int32_t cnum = 0;
        int cwidth = 0;
        if (!parse_seq_filename(cand->file_name, cstem, sizeof(cstem), cext, sizeof(cext), &cnum, &cwidth)) {
            continue;
        }
        if (cwidth != digit_width) continue;
        if (dm_strcasecmp_ascii(ext, cext) != 0) continue;
#ifdef _WIN32
        if (dm_strcasecmp_ascii(stem, cstem) != 0) continue;
#else
        if (strcmp(stem, cstem) != 0) continue;
#endif
        ++matched;
        if (cnum < min_frame) {
            min_frame = cnum;
            dm_copy_str(min_file, sizeof(min_file), cand->file_path);
        }
        if (cnum > max_frame) {
            max_frame = cnum;
        }
    }

    if (matched >= 2) {
        out_info->is_sequence = true;
        out_info->frame_count = matched;
        out_info->first_frame = min_frame;
        out_info->last_frame = max_frame;
        dm_copy_str(out_info->first_file_path, sizeof(out_info->first_file_path), min_file);
        int w = (digit_width >= 1 && digit_width <= 9) ? digit_width : 1;
        long lo = (min_frame >= 0) ? (long)min_frame : 0L;
        long hi = (max_frame >= 0) ? (long)max_frame : 0L;
        char min_buf[32];
        char max_buf[32];
        snprintf(min_buf, sizeof(min_buf), "%0*ld", w, lo);
        snprintf(max_buf, sizeof(max_buf), "%0*ld", w, hi);
        char pat_name[DM_MAX_NAME * 2 + 64];
        snprintf(pat_name, sizeof(pat_name), "%s[%s-%s]%s", stem, min_buf, max_buf, ext);
        if (sel_parent[0]) {
            dm_path_join(sel_parent, pat_name, out_info->pattern_path, sizeof(out_info->pattern_path));
        } else {
            dm_copy_str(out_info->pattern_path, sizeof(out_info->pattern_path), pat_name);
        }
        return true;
    }

    return false;
}

bool dm_djv_build_command_line(
    const char *exe_path,
    const char *target_path,
    char *out_cmdline,
    size_t out_cap
) {
    if (!exe_path || !*exe_path || !target_path || !*target_path || !out_cmdline || out_cap < 16) {
        return false;
    }
    if (!dm_path_is_absolute(target_path)) {
        return false;
    }
    char qexe[DM_MAX_PATH * 2];
    char qtarget[DM_MAX_PATH * 2];
    if (!dm_quicklook_quote_arg(exe_path, qexe, sizeof(qexe)) ||
        !dm_quicklook_quote_arg(target_path, qtarget, sizeof(qtarget))) {
        return false;
    }
    int n = snprintf(out_cmdline, out_cap, "%s %s", qexe, qtarget);
    return n > 0 && (size_t)n < out_cap;
}

bool dm_djv_build_sequence_command_line(
    const char *exe_path,
    const char *target_path,
    int32_t fps,
    char *out_cmdline,
    size_t out_cap
) {
    if (!exe_path || !*exe_path || !target_path || !*target_path || !out_cmdline || out_cap < 16) {
        return false;
    }
    if (!dm_path_is_absolute(target_path)) {
        return false;
    }
    char qexe[DM_MAX_PATH * 2];
    char qtarget[DM_MAX_PATH * 2];
    if (!dm_quicklook_quote_arg(exe_path, qexe, sizeof(qexe)) ||
        !dm_quicklook_quote_arg(target_path, qtarget, sizeof(qtarget))) {
        return false;
    }
    if (fps < 1 || fps > 120) fps = 24;
    int n = snprintf(out_cmdline, out_cap, "%s %s -speed %d", qexe, qtarget, (int)fps);
    return n > 0 && (size_t)n < out_cap;
}

bool dm_everything_build_command_line(
    const char *exe_path,
    const char *folder_path,
    const char *search_query,
    char *out_cmdline,
    size_t out_cap
) {
    if (!exe_path || !*exe_path || !out_cmdline || out_cap < 16) {
        return false;
    }
    char qexe[DM_MAX_PATH * 2];
    if (!dm_quicklook_quote_arg(exe_path, qexe, sizeof(qexe))) {
        return false;
    }

    bool has_folder = (folder_path && *folder_path);
    bool has_query = (search_query && *search_query);
    if (has_folder && !dm_path_is_absolute(folder_path)) {
        return false;
    }

    char qfolder[DM_MAX_PATH * 2];
    char qquery[DM_MAX_NAME * 2];
    if (has_folder && has_query) {
        if (!dm_quicklook_quote_arg(folder_path, qfolder, sizeof(qfolder)) ||
            !dm_quicklook_quote_arg(search_query, qquery, sizeof(qquery))) {
            return false;
        }
        int n = snprintf(out_cmdline, out_cap, "%s -path %s -search %s", qexe, qfolder, qquery);
        return n > 0 && (size_t)n < out_cap;
    }
    if (has_folder) {
        if (!dm_quicklook_quote_arg(folder_path, qfolder, sizeof(qfolder))) {
            return false;
        }
        int n = snprintf(out_cmdline, out_cap, "%s -path %s", qexe, qfolder);
        return n > 0 && (size_t)n < out_cap;
    }
    if (has_query) {
        if (!dm_quicklook_quote_arg(search_query, qquery, sizeof(qquery))) {
            return false;
        }
        int n = snprintf(out_cmdline, out_cap, "%s -search %s", qexe, qquery);
        return n > 0 && (size_t)n < out_cap;
    }
    int n = snprintf(out_cmdline, out_cap, "%s", qexe);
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

bool dm_browse_open_location(const char *target_path, char *out_status, size_t status_cap) {
    char args_utf8[DM_MAX_PATH * 2];
    if (!dm_browse_build_args(target_path, args_utf8, sizeof(args_utf8))) {
        if (out_status) dm_copy_str(out_status, status_cap, "Select an item with a valid full path.");
        return false;
    }
    wchar_t wargs[DM_MAX_PATH * 2];
    if (MultiByteToWideChar(CP_UTF8, 0, args_utf8, -1, wargs, DM_MAX_PATH * 2) <= 0) {
        if (out_status) dm_copy_str(out_status, status_cap, "Failed to encode Explorer arguments.");
        return false;
    }
    HINSTANCE res = ShellExecuteW(NULL, L"open", L"explorer.exe", wargs, NULL, SW_SHOWNORMAL);
    if ((INT_PTR)res <= 32) {
        if (out_status) snprintf(out_status, status_cap, "Could not open Explorer (code %ld).", (long)(INT_PTR)res);
        return false;
    }
    if (out_status) dm_copy_str(out_status, status_cap, "Opened location in Windows Explorer.");
    return true;
}

bool dm_djv_auto_detect(char *out_exe, size_t out_cap) {
    if (!out_exe || out_cap == 0) return false;
    out_exe[0] = '\0';
    return try_env_subpath(L"ProgramFiles", L"DJV2\\bin\\djv.exe", out_exe, out_cap) ||
           try_env_subpath(L"ProgramFiles", L"DJV\\bin\\djv.exe", out_exe, out_cap) ||
           try_env_subpath(L"ProgramFiles(x86)", L"DJV2\\bin\\djv.exe", out_exe, out_cap) ||
           try_env_subpath(L"LOCALAPPDATA", L"Programs\\DJV2\\bin\\djv.exe", out_exe, out_cap) ||
           try_search_path(L"djv.exe", out_exe, out_cap) ||
           try_search_path(L"djv_view.exe", out_exe, out_cap);
}

bool dm_djv_launch(const DmSettings *settings, const char *target_path, char *out_status, size_t status_cap) {
    char exe_path[DM_MAX_PATH];
    exe_path[0] = '\0';
    if (settings && settings->djv_exe_path[0]) {
        dm_copy_str(exe_path, sizeof(exe_path), settings->djv_exe_path);
    } else {
        dm_djv_auto_detect(exe_path, sizeof(exe_path));
    }
    if (!exe_path[0]) {
        if (out_status) dm_copy_str(out_status, status_cap, "DJV is not installed or configured (Settings > QuickLook & Tools).");
        return false;
    }
    if (!win_file_exists_utf8(exe_path)) {
        if (out_status) snprintf(out_status, status_cap, "Configured DJV executable not found: %s", exe_path);
        return false;
    }
    char cmd_utf8[DM_MAX_PATH * 4];
    if (!dm_djv_build_command_line(exe_path, target_path, cmd_utf8, sizeof(cmd_utf8))) {
        if (out_status) dm_copy_str(out_status, status_cap, "Failed to quote DJV target path.");
        return false;
    }
    wchar_t wexe[DM_MAX_PATH];
    wchar_t wcmd[DM_MAX_PATH * 4];
    if (MultiByteToWideChar(CP_UTF8, 0, exe_path, -1, wexe, DM_MAX_PATH) <= 0 ||
        MultiByteToWideChar(CP_UTF8, 0, cmd_utf8, -1, wcmd, DM_MAX_PATH * 4) <= 0) {
        return false;
    }
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    if (!CreateProcessW(wexe, wcmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        if (out_status) snprintf(out_status, status_cap, "Failed to launch DJV (error %lu).", (unsigned long)GetLastError());
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    if (out_status) dm_copy_str(out_status, status_cap, "Opened in DJV.");
    return true;
}

bool dm_djv_launch_sequence(
    const DmSettings *settings,
    const char *target_path,
    int32_t fps,
    char *out_status,
    size_t status_cap
) {
    char exe_path[DM_MAX_PATH];
    exe_path[0] = '\0';
    if (settings && settings->djv_exe_path[0]) {
        dm_copy_str(exe_path, sizeof(exe_path), settings->djv_exe_path);
    } else {
        dm_djv_auto_detect(exe_path, sizeof(exe_path));
    }
    if (!exe_path[0]) {
        if (out_status) dm_copy_str(out_status, status_cap, "DJV is not installed or configured (Settings > QuickLook & Tools).");
        return false;
    }
    if (!win_file_exists_utf8(exe_path)) {
        if (out_status) snprintf(out_status, status_cap, "Configured DJV executable not found: %s", exe_path);
        return false;
    }
    char cmd_utf8[DM_MAX_PATH * 4];
    if (!dm_djv_build_sequence_command_line(exe_path, target_path, fps, cmd_utf8, sizeof(cmd_utf8))) {
        if (out_status) dm_copy_str(out_status, status_cap, "Failed to quote DJV sequence path.");
        return false;
    }
    wchar_t wexe[DM_MAX_PATH];
    wchar_t wcmd[DM_MAX_PATH * 4];
    if (MultiByteToWideChar(CP_UTF8, 0, exe_path, -1, wexe, DM_MAX_PATH) <= 0 ||
        MultiByteToWideChar(CP_UTF8, 0, cmd_utf8, -1, wcmd, DM_MAX_PATH * 4) <= 0) {
        return false;
    }
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    if (!CreateProcessW(wexe, wcmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        if (out_status) snprintf(out_status, status_cap, "Failed to launch DJV sequence (error %lu).", (unsigned long)GetLastError());
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    if (out_status) dm_copy_str(out_status, status_cap, "Opened image sequence in DJV.");
    return true;
}

bool dm_everything_auto_detect(char *out_exe, size_t out_cap) {
    if (!out_exe || out_cap == 0) return false;
    out_exe[0] = '\0';
    return try_env_subpath(L"ProgramFiles", L"Everything\\Everything.exe", out_exe, out_cap) ||
           try_env_subpath(L"ProgramFiles(x86)", L"Everything\\Everything.exe", out_exe, out_cap) ||
           try_env_subpath(L"LOCALAPPDATA", L"Programs\\Everything\\Everything.exe", out_exe, out_cap) ||
           try_search_path(L"Everything.exe", out_exe, out_cap);
}

bool dm_everything_launch(
    const DmSettings *settings,
    const char *folder_path,
    const char *search_query,
    char *out_status,
    size_t status_cap
) {
    char exe_path[DM_MAX_PATH];
    exe_path[0] = '\0';
    if (settings && settings->everything_exe_path[0]) {
        dm_copy_str(exe_path, sizeof(exe_path), settings->everything_exe_path);
    } else {
        dm_everything_auto_detect(exe_path, sizeof(exe_path));
    }
    if (!exe_path[0]) {
        if (out_status) dm_copy_str(out_status, status_cap, "Everything Search is not installed or configured (Settings > QuickLook & Tools).");
        return false;
    }
    if (!win_file_exists_utf8(exe_path)) {
        if (out_status) snprintf(out_status, status_cap, "Configured Everything.exe not found: %s", exe_path);
        return false;
    }
    char cmd_utf8[DM_MAX_PATH * 4];
    if (!dm_everything_build_command_line(exe_path, folder_path, search_query, cmd_utf8, sizeof(cmd_utf8))) {
        if (out_status) dm_copy_str(out_status, status_cap, "Failed to quote Everything arguments.");
        return false;
    }
    wchar_t wexe[DM_MAX_PATH];
    wchar_t wcmd[DM_MAX_PATH * 4];
    if (MultiByteToWideChar(CP_UTF8, 0, exe_path, -1, wexe, DM_MAX_PATH) <= 0 ||
        MultiByteToWideChar(CP_UTF8, 0, cmd_utf8, -1, wcmd, DM_MAX_PATH * 4) <= 0) {
        return false;
    }
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    if (!CreateProcessW(wexe, wcmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        if (out_status) snprintf(out_status, status_cap, "Failed to launch Everything (error %lu).", (unsigned long)GetLastError());
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    if (out_status) dm_copy_str(out_status, status_cap, "Opened Everything Search.");
    return true;
}

#else

bool dm_browse_open_location(const char *target_path, char *out_status, size_t status_cap) {
    (void)target_path;
    if (out_status) dm_copy_str(out_status, status_cap, "Browse Location requires Windows Explorer.");
    return false;
}

bool dm_djv_auto_detect(char *out_exe, size_t out_cap) {
    if (out_exe && out_cap > 0) out_exe[0] = '\0';
    return false;
}

bool dm_djv_launch(const DmSettings *settings, const char *target_path, char *out_status, size_t status_cap) {
    (void)settings; (void)target_path;
    if (out_status) dm_copy_str(out_status, status_cap, "DJV process launch requires Windows.");
    return false;
}

bool dm_djv_launch_sequence(const DmSettings *settings, const char *target_path, int32_t fps, char *out_status, size_t status_cap) {
    (void)settings; (void)target_path; (void)fps;
    if (out_status) dm_copy_str(out_status, status_cap, "DJV sequence launch requires Windows.");
    return false;
}

bool dm_everything_auto_detect(char *out_exe, size_t out_cap) {
    if (out_exe && out_cap > 0) out_exe[0] = '\0';
    return false;
}

bool dm_everything_launch(const DmSettings *settings, const char *folder_path, const char *search_query, char *out_status, size_t status_cap) {
    (void)settings; (void)folder_path; (void)search_query;
    if (out_status) dm_copy_str(out_status, status_cap, "Everything Search launch requires Windows.");
    return false;
}

#endif
