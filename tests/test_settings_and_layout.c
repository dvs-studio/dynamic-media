#include "dm_preview_scheduler.h"
#include "dm_settings.h"
#include "dm_ui_layout.h"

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
    MockKvPair pairs[16];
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

    /* 3. Bounded Preview Scheduler, selection priority, stale-token rejection, 5s playback */
    DmPreviewScheduler sched;
    dm_scheduler_init(&sched, 2, 1024);

    uint64_t r1 = 0, r2 = 0, r3 = 0;
    DM_CHECK(dm_scheduler_enqueue(&sched, 0, "C:\\dir\\a.mp4", false, 320, 15, &r1));
    DM_CHECK(dm_scheduler_enqueue(&sched, 1, "C:\\dir\\b.mp4", false, 320, 15, &r2));
    DM_CHECK(dm_scheduler_enqueue(&sched, 2, "C:\\dir\\c.mp4", true,  320, 15, &r3));

    DmPreviewJob j1, j2, j3;
    DM_CHECK(dm_scheduler_pop_next(&sched, &j1));
    DM_CHECK(j1.entry_index == 2); /* Selected card takes highest priority */
    DM_CHECK(dm_scheduler_pop_next(&sched, &j2));
    DM_CHECK(!dm_scheduler_pop_next(&sched, &j3)); /* Concurrency cap = 2 respected */

    dm_scheduler_job_finished(&sched);
    DM_CHECK(dm_scheduler_pop_next(&sched, &j3));

    /* 3-factor stale rejection */
    DM_CHECK(dm_scheduler_should_accept_result(&sched, sched.folder_generation, r3, "C:\\dir\\c.mp4", r3, "C:\\dir\\c.mp4"));
    DM_CHECK(!dm_scheduler_should_accept_result(&sched, sched.folder_generation - 1, r3, "C:\\dir\\c.mp4", r3, "C:\\dir\\c.mp4"));
    DM_CHECK(!dm_scheduler_should_accept_result(&sched, sched.folder_generation, r1, "C:\\dir\\c.mp4", r3, "C:\\dir\\c.mp4"));
    DM_CHECK(!dm_scheduler_should_accept_result(&sched, sched.folder_generation, r3, "C:\\dir\\other.mp4", r3, "C:\\dir\\c.mp4"));

    /* Memory budget tracking */
    dm_scheduler_account_alloc(&sched, 2048);
    DM_CHECK(dm_scheduler_over_budget(&sched));
    dm_scheduler_account_free(&sched, 1500);
    DM_CHECK(!dm_scheduler_over_budget(&sched));

    /* Video 5s non-loop playback vs animated image loop */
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

    DM_CHECK(dm_scheduler_step_card_playback(&vp, 2600, true));
    DM_CHECK(vp.current_frame_idx == 1);
    DM_CHECK(!vp.finished_segment);
    dm_scheduler_step_card_playback(&vp, 2600, true);
    DM_CHECK(vp.finished_segment);
    DM_CHECK(vp.current_frame_idx == 1); /* Holds final frame; never loops video */
    free(vp.media.frames);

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

    DM_CHECK(dm_scheduler_step_card_playback(&gp, 110, true));
    DM_CHECK(gp.current_frame_idx == 1);
    DM_CHECK(dm_scheduler_step_card_playback(&gp, 110, true));
    DM_CHECK(gp.current_frame_idx == 0); /* Looped back cleanly */
    DM_CHECK(!gp.finished_segment);
    free(gp.media.frames);

    printf("test_settings_and_layout: PASSED\n");
    return 0;
}
