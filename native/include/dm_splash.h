#ifndef DM_SPLASH_H
#define DM_SPLASH_H

#include "dm_theme.h"
#include "dm_types.h"

#ifdef _WIN32
#include <windows.h>
#endif

typedef struct DmSplashState {
    bool open;
    bool indeterminate;
    int progress_pct;
    uint64_t opened_ms;
    uint64_t generation;
    char stage[128];
    char version_text[64];
    DmThemePalette palette;
#ifdef _WIN32
    HWND hwnd;
#endif
} DmSplashState;

void dm_splash_init(DmSplashState *splash, const DmThemePalette *palette, const char *version_text);
bool dm_splash_open(DmSplashState *splash, void *hinstance, uint64_t opened_ms);
void dm_splash_set_stage(DmSplashState *splash, const char *stage, int progress_pct, bool indeterminate);
bool dm_splash_can_close(const DmSplashState *splash, uint64_t now_ms);
void dm_splash_pump(DmSplashState *splash);
void dm_splash_close(DmSplashState *splash, uint64_t now_ms);

#endif /* DM_SPLASH_H */
