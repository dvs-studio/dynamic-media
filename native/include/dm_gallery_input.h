#ifndef DM_GALLERY_INPUT_H
#define DM_GALLERY_INPUT_H

#include "dm_types.h"

typedef enum DmGalleryClickAction {
    DM_CLICK_NONE = 0,
    DM_CLICK_OVERLAY_HANDLE = 1,
    DM_CLICK_SELECT_SINGLE = 2,
    DM_CLICK_SELECT_RANGE = 3,
    DM_CLICK_SELECT_TOGGLE = 4,
    DM_CLICK_REVEAL_EXPLORER = 5
} DmGalleryClickAction;

DmGalleryClickAction dm_gallery_input_click_action(
    bool hit_overlay,
    bool ctrl_down,
    bool shift_down,
    bool ctrl_click_reveals_explorer);

size_t dm_gallery_input_apply_selection(
    DmMediaEntry *items,
    size_t count,
    size_t clicked_index,
    DmGalleryClickAction action,
    int *anchor_index);

bool dm_gallery_input_exceeds_drag_threshold(
    int start_x,
    int start_y,
    int cur_x,
    int cur_y,
    int thresh_x,
    int thresh_y);

size_t dm_gallery_input_collect_drag_indices(
    const DmMediaEntry *items,
    size_t count,
    size_t pressed_index,
    size_t *out_indices,
    size_t max_indices);

#endif /* DM_GALLERY_INPUT_H */
