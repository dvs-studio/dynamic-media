#include "dm_shell.h"
#include "dm_paths.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>

static const wchar_t *kRegDirShell = L"Software\\Classes\\Directory\\shell\\DynamicMediaBookmark";
static const wchar_t *kRegDirCmd = L"Software\\Classes\\Directory\\shell\\DynamicMediaBookmark\\command";
static const wchar_t *kRegBgShell = L"Software\\Classes\\Directory\\Background\\shell\\DynamicMediaBookmark";
static const wchar_t *kRegBgCmd = L"Software\\Classes\\Directory\\Background\\shell\\DynamicMediaBookmark\\command";

static bool write_reg_sz(HKEY root, const wchar_t *subkey, const wchar_t *value_name, const wchar_t *data) {
    HKEY hkey = NULL;
    LONG rc = RegCreateKeyExW(
        root,
        subkey,
        0,
        NULL,
        REG_OPTION_NON_VOLATILE,
        KEY_WRITE,
        NULL,
        &hkey,
        NULL
    );
    if (rc != ERROR_SUCCESS) {
        return false;
    }
    DWORD bytes = (DWORD)((wcslen(data) + 1) * sizeof(wchar_t));
    rc = RegSetValueExW(hkey, value_name, 0, REG_SZ, (const BYTE *)data, bytes);
    RegCloseKey(hkey);
    return rc == ERROR_SUCCESS;
}

bool dm_shell_is_context_menu_installed(void) {
    HKEY hkey = NULL;
    LONG rc = RegOpenKeyExW(HKEY_CURRENT_USER, kRegDirCmd, 0, KEY_READ, &hkey);
    if (rc == ERROR_SUCCESS) {
        RegCloseKey(hkey);
        return true;
    }
    return false;
}

bool dm_shell_install_context_menu(const char *exe_path) {
    wchar_t wexe[DM_MAX_PATH];
    if (exe_path && *exe_path) {
        if (MultiByteToWideChar(CP_UTF8, 0, exe_path, -1, wexe, DM_MAX_PATH) <= 0) {
            return false;
        }
    } else {
        DWORD n = GetModuleFileNameW(NULL, wexe, DM_MAX_PATH);
        if (n == 0 || n >= DM_MAX_PATH) {
            return false;
        }
    }

    wchar_t icon_val[DM_MAX_PATH + 8];
    _snwprintf(icon_val, DM_MAX_PATH + 8, L"\"%ls\",0", wexe);

    wchar_t dir_cmd[DM_MAX_PATH + 64];
    _snwprintf(dir_cmd, DM_MAX_PATH + 64, L"\"%ls\" --bookmark \"%%1\"", wexe);

    wchar_t bg_cmd[DM_MAX_PATH + 64];
    _snwprintf(bg_cmd, DM_MAX_PATH + 64, L"\"%ls\" --bookmark \"%%V\"", wexe);

    const wchar_t *label = L"Bookmark in Dynamic Media";

    bool ok =
        write_reg_sz(HKEY_CURRENT_USER, kRegDirShell, NULL, label) &&
        write_reg_sz(HKEY_CURRENT_USER, kRegDirShell, L"Icon", icon_val) &&
        write_reg_sz(HKEY_CURRENT_USER, kRegDirCmd, NULL, dir_cmd) &&
        write_reg_sz(HKEY_CURRENT_USER, kRegBgShell, NULL, label) &&
        write_reg_sz(HKEY_CURRENT_USER, kRegBgShell, L"Icon", icon_val) &&
        write_reg_sz(HKEY_CURRENT_USER, kRegBgCmd, NULL, bg_cmd);

    if (ok) {
        SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    }
    return ok;
}

bool dm_shell_uninstall_context_menu(void) {
    LONG rc1 = RegDeleteTreeW(HKEY_CURRENT_USER, kRegDirShell);
    LONG rc2 = RegDeleteTreeW(HKEY_CURRENT_USER, kRegBgShell);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    return (rc1 == ERROR_SUCCESS || rc1 == ERROR_FILE_NOT_FOUND) &&
           (rc2 == ERROR_SUCCESS || rc2 == ERROR_FILE_NOT_FOUND);
}

#else

bool dm_shell_is_context_menu_installed(void) {
    return false;
}

bool dm_shell_install_context_menu(const char *exe_path) {
    (void)exe_path;
    return false;
}

bool dm_shell_uninstall_context_menu(void) {
    return false;
}

#endif
