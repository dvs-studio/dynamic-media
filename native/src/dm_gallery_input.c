#include "dm_gallery_input.h"

#include <stdlib.h>

DmGalleryClickAction dm_gallery_input_click_action(
    bool hit_overlay,
    bool ctrl_down,
    bool shift_down,
    bool ctrl_click_reveals_explorer) {
    if (hit_overlay) {
        return DM_CLICK_OVERLAY_HANDLE;
    }
    if (ctrl_down && ctrl_click_reveals_explorer && !shift_down) {
        return DM_CLICK_REVEAL_EXPLORER;
    }
    if (shift_down) {
        return DM_CLICK_SELECT_RANGE;
    }
    if (ctrl_down) {
        return DM_CLICK_SELECT_TOGGLE;
    }
    return DM_CLICK_SELECT_SINGLE;
}

size_t dm_gallery_input_apply_selection(
    DmMediaEntry *items,
    size_t count,
    size_t clicked_index,
    DmGalleryClickAction action,
    int *anchor_index) {
    if (!items || count == 0 || clicked_index >= count) {
        return 0;
    }
    if (action == DM_CLICK_NONE || action == DM_CLICK_OVERLAY_HANDLE) {
        size_t cur = 0;
        for (size_t i = 0; i < count; i++) {
            if (items[i].selected) cur++;
        }
        return cur;
    }
    if (action == DM_CLICK_SELECT_SINGLE || action == DM_CLICK_REVEAL_EXPLORER) {
        for (size_t i = 0; i < count; i++) {
            items[i].selected = (i == clicked_index);
        }
        if (anchor_index) {
            *anchor_index = (int)clicked_index;
        }
        return 1;
    }
    if (action == DM_CLICK_SELECT_TOGGLE) {
        items[clicked_index].selected = !items[clicked_index].selected;
        if (anchor_index && items[clicked_index].selected) {
            *anchor_index = (int)clicked_index;
        }
    } else if (action == DM_CLICK_SELECT_RANGE) {
        size_t a = clicked_index;
        if (anchor_index && *anchor_index >= 0 && (size_t)*anchor_index < count) {
            a = (size_t)*anchor_index;
        } else if (anchor_index) {
            *anchor_index = (int)clicked_index;
        }
        size_t lo = (a < clicked_index) ? a : clicked_index;
        size_t hi = (a > clicked_index) ? a : clicked_index;
        for (size_t i = 0; i < count; i++) {
            items[i].selected = (i >= lo && i <= hi);
        }
    }

    size_t selected_count = 0;
    for (size_t i = 0; i < count; i++) {
        if (items[i].selected) selected_count++;
    }
    return selected_count;
}

bool dm_gallery_input_exceeds_drag_threshold(
    int start_x,
    int start_y,
    int cur_x,
    int cur_y,
    int thresh_x,
    int thresh_y) {
    int dx = cur_x - start_x;
    int dy = cur_y - start_y;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    if (thresh_x <= 0) thresh_x = 4;
    if (thresh_y <= 0) thresh_y = 4;
    return dx >= thresh_x || dy >= thresh_y;
}

size_t dm_gallery_input_collect_drag_indices(
    const DmMediaEntry *items,
    size_t count,
    size_t pressed_index,
    size_t *out_indices,
    size_t max_indices) {
    if (!items || count == 0 || pressed_index >= count || !out_indices || max_indices == 0) {
        return 0;
    }
    if (!items[pressed_index].selected) {
        out_indices[0] = pressed_index;
        return 1;
    }
    size_t n = 0;
    for (size_t i = 0; i < count && n < max_indices; i++) {
        if (items[i].selected) {
            out_indices[n++] = i;
        }
    }
    if (n == 0) {
        out_indices[0] = pressed_index;
        return 1;
    }
    return n;
}
