#include "file_reloader.h"

#include <stdbool.h>
#include <stdlib.h>

#include "core/document_list.h"
#include "dialogs/prompter.h"
#include "foundation/memory.h"
#include "foundation/rune.h"
#include "foundation/string_builder.h"
#include "platform/clock.h"
#include "platform/file_system.h"

FileReloader *file_reloader_new(Editor *editor)
{
    FileReloader *self = mem_zalloc(sizeof(FileReloader));
    self->editor = editor;
    self->watcher = file_watcher_new();
    editor->terminal->watcher = self->watcher;
    return self;
}

void file_reloader_free(FileReloader *self)
{
    if (self == NULL)
        return;
    self->editor->terminal->watcher = NULL;
    file_watcher_free(self->watcher);
    free(self);
}

static void show_message(Editor *editor, const Document *document, const char *text, bool is_error)
{
    StringBuilder message;
    sb_init(&message);
    sb_append(&message, fs_file_name(document_full_path(document)));
    sb_append(&message, text);
    if (is_error)
        status_bar_show_error(&editor->status, sb_text(&message));
    else
        status_bar_show(&editor->status, sb_text(&message));
    sb_free(&message);
}

/*
 * Where a line is after a reload: lines after the changed ones move with their text, the others keep their number. The first line
 * stays the first, so a window at the top of a file shows what has been added there.
 */
static int line_after(const DocumentReload *reload, int line)
{
    if (line == 0)
        return 0;
    if (line >= reload->old_end_line)
        return line + reload->new_end_line - reload->old_end_line;
    if (line >= reload->new_end_line && line > reload->first_line)
        return reload->new_end_line > reload->first_line ? reload->new_end_line - 1 : reload->first_line;
    return line;
}

/* The cursor and scroll position of one window, before the reload. */
typedef struct WindowPosition
{
    int cursor_line;
    int top_line;
} WindowPosition;

/* The cursor that undoing the reload goes back to: that of a window showing the document, the current one if possible. */
static CursorPosition cursor_of(const Editor *editor, const Document *document, const PointerList *windows)
{
    if (editor_current_document(editor) == document)
        return editor_window_cursor(editor_current_window(editor));
    for (int i = 0; i < windows->length; i++)
    {
        const EditorWindow *window = windows->data[i];
        if (window->document == document)
            return editor_window_cursor(window);
    }
    return document_saved_cursor(document);
}

/* Reads the file again; returns false if that fails, with a message. */
static bool reload(FileReloader *self, Document *document)
{
    Editor *editor = self->editor;
    PointerList windows;
    ptrlist_init(&windows);
    window_manager_list_windows(editor->windows, &windows);
    WindowPosition *positions = mem_alloc(sizeof(WindowPosition) * (size_t)windows.length);
    for (int i = 0; i < windows.length; i++)
    {
        const EditorWindow *window = windows.data[i];
        positions[i].cursor_line = window->cursor_line;
        positions[i].top_line = window->top_line;
    }
    CursorPosition saved_cursor = document_saved_cursor(document);
    int saved_top_line = document_saved_top_line(document);

    editor_begin_undo_step(editor, cursor_of(editor, document, &windows));
    DocumentReload change;
    const char *error = NULL;
    bool failed = document_reload(document, &change, &error) != 0;
    if (failed)
    {
        StringBuilder text;
        sb_init(&text);
        sb_append_format(&text, " has changed on disk, but cannot be read: %s", error);
        show_message(editor, document, sb_text(&text), true);
        sb_free(&text);
    }
    else if (change.old_end_line > change.first_line || change.new_end_line > change.first_line)
    {
        for (int i = 0; i < windows.length; i++)
        {
            EditorWindow *window = windows.data[i];
            if (window->document == document)
            {
                window->cursor_line = line_after(&change, positions[i].cursor_line);
                window->top_line = line_after(&change, positions[i].top_line);
                editor_window_clamp_to_document(window);
            }
        }
        saved_cursor.line = line_after(&change, saved_cursor.line);
        document_set_saved_cursor(document, saved_cursor);
        document_set_saved_top_line(document, line_after(&change, saved_top_line));
        document_clear_mark(document);
        if (editor->has_highlight && editor->highlight.document == document)
            editor_clear_highlight(editor);
    }
    editor_begin_undo_step(editor, editor_window_cursor(editor_current_window(editor)));
    free(positions);
    ptrlist_free(&windows);
    return !failed;
}

/* Asks whether to read the file of a modified buffer again. */
static ReloadResult ask(FileReloader *self, Document *document)
{
    StringBuilder question;
    sb_init(&question);
    sb_append_format(&question, "%s changed on disk and in Blite.  Reload it [yn]? ",
                     fs_file_name(document_full_path(document)));
    rune answer = prompter_ask_letter(self->editor->prompter, sb_text(&question), "yn");
    sb_free(&question);
    if (answer == 'y')
        return reload(self, document) ? RELOAD_DONE : RELOAD_CANCELED;
    if (answer == 'n')
    {
        document_accept_file(document);
        return RELOAD_DECLINED;
    }
    return RELOAD_CANCELED;
}

/* Whether to ask about modified buffers: not when a file changes while the user may be typing. */
typedef enum AskMode
{
    ASK_USER,
    ONLY_TELL_USER,
} AskMode;

static bool handle_changed(FileReloader *self, Document *document, AskMode mode)
{
    if (!document_is_modified(document))
        return reload(self, document);
    if (mode == ASK_USER)
        return ask(self, document) == RELOAD_DONE;
    if (document_is_new_change(document))
        show_message(self->editor, document, " changed on disk and in Blite.", true);
    return false;
}

/*
 * Notices a file made read-only, or writable, by another program (chmod, attrib), which changes neither its contents nor its time.
 * An unmodified buffer follows its file: RO, or RW again. A modified one stays RW, so that typing goes on, and is told to save
 * under another name (Mikael's choice; saving there would fail in the error popup, which asks for one). A buffer the user made
 * read-only (-r, F10 read_only, the session) stays so.
 */
static void check_access(Editor *editor, Document *document)
{
    if (document_is_new(document) || document_disk_path(document)[0] == '\0' || document_access(document) == DOCUMENT_READ_ONLY)
        return;
    bool read_only = fs_is_read_only(document_disk_path(document));
    if (read_only == document_file_is_read_only(document))
        return;
    document_set_file_read_only(document, read_only);
    if (read_only && document_is_modified(document))
    {
        show_message(editor, document, " is now read-only on disk: save it under another name (Alt+O).", true);
    }
    else if (read_only)
    {
        document_set_access(document, DOCUMENT_READ_ONLY_DISK);
        show_message(editor, document, " is now read-only on disk.", false);
    }
    else
    {
        document_set_access(document, DOCUMENT_READ_WRITE);
        show_message(editor, document, " can be written again.", false);
    }
}

static void check_all(FileReloader *self, AskMode mode)
{
    Editor *editor = self->editor;
    if (!editor->settings->auto_reload)
        return;
    long long start = clock_milliseconds();
    int reloaded = 0;
    const Document *last = NULL;
    bool last_was_modified = false;
    for (int i = 0; i < document_list_count(editor->documents); i++)
    {
        Document *document = document_list_get(editor->documents, i);
        DocumentFileState state = document_file_state(document);
        if (state == DOCUMENT_FILE_MISSING)
        {
            document_accept_file(document);
            show_message(editor, document, " no longer exists on disk.", true);
            continue;
        }
        check_access(editor, document);
        if (state == DOCUMENT_FILE_SAME)
            continue;
        bool was_modified = document_is_modified(document);
        if (handle_changed(self, document, mode))
        {
            reloaded++;
            last = document;
            last_was_modified = was_modified;
        }
    }
    if (reloaded == 1)
    {
        show_message(editor, last, last_was_modified ? " reloaded.  Undo brings your own text back." :
                     " has changed on disk and was reloaded.", false);
    }
    else if (reloaded > 1)
    {
        StringBuilder message;
        sb_init(&message);
        sb_append_format(&message, "%d files have changed on disk and were reloaded.", reloaded);
        status_bar_show(&editor->status, sb_text(&message));
        sb_free(&message);
    }
    if (mode == ONLY_TELL_USER)
    {
        /* A large file that is written to all the time takes at most a tenth of Blite's time. */
        file_watcher_rest(self->watcher, (int)(clock_milliseconds() - start) * 9);
    }
}

void file_reloader_check_all(FileReloader *self)
{
    check_all(self, ASK_USER);
    file_watcher_start_over(self->watcher);
}

void file_reloader_check_watched(FileReloader *self)
{
    check_all(self, ONLY_TELL_USER);
}

void file_reloader_watch(FileReloader *self)
{
    const Editor *editor = self->editor;
    StringList paths;
    strlist_init(&paths);
    for (int i = 0; editor->settings->auto_reload && i < document_list_count(editor->documents); i++)
    {
        const char *path = document_disk_path(document_list_get(editor->documents, i));
        if (path[0] != '\0')
            strlist_add(&paths, path);
    }
    file_watcher_watch(self->watcher, &paths);
    strlist_free(&paths);
}

ReloadResult file_reloader_check_before_saving(FileReloader *self, Document *document)
{
    Editor *editor = self->editor;
    if (!editor->settings->auto_reload || document_file_state(document) != DOCUMENT_FILE_CHANGED)
        return RELOAD_NOT_NEEDED;
    if (document_is_modified(document))
    {
        ReloadResult result = ask(self, document);
        if (result == RELOAD_DONE)
            show_message(editor, document, " reloaded, not written.  Undo brings your own text back.", false);
        return result;
    }
    if (!reload(self, document))
        return RELOAD_CANCELED;
    show_message(editor, document, " has changed on disk and was reloaded, not written.", false);
    return RELOAD_DONE;
}
