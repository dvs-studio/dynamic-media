#ifndef DM_SHELL_ACTIONS_H
#define DM_SHELL_ACTIONS_H

#include "dm_types.h"

bool dm_shell_is_cache_internal_path(const char *utf8_path);

bool dm_shell_reveal_path_in_explorer(
    const char *utf8_path,
    char *out_status,
    size_t status_cap);

bool dm_shell_open_path_default(
    const char *utf8_path,
    char *out_status,
    size_t status_cap);

#ifdef _WIN32
#include <windows.h>

bool dm_shell_reveal_wide_in_explorer(
    const wchar_t *wpath,
    char *out_status,
    size_t status_cap);

bool dm_shell_open_with_dialog(
    HWND owner,
    const char *utf8_path,
    char *out_status,
    size_t status_cap);

/* Native Windows context menu, composed with Dynamic Media's own submenu. */
bool dm_shell_show_native_context_menu(
    HWND owner,
    const char *utf8_path,
    POINT screen_point,
    HMENU app_submenu,
    UINT *out_command,
    char *out_status,
    size_t status_cap);

/* Forward menu messages while the native IContextMenu is active. */
bool dm_shell_context_menu_handle_message(
    UINT msg,
    WPARAM wparam,
    LPARAM lparam,
    LRESULT *out_result);
#endif

#endif /* DM_SHELL_ACTIONS_H */
