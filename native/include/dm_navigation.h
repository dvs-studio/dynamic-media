#ifndef DM_NAVIGATION_H
#define DM_NAVIGATION_H

#include "dm_types.h"

#define DM_NAV_MAX_HISTORY 100
#define DM_NAV_MAX_BREADCRUMBS 32

typedef struct DmNavHistory {
    char items[DM_NAV_MAX_HISTORY][DM_MAX_PATH];
    size_t count;
    size_t cursor; /* Index of current location when count > 0 */
    size_t max_entries;
} DmNavHistory;

typedef struct DmBreadcrumb {
    char label[DM_MAX_NAME];
    char full_path[DM_MAX_PATH];
} DmBreadcrumb;

void dm_nav_history_init(DmNavHistory *hist, size_t max_entries);
void dm_nav_history_set_limit(DmNavHistory *hist, size_t max_entries);
void dm_nav_history_clear(DmNavHistory *hist);
bool dm_nav_history_push(DmNavHistory *hist, const char *path);
bool dm_nav_history_can_back(const DmNavHistory *hist);
bool dm_nav_history_can_forward(const DmNavHistory *hist);
bool dm_nav_history_back(DmNavHistory *hist, char *out_path, size_t out_cap);
bool dm_nav_history_forward(DmNavHistory *hist, char *out_path, size_t out_cap);
const char *dm_nav_history_current(const DmNavHistory *hist);

bool dm_nav_split_breadcrumbs(
    const char *folder_path,
    DmBreadcrumb *out_crumbs,
    size_t max_crumbs,
    size_t *out_count
);

void dm_sort_media_entries(
    DmMediaEntry *entries,
    size_t count,
    DmSortKey sort_key,
    bool ascending,
    bool folders_first
);

size_t dm_filter_media_entries(
    const DmMediaEntry *all_entries,
    size_t all_count,
    const char *search_query,
    DmMediaKind kind_filter,
    bool show_folders,
    size_t *out_indices,
    size_t max_indices
);

int dm_find_entry_index_by_path(
    const DmMediaEntry *all_entries,
    const size_t *visible_indices,
    size_t visible_count,
    const char *target_path
);

#endif /* DM_NAVIGATION_H */
