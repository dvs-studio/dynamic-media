#include "dm_icons.h"

#include <stdio.h>
#include <string.h>

typedef struct DmIconMeta {
    DmIconId id;
    const char *name;
    const char *tooltip;
    const char *accessible_name;
} DmIconMeta;

static const DmIconMeta DM_ICON_META_TABLE[] = {
    { DM_ICON_APP_MARK,        "app_mark",        "Dynamic Media",                       "Dynamic Media application icon" },
    { DM_ICON_BACK,            "back",            "Back (Alt+Left)",                   "Navigate back" },
    { DM_ICON_FORWARD,         "forward",         "Forward (Alt+Right)",               "Navigate forward" },
    { DM_ICON_UP,              "up",              "Up one folder (Alt+Up)",            "Go up one folder" },
    { DM_ICON_HOME,            "home",            "Quick Access Home",                 "Quick Access Home" },
    { DM_ICON_BOOKMARK,        "bookmark",        "Bookmark this folder",              "Bookmark folder" },
    { DM_ICON_BOOKMARK_FILLED, "bookmark_filled", "Bookmarked folder",                 "Bookmarked folder" },
    { DM_ICON_REFRESH,         "refresh",         "Refresh folder (F5)",               "Refresh folder" },
    { DM_ICON_SEARCH,          "search",          "Search current folder (Ctrl+F)",    "Search" },
    { DM_ICON_CLEAR,           "clear",           "Clear search filter",               "Clear search" },
    { DM_ICON_SORT,            "sort",            "Sort items",                        "Sort items" },
    { DM_ICON_FILTER,          "filter",          "Filter by media type",              "Filter media type" },
    { DM_ICON_TILE_SIZE,       "tile_size",       "Cycle card tile size",              "Tile size" },
    { DM_ICON_NAV_PANE,        "nav_pane",        "Toggle Navigation pane (Alt+1)",    "Toggle Navigation pane" },
    { DM_ICON_INSPECTOR_PANE,  "inspector_pane",  "Toggle Inspector pane (Alt+2)",     "Toggle Inspector pane" },
    { DM_ICON_QUICKLOOK,       "quicklook",       "QuickLook preview (Space)",         "QuickLook preview" },
    { DM_ICON_REVEAL,          "reveal",          "Show in File Explorer (Ctrl+Click)", "Show in File Explorer" },
    { DM_ICON_DJV,             "djv",             "Open in DJV",                       "Open in DJV" },
    { DM_ICON_EVERYTHING,      "everything",      "Search with Everything",            "Search with Everything" },
    { DM_ICON_CUSTOMIZE,       "customize",       "Customize toolbar",                 "Customize toolbar" },
    { DM_ICON_SETTINGS,        "settings",        "Settings (Ctrl+,)",                 "Settings" },
    { DM_ICON_OVERFLOW,        "overflow",        "More toolbar commands",             "More commands" },
    { DM_ICON_PLAY,            "play",            "Play preview",                      "Play preview" },
    { DM_ICON_PAUSE,           "pause",           "Pause preview",                     "Pause preview" },
    { DM_ICON_LOOP_SOURCE,     "loop_source",     "Loop: Source",                      "Loop mode Source" },
    { DM_ICON_LOOP_INFINITE,   "loop_infinite",   "Loop: Infinite",                    "Loop mode Infinite" },
    { DM_ICON_LOOP_OFF,        "loop_off",        "Loop: Off (hold frame)",            "Loop mode Off" },
    { DM_ICON_MUTED,           "muted",           "Video preview is always muted",     "Muted video indicator" },
    { DM_ICON_SPEAKER,         "speaker",         "Audio hover preview",               "Audio speaker indicator" },
    { DM_ICON_AUDIO,           "audio",           "Audio media",                       "Audio media" },
    { DM_ICON_IMAGE,           "image",           "Still image",                       "Still image" },
    { DM_ICON_VIDEO,           "video",           "Video clip",                        "Video clip" },
    { DM_ICON_ANIM,            "anim",            "Animated image",                    "Animated image" },
    { DM_ICON_FOLDER,          "folder",          "Folder",                            "Folder" },
    { DM_ICON_DRIVE,           "drive",           "Drive or root volume",              "Drive volume" },
    { DM_ICON_CACHE,           "cache",           "Thumbnail cache",                   "Thumbnail cache" },
    { DM_ICON_LOADING,         "loading",         "Loading",                           "Loading indicator" },
    { DM_ICON_SUCCESS,         "success",         "Completed",                         "Success status" },
    { DM_ICON_WARNING,         "warning",         "Warning",                           "Warning status" },
    { DM_ICON_ERROR,           "error",           "Error",                             "Error status" },
    { DM_ICON_INFO,            "info",            "Information",                       "Information" },
    { DM_ICON_RESET,           "reset",           "Reset to defaults",                 "Reset to defaults" },
    { DM_ICON_COLOUR,          "colour",          "Semantic colours",                  "Colour picker" },
    { DM_ICON_FONT,            "font",            "Typography",                        "Typography" },
    { DM_ICON_CONTRAST,        "contrast",        "Contrast and accessibility",        "Contrast checker" },
    { DM_ICON_THEME,           "theme",           "Theme presets",                     "Theme presets" }
};

DmIconId dm_icon_for_command(DmCommandId cmd) {
    switch (cmd) {
        case DM_CMD_BACK: return DM_ICON_BACK;
        case DM_CMD_FORWARD: return DM_ICON_FORWARD;
        case DM_CMD_UP: return DM_ICON_UP;
        case DM_CMD_HOME: return DM_ICON_HOME;
        case DM_CMD_BOOKMARK: return DM_ICON_BOOKMARK;
        case DM_CMD_REFRESH: return DM_ICON_REFRESH;
        case DM_CMD_SORT: return DM_ICON_SORT;
        case DM_CMD_FILTER: return DM_ICON_FILTER;
        case DM_CMD_TILE_SIZE: return DM_ICON_TILE_SIZE;
        case DM_CMD_TOGGLE_NAV: return DM_ICON_NAV_PANE;
        case DM_CMD_TOGGLE_INSPECTOR: return DM_ICON_INSPECTOR_PANE;
        case DM_CMD_QUICKLOOK: return DM_ICON_QUICKLOOK;
        case DM_CMD_CUSTOMIZE_TOOLBAR: return DM_ICON_CUSTOMIZE;
        case DM_CMD_SETTINGS: return DM_ICON_SETTINGS;
        case DM_CMD_BROWSE_LOCATION: return DM_ICON_REVEAL;
        case DM_CMD_DJV: return DM_ICON_DJV;
        case DM_CMD_EVERYTHING: return DM_ICON_EVERYTHING;
        case DM_CMD_NONE:
        case DM_CMD_SEPARATOR:
        default:
            return DM_ICON_INFO;
    }
}

const char *dm_icon_name(DmIconId id) {
    if (id < 0 || id >= DM_ICON_COUNT) {
        return "info";
    }
    return DM_ICON_META_TABLE[id].name;
}

const char *dm_icon_tooltip(DmIconId id) {
    if (id < 0 || id >= DM_ICON_COUNT) {
        return "Dynamic Media";
    }
    return DM_ICON_META_TABLE[id].tooltip;
}

const char *dm_icon_accessible_name(DmIconId id) {
    if (id < 0 || id >= DM_ICON_COUNT) {
        return "Action";
    }
    return DM_ICON_META_TABLE[id].accessible_name;
}

const char *dm_icon_svg_relpath(DmIconId id, char *out, size_t cap) {
    if (!out || cap == 0) {
        return "";
    }
    snprintf(out, cap, "resources/icons/source/%s.svg", dm_icon_name(id));
    return out;
}

bool dm_icon_registry_is_complete(void) {
    size_t n = sizeof(DM_ICON_META_TABLE) / sizeof(DM_ICON_META_TABLE[0]);
    if (n != (size_t)DM_ICON_COUNT) {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        if ((size_t)DM_ICON_META_TABLE[i].id != i) {
            return false;
        }
        if (!DM_ICON_META_TABLE[i].name || !DM_ICON_META_TABLE[i].name[0]) {
            return false;
        }
        if (!DM_ICON_META_TABLE[i].tooltip || !DM_ICON_META_TABLE[i].tooltip[0]) {
            return false;
        }
        if (!DM_ICON_META_TABLE[i].accessible_name || !DM_ICON_META_TABLE[i].accessible_name[0]) {
            return false;
        }
    }
    return true;
}

#ifdef _WIN32

static int dm_px(RECT rc, double u) {
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    int s = (w < h) ? w : h;
    int ox = rc.left + (w - s) / 2;
    return ox + (int)((u / 24.0) * (double)s + 0.5);
}

static int dm_py(RECT rc, double v) {
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    int s = (w < h) ? w : h;
    int oy = rc.top + (h - s) / 2;
    return oy + (int)((v / 24.0) * (double)s + 0.5);
}

static void dm_line(HDC hdc, RECT rc, double x1, double y1, double x2, double y2) {
    MoveToEx(hdc, dm_px(rc, x1), dm_py(rc, y1), NULL);
    LineTo(hdc, dm_px(rc, x2), dm_py(rc, y2));
}

static void dm_poly3(HDC hdc, RECT rc, double x1, double y1, double x2, double y2, double x3, double y3, bool close_fill) {
    POINT pts[3];
    pts[0].x = dm_px(rc, x1); pts[0].y = dm_py(rc, y1);
    pts[1].x = dm_px(rc, x2); pts[1].y = dm_py(rc, y2);
    pts[2].x = dm_px(rc, x3); pts[2].y = dm_py(rc, y3);
    if (close_fill) {
        Polygon(hdc, pts, 3);
    } else {
        Polyline(hdc, pts, 3);
    }
}

static void dm_circle(HDC hdc, RECT rc, double cx, double cy, double r, bool filled, COLORREF color, HPEN stroke_pen) {
    int l = dm_px(rc, cx - r);
    int t = dm_py(rc, cy - r);
    int rr = dm_px(rc, cx + r);
    int b = dm_py(rc, cy + r);
    if (filled) {
        HBRUSH bfill = CreateSolidBrush(color);
        HGDIOBJ ob = SelectObject(hdc, bfill);
        HGDIOBJ op = SelectObject(hdc, GetStockObject(NULL_PEN));
        Ellipse(hdc, l, t, rr, b);
        SelectObject(hdc, op);
        SelectObject(hdc, ob);
        DeleteObject(bfill);
    } else {
        HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        SelectObject(hdc, stroke_pen);
        Ellipse(hdc, l, t, rr, b);
        SelectObject(hdc, ob);
    }
}

void dm_icon_draw(HDC hdc, DmIconId id, RECT rc, COLORREF color, bool active_fill) {
    if (!hdc || rc.right <= rc.left || rc.bottom <= rc.top) {
        return;
    }
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    int min_dim = (w < h) ? w : h;
    int pen_w = (min_dim >= 22) ? 2 : 1;

    HPEN pen = CreatePen(PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND, pen_w, color);
    HBRUSH fill_brush = CreateSolidBrush(color);
    HGDIOBJ old_pen = SelectObject(hdc, pen);
    HGDIOBJ old_brush = SelectObject(hdc, active_fill ? (HGDIOBJ)fill_brush : GetStockObject(NULL_BRUSH));

    switch (id) {
        case DM_ICON_APP_MARK: {
            RoundRect(hdc, dm_px(rc, 2.5), dm_py(rc, 2.5), dm_px(rc, 21.5), dm_py(rc, 21.5),
                      dm_px(rc, 4.5) - dm_px(rc, 0.0), dm_py(rc, 4.5) - dm_py(rc, 0.0));
            SelectObject(hdc, fill_brush);
            dm_poly3(hdc, rc, 9.0, 7.5, 16.5, 12.0, 9.0, 16.5, true);
        } break;
        case DM_ICON_BACK:
            dm_line(hdc, rc, 19.0, 12.0, 5.0, 12.0);
            dm_poly3(hdc, rc, 11.0, 6.0, 5.0, 12.0, 11.0, 18.0, false);
            break;
        case DM_ICON_FORWARD:
            dm_line(hdc, rc, 5.0, 12.0, 19.0, 12.0);
            dm_poly3(hdc, rc, 13.0, 6.0, 19.0, 12.0, 13.0, 18.0, false);
            break;
        case DM_ICON_UP:
            dm_line(hdc, rc, 12.0, 19.0, 12.0, 5.0);
            dm_poly3(hdc, rc, 6.0, 11.0, 12.0, 5.0, 18.0, 11.0, false);
            break;
        case DM_ICON_HOME: {
            dm_poly3(hdc, rc, 3.5, 11.0, 12.0, 3.5, 20.5, 11.0, false);
            POINT walls[4] = {
                { dm_px(rc, 6.0), dm_py(rc, 9.5) },
                { dm_px(rc, 6.0), dm_py(rc, 20.0) },
                { dm_px(rc, 18.0), dm_py(rc, 20.0) },
                { dm_px(rc, 18.0), dm_py(rc, 9.5) }
            };
            Polyline(hdc, walls, 4);
            POINT door[4] = {
                { dm_px(rc, 10.0), dm_py(rc, 20.0) },
                { dm_px(rc, 10.0), dm_py(rc, 14.5) },
                { dm_px(rc, 14.0), dm_py(rc, 14.5) },
                { dm_px(rc, 14.0), dm_py(rc, 20.0) }
            };
            Polyline(hdc, door, 4);
        } break;
        case DM_ICON_BOOKMARK:
        case DM_ICON_BOOKMARK_FILLED: {
            POINT pts[5] = {
                { dm_px(rc, 6.5), dm_py(rc, 3.5) },
                { dm_px(rc, 17.5), dm_py(rc, 3.5) },
                { dm_px(rc, 17.5), dm_py(rc, 20.5) },
                { dm_px(rc, 12.0), dm_py(rc, 16.5) },
                { dm_px(rc, 6.5), dm_py(rc, 20.5) }
            };
            if (id == DM_ICON_BOOKMARK_FILLED || active_fill) {
                SelectObject(hdc, fill_brush);
            }
            Polygon(hdc, pts, 5);
        } break;
        case DM_ICON_REFRESH:
        case DM_ICON_RESET:
            dm_circle(hdc, rc, 12.0, 12.0, 7.2, false, color, pen);
            dm_poly3(hdc, rc, 16.0, 4.0, 19.5, 7.5, 15.0, 8.8, false);
            break;
        case DM_ICON_SEARCH:
            dm_circle(hdc, rc, 10.5, 10.5, 5.8, false, color, pen);
            dm_line(hdc, rc, 14.8, 14.8, 20.0, 20.0);
            break;
        case DM_ICON_CLEAR:
            dm_line(hdc, rc, 6.0, 6.0, 18.0, 18.0);
            dm_line(hdc, rc, 18.0, 6.0, 6.0, 18.0);
            break;
        case DM_ICON_SORT:
            dm_line(hdc, rc, 4.0, 7.0, 16.0, 7.0);
            dm_line(hdc, rc, 4.0, 12.0, 12.5, 12.0);
            dm_line(hdc, rc, 4.0, 17.0, 9.5, 17.0);
            dm_line(hdc, rc, 17.0, 11.5, 17.0, 19.0);
            dm_poly3(hdc, rc, 14.5, 16.5, 17.0, 19.0, 19.5, 16.5, false);
            break;
        case DM_ICON_FILTER: {
            POINT pts[6] = {
                { dm_px(rc, 3.5), dm_py(rc, 5.0) },
                { dm_px(rc, 20.5), dm_py(rc, 5.0) },
                { dm_px(rc, 14.0), dm_py(rc, 12.5) },
                { dm_px(rc, 14.0), dm_py(rc, 19.0) },
                { dm_px(rc, 10.0), dm_py(rc, 17.5) },
                { dm_px(rc, 10.0), dm_py(rc, 12.5) }
            };
            Polygon(hdc, pts, 6);
        } break;
        case DM_ICON_TILE_SIZE:
            Rectangle(hdc, dm_px(rc, 3.5), dm_py(rc, 3.5), dm_px(rc, 10.5), dm_py(rc, 10.5));
            Rectangle(hdc, dm_px(rc, 13.5), dm_py(rc, 3.5), dm_px(rc, 20.5), dm_py(rc, 10.5));
            Rectangle(hdc, dm_px(rc, 3.5), dm_py(rc, 13.5), dm_px(rc, 10.5), dm_py(rc, 20.5));
            Rectangle(hdc, dm_px(rc, 13.5), dm_py(rc, 13.5), dm_px(rc, 20.5), dm_py(rc, 20.5));
            break;
        case DM_ICON_NAV_PANE:
            Rectangle(hdc, dm_px(rc, 3.0), dm_py(rc, 4.5), dm_px(rc, 21.0), dm_py(rc, 19.5));
            dm_line(hdc, rc, 9.0, 4.5, 9.0, 19.5);
            break;
        case DM_ICON_INSPECTOR_PANE:
            Rectangle(hdc, dm_px(rc, 3.0), dm_py(rc, 4.5), dm_px(rc, 21.0), dm_py(rc, 19.5));
            dm_line(hdc, rc, 15.0, 4.5, 15.0, 19.5);
            break;
        case DM_ICON_QUICKLOOK:
            Ellipse(hdc, dm_px(rc, 3.0), dm_py(rc, 6.5), dm_px(rc, 21.0), dm_py(rc, 17.5));
            dm_circle(hdc, rc, 12.0, 12.0, 2.8, true, color, pen);
            break;
        case DM_ICON_REVEAL:
        case DM_ICON_FOLDER: {
            POINT pts[6] = {
                { dm_px(rc, 3.5), dm_py(rc, 6.0) },
                { dm_px(rc, 9.5), dm_py(rc, 6.0) },
                { dm_px(rc, 11.5), dm_py(rc, 8.2) },
                { dm_px(rc, 20.5), dm_py(rc, 8.2) },
                { dm_px(rc, 20.5), dm_py(rc, 19.0) },
                { dm_px(rc, 3.5), dm_py(rc, 19.0) }
            };
            Polygon(hdc, pts, 6);
            if (id == DM_ICON_REVEAL) {
                dm_line(hdc, rc, 11.5, 13.5, 17.5, 13.5);
                dm_poly3(hdc, rc, 15.0, 11.0, 17.5, 13.5, 15.0, 16.0, false);
            }
        } break;
        case DM_ICON_DJV:
        case DM_ICON_VIDEO:
            Rectangle(hdc, dm_px(rc, 3.5), dm_py(rc, 5.0), dm_px(rc, 20.5), dm_py(rc, 19.0));
            SelectObject(hdc, fill_brush);
            dm_poly3(hdc, rc, 10.0, 9.0, 15.5, 12.0, 10.0, 15.0, true);
            break;
        case DM_ICON_EVERYTHING:
            dm_circle(hdc, rc, 10.5, 10.5, 6.2, false, color, pen);
            dm_line(hdc, rc, 15.2, 15.2, 20.2, 20.2);
            dm_line(hdc, rc, 8.0, 10.5, 13.0, 10.5);
            dm_line(hdc, rc, 10.5, 8.0, 10.5, 13.0);
            break;
        case DM_ICON_CUSTOMIZE:
            dm_line(hdc, rc, 4.0, 7.0, 20.0, 7.0);
            dm_line(hdc, rc, 4.0, 12.0, 20.0, 12.0);
            dm_line(hdc, rc, 4.0, 17.0, 20.0, 17.0);
            dm_circle(hdc, rc, 8.5, 7.0, 2.0, true, color, pen);
            dm_circle(hdc, rc, 15.5, 12.0, 2.0, true, color, pen);
            dm_circle(hdc, rc, 10.0, 17.0, 2.0, true, color, pen);
            break;
        case DM_ICON_SETTINGS:
            dm_circle(hdc, rc, 12.0, 12.0, 7.0, false, color, pen);
            dm_circle(hdc, rc, 12.0, 12.0, 2.8, false, color, pen);
            dm_line(hdc, rc, 12.0, 2.5, 12.0, 5.0);
            dm_line(hdc, rc, 12.0, 19.0, 12.0, 21.5);
            dm_line(hdc, rc, 2.5, 12.0, 5.0, 12.0);
            dm_line(hdc, rc, 19.0, 12.0, 21.5, 12.0);
            break;
        case DM_ICON_OVERFLOW:
            dm_circle(hdc, rc, 5.5, 12.0, 1.5, true, color, pen);
            dm_circle(hdc, rc, 12.0, 12.0, 1.5, true, color, pen);
            dm_circle(hdc, rc, 18.5, 12.0, 1.5, true, color, pen);
            break;
        case DM_ICON_PLAY:
            SelectObject(hdc, fill_brush);
            dm_poly3(hdc, rc, 7.5, 5.5, 18.5, 12.0, 7.5, 18.5, true);
            break;
        case DM_ICON_PAUSE:
            SelectObject(hdc, fill_brush);
            Rectangle(hdc, dm_px(rc, 6.5), dm_py(rc, 5.5), dm_px(rc, 10.2), dm_py(rc, 18.5));
            Rectangle(hdc, dm_px(rc, 13.8), dm_py(rc, 5.5), dm_px(rc, 17.5), dm_py(rc, 18.5));
            break;
        case DM_ICON_LOOP_SOURCE:
            dm_line(hdc, rc, 5.0, 8.0, 18.0, 8.0);
            dm_poly3(hdc, rc, 15.0, 5.5, 18.0, 8.0, 15.0, 10.5, false);
            dm_line(hdc, rc, 19.0, 16.0, 6.0, 16.0);
            dm_poly3(hdc, rc, 9.0, 13.5, 6.0, 16.0, 9.0, 18.5, false);
            break;
        case DM_ICON_LOOP_INFINITE:
            dm_circle(hdc, rc, 8.2, 12.0, 3.8, false, color, pen);
            dm_circle(hdc, rc, 15.8, 12.0, 3.8, false, color, pen);
            break;
        case DM_ICON_LOOP_OFF:
            dm_line(hdc, rc, 5.0, 8.5, 18.0, 8.5);
            dm_line(hdc, rc, 19.0, 15.5, 6.0, 15.5);
            dm_line(hdc, rc, 5.0, 5.0, 19.0, 19.0);
            break;
        case DM_ICON_MUTED:
        case DM_ICON_SPEAKER: {
            POINT cone[6] = {
                { dm_px(rc, 4.0), dm_py(rc, 9.5) },
                { dm_px(rc, 7.5), dm_py(rc, 9.5) },
                { dm_px(rc, 12.0), dm_py(rc, 5.5) },
                { dm_px(rc, 12.0), dm_py(rc, 18.5) },
                { dm_px(rc, 7.5), dm_py(rc, 14.5) },
                { dm_px(rc, 4.0), dm_py(rc, 14.5) }
            };
            SelectObject(hdc, fill_brush);
            Polygon(hdc, cone, 6);
            if (id == DM_ICON_MUTED) {
                dm_line(hdc, rc, 15.0, 9.0, 20.0, 15.0);
                dm_line(hdc, rc, 20.0, 9.0, 15.0, 15.0);
            } else {
                Arc(hdc, dm_px(rc, 11.5), dm_py(rc, 7.5), dm_px(rc, 17.5), dm_py(rc, 16.5),
                    dm_px(rc, 16.5), dm_py(rc, 16.0), dm_px(rc, 16.5), dm_py(rc, 8.0));
                Arc(hdc, dm_px(rc, 12.5), dm_py(rc, 5.0), dm_px(rc, 21.0), dm_py(rc, 19.0),
                    dm_px(rc, 19.5), dm_py(rc, 18.0), dm_px(rc, 19.5), dm_py(rc, 6.0));
            }
        } break;
        case DM_ICON_AUDIO:
            dm_line(hdc, rc, 5.0, 10.0, 5.0, 14.0);
            dm_line(hdc, rc, 8.5, 7.0, 8.5, 17.0);
            dm_line(hdc, rc, 12.0, 4.5, 12.0, 19.5);
            dm_line(hdc, rc, 15.5, 8.0, 15.5, 16.0);
            dm_line(hdc, rc, 19.0, 10.0, 19.0, 14.0);
            break;
        case DM_ICON_IMAGE:
            Rectangle(hdc, dm_px(rc, 3.5), dm_py(rc, 4.5), dm_px(rc, 20.5), dm_py(rc, 19.5));
            dm_circle(hdc, rc, 8.5, 9.0, 1.5, true, color, pen);
            dm_poly3(hdc, rc, 4.5, 17.5, 10.5, 12.0, 14.5, 16.0, false);
            dm_poly3(hdc, rc, 13.5, 15.5, 16.5, 13.0, 19.5, 17.5, false);
            break;
        case DM_ICON_ANIM:
            Rectangle(hdc, dm_px(rc, 4.5), dm_py(rc, 6.0), dm_px(rc, 19.5), dm_py(rc, 18.0));
            dm_line(hdc, rc, 7.0, 3.5, 17.0, 3.5);
            dm_line(hdc, rc, 7.0, 20.5, 17.0, 20.5);
            break;
        case DM_ICON_DRIVE:
            Rectangle(hdc, dm_px(rc, 3.5), dm_py(rc, 6.0), dm_px(rc, 20.5), dm_py(rc, 18.0));
            dm_line(hdc, rc, 3.5, 13.5, 20.5, 13.5);
            dm_circle(hdc, rc, 16.5, 15.8, 1.2, true, color, pen);
            break;
        case DM_ICON_CACHE:
            Rectangle(hdc, dm_px(rc, 4.5), dm_py(rc, 4.5), dm_px(rc, 19.5), dm_py(rc, 9.5));
            Rectangle(hdc, dm_px(rc, 4.5), dm_py(rc, 9.5), dm_px(rc, 19.5), dm_py(rc, 14.5));
            Rectangle(hdc, dm_px(rc, 4.5), dm_py(rc, 14.5), dm_px(rc, 19.5), dm_py(rc, 19.5));
            break;
        case DM_ICON_LOADING:
            Arc(hdc, dm_px(rc, 4.0), dm_py(rc, 4.0), dm_px(rc, 20.0), dm_py(rc, 20.0),
                dm_px(rc, 12.0), dm_py(rc, 4.0), dm_px(rc, 20.0), dm_py(rc, 12.0));
            break;
        case DM_ICON_SUCCESS:
            dm_circle(hdc, rc, 12.0, 12.0, 8.5, false, color, pen);
            dm_poly3(hdc, rc, 8.0, 12.5, 11.0, 15.5, 16.5, 9.0, false);
            break;
        case DM_ICON_WARNING:
            dm_poly3(hdc, rc, 12.0, 3.5, 21.0, 19.5, 3.0, 19.5, false);
            dm_line(hdc, rc, 12.0, 9.5, 12.0, 14.0);
            dm_circle(hdc, rc, 12.0, 16.8, 1.0, true, color, pen);
            break;
        case DM_ICON_ERROR:
            dm_circle(hdc, rc, 12.0, 12.0, 8.5, false, color, pen);
            dm_line(hdc, rc, 9.0, 9.0, 15.0, 15.0);
            dm_line(hdc, rc, 15.0, 9.0, 9.0, 15.0);
            break;
        case DM_ICON_INFO:
            dm_circle(hdc, rc, 12.0, 12.0, 8.5, false, color, pen);
            dm_circle(hdc, rc, 12.0, 8.2, 1.0, true, color, pen);
            dm_line(hdc, rc, 12.0, 11.2, 12.0, 16.2);
            break;
        case DM_ICON_COLOUR:
            dm_circle(hdc, rc, 12.0, 12.0, 8.5, false, color, pen);
            dm_circle(hdc, rc, 9.5, 9.5, 1.5, true, color, pen);
            dm_circle(hdc, rc, 14.5, 9.5, 1.5, true, color, pen);
            dm_circle(hdc, rc, 12.0, 15.0, 1.8, true, color, pen);
            break;
        case DM_ICON_FONT:
            dm_poly3(hdc, rc, 6.5, 18.5, 12.0, 5.5, 17.5, 18.5, false);
            dm_line(hdc, rc, 8.5, 14.0, 15.5, 14.0);
            break;
        case DM_ICON_CONTRAST:
            dm_circle(hdc, rc, 12.0, 12.0, 8.5, false, color, pen);
            Pie(hdc, dm_px(rc, 3.5), dm_py(rc, 3.5), dm_px(rc, 20.5), dm_py(rc, 20.5),
                dm_px(rc, 12.0), dm_py(rc, 20.5), dm_px(rc, 12.0), dm_py(rc, 3.5));
            break;
        case DM_ICON_THEME:
            Rectangle(hdc, dm_px(rc, 3.5), dm_py(rc, 4.5), dm_px(rc, 20.5), dm_py(rc, 19.5));
            dm_line(hdc, rc, 3.5, 9.5, 20.5, 9.5);
            SelectObject(hdc, fill_brush);
            Rectangle(hdc, dm_px(rc, 6.5), dm_py(rc, 12.0), dm_px(rc, 11.5), dm_py(rc, 16.5));
            break;
        default:
            dm_circle(hdc, rc, 12.0, 12.0, 6.0, false, color, pen);
            break;
    }

    SelectObject(hdc, old_brush);
    SelectObject(hdc, old_pen);
    DeleteObject(fill_brush);
    DeleteObject(pen);
}

#endif /* _WIN32 */
