#include "dm_watcher.h"
#include "dm_paths.h"

#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>

struct DmWatcher {
    char folder_path[DM_MAX_PATH];
    DmWatcherCallback callback;
    void *user_data;
    HANDLE dir_handle;
    HANDLE stop_event;
    HANDLE thread_handle;
};

static DWORD WINAPI watcher_thread_proc(LPVOID param) {
    DmWatcher *w = (DmWatcher *)param;
    uint8_t buffer[16384];
    OVERLAPPED ov;
    memset(&ov, 0, sizeof(ov));
    ov.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!ov.hEvent) {
        return 1;
    }

    for (;;) {
        ResetEvent(ov.hEvent);
        DWORD bytes_returned = 0;
        BOOL ok = ReadDirectoryChangesW(
            w->dir_handle,
            buffer,
            sizeof(buffer),
            FALSE,
            FILE_NOTIFY_CHANGE_FILE_NAME |
            FILE_NOTIFY_CHANGE_SIZE |
            FILE_NOTIFY_CHANGE_LAST_WRITE,
            &bytes_returned,
            &ov,
            NULL
        );
        if (!ok) {
            break;
        }

        HANDLE handles[2] = { w->stop_event, ov.hEvent };
        DWORD wait_res = WaitForMultipleObjects(2, handles, FALSE, INFINITE);
        if (wait_res == WAIT_OBJECT_0) {
            CancelIoEx(w->dir_handle, &ov);
            break;
        }
        if (wait_res != WAIT_OBJECT_0 + 1) {
            break;
        }

        if (!GetOverlappedResult(w->dir_handle, &ov, &bytes_returned, FALSE) || bytes_returned == 0) {
            continue;
        }

        DWORD offset = 0;
        for (;;) {
            FILE_NOTIFY_INFORMATION *fni = (FILE_NOTIFY_INFORMATION *)(buffer + offset);
            int wchars = (int)(fni->FileNameLength / sizeof(WCHAR));
            if (wchars > 0 && wchars < DM_MAX_NAME - 1) {
                WCHAR wname[DM_MAX_NAME];
                memcpy(wname, fni->FileName, (size_t)wchars * sizeof(WCHAR));
                wname[wchars] = L'\0';

                char utf8_name[DM_MAX_NAME];
                if (WideCharToMultiByte(CP_UTF8, 0, wname, -1, utf8_name, sizeof(utf8_name), NULL, NULL) > 0) {
                    if (dm_detect_media_kind(utf8_name) != DM_MEDIA_UNKNOWN) {
                        char full_path[DM_MAX_PATH];
                        if (dm_path_join(w->folder_path, utf8_name, full_path, sizeof(full_path))) {
                            bool is_removal = (fni->Action == FILE_ACTION_REMOVED ||
                                               fni->Action == FILE_ACTION_RENAMED_OLD_NAME);
                            if (w->callback) {
                                w->callback(full_path, is_removal, w->user_data);
                            }
                        }
                    }
                }
            }
            if (fni->NextEntryOffset == 0) {
                break;
            }
            offset += fni->NextEntryOffset;
            if (offset >= bytes_returned) {
                break;
            }
        }
    }

    CloseHandle(ov.hEvent);
    return 0;
}

bool dm_watcher_start(const char *folder_path, DmWatcherCallback callback, void *user_data, DmWatcher **out_watcher) {
    if (!folder_path || !*folder_path || !callback || !out_watcher) {
        return false;
    }
    *out_watcher = NULL;

    char norm[DM_MAX_PATH];
    if (!dm_normalize_path(folder_path, norm, sizeof(norm))) {
        return false;
    }

    wchar_t wfolder[DM_MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, norm, -1, wfolder, DM_MAX_PATH) <= 0) {
        return false;
    }

    HANDLE dir_handle = CreateFileW(
        wfolder,
        FILE_LIST_DIRECTORY,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL,
        OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED,
        NULL
    );
    if (dir_handle == INVALID_HANDLE_VALUE) {
        return false;
    }

    DmWatcher *w = (DmWatcher *)calloc(1, sizeof(DmWatcher));
    if (!w) {
        CloseHandle(dir_handle);
        return false;
    }
    dm_copy_str(w->folder_path, sizeof(w->folder_path), norm);
    w->callback = callback;
    w->user_data = user_data;
    w->dir_handle = dir_handle;
    w->stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!w->stop_event) {
        CloseHandle(dir_handle);
        free(w);
        return false;
    }

    w->thread_handle = CreateThread(NULL, 0, watcher_thread_proc, w, 0, NULL);
    if (!w->thread_handle) {
        CloseHandle(w->stop_event);
        CloseHandle(dir_handle);
        free(w);
        return false;
    }

    *out_watcher = w;
    return true;
}

void dm_watcher_stop(DmWatcher *watcher) {
    if (!watcher) {
        return;
    }
    if (watcher->stop_event) {
        SetEvent(watcher->stop_event);
    }
    if (watcher->thread_handle) {
        WaitForSingleObject(watcher->thread_handle, 3000);
        CloseHandle(watcher->thread_handle);
    }
    if (watcher->stop_event) {
        CloseHandle(watcher->stop_event);
    }
    if (watcher->dir_handle && watcher->dir_handle != INVALID_HANDLE_VALUE) {
        CloseHandle(watcher->dir_handle);
    }
    free(watcher);
}

#else

struct DmWatcher {
    int unused;
};

bool dm_watcher_start(const char *folder_path, DmWatcherCallback callback, void *user_data, DmWatcher **out_watcher) {
    (void)folder_path;
    (void)callback;
    (void)user_data;
    if (out_watcher) *out_watcher = NULL;
    return false;
}

void dm_watcher_stop(DmWatcher *watcher) {
    free(watcher);
}

#endif
