#include "dm_navigation.h"
#include "dm_paths.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void dm_nav_history_init(DmNavHistory *hist, size_t max_entries) {
    if (!hist) return;
    memset(hist, 0, sizeof(*hist));
    dm_nav_history_set_limit(hist, max_entries);
}

void dm_nav_history_set_limit(DmNavHistory *hist, size_t max_entries) {
    if (!hist) return;
    if (max_entries < 2) max_entries = 2;
    if (max_entries > DM_NAV_MAX_HISTORY) max_entries = DM_NAV_MAX_HISTORY;
    hist->max_entries = max_entries;
    if (hist->count > hist->max_entries) {
        size_t drop = hist->count - hist->max_entries;
        memmove(hist->items[0], hist->items[drop], hist->max_entries * sizeof(hist->items[0]));
        hist->count = hist->max_entries;
        hist->cursor = (hist->cursor >= drop) ? (hist->cursor - drop) : 0;
    }
}

void dm_nav_history_clear(DmNavHistory *hist) {
    if (!hist) return;
    size_t lim = hist->max_entries;
    memset(hist, 0, sizeof(*hist));
    hist->max_entries = lim > 0 ? lim : 20;
}

bool dm_nav_history_push(DmNavHistory *hist, const char *path) {
    if (!hist || !path || !*path) return false;
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(path, norm, sizeof(norm))) {
        return false;
    }
    if (hist->max_entries < 2 || hist->max_entries > DM_NAV_MAX_HISTORY) {
        hist->max_entries = 20;
    }

    if (hist->count > 0 && dm_strcasecmp_ascii(hist->items[hist->cursor], norm) == 0) {
        return true;
    }

    if (hist->count > 0 && hist->cursor + 1 < hist->count) {
        hist->count = hist->cursor + 1;
    }

    if (hist->count >= hist->max_entries) {
        memmove(hist->items[0], hist->items[1], (hist->max_entries - 1) * sizeof(hist->items[0]));
        hist->count = hist->max_entries - 1;
        if (hist->cursor > 0) --hist->cursor;
    }

    size_t idx = hist->count;
    dm_copy_str(hist->items[idx], sizeof(hist->items[idx]), norm);
    hist->count = idx + 1;
    hist->cursor = idx;
    return true;
}

bool dm_nav_history_can_back(const DmNavHistory *hist) {
    return hist && hist->count > 1 && hist->cursor > 0;
}

bool dm_nav_history_can_forward(const DmNavHistory *hist) {
    return hist && hist->count > 0 && (hist->cursor + 1) < hist->count;
}

bool dm_nav_history_back(DmNavHistory *hist, char *out_path, size_t out_cap) {
    if (!dm_nav_history_can_back(hist) || !out_path || out_cap == 0) {
        return false;
    }
    --hist->cursor;
    dm_copy_str(out_path, out_cap, hist->items[hist->cursor]);
    return true;
}

bool dm_nav_history_forward(DmNavHistory *hist, char *out_path, size_t out_cap) {
    if (!dm_nav_history_can_forward(hist) || !out_path || out_cap == 0) {
        return false;
    }
    ++hist->cursor;
    dm_copy_str(out_path, out_cap, hist->items[hist->cursor]);
    return true;
}

const char *dm_nav_history_current(const DmNavHistory *hist) {
    if (!hist || hist->count == 0 || hist->cursor >= hist->count) {
        return "";
    }
    return hist->items[hist->cursor];
}

bool dm_nav_split_breadcrumbs(
    const char *folder_path,
    DmBreadcrumb *out_crumbs,
    size_t max_crumbs,
    size_t *out_count
) {
    if (!folder_path || !*folder_path || !out_crumbs || max_crumbs == 0 || !out_count) {
        return false;
    }
    *out_count = 0;

    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(folder_path, norm, sizeof(norm))) {
        return false;
    }

    size_t count = 0;
    size_t len = strlen(norm);
    size_t pos = 0;

    /* Drive root e.g. C:\ or C:/ */
    if (len >= 2 && isalpha((unsigned char)norm[0]) && norm[1] == ':') {
        size_t root_len = (len >= 3 && (norm[2] == '\\' || norm[2] == '/')) ? 3 : 2;
        if (count < max_crumbs) {
            dm_copy_str(out_crumbs[count].full_path, sizeof(out_crumbs[count].full_path), norm);
            if (root_len == 3) {
                out_crumbs[count].full_path[3] = '\0';
            } else {
                out_crumbs[count].full_path[2] = '\0';
            }
            snprintf(out_crumbs[count].label, sizeof(out_crumbs[count].label), "%c:", (char)toupper((unsigned char)norm[0]));
            ++count;
        }
        pos = root_len;
    } else if (len > 2 && ((norm[0] == '\\' && norm[1] == '\\') || (norm[0] == '/' && norm[1] == '/'))) {
        /* UNC path \\server\share\... */
        const char *p = norm + 2;
        const char *s1 = strpbrk(p, "\\/");
        if (!s1) {
            dm_copy_str(out_crumbs[0].label, sizeof(out_crumbs[0].label), norm);
            dm_copy_str(out_crumbs[0].full_path, sizeof(out_crumbs[0].full_path), norm);
            *out_count = 1;
            return true;
        }
        const char *s2 = strpbrk(s1 + 1, "\\/");
        size_t share_len = s2 ? (size_t)(s2 - norm) : len;
        if (share_len >= sizeof(out_crumbs[0].full_path)) share_len = sizeof(out_crumbs[0].full_path) - 1;
        memcpy(out_crumbs[0].full_path, norm, share_len);
        out_crumbs[0].full_path[share_len] = '\0';
        dm_copy_str(out_crumbs[0].label, sizeof(out_crumbs[0].label), out_crumbs[0].full_path);
        count = 1;
        pos = s2 ? (size_t)(s2 - norm + 1) : len;
    } else if (norm[0] == '/') {
        dm_copy_str(out_crumbs[0].label, sizeof(out_crumbs[0].label), "/");
        dm_copy_str(out_crumbs[0].full_path, sizeof(out_crumbs[0].full_path), "/");
        count = 1;
        pos = 1;
    }

    while (pos < len && count < max_crumbs) {
        while (pos < len && (norm[pos] == '\\' || norm[pos] == '/')) {
            ++pos;
        }
        if (pos >= len) break;
        size_t start = pos;
        while (pos < len && norm[pos] != '\\' && norm[pos] != '/') {
            ++pos;
        }
        size_t seg_len = pos - start;
        if (seg_len > 0) {
            size_t lbl_copy = seg_len < sizeof(out_crumbs[count].label) - 1
                ? seg_len
                : sizeof(out_crumbs[count].label) - 1;
            memcpy(out_crumbs[count].label, norm + start, lbl_copy);
            out_crumbs[count].label[lbl_copy] = '\0';

            size_t path_copy = pos < sizeof(out_crumbs[count].full_path) - 1
                ? pos
                : sizeof(out_crumbs[count].full_path) - 1;
            memcpy(out_crumbs[count].full_path, norm, path_copy);
            out_crumbs[count].full_path[path_copy] = '\0';
            ++count;
        }
    }

    *out_count = count;
    return count > 0;
}

typedef struct DmSortCtx {
    DmSortKey key;
    bool asc;
    bool folders_first;
} DmSortCtx;

static DmSortCtx g_sort_ctx;

static int compare_media_entries_cb(const void *pa, const void *pb) {
    const DmMediaEntry *a = (const DmMediaEntry *)pa;
    const DmMediaEntry *b = (const DmMediaEntry *)pb;

    if (g_sort_ctx.folders_first) {
        bool fa = (a->kind == DM_MEDIA_FOLDER);
        bool fb = (b->kind == DM_MEDIA_FOLDER);
        if (fa != fb) {
            return fa ? -1 : 1;
        }
    }

    int cmp = 0;
    switch (g_sort_ctx.key) {
        case DM_SORT_TYPE:
            cmp = dm_strcasecmp_ascii(dm_media_kind_label(a->kind), dm_media_kind_label(b->kind));
            if (cmp == 0) {
                cmp = dm_strcasecmp_ascii(a->file_name, b->file_name);
            }
            break;
        case DM_SORT_DATE:
            if (a->mtime < b->mtime) cmp = -1;
            else if (a->mtime > b->mtime) cmp = 1;
            else cmp = dm_strcasecmp_ascii(a->file_name, b->file_name);
            break;
        case DM_SORT_SIZE:
            if (a->file_size < b->file_size) cmp = -1;
            else if (a->file_size > b->file_size) cmp = 1;
            else cmp = dm_strcasecmp_ascii(a->file_name, b->file_name);
            break;
        case DM_SORT_NAME:
        default:
            cmp = dm_strcasecmp_ascii(a->file_name, b->file_name);
            break;
    }

    return g_sort_ctx.asc ? cmp : -cmp;
}

void dm_sort_media_entries(
    DmMediaEntry *entries,
    size_t count,
    DmSortKey sort_key,
    bool ascending,
    bool folders_first
) {
    if (!entries || count < 2) {
        return;
    }
    g_sort_ctx.key = sort_key;
    g_sort_ctx.asc = ascending;
    g_sort_ctx.folders_first = folders_first;
    qsort(entries, count, sizeof(DmMediaEntry), compare_media_entries_cb);
}

size_t dm_filter_media_entries(
    const DmMediaEntry *all_entries,
    size_t all_count,
    const char *search_query,
    DmMediaKind kind_filter,
    bool show_folders,
    size_t *out_indices,
    size_t max_indices
) {
    if (!all_entries || !out_indices || max_indices == 0) {
        return 0;
    }
    size_t out_count = 0;
    for (size_t i = 0; i < all_count && out_count < max_indices; ++i) {
        const DmMediaEntry *ent = &all_entries[i];
        if (ent->kind == DM_MEDIA_FOLDER && !show_folders) {
            continue;
        }
        if (kind_filter != DM_MEDIA_UNKNOWN && ent->kind != kind_filter) {
            continue;
        }
        if (search_query && *search_query && !dm_str_contains_ci(ent->file_name, search_query)) {
            continue;
        }
        out_indices[out_count++] = i;
    }
    return out_count;
}

int dm_find_entry_index_by_path(
    const DmMediaEntry *all_entries,
    const size_t *visible_indices,
    size_t visible_count,
    const char *target_path
) {
    if (!all_entries || !visible_indices || !target_path || !*target_path) {
        return -1;
    }
    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(target_path, norm, sizeof(norm))) {
        dm_copy_str(norm, sizeof(norm), target_path);
    }
    for (size_t vi = 0; vi < visible_count; ++vi) {
        size_t idx = visible_indices[vi];
        if (dm_strcasecmp_ascii(all_entries[idx].file_path, norm) == 0) {
            return (int)vi;
        }
    }
    return -1;
}
