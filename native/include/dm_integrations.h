#ifndef DM_INTEGRATIONS_H
#define DM_INTEGRATIONS_H

#include "dm_settings.h"
#include "dm_types.h"

typedef struct DmImageSequenceInfo {
    bool is_sequence;
    size_t frame_count;
    int32_t first_frame;
    int32_t last_frame;
    char pattern_path[DM_MAX_PATH];
    char first_file_path[DM_MAX_PATH];
} DmImageSequenceInfo;

bool dm_browse_build_args(const char *target_path, char *out_args, size_t out_cap);
bool dm_browse_open_location(const char *target_path, char *out_status, size_t status_cap);

bool dm_djv_detect_image_sequence(
    const DmMediaEntry *entries,
    size_t count,
    size_t selected_idx,
    DmImageSequenceInfo *out_info
);
bool dm_djv_auto_detect(char *out_exe, size_t out_cap);
bool dm_djv_build_command_line(
    const char *exe_path,
    const char *target_path,
    char *out_cmdline,
    size_t out_cap
);
bool dm_djv_build_sequence_command_line(
    const char *exe_path,
    const char *target_path,
    int32_t fps,
    char *out_cmdline,
    size_t out_cap
);
bool dm_djv_launch(
    const DmSettings *settings,
    const char *target_path,
    char *out_status,
    size_t status_cap
);
bool dm_djv_launch_sequence(
    const DmSettings *settings,
    const char *target_path,
    int32_t fps,
    char *out_status,
    size_t status_cap
);

bool dm_everything_auto_detect(char *out_exe, size_t out_cap);
bool dm_everything_build_command_line(
    const char *exe_path,
    const char *folder_path,
    const char *search_query,
    char *out_cmdline,
    size_t out_cap
);
bool dm_everything_launch(
    const DmSettings *settings,
    const char *folder_path,
    const char *search_query,
    char *out_status,
    size_t status_cap
);

#endif /* DM_INTEGRATIONS_H */
