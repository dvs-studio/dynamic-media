#include "dm_gallery_input.h"
#include "dm_icons.h"
#include "dm_paths.h"
#include "dm_preview_scheduler.h"
#include "dm_resampler.h"
#include "dm_settings.h"
#include "dm_still_preview.h"
#include "dm_theme.h"
#include "dm_ui_layout.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

#define DM_CHECK(cond)                                                          \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "CHECK FAILED (%s:%d): %s\n", __FILE__, __LINE__,   \
                    #cond);                                                     \
            return 1;                                                           \
        }                                                                       \
    } while (0)

typedef struct MockKvPair {
    const char *key;
    const char *val;
} MockKvPair;

typedef struct MockStore {
    MockKvPair pairs[24];
    size_t count;
} MockStore;

static bool mock_get_fn(void *ctx, const char *key, char *out_val, size_t out_cap) {
    const MockStore *st = (const MockStore *)ctx;
    for (size_t i = 0; i < st->count; ++i) {
        if (strcmp(st->pairs[i].key, key) == 0) {
            snprintf(out_val, out_cap, "%s", st->pairs[i].val);
            return true;
        }
    }
    return false;
}

static void get_temp_ini_path(char *out, size_t cap) {
#ifdef _WIN32
    char tmp[DM_MAX_PATH];
    GetTempPathA(sizeof(tmp), tmp);
    snprintf(out, cap, "%sdm_test_defaults_%lu.ini", tmp, (unsigned long)GetCurrentProcessId());
#else
    snprintf(out, cap, "/tmp/dm_test_defaults.ini");
#endif
}

int main(void) {
    /* 1. 3-tier settings precedence & fixed 5s/muted contract */
    char ini_path[DM_MAX_PATH];
    get_temp_ini_path(ini_path, sizeof(ini_path));
    FILE *fp = fopen(ini_path, "wb");
    DM_CHECK(fp != NULL);
    fprintf(fp,
        "[dynamic_media]\n"
        "gallery_preview_seconds=99\n"
        "gallery_preview_muted=0\n"
        "gallery.target_fps=24\n"
        "gallery.concurrent_jobs=2\n"
        "appearance.tile_size=large\n"
        "navigation.history_limit=1\n"
    );
    fclose(fp);

    MockStore store;
    memset(&store, 0, sizeof(store));
    store.pairs[store.count++] = (MockKvPair){ "gallery.target_fps", "999" }; /* invalid -> fallback/keep valid */
    store.pairs[store.count++] = (MockKvPair){ "appearance.tile_size", "small" }; /* store overrides INI */
    store.pairs[store.count++] = (MockKvPair){ "toolbar.layout", "sep,back,sep,sep,back,browse_location,djv,everything,bogus_cmd,settings,sep" };
    store.pairs[store.count++] = (MockKvPair){ "gallery_preview_seconds", "30" };
    store.pairs[store.count++] = (MockKvPair){ "gallery_preview_muted", "false" };
    store.pairs[store.count++] = (MockKvPair){ "integrations.djv_exe_path", "C:\\Tools\\DJV2\\bin\\djv.exe" };
    store.pairs[store.count++] = (MockKvPair){ "integrations.everything_exe_path", "C:\\Tools\\Everything\\Everything.exe" };

    DmSettings s;
    DM_CHECK(dm_settings_load_all(&s, ini_path, mock_get_fn, &store));
    remove(ini_path);

    DM_CHECK(s.gallery_preview_seconds == 5);
    DM_CHECK(s.gallery_preview_muted == true);
    DM_CHECK(s.concurrent_jobs == 2);
    DM_CHECK(s.target_fps == DM_GALLERY_DEFAULT_FPS); /* invalid 999 falls back cleanly to default 15 */
    DM_CHECK(s.tile_size == DM_TILE_SMALL);
    DM_CHECK(s.history_limit == 5); /* clamped from 1 to min 5 */
    DM_CHECK(strcmp(s.djv_exe_path, "C:\\Tools\\DJV2\\bin\\djv.exe") == 0);
    DM_CHECK(strcmp(s.everything_exe_path, "C:\\Tools\\Everything\\Everything.exe") == 0);
    DM_CHECK(s.loop_mode == DM_LOOP_INFINITE);
    DM_CHECK(s.audio_hover_preview_enabled == true);
    DM_CHECK(s.audio_preview_volume_pct == 30);
    DM_CHECK(s.ctrl_click_reveals_explorer == true);

    /* Quality presets */
    dm_settings_apply_quality_preset(&s, DM_QUALITY_EFFICIENT);
    DM_CHECK(s.thumb_max_dim == 192 && s.target_fps == 12 && s.concurrent_jobs == 1 && s.max_preview_dim == 240 && s.preview_memory_mb == 48);
    dm_settings_apply_quality_preset(&s, DM_QUALITY_HIGH);
    DM_CHECK(s.thumb_max_dim == 384 && s.target_fps == 24 && s.concurrent_jobs == 1 && s.max_preview_dim == 480 && s.preview_memory_mb == 128);
    dm_settings_apply_quality_preset(&s, DM_QUALITY_BALANCED);
    DM_CHECK(s.thumb_max_dim == 256 && s.target_fps == 15 && s.concurrent_jobs == 2 && s.max_preview_dim == 320 && s.preview_memory_mb == 96);

    /* Legacy key migrations + explicit precedence */
    MockStore mig_store;
    memset(&mig_store, 0, sizeof(mig_store));
    mig_store.pairs[mig_store.count++] = (MockKvPair){ "gallery.loop_animated_images", "0" };
    mig_store.pairs[mig_store.count++] = (MockKvPair){ "appearance.theme", "light" };
    DM_CHECK(dm_settings_load_all(&s, NULL, mock_get_fn, &mig_store));
    DM_CHECK(s.loop_mode == DM_LOOP_OFF);
    DM_CHECK(s.theme_preset == DM_PRESET_ARCTIC_SLATE);

    mig_store.pairs[mig_store.count++] = (MockKvPair){ "gallery.loop_mode", "infinite" };
    mig_store.pairs[mig_store.count++] = (MockKvPair){ "appearance.theme_preset", "carbon_cyan" };
    DM_CHECK(dm_settings_load_all(&s, NULL, mock_get_fn, &mig_store));
    DM_CHECK(s.loop_mode == DM_LOOP_INFINITE);
    DM_CHECK(s.theme_preset == DM_PRESET_CARBON_CYAN);

    /* Reload main store to restore toolbar/settings expectations */
    DM_CHECK(dm_settings_load_all(&s, NULL, mock_get_fn, &store));

    /* Toolbar deduplication & separator cleanup */
    DM_CHECK(s.toolbar_count == 6);
    DM_CHECK(s.toolbar_items[0] == DM_CMD_BACK);
    DM_CHECK(s.toolbar_items[1] == DM_CMD_SEPARATOR);
    DM_CHECK(s.toolbar_items[2] == DM_CMD_BROWSE_LOCATION);
    DM_CHECK(s.toolbar_items[3] == DM_CMD_DJV);
    DM_CHECK(s.toolbar_items[4] == DM_CMD_EVERYTHING);
    DM_CHECK(s.toolbar_items[5] == DM_CMD_SETTINGS);

    char csv[256];
    DM_CHECK(dm_toolbar_serialize_layout(s.toolbar_items, s.toolbar_count, csv, sizeof(csv)));
    DM_CHECK(strcmp(csv, "back,sep,browse_location,djv,everything,settings") == 0);

    /* Category reset isolation */
    s.confirm_clear_cache = false;
    s.show_hidden = true;
    dm_settings_reset_category(&s, DM_SCAT_NAVIGATION);
    DM_CHECK(s.show_hidden == false);
    DM_CHECK(s.confirm_clear_cache == false);

    dm_settings_reset_category(&s, DM_SCAT_QUICKLOOK);
    DM_CHECK(s.djv_exe_path[0] == '\0');
    DM_CHECK(s.everything_exe_path[0] == '\0');
    DM_CHECK(s.confirm_clear_cache == false);

    dm_settings_reset_all(&s);
    DM_CHECK(s.confirm_clear_cache == true);
    DM_CHECK(s.toolbar_count > 5);

    /* 2. DPI-aware layout solver, overflow, pane collapse, & card hit-testing */
    DM_CHECK(dm_ui_scale_px(100, 96, 0) == 100);
    DM_CHECK(dm_ui_scale_px(100, 144, 0) == 150);
    DM_CHECK(dm_ui_scale_px(100, 192, 0) == 200);
    DM_CHECK(dm_ui_scale_px(100, 96, 150) == 150); /* UI scale override */

    DmUiLayoutParams lp;
    memset(&lp, 0, sizeof(lp));
    lp.client_w = 1320;
    lp.client_h = 840;
    lp.dpi = 96;
    lp.ui_scale_pct = 0;
    lp.density = DM_DENSITY_COMFORTABLE;
    lp.tile_size = DM_TILE_MEDIUM;
    lp.toolbar_labels = DM_TOOLBAR_LABELS_AUTO;
    lp.is_home_view = false;
    lp.show_nav_pane = true;
    lp.show_inspector_pane = true;
    lp.show_status_bar = true;
    lp.nav_width_dip = 240;
    lp.inspector_width_dip = 340;
    lp.item_count = 12;
    lp.scroll_y = 0;
    lp.toolbar_items = s.toolbar_items;
    lp.toolbar_count = s.toolbar_count;

    DmUiLayout lay;
    dm_ui_compute_layout(&lp, &lay);
    DM_CHECK(lay.nav_visible);
    DM_CHECK(lay.inspector_visible);
    DM_CHECK(lay.gallery_rect.right - lay.gallery_rect.left >= 360);
    DM_CHECK(lay.cols >= 2);

    DmRect c0;
    DM_CHECK(dm_ui_card_rect(&lay, 0, &c0));
    DM_CHECK(dm_ui_hit_test_card(&lay, 12, (c0.left + c0.right) / 2, (c0.top + c0.bottom) / 2) == 0);

    /* Card overlay rects & hit testing (video vs audio) */
    DmCardOverlayRects ov_vid, ov_aud;
    dm_ui_compute_card_overlay_rects(c0, 96, 0, true, true, false, &ov_vid);
    DM_CHECK(dm_ui_hit_test_card_overlay(&ov_vid,
        (ov_vid.play_pause_rect.left + ov_vid.play_pause_rect.right) / 2,
        (ov_vid.play_pause_rect.top + ov_vid.play_pause_rect.bottom) / 2) == DM_OVERLAY_PLAY_PAUSE);
    DM_CHECK(dm_ui_hit_test_card_overlay(&ov_vid,
        (ov_vid.loop_mode_rect.left + ov_vid.loop_mode_rect.right) / 2,
        (ov_vid.loop_mode_rect.top + ov_vid.loop_mode_rect.bottom) / 2) == DM_OVERLAY_LOOP_MODE);
    DM_CHECK(dm_ui_hit_test_card_overlay(&ov_vid,
        (ov_vid.quicklook_rect.left + ov_vid.quicklook_rect.right) / 2,
        (ov_vid.quicklook_rect.top + ov_vid.quicklook_rect.bottom) / 2) == DM_OVERLAY_QUICKLOOK);
    DM_CHECK(dm_ui_hit_test_card_overlay(&ov_vid, c0.left + 2, c0.bottom - 2) == DM_OVERLAY_NONE);

    dm_ui_compute_card_overlay_rects(c0, 96, 0, false, false, true, &ov_aud);
    DM_CHECK(dm_ui_hit_test_card_overlay(&ov_aud,
        (ov_aud.speaker_or_muted_rect.left + ov_aud.speaker_or_muted_rect.right) / 2,
        (ov_aud.speaker_or_muted_rect.top + ov_aud.speaker_or_muted_rect.bottom) / 2) == DM_OVERLAY_SPEAKER);

    /* Home view uses header offset cleanly for hit testing */
    lp.is_home_view = true;
    dm_ui_compute_layout(&lp, &lay);
    DM_CHECK(!lay.inspector_visible);
    DM_CHECK(dm_ui_card_rect(&lay, 0, &c0));
    DM_CHECK(dm_ui_hit_test_card(&lay, 4, c0.left + 10, c0.top + 10) == 0);

    /* Narrow window collapses optional panes & triggers toolbar overflow */
    lp.is_home_view = false;
    lp.client_w = 540;
    dm_ui_compute_layout(&lp, &lay);
    DM_CHECK(!lay.nav_visible);
    DM_CHECK(!lay.inspector_visible);
    DM_CHECK(lay.gallery_rect.right - lay.gallery_rect.left == 540);
    DM_CHECK(lay.has_overflow);
    DM_CHECK(lay.overflow_count > 0);

    /* 3. Bounded Preview Scheduler, selection priority, memory reservation, stale-token rejection, loop modes */
    /* The scheduler has a 2,048-entry queue; keep this multi-megabyte object off the 1 MiB Windows stack. */
    DmPreviewScheduler *sched = (DmPreviewScheduler *)calloc(1, sizeof(*sched));
    DM_CHECK(sched != NULL);
    dm_scheduler_init(sched, 2, DM_DEFAULT_CACHE_MEMORY_BUDGET_BYTES);

    uint64_t r1 = 0, r2 = 0, r3 = 0;
    DM_CHECK(dm_scheduler_enqueue(sched, 0, "C:\\dir\\a.mp4", false, 320, 15, &r1));
    DM_CHECK(dm_scheduler_enqueue(sched, 1, "C:\\dir\\b.mp4", false, 320, 15, &r2));
    DM_CHECK(dm_scheduler_enqueue(sched, 2, "C:\\dir\\c.mp4", true,  320, 15, &r3));

    DmPreviewJob j1, j2, j3;
    DM_CHECK(dm_scheduler_pop_next(sched, &j1));
    DM_CHECK(j1.entry_index == 2); /* Selected card takes highest priority */
    DM_CHECK(j1.reserved_bytes > 0);
    DM_CHECK(dm_scheduler_pop_next(sched, &j2));
    DM_CHECK(!dm_scheduler_pop_next(sched, &j3)); /* Concurrency cap = 2 respected */

    dm_scheduler_release_reservation(sched, j1.reserved_bytes);
    dm_scheduler_job_finished(sched);
    DM_CHECK(dm_scheduler_pop_next(sched, &j3));
    dm_scheduler_release_reservation(sched, j2.reserved_bytes);
    dm_scheduler_release_reservation(sched, j3.reserved_bytes);
    dm_scheduler_job_finished(sched);
    dm_scheduler_job_finished(sched);

    /* Tight memory budget reservation blocks pop cleanly until memory is released */
    size_t est = dm_scheduler_estimate_job_bytes(320, 15, 5000);
    DM_CHECK(est > 1024);
    dm_scheduler_init(sched, 2, est + 1024);
    DM_CHECK(dm_scheduler_enqueue(sched, 0, "C:\\dir\\m1.mp4", false, 320, 15, &r1));
    DM_CHECK(dm_scheduler_enqueue(sched, 1, "C:\\dir\\m2.mp4", false, 320, 15, &r2));
    DM_CHECK(dm_scheduler_pop_next(sched, &j1));
    DM_CHECK(!dm_scheduler_pop_next(sched, &j2)); /* Blocked by memory budget despite 2-job concurrency */
    dm_scheduler_release_reservation(sched, j1.reserved_bytes);
    dm_scheduler_job_finished(sched);
    DM_CHECK(dm_scheduler_pop_next(sched, &j2));
    dm_scheduler_release_reservation(sched, j2.reserved_bytes);
    dm_scheduler_job_finished(sched);

    /* 3-factor stale rejection */
    DM_CHECK(dm_scheduler_should_accept_result(sched, sched->folder_generation, r2, "C:\\dir\\m2.mp4", r2, "C:\\dir\\m2.mp4"));
    DM_CHECK(!dm_scheduler_should_accept_result(sched, sched->folder_generation - 1, r2, "C:\\dir\\m2.mp4", r2, "C:\\dir\\m2.mp4"));
    DM_CHECK(!dm_scheduler_should_accept_result(sched, sched->folder_generation, r1, "C:\\dir\\m2.mp4", r2, "C:\\dir\\m2.mp4"));
    DM_CHECK(!dm_scheduler_should_accept_result(sched, sched->folder_generation, r2, "C:\\dir\\other.mp4", r2, "C:\\dir\\m2.mp4"));

    /* Memory budget tracking */
    dm_scheduler_init(sched, 2, 1024);
    dm_scheduler_account_alloc(sched, 2048);
    DM_CHECK(dm_scheduler_over_budget(sched));
    dm_scheduler_account_free(sched, 1500);
    DM_CHECK(!dm_scheduler_over_budget(sched));

    /* Video 5s non-loop under DM_LOOP_SOURCE vs infinite predecoded wrap under DM_LOOP_INFINITE & paused */
    DmCardPreviewState vp;
    memset(&vp, 0, sizeof(vp));
    vp.ready = true;
    vp.media.kind = DM_MEDIA_VIDEO;
    vp.media.is_animated = true;
    vp.media.loop_count = -1;
    vp.media.frame_count = 2;
    vp.media.frames = (DmFrame *)calloc(2, sizeof(DmFrame));
    vp.media.frames[0].delay_ms = 2500;
    vp.media.frames[0].pts_ms = 0;
    vp.media.frames[1].delay_ms = 2500;
    vp.media.frames[1].pts_ms = 2500;

    DM_CHECK(dm_scheduler_step_card_playback(&vp, 2600, DM_LOOP_SOURCE));
    DM_CHECK(vp.current_frame_idx == 1);
    DM_CHECK(!vp.finished_segment);
    dm_scheduler_step_card_playback(&vp, 2600, DM_LOOP_SOURCE);
    DM_CHECK(vp.finished_segment);
    DM_CHECK(vp.current_frame_idx == 1); /* Holds final frame in DM_LOOP_SOURCE */

    dm_scheduler_restart_card_segment(&vp);
    DM_CHECK(!vp.finished_segment && vp.current_frame_idx == 0);
    DM_CHECK(dm_scheduler_step_card_playback(&vp, 2600, DM_LOOP_INFINITE));
    DM_CHECK(vp.current_frame_idx == 1);
    DM_CHECK(dm_scheduler_step_card_playback(&vp, 2600, DM_LOOP_INFINITE));
    DM_CHECK(vp.current_frame_idx == 0); /* Repeats predecoded 5s frames infinitely without finishing */
    DM_CHECK(!vp.finished_segment);
    DM_CHECK(vp.loops_completed >= 1);

    vp.paused = true;
    DM_CHECK(!dm_scheduler_step_card_playback(&vp, 2600, DM_LOOP_INFINITE));
    DM_CHECK(vp.current_frame_idx == 0); /* Pause freezes frame */
    free(vp.media.frames);

    /* Animated GIF loop source vs off */
    DmCardPreviewState gp;
    memset(&gp, 0, sizeof(gp));
    gp.ready = true;
    gp.media.kind = DM_MEDIA_GIF;
    gp.media.is_animated = true;
    gp.media.loop_count = 0; /* infinite */
    gp.media.frame_count = 2;
    gp.media.frames = (DmFrame *)calloc(2, sizeof(DmFrame));
    gp.media.frames[0].delay_ms = 100;
    gp.media.frames[1].delay_ms = 100;

    DM_CHECK(dm_scheduler_step_card_playback(&gp, 110, DM_LOOP_SOURCE));
    DM_CHECK(gp.current_frame_idx == 1);
    DM_CHECK(dm_scheduler_step_card_playback(&gp, 110, DM_LOOP_SOURCE));
    DM_CHECK(gp.current_frame_idx == 0);
    DM_CHECK(!gp.finished_segment);

    dm_scheduler_restart_card_segment(&gp);
    DM_CHECK(dm_scheduler_step_card_playback(&gp, 110, DM_LOOP_OFF));
    dm_scheduler_step_card_playback(&gp, 110, DM_LOOP_OFF);
    DM_CHECK(gp.finished_segment && gp.current_frame_idx == 1);
    free(gp.media.frames);

    /* 4. Theme presets, HEX roundtrip, WCAG contrast & custom warning */
    uint32_t parsed_rgb = 0;
    char hex_out[16];
    DM_CHECK(dm_theme_parse_hex_rgb("#3B82F6", &parsed_rgb));
    DM_CHECK(parsed_rgb == 0x3B82F6u);
    dm_theme_format_hex_rgb(parsed_rgb, hex_out, sizeof(hex_out));
    DM_CHECK(strcmp(hex_out, "#3B82F6") == 0);
    DM_CHECK(!dm_theme_parse_hex_rgb("nothex", &parsed_rgb));

    DM_CHECK(fabs(dm_theme_contrast_ratio(0xFFFFFFu, 0x000000u) - 21.0) < 0.1);

    DmThemePalette p_dark, p_light, p_cyan, p_forest, p_sand;
    dm_theme_get_preset_palette(DM_PRESET_GRAPHITE_STUDIO, &p_dark);
    dm_theme_get_preset_palette(DM_PRESET_ARCTIC_SLATE, &p_light);
    dm_theme_get_preset_palette(DM_PRESET_CARBON_CYAN, &p_cyan);
    dm_theme_get_preset_palette(DM_PRESET_FOREST_NIGHT, &p_forest);
    dm_theme_get_preset_palette(DM_PRESET_WARM_SAND, &p_sand);
    DM_CHECK(p_dark.is_dark && !p_light.is_dark && p_cyan.is_dark && p_forest.is_dark && p_sand.is_dark);
    DM_CHECK(p_dark.text_contrast_ratio >= 4.5);
    DM_CHECK(p_light.text_contrast_ratio >= 4.5);
    DM_CHECK(p_cyan.text_contrast_ratio >= 4.5);
    DM_CHECK(p_forest.text_contrast_ratio >= 4.5);
    DM_CHECK(p_sand.text_contrast_ratio >= 4.5);
    DM_CHECK(p_cyan.accent != p_dark.accent);
    DM_CHECK(p_forest.window_bg != p_dark.window_bg);

    DmSettings custom_s;
    dm_settings_init_defaults(&custom_s);
    custom_s.theme_preset = DM_PRESET_CUSTOM;
    dm_copy_str(custom_s.custom_bg_hex, sizeof(custom_s.custom_bg_hex), "#F5F5F5");
    dm_copy_str(custom_s.custom_surface1_hex, sizeof(custom_s.custom_surface1_hex), "#FFFFFF");
    custom_s.text_colour_mode = DM_TEXT_AUTO;
    DmThemePalette resolved;
    dm_theme_resolve_palette(&custom_s, &resolved);
    DM_CHECK(!resolved.is_dark);
    DM_CHECK(resolved.text_contrast_ratio >= 4.5);
    DM_CHECK(!resolved.low_contrast_warning);

    /* Low contrast manual warning check */
    custom_s.text_colour_mode = DM_TEXT_CUSTOM;
    dm_copy_str(custom_s.text_primary_custom_hex, sizeof(custom_s.text_primary_custom_hex), "#E5E5E5");
    dm_theme_resolve_palette(&custom_s, &resolved);
    DM_CHECK(resolved.low_contrast_warning);
    DM_CHECK(resolved.text_contrast_ratio < 4.5);

    /* 5. Complete SVG/PNG vector icon registry */
    DM_CHECK(dm_icon_registry_is_complete());
    DM_CHECK(dm_icon_for_command(DM_CMD_BACK) == DM_ICON_BACK);
    DM_CHECK(dm_icon_for_command(DM_CMD_QUICKLOOK) == DM_ICON_QUICKLOOK);
    DM_CHECK(dm_icon_for_command(DM_CMD_DJV) == DM_ICON_DJV);

    /* 6. True premultiplied-alpha resampler (area downscale + bilinear upscale) */
    uint8_t src4x4[4 * 4 * 4];
    for (int y = 0; y < 4; ++y) {
        for (int x = 0; x < 4; ++x) {
            uint8_t *px = src4x4 + (y * 4 + x) * 4;
            if (x < 2) {
                px[0] = 255; px[1] = 255; px[2] = 255; px[3] = 255;
            } else {
                px[0] = 0; px[1] = 0; px[2] = 0; px[3] = 0;
            }
        }
    }
    uint8_t *down2x2 = dm_resample_bgra_auto(src4x4, 4, 4, 2, 2);
    DM_CHECK(down2x2 != NULL);
    DM_CHECK(down2x2[0] == 255 && down2x2[3] == 255);
    DM_CHECK(down2x2[4 + 3] == 0);
    free(down2x2);

    uint8_t src2x1[2 * 4] = { 255, 255, 255, 255,   0, 0, 0, 0 };
    uint8_t *down1x1 = dm_resample_bgra_auto(src2x1, 2, 1, 1, 1);
    DM_CHECK(down1x1 != NULL);
    DM_CHECK(down1x1[3] >= 127 && down1x1[3] <= 128);
    DM_CHECK(down1x1[0] >= 250 && down1x1[1] >= 250 && down1x1[2] >= 250);
    free(down1x1);

    uint8_t *up4x4 = dm_resample_bgra_auto(src2x1, 2, 1, 4, 2);
    DM_CHECK(up4x4 != NULL);
    free(up4x4);

    /* 7. Selected Still Preview LRU Cache (2 slots + 32 MiB cap + stale rejection) */
    DmStillPreviewCache scache;
    dm_still_cache_init(&scache);
    uint8_t *p1 = (uint8_t *)calloc(1, 64 * 64 * 4);
    uint8_t *p2 = (uint8_t *)calloc(1, 64 * 64 * 4);
    uint8_t *p3 = (uint8_t *)calloc(1, 64 * 64 * 4);
    DM_CHECK(dm_still_cache_insert(&scache, "C:\\a.png", 10, 100, 1280, 2000, 1000, 64, 64, p1));
    DM_CHECK(dm_still_cache_insert(&scache, "C:\\b.png", 10, 200, 1280, 2000, 1000, 64, 64, p2));
    DM_CHECK(dm_still_cache_find(&scache, "C:\\a.png", 10, 100, 1000) != NULL); /* touch a.png so b.png becomes LRU */
    DM_CHECK(dm_still_cache_insert(&scache, "C:\\c.png", 10, 300, 1280, 2000, 1000, 64, 64, p3));
    DM_CHECK(dm_still_cache_find(&scache, "C:\\b.png", 10, 200, 1000) == NULL); /* b.png evicted */
    DM_CHECK(dm_still_cache_find(&scache, "C:\\a.png", 10, 100, 1000) != NULL);
    DM_CHECK(dm_still_cache_find(&scache, "C:\\c.png", 10, 300, 1000) != NULL);

    uint64_t sreq = dm_still_cache_begin_request(&scache, "C:\\c.png");
    DM_CHECK(dm_still_cache_accept_request(&scache, sreq, "C:\\c.png"));
    uint64_t sreq2 = dm_still_cache_begin_request(&scache, "C:\\a.png");
    DM_CHECK(!dm_still_cache_accept_request(&scache, sreq, "C:\\c.png"));
    DM_CHECK(dm_still_cache_accept_request(&scache, sreq2, "C:\\a.png"));
    dm_still_cache_clear(&scache);

    /* 8. Gallery Input Classification, Selection, Range, Multi-select Drag & Threshold */
    DM_CHECK(dm_gallery_input_click_action(true,  true, false, true)  == DM_CLICK_OVERLAY_HANDLE);
    DM_CHECK(dm_gallery_input_click_action(false, true, false, true)  == DM_CLICK_REVEAL_EXPLORER);
    DM_CHECK(dm_gallery_input_click_action(false, true, false, false) == DM_CLICK_SELECT_TOGGLE);
    DM_CHECK(dm_gallery_input_click_action(false, false, true, true)  == DM_CLICK_SELECT_RANGE);
    DM_CHECK(dm_gallery_input_click_action(false, false, false, true) == DM_CLICK_SELECT_SINGLE);

    DmMediaEntry gitems[4];
    memset(gitems, 0, sizeof(gitems));
    int anchor = -1;
    DM_CHECK(dm_gallery_input_apply_selection(gitems, 4, 1, DM_CLICK_SELECT_SINGLE, &anchor) == 1);
    DM_CHECK(gitems[1].selected && anchor == 1);
    DM_CHECK(dm_gallery_input_apply_selection(gitems, 4, 3, DM_CLICK_SELECT_RANGE, &anchor) == 3);
    DM_CHECK(gitems[1].selected && gitems[2].selected && gitems[3].selected && !gitems[0].selected);

    /* Multi-select outbound drag keeps all selected items when pressed card is already selected */
    size_t drag_idxs[4];
    size_t dcount = dm_gallery_input_collect_drag_indices(gitems, 4, 2, drag_idxs, 4);
    DM_CHECK(dcount == 3);
    DM_CHECK(drag_idxs[0] == 1 && drag_idxs[1] == 2 && drag_idxs[2] == 3);

    /* Dragging unselected item collects only that item */
    dcount = dm_gallery_input_collect_drag_indices(gitems, 4, 0, drag_idxs, 4);
    DM_CHECK(dcount == 1 && drag_idxs[0] == 0);

    DM_CHECK(!dm_gallery_input_exceeds_drag_threshold(10, 10, 12, 12, 4, 4));
    DM_CHECK(dm_gallery_input_exceeds_drag_threshold(10, 10, 15, 10, 4, 4));

    /* 9. Focus Tiers (HOT/WARM/COLD), Multi-Row Unlimited Playback Queue, Warm 0.6x Pacing & Compositor */
    DmUiLayoutParams flp = lp;
    flp.client_w = 1320;
    flp.client_h = 720;
    flp.is_home_view = false;
    flp.tile_size = DM_TILE_MEDIUM;
    flp.item_count = 40;
    flp.scroll_y = 0;
    DmUiLayout flay;
    dm_ui_compute_layout(&flp, &flay);
    DM_CHECK(flay.cols >= 2);
    DM_CHECK(dm_ui_card_focus_tier(&flay, 0) == DM_FOCUS_HOT);

    size_t first_warm = 0;
    size_t first_cold = 0;
    for (size_t i = 0; i < 40; ++i) {
        DmFocusTier t = dm_ui_card_focus_tier(&flay, i);
        if (t == DM_FOCUS_WARM && first_warm == 0) first_warm = i;
        if (first_warm > 0 && t == DM_FOCUS_COLD && first_cold == 0) first_cold = i;
    }
    DM_CHECK(first_warm >= (size_t)flay.cols);
    DM_CHECK(first_cold > first_warm);
    DM_CHECK(dm_ui_card_focus_tier(&flay, first_warm + (size_t)flay.cols) == DM_FOCUS_COLD);

    /* Scrolling past the top rows transitions scrolled-off rows to COLD */
    flp.scroll_y = (flay.card_h + flay.card_gap) * 2;
    dm_ui_compute_layout(&flp, &flay);
    DM_CHECK(dm_ui_card_focus_tier(&flay, 0) == DM_FOCUS_COLD);

    /* Enqueue 12 HOT + WARM items cleanly (no 4-card cap) & COLD ignored */
    dm_scheduler_init(sched, 2, DM_DEFAULT_CACHE_MEMORY_BUDGET_BYTES);
    uint64_t cold_id = 999;
    DM_CHECK(!dm_scheduler_enqueue_tiered(sched, 99, "C:\\dir\\cold.mp4", false, DM_FOCUS_COLD, 320, 15, &cold_id));
    for (size_t i = 0; i < 12; ++i) {
        char fbuf[64];
        snprintf(fbuf, sizeof(fbuf), "C:\\dir\\clip_%02zu.mp4", i);
        uint64_t rid = 0;
        DmFocusTier tier = (i < 8) ? DM_FOCUS_HOT : DM_FOCUS_WARM;
        bool is_sel = (i == 6);
        DM_CHECK(dm_scheduler_enqueue_tiered(sched, i, fbuf, is_sel, tier, 320, 15, &rid));
        DM_CHECK(rid > 0);
    }
    DM_CHECK(sched->queue_count == 12);

    /* Pop order: selected HOT (6), remaining HOT before WARM */
    DmPreviewJob tjob;
    DM_CHECK(dm_scheduler_pop_next(sched, &tjob));
    DM_CHECK(tjob.entry_index == 6);
    dm_scheduler_release_reservation(sched, tjob.reserved_bytes);
    dm_scheduler_job_finished(sched);

    size_t popped_warm_at = 0;
    for (size_t k = 1; k < 12; ++k) {
        DM_CHECK(dm_scheduler_pop_next(sched, &tjob));
        if (tjob.focus_tier == DM_FOCUS_WARM && popped_warm_at == 0) {
            popped_warm_at = k;
        }
        dm_scheduler_release_reservation(sched, tjob.reserved_bytes);
        dm_scheduler_job_finished(sched);
    }
    DM_CHECK(popped_warm_at == 8);

    /* Tiered playback pacing: WARM runs at ~0.6x HOT */
    DmCardPreviewState hot_st, warm_st;
    memset(&hot_st, 0, sizeof(hot_st));
    memset(&warm_st, 0, sizeof(warm_st));
    hot_st.ready = true;
    warm_st.ready = true;
    hot_st.media.kind = warm_st.media.kind = DM_MEDIA_GIF;
    hot_st.media.is_animated = warm_st.media.is_animated = true;
    hot_st.media.loop_count = warm_st.media.loop_count = 0;
    hot_st.media.frame_count = warm_st.media.frame_count = 10;
    hot_st.media.frames = (DmFrame *)calloc(10, sizeof(DmFrame));
    warm_st.media.frames = (DmFrame *)calloc(10, sizeof(DmFrame));
    for (size_t i = 0; i < 10; ++i) {
        hot_st.media.frames[i].delay_ms = 100;
        warm_st.media.frames[i].delay_ms = 100;
    }
    for (int tick = 0; tick < 5; ++tick) {
        dm_scheduler_step_card_playback_tiered(&hot_st, 100, DM_LOOP_INFINITE, DM_FOCUS_HOT);
        dm_scheduler_step_card_playback_tiered(&warm_st, 100, DM_LOOP_INFINITE, DM_FOCUS_WARM);
    }
    DM_CHECK(hot_st.current_frame_idx == 5);
    DM_CHECK(warm_st.current_frame_idx == 3);
    DM_CHECK(!dm_scheduler_step_card_playback_tiered(&warm_st, 100, DM_LOOP_INFINITE, DM_FOCUS_COLD));
    free(hot_st.media.frames);
    free(warm_st.media.frames);

    /* Transparent BGRA composite onto backdrop must prevent cyan/transparent halo bleed */
    uint8_t dirty_transparent[2 * 4] = {
        255, 255, 0, 0,    /* Pure transparent cyan RGB=(0,255,255), alpha=0 */
        0, 0, 255, 255     /* Opaque red RGB=(255,0,0), alpha=255 */
    };
    uint8_t *comp_bg = dm_composite_bgra_over_rgb(dirty_transparent, 2, 1, 0x203040u);
    DM_CHECK(comp_bg != NULL);
    DM_CHECK(comp_bg[2] == 0x20 && comp_bg[1] == 0x30 && comp_bg[0] == 0x40 && comp_bg[3] == 255);
    DM_CHECK(comp_bg[6] == 255 && comp_bg[5] == 0 && comp_bg[4] == 0 && comp_bg[7] == 255);
    free(comp_bg);

    /* 10. Audio delay v2 migration, video cache presets, & new v1.x setting keys */
    MockStore adv_store;
    memset(&adv_store, 0, sizeof(adv_store));
    adv_store.pairs[adv_store.count++] = (MockKvPair){ "audio.hover_delay_ms", "1500" };
    adv_store.pairs[adv_store.count++] = (MockKvPair){ "audio.preview_loop", "1" };
    adv_store.pairs[adv_store.count++] = (MockKvPair){ "video.cache_preset", "economy" };
    adv_store.pairs[adv_store.count++] = (MockKvPair){ "navigation.show_other_files", "1" };
    adv_store.pairs[adv_store.count++] = (MockKvPair){ "models.thumb_size_px", "768" };
    adv_store.pairs[adv_store.count++] = (MockKvPair){ "integrations.djv_sequence_fps", "60" };
    DM_CHECK(dm_settings_load_all(&s, NULL, mock_get_fn, &adv_store));
    DM_CHECK(s.audio_hover_delay_ms == 300); /* legacy 1500ms migrated cleanly to 300ms */
    DM_CHECK(s.audio_preview_loop == true);
    DM_CHECK(s.video_cache_preset == DM_VCACHE_ECONOMY);
    DM_CHECK(s.show_other_files == true);
    DM_CHECK(s.models_thumb_size_px == 768);
    DM_CHECK(s.djv_sequence_fps == 60);

    adv_store.pairs[adv_store.count++] = (MockKvPair){ "settings.audio_delay_v2", "1" };
    DM_CHECK(dm_settings_load_all(&s, NULL, mock_get_fn, &adv_store));
    DM_CHECK(s.audio_hover_delay_ms == 1500); /* explicit v2 override honored */

    dm_settings_apply_video_cache_preset(&s, DM_VCACHE_ECONOMY);
    DM_CHECK(s.video_cache_fps == 6 && s.video_cache_max_dim_px == 160);
    dm_settings_apply_video_cache_preset(&s, DM_VCACHE_BALANCED);
    DM_CHECK(s.video_cache_fps == 8 && s.video_cache_max_dim_px == 240);
    dm_settings_apply_video_cache_preset(&s, DM_VCACHE_HIGH);
    DM_CHECK(s.video_cache_fps == 15 && s.video_cache_max_dim_px == 480);

    /* 11. DWM chrome color derivation, BGR COLORREF conversion, contrast & 3D model settings */
    DM_CHECK(dm_rgb_to_colorref(0x123456u) == 0x563412u);
    DM_CHECK(dm_colorref_to_rgb(0x563412u) == 0x123456u);

    DmThemeChromeColors cc_dark, cc_light;
    dm_theme_compute_chrome_colors(&p_dark, &cc_dark);
    dm_theme_compute_chrome_colors(&p_light, &cc_light);
    DM_CHECK(cc_dark.dark_mode_hint == true);
    DM_CHECK(cc_light.dark_mode_hint == false);
    DM_CHECK(cc_dark.active_border_rgb != cc_dark.inactive_border_rgb);
    DM_CHECK(cc_light.active_border_rgb != cc_light.inactive_border_rgb);
    DM_CHECK(cc_dark.caption_colorref == dm_rgb_to_colorref(cc_dark.caption_rgb));
    DM_CHECK(dm_theme_contrast_ratio(cc_dark.caption_rgb, cc_dark.text_rgb) >= 4.5);
    DM_CHECK(dm_theme_contrast_ratio(cc_light.caption_rgb, cc_light.text_rgb) >= 4.5);

    MockStore mdl_store;
    memset(&mdl_store, 0, sizeof(mdl_store));
    mdl_store.pairs[mdl_store.count++] = (MockKvPair){ "models.default_renderer", "blender" };
    mdl_store.pairs[mdl_store.count++] = (MockKvPair){ "models.prefer_shell_thumbnail", "1" };
    DM_CHECK(dm_settings_load_all(&s, NULL, mock_get_fn, &mdl_store));
    DM_CHECK(s.models_default_renderer == DM_MODEL_RENDERER_BLENDER);
    DM_CHECK(s.models_prefer_shell_thumbnail == true);

    dm_settings_reset_category(&s, DM_SCAT_CACHE);
    DM_CHECK(s.models_default_renderer == DM_MODEL_RENDERER_BUILTIN);
    DM_CHECK(s.models_prefer_shell_thumbnail == false);

    /* Custom font profile & compact metrics resolution */
    DmSettings font_s;
    dm_settings_init_defaults(&font_s);
    font_s.font_profile = DM_FONT_COMPACT_STUDIO;
    DmThemePalette font_pal;
    dm_theme_resolve_palette(&font_s, &font_pal);
    DM_CHECK(font_pal.compact_metrics == true);

    font_s.font_profile = DM_FONT_CUSTOM;
    dm_copy_str(font_s.font_ui_custom, sizeof(font_s.font_ui_custom), "Inter");
    dm_copy_str(font_s.font_heading_custom, sizeof(font_s.font_heading_custom), "Inter SemiBold");
    dm_copy_str(font_s.font_mono_custom, sizeof(font_s.font_mono_custom), "JetBrains Mono");
    dm_theme_resolve_palette(&font_s, &font_pal);
    DM_CHECK(font_pal.compact_metrics == false);
    DM_CHECK(strcmp(font_pal.ui_font, "Inter") == 0);
    DM_CHECK(strcmp(font_pal.heading_font, "Inter SemiBold") == 0);
    DM_CHECK(strcmp(font_pal.mono_font, "JetBrains Mono") == 0);

    free(sched);
    printf("test_settings_and_layout: PASSED\n");
    return 0;
}
