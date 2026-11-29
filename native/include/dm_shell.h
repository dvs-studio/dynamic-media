#ifndef DM_SHELL_H
#define DM_SHELL_H

#include "dm_types.h"

bool dm_shell_is_context_menu_installed(void);
bool dm_shell_install_context_menu(const char *exe_path);
bool dm_shell_uninstall_context_menu(void);

#endif /* DM_SHELL_H */
