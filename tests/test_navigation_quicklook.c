#include "dm_drag_source.h"
#include "dm_dragdrop.h"
#include "dm_integrations.h"
#include "dm_navigation.h"
#include "dm_paths.h"
#include "dm_quicklook.h"
#include "dm_settings.h"
#include "dm_shell_actions.h"

#include <stdio.h>
#include <string.h>

#define DM_CHECK(cond)                                                          \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "CHECK FAILED (%s:%d): %s\n", __FILE__, __LINE__,   \
                    #cond);                                                     \
            return 1;                                                           \
        }                                                                       \
    } while (0)

static DmMediaEntry make_entry(const char *name, DmMediaKind kind, int64_t size, int64_t mtime) {
    DmMediaEntry e;
    memset(&e, 0, sizeof(e));
    char raw[DM_MAX_PATH];
    snprintf(raw, sizeof(raw), "C:\\Media\\%s", name);
    if (!dm_normalize_path(raw, e.file_path, sizeof(e.file_path))) {
        dm_copy_str(e.file_path, sizeof(e.file_path), raw);
    }
    dm_copy_str(e.file_name, sizeof(e.file_name), name);
    e.kind = kind;
    e.file_size = size;
    e.mtime = mtime;
    return e;
}

int main(void) {
    /* 1. Bounded navigation history */
    DmNavHistory hist;
    dm_nav_history_init(&hist, 5);
    DM_CHECK(!dm_nav_history_can_back(&hist));
    DM_CHECK(!dm_nav_history_can_forward(&hist));

    DM_CHECK(dm_nav_history_push(&hist, "C:\\A"));
    DM_CHECK(dm_nav_history_push(&hist, "C:\\A")); /* duplicate consecutive push suppressed */
    DM_CHECK(hist.count == 1);
    DM_CHECK(dm_nav_history_push(&hist, "C:\\B"));
    DM_CHECK(dm_nav_history_push(&hist, "C:\\C"));
    DM_CHECK(dm_nav_history_can_back(&hist));
    DM_CHECK(!dm_nav_history_can_forward(&hist));

    char loc[DM_MAX_PATH];
    DM_CHECK(dm_nav_history_back(&hist, loc, sizeof(loc)));
#ifdef _WIN32
    DM_CHECK(strcmp(loc, "C:\\B") == 0);
#else
    DM_CHECK(strcmp(loc, "C:/B") == 0);
#endif
    DM_CHECK(dm_nav_history_can_forward(&hist));

    /* Pushing new destination truncates forward stack */
    DM_CHECK(dm_nav_history_push(&hist, "C:\\D"));
    DM_CHECK(!dm_nav_history_can_forward(&hist));
    DM_CHECK(hist.count == 3);

    DM_CHECK(dm_nav_history_back(&hist, loc, sizeof(loc)));
    DM_CHECK(dm_nav_history_forward(&hist, loc, sizeof(loc)));
#ifdef _WIN32
    DM_CHECK(strcmp(loc, "C:\\D") == 0);
#else
    DM_CHECK(strcmp(loc, "C:/D") == 0);
#endif

    /* Enforce max_entries clamping (limit 5) */
    DM_CHECK(dm_nav_history_push(&hist, "C:\\E"));
    DM_CHECK(dm_nav_history_push(&hist, "C:\\F"));
    DM_CHECK(dm_nav_history_push(&hist, "C:\\G"));
    DM_CHECK(dm_nav_history_push(&hist, "C:\\H"));
    DM_CHECK(hist.count == 5);

    /* 2. Breadcrumbs splitting: Windows drive, UNC, POSIX (labels + full paths) */
    DmBreadcrumb crumbs[DM_NAV_MAX_BREADCRUMBS];
    size_t ccount = 0;
    DM_CHECK(dm_nav_split_breadcrumbs("C:\\Projects\\Demo\\Shots", crumbs, DM_NAV_MAX_BREADCRUMBS, &ccount));
    DM_CHECK(ccount == 4);
    DM_CHECK(strcmp(crumbs[0].label, "C:") == 0);
    DM_CHECK(strcmp(crumbs[3].label, "Shots") == 0);
#ifdef _WIN32
    DM_CHECK(strcmp(crumbs[0].full_path, "C:\\") == 0);
    DM_CHECK(strcmp(crumbs[1].full_path, "C:\\Projects") == 0);
    DM_CHECK(strcmp(crumbs[3].full_path, "C:\\Projects\\Demo\\Shots") == 0);
#else
    DM_CHECK(strcmp(crumbs[0].full_path, "C:/") == 0);
    DM_CHECK(strcmp(crumbs[1].full_path, "C:/Projects") == 0);
    DM_CHECK(strcmp(crumbs[3].full_path, "C:/Projects/Demo/Shots") == 0);
#endif

    DM_CHECK(dm_nav_split_breadcrumbs("\\\\nas01\\media\\renders", crumbs, DM_NAV_MAX_BREADCRUMBS, &ccount));
    DM_CHECK(ccount == 2);
#ifdef _WIN32
    DM_CHECK(strcmp(crumbs[0].label, "\\\\nas01\\media") == 0);
    DM_CHECK(strcmp(crumbs[0].full_path, "\\\\nas01\\media") == 0);
    DM_CHECK(strcmp(crumbs[1].full_path, "\\\\nas01\\media\\renders") == 0);
#else
    DM_CHECK(strcmp(crumbs[0].label, "//nas01/media") == 0);
    DM_CHECK(strcmp(crumbs[0].full_path, "//nas01/media") == 0);
    DM_CHECK(strcmp(crumbs[1].full_path, "//nas01/media/renders") == 0);
#endif
    DM_CHECK(strcmp(crumbs[1].label, "renders") == 0);

#ifndef _WIN32
    /* POSIX breadcrumb parsing is validated only on POSIX; Windows drive/UNC paths above remain covered. */
    DM_CHECK(dm_nav_split_breadcrumbs("/home/artist/clips", crumbs, DM_NAV_MAX_BREADCRUMBS, &ccount));
    DM_CHECK(ccount == 4);
    DM_CHECK(strcmp(crumbs[0].label, "/") == 0);
    DM_CHECK(strcmp(crumbs[0].full_path, "/") == 0);
    DM_CHECK(strcmp(crumbs[3].label, "clips") == 0);
#endif

    /* 3. Sorting and filtering */
    DmMediaEntry items[4];
    items[0] = make_entry("zeta.mp4", DM_MEDIA_VIDEO, 400, 10);
    items[1] = make_entry("alpha_dir", DM_MEDIA_FOLDER, 0, 50);
    items[2] = make_entry("beta.png", DM_MEDIA_PNG, 100, 30);
    items[3] = make_entry("gamma.apng", DM_MEDIA_APNG, 250, 20);

    dm_sort_media_entries(items, 4, DM_SORT_NAME, true, true);
    DM_CHECK(strcmp(items[0].file_name, "alpha_dir") == 0);
    DM_CHECK(strcmp(items[1].file_name, "beta.png") == 0);
    DM_CHECK(strcmp(items[3].file_name, "zeta.mp4") == 0);

    dm_sort_media_entries(items, 4, DM_SORT_SIZE, false, true);
    DM_CHECK(strcmp(items[0].file_name, "alpha_dir") == 0);
    DM_CHECK(strcmp(items[1].file_name, "zeta.mp4") == 0);
    DM_CHECK(strcmp(items[3].file_name, "beta.png") == 0);

    dm_sort_media_entries(items, 4, DM_SORT_DATE, false, false);
    DM_CHECK(strcmp(items[0].file_name, "alpha_dir") == 0);
    DM_CHECK(strcmp(items[1].file_name, "beta.png") == 0);

    size_t vis[4];
    size_t vcount = dm_filter_media_entries(items, 4, "apng", DM_MEDIA_UNKNOWN, true, vis, 4);
    DM_CHECK(vcount == 1);
    DM_CHECK(strcmp(items[vis[0]].file_name, "gamma.apng") == 0);

    vcount = dm_filter_media_entries(items, 4, "", DM_MEDIA_UNKNOWN, false, vis, 4);
    DM_CHECK(vcount == 3); /* Folder excluded when show_folders=false */

    int found_idx = dm_find_entry_index_by_path(items, vis, vcount, "C:\\Media\\zeta.mp4");
    DM_CHECK(found_idx >= 0);

    /* 4. QuickLook Windows CommandLineToArgvW-safe quoting & command construction */
    char quoted[512];
    DM_CHECK(dm_quicklook_quote_arg("C:\\Media\\Caf\xC3\xA9 & (Take 1)\\hero \"cut\".mp4", quoted, sizeof(quoted)));
    DM_CHECK(quoted[0] == '"');
    DM_CHECK(strstr(quoted, "\\\"cut\\\"") != NULL);
    DM_CHECK(strstr(quoted, "Caf\xC3\xA9 & (Take 1)") != NULL);

    /* Trailing backslash inside quotes must be doubled */
    DM_CHECK(dm_quicklook_quote_arg("C:\\Folder With Space\\", quoted, sizeof(quoted)));
    DM_CHECK(strcmp(quoted, "\"C:\\Folder With Space\\\\\"") == 0);

    DmSettings s;
    dm_settings_init_defaults(&s);
    dm_copy_str(s.quicklook_exe_path, sizeof(s.quicklook_exe_path), "C:\\Tools\\QuickLook\\QuickLook.exe");
    dm_copy_str(s.quicklook_bridge_path, sizeof(s.quicklook_bridge_path), "C:\\Tools\\QuickLook\\QuickLook.Plugin.Bridge\\Bridge.exe");

    DmQuickLookMethod m = DM_QL_METHOD_EXE;
    char resolved_exe[DM_MAX_PATH];
    s.quicklook_method = DM_QL_METHOD_AUTO;
    DM_CHECK(dm_quicklook_resolve_method(&s, &m, resolved_exe, sizeof(resolved_exe)));
    DM_CHECK(m == DM_QL_METHOD_BRIDGE); /* Auto prefers Bridge when both configured */

    s.quicklook_bridge_path[0] = '\0';
    DM_CHECK(dm_quicklook_resolve_method(&s, &m, resolved_exe, sizeof(resolved_exe)));
    DM_CHECK(m == DM_QL_METHOD_EXE);

    char cmdline[2048];
    DM_CHECK(dm_quicklook_build_command_line(
        DM_QL_METHOD_EXE,
        s.quicklook_exe_path,
        "C:\\Projects\\My Clip (4K) & Test\\frame 01.mp4",
        cmdline,
        sizeof(cmdline)
    ));
    DM_CHECK(strstr(cmdline, "\"C:\\Tools\\QuickLook\\QuickLook.exe\"") != NULL);
    DM_CHECK(strstr(cmdline, "\"C:\\Projects\\My Clip (4K) & Test\\frame 01.mp4\"") != NULL);

    /* Relative file path must be rejected */
    DM_CHECK(!dm_quicklook_build_command_line(
        DM_QL_METHOD_EXE,
        s.quicklook_exe_path,
        "relative\\clip.mp4",
        cmdline,
        sizeof(cmdline)
    ));

    /* 5. Browse Location, DJV sequence detection/launch & Everything Search CLI */
    char browse_args[1024];
    DM_CHECK(dm_browse_build_args("C:\\Media Folder\\shot 01.mp4", browse_args, sizeof(browse_args)));
#ifdef _WIN32
    DM_CHECK(strcmp(browse_args, "/select,\"C:\\Media Folder\\shot 01.mp4\"") == 0);
#else
    DM_CHECK(strcmp(browse_args, "/select,\"C:/Media Folder/shot 01.mp4\"") == 0);
#endif
    DM_CHECK(!dm_browse_build_args("relative\\shot.mp4", browse_args, sizeof(browse_args)));

    DmMediaEntry seq_items[5];
    seq_items[0] = make_entry("shot_0001.png", DM_MEDIA_PNG, 100, 1);
    seq_items[1] = make_entry("shot_0002.png", DM_MEDIA_PNG, 100, 2);
    seq_items[2] = make_entry("shot_0003.png", DM_MEDIA_PNG, 100, 3);
    seq_items[3] = make_entry("other_plate.jpg", DM_MEDIA_JPEG, 100, 4);
    seq_items[4] = make_entry("hero_0010.png", DM_MEDIA_PNG, 100, 5);

    DmImageSequenceInfo seq_info;
    DM_CHECK(dm_djv_detect_image_sequence(seq_items, 5, 1, &seq_info));
    DM_CHECK(seq_info.is_sequence);
    DM_CHECK(seq_info.frame_count == 3);
    DM_CHECK(seq_info.first_frame == 1);
    DM_CHECK(seq_info.last_frame == 3);
    DM_CHECK(strstr(seq_info.pattern_path, "shot_[0001-0003].png") != NULL);

    DM_CHECK(!dm_djv_detect_image_sequence(seq_items, 5, 4, &seq_info));
    DM_CHECK(!seq_info.is_sequence); /* single frame does not trigger sequence prompt */
    DM_CHECK(seq_info.frame_count == 1);

    DM_CHECK(dm_djv_build_command_line(
        "C:\\Program Files\\DJV2\\bin\\djv.exe",
        "C:\\Renders\\shot_0001.png",
        cmdline,
        sizeof(cmdline)
    ));
    DM_CHECK(strstr(cmdline, "\"C:\\Program Files\\DJV2\\bin\\djv.exe\"") != NULL);
    DM_CHECK(strstr(cmdline, "\"C:\\Renders\\shot_0001.png\"") != NULL);

    DM_CHECK(dm_everything_build_command_line(
        "C:\\Program Files\\Everything\\Everything.exe",
        "C:\\Renders\\Demo Project",
        "hero",
        cmdline,
        sizeof(cmdline)
    ));
    DM_CHECK(strstr(cmdline, "\"C:\\Program Files\\Everything\\Everything.exe\"") != NULL);
    DM_CHECK(strstr(cmdline, "-path \"") != NULL);
    DM_CHECK(strstr(cmdline, "-search ") != NULL);
    DM_CHECK(strstr(cmdline, "hero") != NULL);

    /* 6. Inbound Drag-and-Drop Zone Routing & Outbound Drag / Shell Safety */
    DmDroppedPathItem drop_folder = { "C:\\Projects\\Renders", true };
    DmDropPlan plan;
    DM_CHECK(dm_dragdrop_classify_paths(DM_DROP_ZONE_GALLERY, &drop_folder, 1, &plan));
    DM_CHECK(plan.action == DM_DROP_ACTION_NAV_FOLDER);

    DmDroppedPathItem drop_bookmarks[2] = {
        { "C:\\Projects\\Renders", true },
        { "C:\\Projects\\Sprites", true }
    };
    DM_CHECK(dm_dragdrop_classify_paths(DM_DROP_ZONE_BOOKMARKS, drop_bookmarks, 2, &plan));
    DM_CHECK(plan.action == DM_DROP_ACTION_ADD_BOOKMARKS && plan.select_count == 2);

    DmDroppedPathItem drop_bm_file = { "C:\\Projects\\clip.mp4", false };
    DM_CHECK(!dm_dragdrop_classify_paths(DM_DROP_ZONE_BOOKMARKS, &drop_bm_file, 1, &plan));
    DM_CHECK(plan.action == DM_DROP_ACTION_REJECTED);

    DmDroppedPathItem drop_same_parent[2] = {
        { "C:\\Projects\\a.mp4", false },
        { "C:\\Projects\\b.png", false }
    };
    DM_CHECK(dm_dragdrop_classify_paths(DM_DROP_ZONE_GALLERY, drop_same_parent, 2, &plan));
    DM_CHECK(plan.action == DM_DROP_ACTION_OPEN_FILE_AND_SELECT && plan.select_count == 2);

    DmDroppedPathItem drop_mixed_parent[2] = {
        { "C:\\Projects\\A\\a.mp4", false },
        { "C:\\Projects\\B\\b.png", false }
    };
    DM_CHECK(!dm_dragdrop_classify_paths(DM_DROP_ZONE_GALLERY, drop_mixed_parent, 2, &plan));
    DM_CHECK(plan.action == DM_DROP_ACTION_REJECTED);

    /* Exceeding DM_MAX_DROP_ITEMS (256) rejected safely */
    DM_CHECK(!dm_dragdrop_classify_paths(DM_DROP_ZONE_GALLERY, drop_same_parent, DM_MAX_DROP_ITEMS + 1, &plan));
    DM_CHECK(plan.action == DM_DROP_ACTION_REJECTED);

    /* Cache-internal paths blocked from outbound drag & Explorer reveal */
    DM_CHECK(dm_shell_is_cache_internal_path("C:\\Media\\.Xcache\\thumbs\\abc.dmthumb"));
    DM_CHECK(!dm_shell_is_cache_internal_path("C:\\Media\\shot_001.mp4"));

    const char *good_drag_paths[2] = { "C:\\Media\\a.mp4", "C:\\Media\\b.png" };
    const char *bad_drag_paths[2] = { "C:\\Media\\a.mp4", "C:\\Media\\.Xcache\\cache.sqlite" };
    DM_CHECK(dm_drag_source_validate_paths(good_drag_paths, 2));
    DM_CHECK(!dm_drag_source_validate_paths(bad_drag_paths, 2));

    printf("test_navigation_quicklook: PASSED\n");
    return 0;
}
