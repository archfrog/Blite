#include "file_watcher.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#elif defined(__linux__)
#include <errno.h>
#include <limits.h>
#include <sys/inotify.h>
#include <unistd.h>
#endif

#include "clock.h"
#include "file_system.h"
#include "foundation/memory.h"
#include "platform/system_errors.h"
#include "platform/wide_text.h"
#include "platform/windows_path.h"

/* Changes are reported after a pause this long, but not later than the limit after the first one. */
#define PAUSE_MS 100
#define LIMIT_MS 1000

/* One watched folder. */
typedef struct WatchedFolder
{
    char *path;       /* owned */
    StringList names; /* the files in it that matter */
#ifdef _WIN32
    HANDLE handle;
#else
    int descriptor;
#endif
} WatchedFolder;

struct FileWatcher
{
    StringList paths; /* as given to file_watcher_watch */
    WatchedFolder *folders; /* owned */
    int folder_count;
    int folder_capacity;
    bool must_watch_again; /* A folder has been deleted, and perhaps created again. */
    bool has_changes;
    long long first_change;
    long long last_change;
    long long rest_until;
#ifndef _WIN32
    int inotify;
#endif
};

/* ---- what the platform has to do ---- */

static void note_change(FileWatcher *self)
{
    self->last_change = clock_milliseconds();
    if (!self->has_changes)
    {
        self->has_changes = true;
        self->first_change = self->last_change;
    }
}

#ifdef _WIN32

static bool start_watching(FileWatcher *self, WatchedFolder *folder)
{
    if (self->folder_count >= FILE_WATCHER_MAX_HANDLES)
        return false;
    wchar_t *path = windows_path_for_api(folder->path);
    /* FILE_NOTIFY_CHANGE_ATTRIBUTES: a file made read-only or writable (attrib), which changes neither contents nor time. */
    folder->handle = FindFirstChangeNotificationW(path, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_SIZE |
                                                  FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_ATTRIBUTES);
    free(path);
    return folder->handle != INVALID_HANDLE_VALUE;
}

static void stop_watching(FileWatcher *self, WatchedFolder *folder)
{
    (void)self;
    if (!FindCloseChangeNotification(folder->handle))
        SYSTEM_ERROR_WINDOWS("FindCloseChangeNotification", folder->path);
}

int file_watcher_handles(const FileWatcher *self, void **handles)
{
    for (int i = 0; i < self->folder_count; i++)
        handles[i] = self->folders[i].handle;
    return self->folder_count;
}

void file_watcher_signaled(FileWatcher *self, int index)
{
    note_change(self);
    if (!FindNextChangeNotification(self->folders[index].handle))
    {
        /* The folder is gone: its handle would be signaled forever. */
        self->must_watch_again = true;
        stop_watching(self, &self->folders[index]);
        free(self->folders[index].path);
        strlist_free(&self->folders[index].names);
        self->folders[index] = self->folders[--self->folder_count];
    }
}

#else

static bool start_watching(FileWatcher *self, WatchedFolder *folder)
{
#ifdef __linux__
    if (self->inotify < 0)
        return false;
    /* IN_ATTRIB: a file made read-only or writable (chmod), which changes neither its contents nor its time. */
    folder->descriptor = inotify_add_watch(self->inotify, folder->path, IN_MODIFY | IN_CLOSE_WRITE | IN_ATTRIB | IN_CREATE |
                                           IN_DELETE | IN_MOVED_FROM | IN_MOVED_TO | IN_ONLYDIR);
    return folder->descriptor >= 0;
#else
    (void)self;
    (void)folder;
    return 0;
#endif
}

static void stop_watching(FileWatcher *self, WatchedFolder *folder)
{
#ifdef __linux__
    /* EINVAL: the kernel has removed the watch already, as it does when the folder is deleted. */
    if (inotify_rm_watch(self->inotify, folder->descriptor) != 0 && errno != EINVAL)
        SYSTEM_ERROR("inotify_rm_watch", errno, folder->path);
#else
    (void)self;
    (void)folder;
#endif
}

int file_watcher_descriptor(const FileWatcher *self)
{
    return self->inotify;
}

#ifdef __linux__

static bool is_watched(const FileWatcher *self, int descriptor, const char *name)
{
    for (int i = 0; i < self->folder_count; i++)
    {
        const WatchedFolder *folder = &self->folders[i];
        for (int k = 0; folder->descriptor == descriptor && k < folder->names.length; k++)
        {
            if (strcmp(folder->names.data[k], name) == 0)
                return true;
        }
    }
    return false;
}

static bool has_descriptor(const FileWatcher *self, int descriptor)
{
    for (int i = 0; i < self->folder_count; i++)
    {
        if (self->folders[i].descriptor == descriptor)
            return true;
    }
    return false;
}

#endif

void file_watcher_read(FileWatcher *self)
{
#ifdef __linux__
    union
    {
        struct inotify_event event; /* for the alignment */
        char bytes[16 * (sizeof(struct inotify_event) + NAME_MAX + 1)];
    } buffer;
    ssize_t length = read(self->inotify, buffer.bytes, sizeof(buffer.bytes));
    ssize_t offset = 0;
    while (offset + (ssize_t)sizeof(struct inotify_event) <= length)
    {
        const struct inotify_event *event = (const struct inotify_event *)(const void *)(buffer.bytes + offset);
        if ((event->mask & IN_IGNORED) != 0)
        {
            /* Also sent for folders that stop_watching has removed; those don't matter. */
            if (has_descriptor(self, event->wd))
            {
                self->must_watch_again = true;
                note_change(self);
            }
        }
        else if ((event->mask & IN_Q_OVERFLOW) != 0 || (event->len > 0 && is_watched(self, event->wd, event->name)))
        {
            note_change(self);
        }
        offset += (ssize_t)(sizeof(struct inotify_event) + event->len);
    }
#else
    (void)self;
#endif
}

#endif

/* ---- the watched files ---- */

FileWatcher *file_watcher_new(void)
{
    FileWatcher *self = mem_zalloc(sizeof(FileWatcher));
    strlist_init(&self->paths);
#ifdef __linux__
    self->inotify = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
#elif !defined(_WIN32)
    self->inotify = -1;
#endif
    return self;
}

static void forget_folders(FileWatcher *self)
{
    for (int i = 0; i < self->folder_count; i++)
    {
        stop_watching(self, &self->folders[i]);
        free(self->folders[i].path);
        strlist_free(&self->folders[i].names);
    }
    self->folder_count = 0;
}

void file_watcher_free(FileWatcher *self)
{
    if (self == NULL)
        return;
    forget_folders(self);
    free(self->folders);
    strlist_free(&self->paths);
#ifdef __linux__
    if (self->inotify >= 0 && close(self->inotify) != 0)
        SYSTEM_ERROR("close", errno, "the file watcher's inotify");
#endif
    free(self);
}

static void watch_file(FileWatcher *self, const char *path)
{
    char *folder_path = fs_folder_of(path);
    for (int i = 0; i < self->folder_count; i++)
    {
        if (strcmp(self->folders[i].path, folder_path) == 0)
        {
            strlist_add(&self->folders[i].names, fs_file_name(path));
            free(folder_path);
            return;
        }
    }
    WatchedFolder folder;
    memset(&folder, 0, sizeof(folder));
    folder.path = folder_path;
    if (!start_watching(self, &folder))
    {
        free(folder_path); /* Missing, not allowed, or too many: the file is still checked on other occasions. */
        return;
    }
    strlist_init(&folder.names);
    strlist_add(&folder.names, fs_file_name(path));
    if (self->folder_count >= self->folder_capacity)
    {
        self->folder_capacity = mem_grow(self->folder_capacity, self->folder_count + 1);
        self->folders = mem_realloc(self->folders, sizeof(WatchedFolder) * (size_t)self->folder_capacity);
    }
    self->folders[self->folder_count++] = folder;
}

static bool is_same_list(const StringList *a, const StringList *b)
{
    if (a->length != b->length)
        return false;
    for (int i = 0; i < a->length; i++)
    {
        if (strcmp(a->data[i], b->data[i]) != 0)
            return false;
    }
    return true;
}

void file_watcher_watch(FileWatcher *self, const StringList *paths)
{
    if (!self->must_watch_again && is_same_list(&self->paths, paths))
        return;
    self->must_watch_again = false;
    forget_folders(self);
    StringList copy;
    strlist_init(&copy);
    for (int i = 0; i < paths->length; i++)
    {
        const char *path = paths->data[i];
        strlist_add(&copy, path);
        watch_file(self, path);
        /* For a link, the file it points to is the one that changes. */
        char *target = fs_link_target(path);
        if (target != NULL)
        {
            watch_file(self, target);
            free(target);
        }
    }
    strlist_free(&self->paths);
    self->paths = copy;
}

void file_watcher_start_over(FileWatcher *self)
{
    self->must_watch_again = true;
}

int file_watcher_due_in(const FileWatcher *self)
{
    if (!self->has_changes)
        return -1;
    long long due = self->last_change + PAUSE_MS;
    if (due > self->first_change + LIMIT_MS)
        due = self->first_change + LIMIT_MS;
    if (due < self->rest_until)
        due = self->rest_until;
    long long left = due - clock_milliseconds();
    return left > 0 ? (int)left : 0;
}

void file_watcher_clear(FileWatcher *self)
{
    self->has_changes = false;
}

void file_watcher_rest(FileWatcher *self, int milliseconds)
{
    self->rest_until = clock_milliseconds() + milliseconds;
}
