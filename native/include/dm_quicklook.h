#ifndef DM_QUICKLOOK_H
#define DM_QUICKLOOK_H

#include "dm_settings.h"
#include "dm_types.h"

bool dm_quicklook_quote_arg(const char *arg, char *out, size_t out_cap);

bool dm_quicklook_resolve_method(
    const DmSettings *settings,
    DmQuickLookMethod *out_method,
    char *out_exe_path,
    size_t exe_cap
);

bool dm_quicklook_build_command_line(
    DmQuickLookMethod method,
    const char *exe_path,
    const char *target_file_path,
    char *out_cmdline,
    size_t out_cap
);

bool dm_quicklook_auto_detect(
    char *out_ql_exe,
    size_t ql_cap,
    char *out_bridge_exe,
    size_t bridge_cap
);

bool dm_quicklook_launch_file(
    const DmSettings *settings,
    const char *target_file_path,
    uint64_t now_tick_ms,
    uint64_t *in_out_last_launch_ms,
    char *out_status,
    size_t status_cap
);

#endif /* DM_QUICKLOOK_H */
