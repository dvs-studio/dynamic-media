#include "dm_navigation.h"
#include "dm_paths.h"
#include "dm_quicklook.h"
#include "dm_settings.h"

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

    /* 2. Breadcrumbs splitting: Windows drive, UNC, POSIX */
    DmBreadcrumb crumbs[DM_NAV_MAX_BREADCRUMBS];
    size_t ccount = 0;
    DM_CHECK(dm_nav_split_breadcrumbs("C:\\Projects\\Demo\\Shots", crumbs, DM_NAV_MAX_BREADCRUMBS, &ccount));
    DM_CHECK(ccount == 4);
    DM_CHECK(strcmp(crumbs[0].label, "C:") == 0);
    DM_CHECK(strcmp(crumbs[3].label, "Shots") == 0);

    DM_CHECK(dm_nav_split_breadcrumbs("\\\\nas01\\media\\renders", crumbs, DM_NAV_MAX_BREADCRUMBS, &ccount));
    DM_CHECK(ccount == 2);
#ifdef _WIN32
    DM_CHECK(strcmp(crumbs[0].label, "\\\\nas01\\media") == 0);
#else
    DM_CHECK(strcmp(crumbs[0].label, "//nas01/media") == 0);
#endif
    DM_CHECK(strcmp(crumbs[1].label, "renders") == 0);

#ifndef _WIN32
    /* POSIX breadcrumb parsing is validated only on POSIX; Windows drive/UNC paths above remain covered. */
    DM_CHECK(dm_nav_split_breadcrumbs("/home/artist/clips", crumbs, DM_NAV_MAX_BREADCRUMBS, &ccount));
    DM_CHECK(ccount == 4);
    DM_CHECK(strcmp(crumbs[0].label, "/") == 0);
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

    printf("test_navigation_quicklook: PASSED\n");
    return 0;
}
