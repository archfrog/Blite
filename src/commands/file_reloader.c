#include "file_reloader.h"

#include <stdlib.h>

#include "core/document_list.h"
#include "dialogs/prompter.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "platform/file_system.h"

FileReloader *file_reloader_new(Editor *editor)
{
    FileReloader *self = mem_zalloc(sizeof(FileReloader));
    self->editor = editor;
    return self;
}

void file_reloader_free(FileReloader *self)
{
    free(self);
}

static void show_message(Editor *editor, const Document *document, const char *text, int is_error)
{
    StringBuilder message;
    sb_init(&message);
    sb_append(&message, fs_file_name(document_full_path(document)));
    sb_append(&message, text);
    if (is_error)
    {
        status_bar_show_error(&editor->status, sb_text(&message));
    }
    else
    {
        status_bar_show(&editor->status, sb_text(&message));
    }
    sb_free(&message);
}

/*
 * Where a line is after a reload: lines after the changed ones move with their text, the others keep their number. The first line
 * stays the first, so a window at the top of a file shows what has been added there.
 */
static int line_after(const DocumentReload *reload, int line)
{
    if (line == 0)
    {
        return 0;
    }
    if (line >= reload->old_end_line)
    {
        return line + reload->new_end_line - reload->old_end_line;
    }
    if (line >= reload->new_end_line && line > reload->first_line)
    {
        return reload->new_end_line > reload->first_line ? reload->new_end_line - 1 : reload->first_line;
    }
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
    {
        return editor_window_cursor(editor_current_window(editor));
    }
    for (int i = 0; i < windows->length; i++)
    {
        const EditorWindow *window = windows->data[i];
        if (window->document == document)
        {
            return editor_window_cursor(window);
        }
    }
    return document_saved_cursor(document);
}

/* Reads the file again; returns 0 if that fails, with a message. */
static int reload(FileReloader *self, Document *document)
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
    int failed = document_reload(document, &change, &error) != 0;
    editor_begin_undo_step(editor, editor_window_cursor(editor_current_window(editor)));
    if (failed)
    {
        StringBuilder text;
        sb_init(&text);
        sb_append_format(&text, " has changed on disk, but cannot be read: %s", error);
        show_message(editor, document, sb_text(&text), 1);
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
        {
            editor_clear_highlight(editor);
        }
    }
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
    int answer = prompter_ask_letter(self->editor->prompter, sb_text(&question), "yn");
    sb_free(&question);
    if (answer == 'y')
    {
        return reload(self, document) ? RELOAD_DONE : RELOAD_CANCELED;
    }
    if (answer == 'n')
    {
        document_accept_file(document);
        return RELOAD_DECLINED;
    }
    return RELOAD_CANCELED;
}

void file_reloader_check_all(FileReloader *self)
{
    Editor *editor = self->editor;
    if (!editor->settings->auto_reload)
    {
        return;
    }
    int reloaded = 0;
    const Document *last = NULL;
    int last_was_modified = 0;
    for (int i = 0; i < document_list_count(editor->documents); i++)
    {
        Document *document = document_list_get(editor->documents, i);
        DocumentFileState state = document_file_state(document);
        if (state == DOCUMENT_FILE_MISSING)
        {
            document_accept_file(document);
            show_message(editor, document, " no longer exists on disk.", 1);
            continue;
        }
        if (state == DOCUMENT_FILE_SAME)
        {
            continue;
        }
        int was_modified = document_is_modified(document);
        if (was_modified ? ask(self, document) == RELOAD_DONE : reload(self, document))
        {
            reloaded++;
            last = document;
            last_was_modified = was_modified;
        }
    }
    if (reloaded == 1)
    {
        show_message(editor, last, last_was_modified ? " reloaded.  Undo brings your own text back." :
                     " has changed on disk and was reloaded.", 0);
    }
    else if (reloaded > 1)
    {
        StringBuilder message;
        sb_init(&message);
        sb_append_format(&message, "%d files have changed on disk and were reloaded.", reloaded);
        status_bar_show(&editor->status, sb_text(&message));
        sb_free(&message);
    }
}

ReloadResult file_reloader_check_before_saving(FileReloader *self, Document *document)
{
    Editor *editor = self->editor;
    if (!editor->settings->auto_reload || document_file_state(document) != DOCUMENT_FILE_CHANGED)
    {
        return RELOAD_NOT_NEEDED;
    }
    if (document_is_modified(document))
    {
        ReloadResult result = ask(self, document);
        if (result == RELOAD_DONE)
        {
            show_message(editor, document, " reloaded, not written.  Undo brings your own text back.", 0);
        }
        return result;
    }
    if (!reload(self, document))
    {
        return RELOAD_CANCELED;
    }
    show_message(editor, document, " has changed on disk and was reloaded, not written.", 0);
    return RELOAD_DONE;
}
