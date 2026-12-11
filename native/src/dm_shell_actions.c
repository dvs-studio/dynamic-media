#ifndef COBJMACROS
#define COBJMACROS
#endif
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
#include <shobjidl.h>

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


#ifdef _WIN32

static IContextMenu2 *g_active_context_menu2;
static IContextMenu3 *g_active_context_menu3;

bool dm_shell_open_path_default(const char *utf8_path, char *out_status, size_t status_cap) {
    if (out_status && status_cap) out_status[0] = '\0';
    if (!utf8_path || !utf8_path[0] || dm_shell_is_cache_internal_path(utf8_path)) {
        if (out_status && status_cap) snprintf(out_status, status_cap, "Select a valid file or folder to open.");
        return false;
    }
    wchar_t wpath[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, utf8_path, -1, wpath, DM_MAX_PATH) <= 0) {
        if (out_status && status_cap) snprintf(out_status, status_cap, "Selected path has invalid UTF-8 encoding.");
        return false;
    }
    DWORD attrs = GetFileAttributesW(wpath);
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        if (out_status && status_cap) snprintf(out_status, status_cap, "Selected item no longer exists.");
        return false;
    }
    HINSTANCE result = ShellExecuteW(NULL, L"open", wpath, NULL, NULL, SW_SHOWNORMAL);
    bool ok = (INT_PTR)result > 32;
    if (out_status && status_cap) {
        snprintf(out_status, status_cap, "%s",
                 ok ? "Opened with the Windows default file association."
                    : "Windows could not open this item with its default association.");
    }
    return ok;
}

bool dm_shell_open_with_dialog(HWND owner, const char *utf8_path, char *out_status, size_t status_cap) {
    if (out_status && status_cap) out_status[0] = '\0';
    if (!utf8_path || !utf8_path[0] || dm_shell_is_cache_internal_path(utf8_path)) {
        if (out_status && status_cap) snprintf(out_status, status_cap, "Select a valid file before choosing Open with.");
        return false;
    }
    wchar_t wpath[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, utf8_path, -1, wpath, DM_MAX_PATH) <= 0) {
        if (out_status && status_cap) snprintf(out_status, status_cap, "Selected path has invalid UTF-8 encoding.");
        return false;
    }
    DWORD attrs = GetFileAttributesW(wpath);
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        if (out_status && status_cap) snprintf(out_status, status_cap, "Open with is available for an existing file.");
        return false;
    }

    OPENASINFO info;
    memset(&info, 0, sizeof(info));
    info.pcszFile = wpath;
    info.oaifInFlags = OAIF_EXEC;
    HRESULT hr = SHOpenWithDialog(owner, &info);
    bool ok = SUCCEEDED(hr);
    if (out_status && status_cap) {
        snprintf(out_status, status_cap, "%s",
                 ok ? "Windows Open with dialog completed."
                    : "Windows Open with dialog could not be opened.");
    }
    return ok;
}

bool dm_shell_context_menu_handle_message(UINT msg, WPARAM wparam, LPARAM lparam, LRESULT *out_result) {
    if (!g_active_context_menu2 && !g_active_context_menu3) return false;
    HRESULT hr = E_NOTIMPL;
    LRESULT result = 0;
    if (g_active_context_menu3) {
        hr = IContextMenu3_HandleMenuMsg2(g_active_context_menu3, msg, wparam, lparam, &result);
    }
    if (FAILED(hr) && g_active_context_menu2) {
        hr = IContextMenu2_HandleMenuMsg(g_active_context_menu2, msg, wparam, lparam);
        result = 0;
    }
    if (SUCCEEDED(hr)) {
        if (out_result) *out_result = result;
        return true;
    }
    return false;
}

bool dm_shell_show_native_context_menu(
    HWND owner,
    const char *utf8_path,
    POINT screen_point,
    HMENU app_submenu,
    UINT *out_command,
    char *out_status,
    size_t status_cap
) {
    if (out_command) *out_command = 0;
    if (out_status && status_cap) out_status[0] = '\0';
    if (!owner || !utf8_path || !utf8_path[0] || dm_shell_is_cache_internal_path(utf8_path)) {
        if (out_status && status_cap) snprintf(out_status, status_cap, "No eligible file-system item is selected.");
        return false;
    }

    wchar_t wpath[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, utf8_path, -1, wpath, DM_MAX_PATH) <= 0) {
        if (out_status && status_cap) snprintf(out_status, status_cap, "Selected path has invalid UTF-8 encoding.");
        return false;
    }
    DWORD attrs = GetFileAttributesW(wpath);
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        if (out_status && status_cap) snprintf(out_status, status_cap, "Selected item no longer exists.");
        return false;
    }

    PIDLIST_ABSOLUTE pidl = NULL;
    SFGAOF sfgao = 0;
    HRESULT hr = SHParseDisplayName(wpath, NULL, &pidl, 0, &sfgao);
    if (FAILED(hr) || !pidl) {
        if (out_status && status_cap) snprintf(out_status, status_cap, "Windows could not resolve the selected shell item.");
        return false;
    }

    IShellFolder *parent = NULL;
    PCUITEMID_CHILD child = NULL;
    hr = SHBindToParent(pidl, &IID_IShellFolder, (void **)&parent, &child);
    if (FAILED(hr) || !parent || !child) {
        if (parent) IShellFolder_Release(parent);
        ILFree(pidl);
        if (out_status && status_cap) snprintf(out_status, status_cap, "Windows could not bind the selected shell item.");
        return false;
    }

    IContextMenu *context_menu = NULL;
    hr = IShellFolder_GetUIObjectOf(parent, owner, 1, &child, &IID_IContextMenu, NULL, (void **)&context_menu);
    IShellFolder_Release(parent);
    ILFree(pidl);
    if (FAILED(hr) || !context_menu) {
        if (out_status && status_cap) snprintf(out_status, status_cap, "The selected item has no Windows Shell context menu.");
        return false;
    }

    HMENU root = CreatePopupMenu();
    if (!root) {
        IContextMenu_Release(context_menu);
        return false;
    }
    const UINT shell_first = 1;
    const UINT shell_last = 4999;
    hr = IContextMenu_QueryContextMenu(context_menu, root, 0, shell_first, shell_last, CMF_NORMAL | CMF_EXTENDEDVERBS);
    if (FAILED(hr)) {
        DestroyMenu(root);
        IContextMenu_Release(context_menu);
        if (out_status && status_cap) snprintf(out_status, status_cap, "Windows could not build the native context menu.");
        return false;
    }

    if (app_submenu) {
        AppendMenuW(root, MF_SEPARATOR, 0, NULL);
        AppendMenuW(root, MF_POPUP, (UINT_PTR)app_submenu, L"Dynamic Media");
    }

    IContextMenu2 *context_menu2 = NULL;
    IContextMenu3 *context_menu3 = NULL;
    (void)IUnknown_QueryInterface((IUnknown *)context_menu, &IID_IContextMenu2, (void **)&context_menu2);
    (void)IUnknown_QueryInterface((IUnknown *)context_menu, &IID_IContextMenu3, (void **)&context_menu3);
    g_active_context_menu2 = context_menu2;
    g_active_context_menu3 = context_menu3;

    SetForegroundWindow(owner);
    UINT selected = TrackPopupMenuEx(
        root,
        TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD,
        screen_point.x,
        screen_point.y,
        owner,
        NULL
    );
    PostMessageW(owner, WM_NULL, 0, 0);

    g_active_context_menu3 = NULL;
    g_active_context_menu2 = NULL;
    if (context_menu3) IContextMenu3_Release(context_menu3);
    if (context_menu2) IContextMenu2_Release(context_menu2);

    bool ok = true;
    if (selected >= shell_first && selected <= shell_last) {
        CMINVOKECOMMANDINFOEX invoke;
        memset(&invoke, 0, sizeof(invoke));
        invoke.cbSize = sizeof(invoke);
        invoke.fMask = CMIC_MASK_UNICODE | CMIC_MASK_PTINVOKE;
        invoke.hwnd = owner;
        invoke.lpVerb = MAKEINTRESOURCEA(selected - shell_first);
        invoke.lpVerbW = MAKEINTRESOURCEW(selected - shell_first);
        invoke.nShow = SW_SHOWNORMAL;
        invoke.ptInvoke = screen_point;
        HRESULT invoke_hr = IContextMenu_InvokeCommand(context_menu, (LPCMINVOKECOMMANDINFO)&invoke);
        ok = SUCCEEDED(invoke_hr);
        if (!ok && out_status && status_cap) snprintf(out_status, status_cap, "Windows Shell could not execute the selected context command.");
    } else if (selected != 0 && out_command) {
        *out_command = selected;
    }

    DestroyMenu(root); /* Also destroys the attached Dynamic Media submenu. */
    IContextMenu_Release(context_menu);
    if (out_status && status_cap && !out_status[0]) {
        snprintf(out_status, status_cap, "%s", selected ? "Windows context-menu command completed." : "Context menu dismissed.");
    }
    return ok;
}

#else

bool dm_shell_open_path_default(const char *utf8_path, char *out_status, size_t status_cap) {
    (void)utf8_path;
    if (out_status && status_cap) snprintf(out_status, status_cap, "Default application opening is available on Windows.");
    return false;
}

#endif
