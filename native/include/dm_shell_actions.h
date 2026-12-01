#ifndef DM_SHELL_ACTIONS_H
#define DM_SHELL_ACTIONS_H

#include "dm_types.h"

bool dm_shell_is_cache_internal_path(const char *utf8_path);

bool dm_shell_reveal_path_in_explorer(
    const char *utf8_path,
    char *out_status,
    size_t status_cap);

#ifdef _WIN32
#include <windows.h>
bool dm_shell_reveal_wide_in_explorer(
    const wchar_t *wpath,
    char *out_status,
    size_t status_cap);
#endif

#endif /* DM_SHELL_ACTIONS_H */
