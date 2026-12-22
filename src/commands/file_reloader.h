#ifndef BLITE_FILE_RELOADER_H
#define BLITE_FILE_RELOADER_H

#include "core/editor.h"

/*
 * Notices files that other programs have changed (the auto-reload setting). An unmodified buffer is read again; for a modified
 * one the user is asked. A reload is one undo step, so nothing is lost by it, and the cursors stay on their lines. A deleted file
 * is only reported.
 */
typedef struct FileReloader
{
    Editor *editor;
    FileWatcher *watcher; /* owned */
} FileReloader;

/* What became of a buffer whose file may have changed. */
typedef enum ReloadResult
{
    RELOAD_NOT_NEEDED, /* The file has not changed, or auto-reload is off. */
    RELOAD_DONE,
    RELOAD_DECLINED,   /* The user keeps the buffer's text, and is not asked again about this change. */
    RELOAD_CANCELED,   /* Esc: the user is asked again at the next check. */
} ReloadResult;

FileReloader *file_reloader_new(Editor *editor);
void file_reloader_free(FileReloader *self);
/* Checks every buffer: when the user comes back to Blite's window or from a shell. */
void file_reloader_check_all(FileReloader *self);
/*
 * Checks every buffer when the watcher has seen changes. It can come at any time, also while the user is typing, so a modified
 * buffer is only mentioned on the status line; the question comes with one of the other checks.
 */
void file_reloader_check_watched(FileReloader *self);
/* Watches the files of the buffers there are now; to be called before waiting for input. */
void file_reloader_watch(FileReloader *self);
/* Checks a buffer that is about to be saved. */
ReloadResult file_reloader_check_before_saving(FileReloader *self, Document *document);

#endif
