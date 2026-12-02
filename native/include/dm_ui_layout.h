#ifndef DM_UI_LAYOUT_H
#define DM_UI_LAYOUT_H

#include "dm_settings.h"
#include "dm_types.h"

typedef struct DmUiToolbarButtonRect {
    DmCommandId id;
    DmRect rect;
    bool is_separator;
} DmUiToolbarButtonRect;

typedef struct DmUiLayoutParams {
    int32_t client_w;
    int32_t client_h;
    int32_t dpi;
    int32_t ui_scale_pct;
    DmDensityMode density;
    DmTileSize tile_size;
    DmToolbarLabelMode toolbar_labels;
    bool is_home_view;
    bool show_nav_pane;
    bool show_inspector_pane;
    bool show_status_bar;
    int32_t nav_width_dip;
    int32_t inspector_width_dip;
    size_t item_count;
    int32_t scroll_y;
    const DmCommandId *toolbar_items;
    size_t toolbar_count;
    bool show_prep_banner;
} DmUiLayoutParams;

typedef struct DmUiLayout {
    int32_t effective_dpi;
    int32_t client_w;
    int32_t client_h;

    DmRect title_bar;
    DmRect command_bar;
    DmRect location_bar;
    DmRect breadcrumb_rect;
    DmRect search_rect;

    DmUiToolbarButtonRect toolbar_buttons[DM_MAX_TOOLBAR_ITEMS];
    size_t toolbar_visible_count;
    DmCommandId overflow_commands[DM_MAX_TOOLBAR_ITEMS];
    size_t overflow_count;
    bool has_overflow;
    DmRect overflow_btn_rect;

    bool nav_visible;
    bool inspector_visible;
    bool status_visible;

    DmRect nav_rect;
    DmRect nav_splitter_rect;
    DmRect gallery_rect;
    DmRect inspector_splitter_rect;
    DmRect inspector_rect;
    DmRect inspector_stage_rect;
    DmRect status_bar_rect;

    int32_t card_w;
    int32_t card_h;
    int32_t card_gap;
    int32_t cols;
    int32_t pad;
    int32_t cards_top_offset;
    int32_t content_height;
    int32_t max_scroll_y;
    int32_t clamped_scroll_y;
} DmUiLayout;

typedef enum DmCardOverlayHit {
    DM_OVERLAY_NONE = 0,
    DM_OVERLAY_PLAY_PAUSE = 1,
    DM_OVERLAY_LOOP_MODE = 2,
    DM_OVERLAY_QUICKLOOK = 3,
    DM_OVERLAY_SPEAKER = 4
} DmCardOverlayHit;

typedef struct DmCardOverlayRects {
    DmRect play_pause_rect;
    DmRect loop_mode_rect;
    DmRect quicklook_rect;
    DmRect speaker_or_muted_rect;
} DmCardOverlayRects;

int32_t dm_ui_scale_px(int32_t dip, int32_t dpi, int32_t ui_scale_pct);
void dm_ui_compute_layout(const DmUiLayoutParams *params, DmUiLayout *out);

bool dm_ui_rect_contains(DmRect r, int32_t x, int32_t y);
bool dm_ui_card_rect(const DmUiLayout *layout, size_t item_index, DmRect *out_rect);
bool dm_ui_card_is_visible(const DmUiLayout *layout, size_t item_index);
DmFocusTier dm_ui_card_focus_tier(const DmUiLayout *layout, size_t item_index);
int dm_ui_hit_test_card(const DmUiLayout *layout, size_t item_count, int32_t mx, int32_t my);
DmCommandId dm_ui_hit_test_toolbar(const DmUiLayout *layout, int32_t mx, int32_t my, bool *out_is_overflow);

void dm_ui_compute_card_overlay_rects(
    DmRect card_rect,
    int32_t dpi,
    int32_t ui_scale_pct,
    bool has_playback_controls,
    bool is_video,
    bool is_audio,
    DmCardOverlayRects *out);

DmCardOverlayHit dm_ui_hit_test_card_overlay(
    const DmCardOverlayRects *overlays,
    int32_t mx,
    int32_t my);

#endif /* DM_UI_LAYOUT_H */
