#ifndef DM_SHELL_H
#define DM_SHELL_H

#include "dm_types.h"

bool dm_shell_is_context_menu_installed(void);
bool dm_shell_install_context_menu(const char *exe_path);
bool dm_shell_uninstall_context_menu(void);

bool dm_shell_is_3d_provider_registered(void);
bool dm_shell_register_3d_provider(const char *dll_path);
bool dm_shell_unregister_3d_provider(void);

#endif /* DM_SHELL_H */
