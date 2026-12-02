#include "dm_ui_layout.h"

#include <string.h>

int32_t dm_ui_scale_px(int32_t dip, int32_t dpi, int32_t ui_scale_pct) {
    int32_t eff = dpi > 0 ? dpi : 96;
    if (ui_scale_pct >= 100 && ui_scale_pct <= 200) {
        eff = (96 * ui_scale_pct) / 100;
    }
    int64_t val = ((int64_t)dip * (int64_t)eff + 48) / 96;
    return val > 0 ? (int32_t)val : 1;
}

static int32_t measure_command_width(
    DmCommandId id,
    DmToolbarLabelMode labels,
    int32_t dpi,
    int32_t scale_pct,
    bool compact
) {
    if (id == DM_CMD_SEPARATOR) {
        return dm_ui_scale_px(10, dpi, scale_pct);
    }
    if (labels == DM_TOOLBAR_LABELS_ICONS) {
        return dm_ui_scale_px(compact ? 30 : 34, dpi, scale_pct);
    }
    const DmCommandMeta *meta = dm_toolbar_find_command(id);
    if (!meta) return dm_ui_scale_px(34, dpi, scale_pct);
    size_t len = strlen(meta->label);
    int32_t dip = 32 + (int32_t)len * 7;
    if (dip < 58) dip = 58;
    if (dip > 118) dip = 118;
    if (compact) dip -= 6;
    return dm_ui_scale_px(dip, dpi, scale_pct);
}

void dm_ui_compute_layout(const DmUiLayoutParams *p, DmUiLayout *out) {
    if (!p || !out) return;
    memset(out, 0, sizeof(*out));

    int32_t dpi = p->dpi > 0 ? p->dpi : 96;
    int32_t sc = p->ui_scale_pct;
    int32_t eff_dpi = (sc >= 100 && sc <= 200) ? ((96 * sc) / 100) : dpi;
    out->effective_dpi = eff_dpi;

    int32_t cw = p->client_w > 100 ? p->client_w : 100;
    int32_t ch = p->client_h > 100 ? p->client_h : 100;
    out->client_w = cw;
    out->client_h = ch;

    bool compact = (p->density == DM_DENSITY_COMPACT);
    int32_t pad = dm_ui_scale_px(compact ? 8 : 12, dpi, sc);
    out->pad = pad;

    int32_t title_h = dm_ui_scale_px(compact ? 30 : 34, dpi, sc);
    int32_t cmd_h = dm_ui_scale_px(compact ? 36 : 42, dpi, sc);
    int32_t loc_h = dm_ui_scale_px(compact ? 32 : 36, dpi, sc);
    int32_t status_h = p->show_status_bar ? dm_ui_scale_px(compact ? 24 : 28, dpi, sc) : 0;

    out->title_bar = (DmRect){ 0, 0, cw, title_h };
    out->command_bar = (DmRect){ 0, title_h, cw, title_h + cmd_h };
    out->location_bar = (DmRect){ 0, title_h + cmd_h, cw, title_h + cmd_h + loc_h };

    out->status_visible = p->show_status_bar;
    if (p->show_status_bar) {
        out->status_bar_rect = (DmRect){ 0, ch - status_h, cw, ch };
    }

    /* Location bar: Breadcrumbs/Address on left, Search on right */
    int32_t search_w = dm_ui_scale_px(cw >= dm_ui_scale_px(900, dpi, sc) ? 240 : 170, dpi, sc);
    if (search_w > cw / 3) search_w = cw / 3;
    int32_t loc_top = out->location_bar.top + dm_ui_scale_px(4, dpi, sc);
    int32_t loc_bot = out->location_bar.bottom - dm_ui_scale_px(4, dpi, sc);
    out->search_rect = (DmRect){ cw - pad - search_w, loc_top, cw - pad, loc_bot };
    out->breadcrumb_rect = (DmRect){ pad, loc_top, out->search_rect.left - pad, loc_bot };

    /* Command bar buttons & automatic overflow */
    DmToolbarLabelMode lbl_mode = p->toolbar_labels;
    if (lbl_mode == DM_TOOLBAR_LABELS_AUTO) {
        lbl_mode = (cw < dm_ui_scale_px(1080, dpi, sc))
            ? DM_TOOLBAR_LABELS_ICONS
            : DM_TOOLBAR_LABELS_ICONS_TEXT;
    }

    int32_t overflow_w = dm_ui_scale_px(32, dpi, sc);
    int32_t btn_gap = dm_ui_scale_px(4, dpi, sc);
    int32_t btn_top = out->command_bar.top + dm_ui_scale_px(4, dpi, sc);
    int32_t btn_bot = out->command_bar.bottom - dm_ui_scale_px(4, dpi, sc);
    int32_t max_cmd_right = cw - pad - overflow_w - btn_gap;
    int32_t cursor_x = pad;

    const DmCommandId *tb = p->toolbar_items;
    size_t tb_count = p->toolbar_count;
    bool overflow_started = false;

    for (size_t i = 0; i < tb_count && i < DM_MAX_TOOLBAR_ITEMS; ++i) {
        DmCommandId id = tb[i];
        int32_t w = measure_command_width(id, lbl_mode, dpi, sc, compact);
        if (!overflow_started && (cursor_x + w <= max_cmd_right)) {
            if (id == DM_CMD_SEPARATOR && out->toolbar_visible_count == 0) {
                continue;
            }
            DmUiToolbarButtonRect *br = &out->toolbar_buttons[out->toolbar_visible_count++];
            br->id = id;
            br->is_separator = (id == DM_CMD_SEPARATOR);
            br->rect = (DmRect){ cursor_x, btn_top, cursor_x + w, btn_bot };
            cursor_x += w + btn_gap;
        } else {
            overflow_started = true;
            if (id != DM_CMD_SEPARATOR) {
                out->overflow_commands[out->overflow_count++] = id;
            }
        }
    }

    /* Strip trailing visible separator if overflow started right after it */
    while (out->toolbar_visible_count > 0 &&
           out->toolbar_buttons[out->toolbar_visible_count - 1].is_separator) {
        --out->toolbar_visible_count;
    }

    out->has_overflow = (out->overflow_count > 0);
    if (out->has_overflow) {
        out->overflow_btn_rect = (DmRect){ cw - pad - overflow_w, btn_top, cw - pad, btn_bot };
    }

    /* Body panes: maintain minimum usable gallery width before collapsing optional panes */
    int32_t body_top = out->location_bar.bottom;
    int32_t body_bot = ch - status_h;
    if (body_bot < body_top + 60) body_bot = body_top + 60;

    int32_t min_gallery_w = dm_ui_scale_px(360, dpi, sc);
    int32_t splitter_w = dm_ui_scale_px(5, dpi, sc);
    int32_t nav_w = dm_ui_scale_px(p->nav_width_dip > 0 ? p->nav_width_dip : 240, dpi, sc);
    int32_t insp_w = dm_ui_scale_px(p->inspector_width_dip > 0 ? p->inspector_width_dip : 340, dpi, sc);

    bool want_nav = p->show_nav_pane;
    bool want_insp = p->show_inspector_pane && !p->is_home_view;

    int32_t rem_w = cw;
    if (want_nav && (rem_w - nav_w - splitter_w < min_gallery_w)) {
        want_nav = false;
    }
    if (want_nav) {
        rem_w -= (nav_w + splitter_w);
    }
    if (want_insp && (rem_w - insp_w - splitter_w < min_gallery_w)) {
        want_insp = false;
    }

    out->nav_visible = want_nav;
    out->inspector_visible = want_insp;

    int32_t g_left = 0;
    int32_t g_right = cw;

    if (want_nav) {
        out->nav_rect = (DmRect){ 0, body_top, nav_w, body_bot };
        out->nav_splitter_rect = (DmRect){ nav_w, body_top, nav_w + splitter_w, body_bot };
        g_left = nav_w + splitter_w;
    }
    if (want_insp) {
        out->inspector_rect = (DmRect){ cw - insp_w, body_top, cw, body_bot };
        out->inspector_splitter_rect = (DmRect){ cw - insp_w - splitter_w, body_top, cw - insp_w, body_bot };
        g_right = cw - insp_w - splitter_w;
        int32_t ip = dm_ui_scale_px(12, dpi, sc);
        int32_t stage_h = ((body_bot - body_top) * 52) / 100;
        if (stage_h < dm_ui_scale_px(160, dpi, sc)) stage_h = dm_ui_scale_px(160, dpi, sc);
        out->inspector_stage_rect = (DmRect){
            out->inspector_rect.left + ip,
            out->inspector_rect.top + ip,
            out->inspector_rect.right - ip,
            out->inspector_rect.top + ip + stage_h
        };
    }

    out->gallery_rect = (DmRect){ g_left, body_top, g_right, body_bot };
    int32_t gw = g_right - g_left;
    int32_t gh = body_bot - body_top;

    /* Card geometry */
    if (p->is_home_view) {
        out->card_w = dm_ui_scale_px(320, dpi, sc);
        out->card_h = dm_ui_scale_px(compact ? 84 : 96, dpi, sc);
        out->card_gap = dm_ui_scale_px(compact ? 10 : 14, dpi, sc);
    } else {
        int32_t base_w = 188;
        int32_t base_h = 186;
        if (p->tile_size == DM_TILE_SMALL) {
            base_w = 148;
            base_h = 152;
        } else if (p->tile_size == DM_TILE_LARGE) {
            base_w = 248;
            base_h = 232;
        } else if (p->tile_size == DM_TILE_AUTO) {
            base_w = (gw > dm_ui_scale_px(900, dpi, sc)) ? 210 : 176;
            base_h = base_w;
        }
        out->card_w = dm_ui_scale_px(base_w, dpi, sc);
        out->card_h = dm_ui_scale_px(base_h, dpi, sc);
        out->card_gap = dm_ui_scale_px(compact ? 10 : 14, dpi, sc);
    }

    int32_t usable_w = gw - 2 * pad;
    if (usable_w < out->card_w) {
        out->cols = 1;
        out->card_w = usable_w > 80 ? usable_w : 80;
    } else {
        out->cols = (usable_w + out->card_gap) / (out->card_w + out->card_gap);
        if (out->cols < 1) out->cols = 1;
    }

    int32_t header_offset = p->is_home_view ? dm_ui_scale_px(44, dpi, sc) : (p->show_prep_banner ? dm_ui_scale_px(38, dpi, sc) : pad);
    out->cards_top_offset = header_offset;
    size_t rows = (p->item_count == 0) ? 0 : ((p->item_count + (size_t)out->cols - 1) / (size_t)out->cols);
    int32_t total_h = header_offset + pad;
    if (rows > 0) {
        total_h += (int32_t)rows * out->card_h + (int32_t)(rows - 1) * out->card_gap;
    }
    out->content_height = total_h;
    out->max_scroll_y = (total_h > gh) ? (total_h - gh) : 0;

    int32_t sy = p->scroll_y;
    if (sy < 0) sy = 0;
    if (sy > out->max_scroll_y) sy = out->max_scroll_y;
    out->clamped_scroll_y = sy;
}

bool dm_ui_rect_contains(DmRect r, int32_t x, int32_t y) {
    return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}

bool dm_ui_card_rect(const DmUiLayout *layout, size_t item_index, DmRect *out_rect) {
    if (!layout || !out_rect || layout->cols <= 0) return false;
    int32_t col = (int32_t)(item_index % (size_t)layout->cols);
    int32_t row = (int32_t)(item_index / (size_t)layout->cols);
    int32_t y_base = layout->gallery_rect.top + layout->cards_top_offset - layout->clamped_scroll_y;
    int32_t x = layout->gallery_rect.left + layout->pad + col * (layout->card_w + layout->card_gap);
    int32_t y = y_base + row * (layout->card_h + layout->card_gap);
    *out_rect = (DmRect){ x, y, x + layout->card_w, y + layout->card_h };
    return true;
}

bool dm_ui_card_is_visible(const DmUiLayout *layout, size_t item_index) {
    DmRect r;
    if (!dm_ui_card_rect(layout, item_index, &r)) return false;
    return r.bottom > layout->gallery_rect.top && r.top < layout->gallery_rect.bottom &&
           r.right > layout->gallery_rect.left && r.left < layout->gallery_rect.right;
}

DmFocusTier dm_ui_card_focus_tier(const DmUiLayout *layout, size_t item_index) {
    if (!layout ||
        layout->gallery_rect.right <= layout->gallery_rect.left ||
        layout->gallery_rect.bottom <= layout->gallery_rect.top) {
        return DM_FOCUS_COLD;
    }
    DmRect r;
    if (!dm_ui_card_rect(layout, item_index, &r)) {
        return DM_FOCUS_COLD;
    }
    if (r.right <= layout->gallery_rect.left || r.left >= layout->gallery_rect.right) {
        return DM_FOCUS_COLD;
    }
    if (r.bottom > layout->gallery_rect.top && r.top < layout->gallery_rect.bottom) {
        return DM_FOCUS_HOT;
    }
    int32_t row_stride = layout->card_h + layout->card_gap;
    if (row_stride > 0 &&
        r.top >= layout->gallery_rect.bottom &&
        (r.top - row_stride) < layout->gallery_rect.bottom) {
        return DM_FOCUS_WARM;
    }
    return DM_FOCUS_COLD;
}

int dm_ui_hit_test_card(const DmUiLayout *layout, size_t item_count, int32_t mx, int32_t my) {
    if (!layout || !dm_ui_rect_contains(layout->gallery_rect, mx, my)) {
        return -1;
    }
    for (size_t i = 0; i < item_count; ++i) {
        DmRect r;
        if (dm_ui_card_rect(layout, i, &r) && dm_ui_rect_contains(r, mx, my)) {
            return (int)i;
        }
    }
    return -1;
}

DmCommandId dm_ui_hit_test_toolbar(const DmUiLayout *layout, int32_t mx, int32_t my, bool *out_is_overflow) {
    if (out_is_overflow) *out_is_overflow = false;
    if (!layout) return DM_CMD_NONE;
    if (layout->has_overflow && dm_ui_rect_contains(layout->overflow_btn_rect, mx, my)) {
        if (out_is_overflow) *out_is_overflow = true;
        return DM_CMD_NONE;
    }
    for (size_t i = 0; i < layout->toolbar_visible_count; ++i) {
        if (layout->toolbar_buttons[i].is_separator) continue;
        if (dm_ui_rect_contains(layout->toolbar_buttons[i].rect, mx, my)) {
            return layout->toolbar_buttons[i].id;
        }
    }
    return DM_CMD_NONE;
}

void dm_ui_compute_card_overlay_rects(
    DmRect card_rect,
    int32_t dpi,
    int32_t ui_scale_pct,
    bool has_playback_controls,
    bool is_video,
    bool is_audio,
    DmCardOverlayRects *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));

    int32_t pad = dm_ui_scale_px(8, dpi, ui_scale_pct);
    int32_t btn = dm_ui_scale_px(26, dpi, ui_scale_pct);
    int32_t gap = dm_ui_scale_px(5, dpi, ui_scale_pct);
    int32_t text_area_h = dm_ui_scale_px(42, dpi, ui_scale_pct);

    int32_t media_top = card_rect.top + pad;
    int32_t media_bot = card_rect.bottom - text_area_h;
    int32_t media_left = card_rect.left + pad;
    int32_t media_right = card_rect.right - pad;
    if (media_bot <= media_top + btn + 4 || media_right <= media_left + btn * 2) {
        return;
    }

    int32_t bx = media_left + 4;
    int32_t by = media_bot - btn - 4;
    if (has_playback_controls) {
        out->play_pause_rect = (DmRect){ bx, by, bx + btn, by + btn };
        bx += btn + gap;
        out->loop_mode_rect = (DmRect){ bx, by, bx + btn, by + btn };
    }

    out->quicklook_rect = (DmRect){ media_right - btn - 4, media_top + 4, media_right - 4, media_top + 4 + btn };

    if (is_video) {
        int32_t bw = dm_ui_scale_px(48, dpi, ui_scale_pct);
        int32_t bh = dm_ui_scale_px(18, dpi, ui_scale_pct);
        out->speaker_or_muted_rect = (DmRect){ media_left + 4, media_top + 4, media_left + 4 + bw, media_top + 4 + bh };
    } else if (is_audio) {
        out->speaker_or_muted_rect = (DmRect){ media_left + 4, media_top + 4, media_left + 4 + btn, media_top + 4 + btn };
    }
}

DmCardOverlayHit dm_ui_hit_test_card_overlay(
    const DmCardOverlayRects *overlays,
    int32_t mx,
    int32_t my) {
    if (!overlays) return DM_OVERLAY_NONE;
    if (overlays->play_pause_rect.right > overlays->play_pause_rect.left &&
        dm_ui_rect_contains(overlays->play_pause_rect, mx, my)) {
        return DM_OVERLAY_PLAY_PAUSE;
    }
    if (overlays->loop_mode_rect.right > overlays->loop_mode_rect.left &&
        dm_ui_rect_contains(overlays->loop_mode_rect, mx, my)) {
        return DM_OVERLAY_LOOP_MODE;
    }
    if (overlays->quicklook_rect.right > overlays->quicklook_rect.left &&
        dm_ui_rect_contains(overlays->quicklook_rect, mx, my)) {
        return DM_OVERLAY_QUICKLOOK;
    }
    if (overlays->speaker_or_muted_rect.right > overlays->speaker_or_muted_rect.left &&
        dm_ui_rect_contains(overlays->speaker_or_muted_rect, mx, my)) {
        return DM_OVERLAY_SPEAKER;
    }
    return DM_OVERLAY_NONE;
}

