#ifndef DM_WATCHER_H
#define DM_WATCHER_H

#include "dm_types.h"

typedef struct DmWatcher DmWatcher;

typedef void (*DmWatcherCallback)(const char *changed_path, bool is_removal, void *user_data);

bool dm_watcher_start(const char *folder_path, DmWatcherCallback callback, void *user_data, DmWatcher **out_watcher);
void dm_watcher_stop(DmWatcher *watcher);

#endif /* DM_WATCHER_H */
