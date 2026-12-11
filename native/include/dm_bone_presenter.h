#ifndef DM_BONE_PRESENTER_H
#define DM_BONE_PRESENTER_H

#include "dm_settings.h"
#include "dm_types.h"

#ifdef _WIN32
#include <windows.h>
#endif

typedef void (*DmBonePresenterBakePoseFn)(
    const char *model_path,
    int32_t clip_index,
    int64_t time_ms,
    void *user_data
);

typedef struct DmBonePresenterHost {
#ifdef _WIN32
    HWND owner;
    HINSTANCE hinstance;
#else
    void *owner;
    void *hinstance;
#endif
    const DmSettings *settings;
    const char *model_path;
    int32_t initial_clip_index;
    DmBonePresenterBakePoseFn on_bake_pose;
    void *user_data;
} DmBonePresenterHost;

/* Probes HKLM/HKCU for installed Microsoft Edge WebView2 Evergreen Runtime (returns true + version if present). */
bool dm_probe_webview2_evergreen(char *out_ver, size_t ver_cap);

/* Resolves offline local resources/viewer/index.html next to the executable or working directory. */
bool dm_resolve_offline_viewer_html(char *out_path, size_t out_cap);

/* Opens the dedicated modal Win32 Bone Presenter with 3D orbit/pan/zoom, clip picker, scrubber, Play/Pause, Loop, Speed, and Bake Pose. */
bool dm_bone_presenter_open_modal(const DmBonePresenterHost *host);

/* Opens external full preview:
   - .glb/.gltf -> Windows Open With / associated viewer
   - .fbx/.bvh -> Evergreen WebView2/Edge offline viewer when installed, optional Blender GUI when configured, or falls back to Bone Presenter. */
bool dm_launch_full_model_preview(
    const DmBonePresenterHost *host,
    char *out_status,
    size_t status_cap
);

#endif /* DM_BONE_PRESENTER_H */
