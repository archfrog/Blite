#ifndef BLITE_FILE_WATCHER_H
#define BLITE_FILE_WATCHER_H

#include "foundation/string_list.h"

/*
 * Tells when one of a set of files may have been changed by another program, without polling: the terminal waits for the
 * watcher's descriptor (inotify on Linux) or handles (Windows) together with its input. It is the files' folders that are
 * watched, because many programs save by replacing the file. Changes are reported when they have paused for a moment, so a file
 * is not read half written.
 *
 * It is only a hint: the file may be unchanged, and changes can be missed (network drives, or no more watches available), so the
 * files must also be looked at on other occasions.
 */
typedef struct FileWatcher FileWatcher;

FileWatcher *file_watcher_new(void);
void file_watcher_free(FileWatcher *self);
/* Watches these files (absolute paths) and no others. Cheap when they are the same as last time. */
void file_watcher_watch(FileWatcher *self, const StringList *paths);
/* Makes the next file_watcher_watch try all folders again, also those that were missing. */
void file_watcher_start_over(FileWatcher *self);
/* Milliseconds until changes should be reported: 0 for now, -1 if there are none. */
int file_watcher_due_in(const FileWatcher *self);
/* Forgets the changes, when they have been reported. */
void file_watcher_clear(FileWatcher *self);
/* Reports nothing more for a while, so that files that take long to read and change all the time leave time for the user. */
void file_watcher_rest(FileWatcher *self, int milliseconds);

#ifdef _WIN32
#define FILE_WATCHER_MAX_HANDLES 60
/* Fills `handles` (room for FILE_WATCHER_MAX_HANDLES) with the HANDLEs to wait for; returns their number. */
int file_watcher_handles(const FileWatcher *self, void **handles);
/* To be called when the handle with this index is signaled. */
void file_watcher_signaled(FileWatcher *self, int index);
#else
/* The descriptor to poll for input, or -1 if files cannot be watched. */
int file_watcher_descriptor(const FileWatcher *self);
/* To be called when the descriptor has input. */
void file_watcher_read(FileWatcher *self);
#endif

#endif
