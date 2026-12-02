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

static const wchar_t *kThumbClsid = L"{A7E8B31C-5E4A-4B9D-9E6F-3C2A8D1F40B2}";
static const wchar_t *kThumbIid   = L"{E357FCCD-A995-4576-B01F-234630154E96}";
static const wchar_t *kThumbBackupRoot = L"Software\\DynamicMedia\\Backup3DHandlers";
static const wchar_t *kModelExts[] = { L".glb", L".gltf", L".fbx", L".obj" };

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

static bool read_reg_sz(HKEY root, const wchar_t *subkey, const wchar_t *value_name, wchar_t *out, DWORD out_chars) {
    if (!out || out_chars == 0) return false;
    out[0] = L'\0';
    HKEY hkey = NULL;
    if (RegOpenKeyExW(root, subkey, 0, KEY_READ, &hkey) != ERROR_SUCCESS) return false;
    DWORD type = 0;
    DWORD bytes = out_chars * (DWORD)sizeof(wchar_t);
    LONG rc = RegQueryValueExW(hkey, value_name, NULL, &type, (LPBYTE)out, &bytes);
    RegCloseKey(hkey);
    return (rc == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ));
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

bool dm_shell_is_3d_provider_registered(void) {
    wchar_t clsid_key[256];
    _snwprintf(clsid_key, 256, L"Software\\Classes\\CLSID\\%ls\\InprocServer32", kThumbClsid);
    wchar_t val[DM_MAX_PATH];
    return read_reg_sz(HKEY_CURRENT_USER, clsid_key, NULL, val, DM_MAX_PATH) && val[0] != L'\0';
}

bool dm_shell_register_3d_provider(const char *dll_path) {
    wchar_t wdll[DM_MAX_PATH] = L"";
    if (dll_path && *dll_path) {
        if (MultiByteToWideChar(CP_UTF8, 0, dll_path, -1, wdll, DM_MAX_PATH) <= 0) {
            return false;
        }
    } else {
        DWORD n = GetModuleFileNameW(NULL, wdll, DM_MAX_PATH);
        if (n == 0 || n >= DM_MAX_PATH) return false;
        wchar_t *sl = wcsrchr(wdll, L'\\');
        if (!sl) return false;
        wcscpy_s(sl + 1, DM_MAX_PATH - (size_t)(sl + 1 - wdll), L"DynamicMediaThumbProvider.dll");
    }

    if (GetFileAttributesW(wdll) == INVALID_FILE_ATTRIBUTES) {
        return false;
    }

    wchar_t clsid_root[256], inproc[256];
    _snwprintf(clsid_root, 256, L"Software\\Classes\\CLSID\\%ls", kThumbClsid);
    _snwprintf(inproc, 256, L"Software\\Classes\\CLSID\\%ls\\InprocServer32", kThumbClsid);

    bool ok =
        write_reg_sz(HKEY_CURRENT_USER, clsid_root, NULL, L"Dynamic Media 3D Thumbnail Provider") &&
        write_reg_sz(HKEY_CURRENT_USER, inproc, NULL, wdll) &&
        write_reg_sz(HKEY_CURRENT_USER, inproc, L"ThreadingModel", L"Apartment");
    if (!ok) return false;

    for (size_t i = 0; i < sizeof(kModelExts) / sizeof(kModelExts[0]); ++i) {
        wchar_t ext_shellex[256], prev_val[128];
        _snwprintf(ext_shellex, 256, L"Software\\Classes\\%ls\\ShellEx\\%ls", kModelExts[i], kThumbIid);
        if (read_reg_sz(HKEY_CURRENT_USER, ext_shellex, NULL, prev_val, 128) &&
            prev_val[0] && _wcsicmp(prev_val, kThumbClsid) != 0) {
            write_reg_sz(HKEY_CURRENT_USER, kThumbBackupRoot, kModelExts[i], prev_val);
        }
        if (!write_reg_sz(HKEY_CURRENT_USER, ext_shellex, NULL, kThumbClsid)) {
            ok = false;
        }
    }

    if (ok) {
        SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    }
    return ok;
}

bool dm_shell_unregister_3d_provider(void) {
    wchar_t clsid_root[256];
    _snwprintf(clsid_root, 256, L"Software\\Classes\\CLSID\\%ls", kThumbClsid);
    RegDeleteTreeW(HKEY_CURRENT_USER, clsid_root);

    for (size_t i = 0; i < sizeof(kModelExts) / sizeof(kModelExts[0]); ++i) {
        wchar_t ext_shellex[256], cur_val[128], prev_val[128];
        _snwprintf(ext_shellex, 256, L"Software\\Classes\\%ls\\ShellEx\\%ls", kModelExts[i], kThumbIid);
        if (read_reg_sz(HKEY_CURRENT_USER, ext_shellex, NULL, cur_val, 128) &&
            _wcsicmp(cur_val, kThumbClsid) == 0) {
            if (read_reg_sz(HKEY_CURRENT_USER, kThumbBackupRoot, kModelExts[i], prev_val, 128) && prev_val[0]) {
                write_reg_sz(HKEY_CURRENT_USER, ext_shellex, NULL, prev_val);
            } else {
                RegDeleteTreeW(HKEY_CURRENT_USER, ext_shellex);
            }
        }
    }
    RegDeleteTreeW(HKEY_CURRENT_USER, kThumbBackupRoot);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    return true;
}

#else

bool dm_shell_is_context_menu_installed(void) { return false; }
bool dm_shell_install_context_menu(const char *exe_path) { (void)exe_path; return false; }
bool dm_shell_uninstall_context_menu(void) { return false; }
bool dm_shell_is_3d_provider_registered(void) { return false; }
bool dm_shell_register_3d_provider(const char *dll_path) { (void)dll_path; return false; }
bool dm_shell_unregister_3d_provider(void) { return false; }

#endif
