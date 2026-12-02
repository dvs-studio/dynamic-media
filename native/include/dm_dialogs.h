#ifndef DM_DIALOGS_H
#define DM_DIALOGS_H

#include "dm_db.h"
#include "dm_settings.h"
#include "dm_types.h"

#ifdef _WIN32
#include <windows.h>

#ifndef WM_DM_THEME_CHANGED
#define WM_DM_THEME_CHANGED (WM_APP + 10)
#endif

typedef void (*DmSettingsApplyFn)(const DmSettings *new_settings, bool persist_to_db, void *user_data);
typedef void (*DmActionVoidFn)(void *user_data);
typedef void (*DmDiagInfoFn)(char *out_buf, size_t out_cap, void *user_data);
typedef bool (*DmTestQuickLookFn)(const DmSettings *candidate_settings, char *out_msg, size_t msg_cap, void *user_data);

typedef struct DmDialogsHost {
    HWND owner_hwnd;
    HINSTANCE hinstance;
    DmDatabase *db;
    const DmSettings *current_settings;
    const DmSettings *saved_settings;
    DmSettingsApplyFn on_apply;
    DmActionVoidFn on_clear_cache;
    DmActionVoidFn on_reset_layout;
    DmActionVoidFn on_refresh_shell_state;
    DmDiagInfoFn on_build_diagnostics;
    DmTestQuickLookFn on_test_quicklook;
    void *user_data;
} DmDialogsHost;

void dm_dialogs_open_settings(const DmDialogsHost *host, DmSettingsCategory initial_cat);
void dm_dialogs_open_toolbar_customizer(const DmDialogsHost *host);

#endif /* _WIN32 */

#endif /* DM_DIALOGS_H */
