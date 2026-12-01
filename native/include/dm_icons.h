#ifndef DM_ICONS_H
#define DM_ICONS_H

#include "dm_settings.h"

#ifdef _WIN32
#include <windows.h>
#endif

typedef enum DmIconId {
    DM_ICON_APP_MARK = 0,
    DM_ICON_BACK,
    DM_ICON_FORWARD,
    DM_ICON_UP,
    DM_ICON_HOME,
    DM_ICON_BOOKMARK,
    DM_ICON_BOOKMARK_FILLED,
    DM_ICON_REFRESH,
    DM_ICON_SEARCH,
    DM_ICON_CLEAR,
    DM_ICON_SORT,
    DM_ICON_FILTER,
    DM_ICON_TILE_SIZE,
    DM_ICON_NAV_PANE,
    DM_ICON_INSPECTOR_PANE,
    DM_ICON_QUICKLOOK,
    DM_ICON_REVEAL,
    DM_ICON_DJV,
    DM_ICON_EVERYTHING,
    DM_ICON_CUSTOMIZE,
    DM_ICON_SETTINGS,
    DM_ICON_OVERFLOW,
    DM_ICON_PLAY,
    DM_ICON_PAUSE,
    DM_ICON_LOOP_SOURCE,
    DM_ICON_LOOP_INFINITE,
    DM_ICON_LOOP_OFF,
    DM_ICON_MUTED,
    DM_ICON_SPEAKER,
    DM_ICON_AUDIO,
    DM_ICON_IMAGE,
    DM_ICON_VIDEO,
    DM_ICON_ANIM,
    DM_ICON_FOLDER,
    DM_ICON_DRIVE,
    DM_ICON_CACHE,
    DM_ICON_LOADING,
    DM_ICON_SUCCESS,
    DM_ICON_WARNING,
    DM_ICON_ERROR,
    DM_ICON_INFO,
    DM_ICON_RESET,
    DM_ICON_COLOUR,
    DM_ICON_FONT,
    DM_ICON_CONTRAST,
    DM_ICON_THEME,
    DM_ICON_COUNT
} DmIconId;

DmIconId dm_icon_for_command(DmCommandId cmd);
const char *dm_icon_name(DmIconId id);
const char *dm_icon_tooltip(DmIconId id);
const char *dm_icon_accessible_name(DmIconId id);
const char *dm_icon_svg_relpath(DmIconId id, char *out, size_t cap);
bool dm_icon_registry_is_complete(void);

#ifdef _WIN32
void dm_icon_draw(HDC hdc, DmIconId id, RECT rc, COLORREF color, bool active_fill);
#endif

#endif /* DM_ICONS_H */
