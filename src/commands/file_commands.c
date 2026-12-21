#include "file_commands.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "block_commands.h"
#include "characters/display_width.h"
#include "command_group.h"
#include "core/document_list.h"
#include "core/file_names.h"
#include "dialogs/file_name_completer.h"
#include "dialogs/popup_list.h"
#include "documents/file_codec.h"
#include "file_reloader.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "foundation/utf8.h"
#include "highlighting/syntax_definition.h"
#include "platform/file_system.h"
#include "sessions/recovery_store.h"

FileCommands *file_commands_new(Editor *editor)
{
    FileCommands *self = mem_zalloc(sizeof(FileCommands));
    self->editor = editor;
    return self;
}

void file_commands_free(FileCommands *self)
{
    free(self);
}

void file_commands_register(FileCommands *self, Keymap *keymap)
{
    keymap_bind(keymap, "M-e", files_edit_file, self);
    keymap_bind(keymap, "M-n", files_next_buffer, self);
    keymap_bind(keymap, "M--", files_previous_buffer, self);
    keymap_bind(keymap, "M-f", files_display_file_name, self);
    keymap_bind(keymap, "M-w", files_write, self);
    keymap_bind(keymap, "M-o", files_change_output_file, self);
    keymap_bind(keymap, "M-r", files_read_file, self);
    keymap_bind(keymap, "C--", files_delete_current_buffer, self);
    keymap_bind(keymap, "M-b", files_buffer_list, self);
    keymap_bind(keymap, "M-x", files_exit, self);
    keymap_bind(keymap, "C-x", files_write_all_and_exit, self);
}

/* How a file name question treats a file chosen from Tab's list. */
typedef enum FileQuestion
{
    FILE_TO_READ,  /* choosing a file answers at once: opening or reading one can do no harm */
    FILE_TO_WRITE  /* the chosen name only goes into the answer, as writing can replace the file */
} FileQuestion;

/* Asks for a file name; NULL if canceled or empty (malloc'd, trimmed). */
static char *ask_file_name(FileCommands *self, const char *label, const char *default_name, FileQuestion question)
{
    static const Completer files_to_read = { NULL, file_name_complete, 1, 1 };
    static const Completer files_to_write = { NULL, file_name_complete, 0, 1 };
    const Completer *completer = question == FILE_TO_READ ? &files_to_read : &files_to_write;
    char *answer = prompter_ask(self->editor->prompter, label, default_name, "file", completer);
    if (answer == NULL)
    {
        return NULL;
    }
    char *start = answer;
    while (*start == ' ' || *start == '\t')
    {
        start++;
    }
    size_t length = strlen(start);
    while (length > 0 && (start[length - 1] == ' ' || start[length - 1] == '\t'))
    {
        length--;
    }
    char *trimmed = length > 0 ? mem_strndup(start, length) : NULL;
    free(answer);
    return trimmed;
}

static void join_messages(const StringList *messages, StringBuilder *output)
{
    for (int i = 0; i < messages->length; i++)
    {
        if (i > 0)
        {
            sb_append(output, "  ");
        }
        sb_append(output, messages->data[i]);
    }
}

void files_edit(FileCommands *self, const char *file_name)
{
    Editor *editor = self->editor;
    StringList messages;
    PointerList opened;
    PointerList open_before; /* to tell which of the opened buffers are new */
    strlist_init(&messages);
    ptrlist_init(&opened);
    ptrlist_init(&open_before);
    for (int i = 0; i < document_list_count(editor->documents); i++)
    {
        ptrlist_add(&open_before, document_list_get(editor->documents, i));
    }
    char *error = NULL;
    if (!document_list_open_matching(editor->documents, file_name, &opened, &messages, &error))
    {
        status_bar_show_error(&editor->status, error);
        free(error);
    }
    else if (opened.length == 0)
    {
        StringBuilder text;
        sb_init(&text);
        join_messages(&messages, &text);
        status_bar_show_error(&editor->status, sb_text(&text));
        sb_free(&text);
    }
    else
    {
        editor_window_show(command_window(editor), opened.data[0]);
        if (opened.length > 1)
        {
            char message[48];
            snprintf(message, sizeof(message), "%d files opened.", opened.length);
            status_bar_show(&editor->status, message);
        }
        else if (messages.length > 0)
        {
            StringBuilder text;
            sb_init(&text);
            join_messages(&messages, &text);
            status_bar_show(&editor->status, sb_text(&text));
            sb_free(&text);
        }
        for (int i = opened.length - 1; i >= 0; i--)
        {
            if (ptrlist_index_of(&open_before, opened.data[i]) < 0)
            {
                files_offer_recovery(self, opened.data[i]); /* the first one last, so that it ends up shown */
            }
        }
    }
    strlist_free(&messages);
    ptrlist_free(&opened);
    ptrlist_free(&open_before);
}

void files_edit_file(void *context)
{
    FileCommands *self = context;
    char *name = ask_file_name(self, "File: ", "", FILE_TO_READ);
    if (name != NULL)
    {
        files_edit(self, name);
        free(name);
    }
}

static void show_neighbor_buffer(FileCommands *self, int step)
{
    Editor *editor = self->editor;
    if (document_list_count(editor->documents) < 2)
    {
        status_bar_show(&editor->status, "No other buffers.");
        return;
    }
    editor_window_show(command_window(editor), document_list_neighbor(editor->documents, command_document(editor), step));
}

void files_next_buffer(void *context)
{
    show_neighbor_buffer(context, 1);
}

void files_previous_buffer(void *context)
{
    show_neighbor_buffer(context, -1);
}

void files_display_file_name(void *context)
{
    Editor *editor = ((FileCommands *)context)->editor;
    Document *document = command_document(editor);
    StringBuilder text;
    sb_init(&text);
    sb_append(&text, "File: ");
    sb_append(&text, document_full_path(document)[0] != '\0' ? document_full_path(document) : document_display_name(document));
    if (document_is_modified(document))
    {
        sb_append_char(&text, '*');
    }
    sb_append_format(&text, "  (%d lines, %s, %s", document_line_count(document),
                     line_ending_name(document_line_ending(document)), document_is_latin1(document) ? "Latin-1" : "UTF-8");
    if (document_has_byte_order_mark(document))
    {
        sb_append(&text, ", BOM");
    }
    if (document_is_read_only(document))
    {
        sb_append(&text, document_access(document) == DOCUMENT_READ_ONLY_DISK ? ", read-only on disk" : ", read-only");
    }
    sb_append_format(&text, ", syntax: %s)", syntax_highlighter_name_for(editor->highlighter, document));
    status_bar_show(&editor->status, sb_text(&text));
    sb_free(&text);
}

static void show_write_failed(Editor *editor, const char *reason)
{
    StringBuilder message;
    sb_init(&message);
    sb_append(&message, "Write failed: ");
    sb_append(&message, reason);
    status_bar_show_error(&editor->status, sb_text(&message));
    sb_free(&message);
}

/* True if `text` ends with `suffix`, ignoring ASCII case. */
static int ends_with_ignoring_case(const char *text, const char *suffix)
{
    size_t text_length = strlen(text);
    size_t suffix_length = strlen(suffix);
    if (suffix_length > text_length)
    {
        return 0;
    }
    const char *tail = text + text_length - suffix_length;
    for (size_t i = 0; i < suffix_length; i++)
    {
        char a = tail[i];
        char b = suffix[i];
        if (a >= 'A' && a <= 'Z')
        {
            a = (char)(a - 'A' + 'a');
        }
        if (a != b)
        {
            return 0;
        }
    }
    return 1;
}

typedef struct FileKind
{
    const char *const *syntaxes;   /* names of syntaxes, NULL after the last one */
    const char *const *extensions; /* also NULL after the last one */
} FileKind;

static int is_of_kind(Document *document, const FileKind *kind)
{
    const SyntaxDefinition *syntax = document_highlight(document)->syntax;
    for (int i = 0; syntax != NULL && kind->syntaxes[i] != NULL; i++)
    {
        if (strcmp(syntax->name, kind->syntaxes[i]) == 0)
        {
            return 1;
        }
    }
    for (int i = 0; kind->extensions[i] != NULL; i++)
    {
        if (ends_with_ignoring_case(document_file_name(document), kind->extensions[i]))
        {
            return 1;
        }
    }
    return 0;
}

/* By the syntax and by the extension, as the syntax can be off or chosen by the user. */
static int is_markdown(Document *document)
{
    static const char *const syntaxes[] = { "markdown", "Markdown", NULL };
    static const char *const extensions[] = { ".md", ".mkd", ".mkdn", ".mdown", ".mdx", ".markdown", NULL };
    static const FileKind markdown = { syntaxes, extensions };
    return is_of_kind(document, &markdown);
}

static int is_patch(Document *document)
{
    static const char *const syntaxes[] = { "patch", NULL };
    static const char *const extensions[] = { ".diff", ".patch", ".debdiff", ".rej", NULL };
    static const FileKind patch = { syntaxes, extensions };
    return is_of_kind(document, &patch);
}

/* Keeps the cursors of the document's windows where they can be after lines are removed (editor_window_clamp_to_document). */
static void clamp_windows_of(Editor *editor, const Document *document)
{
    PointerList windows;
    ptrlist_init(&windows);
    window_manager_list_windows(editor->windows, &windows);
    for (int i = 0; i < windows.length; i++)
    {
        EditorWindow *window = windows.data[i];
        if (window->document == document)
        {
            editor_window_clamp_to_document(window);
        }
    }
    ptrlist_free(&windows);
}

/* ---- recovery files ---- */

/* Puts recovered text into a document as one undo step, keeping the windows that show it inside the text. */
static void restore_into(FileCommands *self, Document *document, const RecoveredText *found)
{
    Editor *editor = self->editor;
    editor_begin_undo_step(editor, editor_window_cursor(command_window(editor)));
    document_restore_text(document, found->data, found->length);
    recovery_store_adopt(editor->recovery, document, found);
    clamp_windows_of(editor, document);
}

/* Asks about one recovery file: 'y', 'n' (also for Esc) or 'd'. Shows the question with the name and when it was written. */
static int ask_about(FileCommands *self, const RecoveredText *found, const char *name)
{
    char when[32];
    recovered_text_time(found, when, sizeof(when));
    StringBuilder question;
    sb_init(&question);
    if (name != NULL)
    {
        sb_append_format(&question, "%s has unsaved changes from %s. Restore them [ynd]? ", name, when);
    }
    else
    {
        sb_append_format(&question, "A buffer without a file had unsaved text at %s. Restore it [ynd]? ", when);
    }
    int answer = prompter_ask_letter(self->editor->prompter, sb_text(&question), "ynd");
    sb_free(&question);
    return answer == 'y' || answer == 'd' ? answer : 'n';
}

static void show_restored(Editor *editor, const RecoveredText *found)
{
    char when[32];
    recovered_text_time(found, when, sizeof(when));
    StringBuilder message;
    sb_init(&message);
    sb_append_format(&message, "Restored the changes from %s. Save them to keep them.", when);
    status_bar_show(&editor->status, sb_text(&message));
    sb_free(&message);
}

/* Deletes a recovery file the user no longer wants, saying so if it can't be deleted. */
static void delete_recovery_file(Editor *editor, const RecoveredText *found)
{
    if (recovery_store_delete(found) != 0)
    {
        status_bar_show_error(&editor->status, "The recovery file could not be deleted.");
    }
    else
    {
        status_bar_show(&editor->status, "Recovery file deleted.");
    }
}

void files_offer_recovery(FileCommands *self, Document *document)
{
    Editor *editor = self->editor;
    if (document_file_name(document)[0] == '\0')
    {
        return;
    }
    PointerList found;
    ptrlist_init(&found);
    recovery_store_find(editor->recovery, document_disk_path(document), &found);
    int asking = 1;
    for (int i = 0; i < found.length; i++)
    {
        RecoveredText *recovered = found.data[i];
        if (asking)
        {
            editor_window_show(command_window(editor), document);
            int answer = ask_about(self, recovered, fs_file_name(document_disk_path(document)));
            if (answer == 'y')
            {
                restore_into(self, document, recovered);
                show_restored(editor, recovered);
                asking = 0; /* older ones are kept: they can be restored after this one is deleted */
            }
            else if (answer == 'd')
            {
                delete_recovery_file(editor, recovered);
            }
            else
            {
                asking = 0;
            }
        }
        recovered_text_free(recovered);
    }
    ptrlist_free(&found);
}

/* An unchanged buffer without a file, which restored text can go into instead of a new buffer. */
static int is_unused(const Document *document)
{
    return document_file_name(document)[0] == '\0' && !document_is_modified(document) && document_line_count(document) == 1 &&
           document_line(document, 0)->length == 0;
}

/* Offers the text of buffers without a file, the newest first; each one restored goes into a buffer of its own. */
static void offer_unnamed_recovery(FileCommands *self)
{
    Editor *editor = self->editor;
    PointerList found;
    ptrlist_init(&found);
    recovery_store_find(editor->recovery, "", &found);
    int asking = 1;
    for (int i = 0; i < found.length; i++)
    {
        RecoveredText *recovered = found.data[i];
        if (asking)
        {
            int answer = ask_about(self, recovered, NULL);
            if (answer == 'y')
            {
                Document *current = command_document(editor);
                Document *document = is_unused(current) ? current : document_list_create_empty(editor->documents);
                editor_window_show(command_window(editor), document);
                restore_into(self, document, recovered);
                show_restored(editor, recovered);
            }
            else if (answer == 'd')
            {
                delete_recovery_file(editor, recovered);
            }
            else
            {
                asking = 0;
            }
        }
        recovered_text_free(recovered);
    }
    ptrlist_free(&found);
}

void files_offer_all_recovery(FileCommands *self)
{
    Editor *editor = self->editor;
    Document *shown = command_document(editor);
    PointerList documents; /* a copy: restoring text without a file can add buffers */
    ptrlist_init(&documents);
    for (int i = 0; i < document_list_count(editor->documents); i++)
    {
        ptrlist_add(&documents, document_list_get(editor->documents, i));
    }
    for (int i = 0; i < documents.length; i++)
    {
        files_offer_recovery(self, documents.data[i]);
    }
    ptrlist_free(&documents);
    if (command_document(editor) != shown && ptrlist_index_of(&editor->documents->documents, shown) >= 0)
    {
        editor_window_show(command_window(editor), shown); /* back to the buffer the start showed */
    }
    offer_unnamed_recovery(self);
}

/*
 * Removes what the settings say before saving. In Markdown, two spaces at the end of a line are a line break; in a patch, an
 * unchanged empty line is a single space, and every line counts.
 */
static void strip_before_saving(Editor *editor, Document *document)
{
    const EditorSettings *settings = editor->settings;
    if ((!settings->strip_trailing && !settings->strip_empty_lines) || is_patch(document))
    {
        return;
    }
    if (settings->strip_trailing && !is_markdown(document))
    {
        document_strip_trailing_whitespace(document);
    }
    if (settings->strip_empty_lines && document_strip_empty_last_lines(document) > 0)
    {
        clamp_windows_of(editor, document);
    }
}

int files_save(FileCommands *self, Document *document)
{
    Editor *editor = self->editor;
    if (document_is_read_only(document))
    {
        status_bar_show_error(&editor->status, "Buffer is read-only.");
        return 0;
    }
    if (document_file_name(document)[0] == '\0')
    {
        char *name = ask_file_name(self, "Write as: ", "", FILE_TO_WRITE);
        if (name == NULL)
        {
            return 0;
        }
        char *expanded = file_names_expand_home(name);
        document_rename(document, expanded);
        free(expanded);
        free(name);
        syntax_highlighter_attach(editor->highlighter, document);
    }
    else
    {
        ReloadResult reloaded = file_reloader_check_before_saving(editor->reloader, document);
        if (reloaded == RELOAD_DONE || reloaded == RELOAD_CANCELED)
        {
            return 0;
        }
    }
    strip_before_saving(editor, document);
    char *error = NULL;
    if (document_save(document, editor->settings->create_backups, &error) != 0)
    {
        show_write_failed(editor, error);
        free(error);
        return 0;
    }
    recovery_store_forget(editor->recovery, document);
    return 1;
}

static void write_marked_block(FileCommands *self)
{
    Editor *editor = self->editor;
    Document *document = command_document(editor);
    Mark *mark = document_mark(document);
    if (mark != NULL && mark->kind == MARK_COLUMN)
    {
        status_bar_show_error(&editor->status, "Can't write column blocks.");
        return;
    }
    char *name = ask_file_name(self, "Write marked area as: ", "", FILE_TO_WRITE);
    if (name == NULL)
    {
        return;
    }
    BlockLines block;
    blocks_lines_of_block(editor->blocks, &block);
    StringBuilder data;
    sb_init(&data);
    document_encode(document, block.lines.data, block.lines.length, block.ends_with_line_ending || block.lines.length > 0, &data);
    linelist_free(&block.lines);
    char *expanded = file_names_expand_home(name);
    free(name);
    int failed = fs_write_all(expanded, data.data != NULL ? data.data : "", data.length) != 0;
    free(expanded);
    sb_free(&data);
    if (failed)
    {
        show_write_failed(editor, fs_last_error());
        return;
    }
    document_clear_mark(document);
    status_bar_show(&editor->status, "Write successful.");
}

void files_write(void *context)
{
    FileCommands *self = context;
    Document *document = command_document(self->editor);
    if (document_mark(document) != NULL)
    {
        write_marked_block(self);
        return;
    }
    if (files_save(self, document))
    {
        status_bar_show(&self->editor->status, "Write successful.");
    }
}

void files_change_output_file(void *context)
{
    if (!command_can_change(((FileCommands *)context)->editor))
    {
        return;
    }
    FileCommands *self = context;
    Editor *editor = self->editor;
    Document *document = command_document(editor);
    char *answer = ask_file_name(self, "Enter new output file name: ", document_file_name(document), FILE_TO_WRITE);
    if (answer == NULL)
    {
        return;
    }
    char *name = file_names_expand_home(answer);
    free(answer);
    if (fs_file_exists(name))
    {
        status_bar_show_error(&editor->status, "File already exists.");
        free(name);
        return;
    }
    Document *other = document_list_find(editor->documents, name);
    if (other != NULL && other != document)
    {
        status_bar_show_error(&editor->status, "That file is already in the buffer list.");
        free(name);
        return;
    }
    document_rename(document, name);
    free(name);
    document_mark_modified(document);
    document_set_backup_done(document, 1);
    syntax_highlighter_attach(editor->highlighter, document);
    status_bar_show(&editor->status, "Output file changed.");
}

/* The text of a file (or open buffer) with '\n' line ends; returns 0 if it cannot be read. */
static int read_text(FileCommands *self, const char *name, IntList *text)
{
    Editor *editor = self->editor;
    Document *source = document_list_find(editor->documents, name);
    if (source != NULL)
    {
        if (source == command_document(editor))
        {
            status_bar_show_error(&editor->status, "Can't read a file into itself.");
            return 0;
        }
        for (int i = 0; i < document_line_count(source); i++)
        {
            const IntList *line = document_line(source, i);
            intlist_add_range(text, line->data, line->length);
            intlist_add(text, '\n');
        }
        return 1;
    }
    size_t length;
    char *data = fs_directory_exists(name) ? NULL : fs_read_all(name, &length);
    if (data == NULL)
    {
        StringBuilder message;
        sb_init(&message);
        sb_append_format(&message, "Unable to read %s.", name);
        status_bar_show_error(&editor->status, sb_text(&message));
        sb_free(&message);
        return 0;
    }
    DecodedText decoded = file_codec_decode(data, length);
    LineEnding line_ending = line_ending_detect(data, length);
    free(data);
    for (int i = 0; i < decoded.length; i++)
    {
        if (decoded.code_points[i] == '\r' && i + 1 < decoded.length && decoded.code_points[i + 1] == '\n')
        {
            continue;
        }
        int is_cr_ending = line_ending == LINE_ENDING_CR && decoded.code_points[i] == '\r';
        intlist_add(text, is_cr_ending ? '\n' : decoded.code_points[i]);
    }
    free(decoded.code_points);
    return 1;
}

void files_read_file(void *context)
{
    if (!command_can_change(((FileCommands *)context)->editor))
    {
        return;
    }
    FileCommands *self = context;
    Editor *editor = self->editor;
    char *answer = ask_file_name(self, "File to read: ", "", FILE_TO_READ);
    if (answer == NULL)
    {
        return;
    }
    char *name = file_names_expand_home(answer);
    free(answer);
    IntList text;
    intlist_init(&text);
    if (read_text(self, name, &text))
    {
        EditorWindow *window = command_window(editor);
        int index = document_prepare_insert(window->document, window->cursor_line, window->cursor_column);
        document_insert_at(window->document, window->cursor_line, index, text.data, text.length);
        status_bar_show(&editor->status, "File read.");
    }
    intlist_free(&text);
    free(name);
}

static int confirm_delete(FileCommands *self, Document *document)
{
    if (!document_is_modified(document))
    {
        return 1;
    }
    int answer = prompter_ask_letter(self->editor->prompter, "This buffer has not been saved.  Delete [ynw]? ", "ynw");
    if (answer == 'y')
    {
        return 1;
    }
    if (answer == 'w')
    {
        return files_save(self, document);
    }
    return 0;
}

/* True if the only buffer is an unchanged one without a file: what deleting the last buffer leaves. */
static int has_only_an_empty_buffer(const Editor *editor)
{
    if (document_list_count(editor->documents) > 1)
    {
        return 0;
    }
    const Document *only = document_list_get(editor->documents, 0);
    return document_file_name(only)[0] == '\0' && !document_is_modified(only);
}

/*
 * Deletes a buffer; windows showing it show `next` instead. `next` is the buffer itself when it is the only one, which gives a
 * new buffer without a file.
 */
static void remove_document(FileCommands *self, Document *document, Document *next)
{
    Editor *editor = self->editor;
    Document *replacement = next != document ? next : document_list_create_empty(editor->documents);
    document_list_remove(editor->documents, document);
    window_manager_replace_document(editor->windows, document, replacement);
    bookmark_table_remove_document(&editor->bookmarks, document);
    if (editor->has_highlight && editor->highlight.document == document)
    {
        editor_clear_highlight(editor);
    }
    recovery_store_forget(editor->recovery, document); /* the user chose to lose the changes */
    document_free(document);
}

void files_delete_current_buffer(void *context)
{
    FileCommands *self = context;
    Editor *editor = self->editor;
    if (has_only_an_empty_buffer(editor))
    {
        status_bar_show_error(&editor->status, "No buffer to delete.");
        return;
    }
    Document *document = command_document(editor);
    if (!confirm_delete(self, document))
    {
        return;
    }
    remove_document(self, document, document_list_neighbor(editor->documents, document, 1));
    status_bar_show(&editor->status, "Buffer deleted.");
}

/* Names wider than this don't widen the name column; their path moves right instead. */
#define BUFFER_LIST_MAX_NAME_WIDTH 40

static int digit_count(int number)
{
    int digits = 1;
    while (number >= 10)
    {
        number /= 10;
        digits++;
    }
    return digits;
}

/* The widest file name in the list (in screen columns), up to BUFFER_LIST_MAX_NAME_WIDTH. */
static int buffer_list_name_width(const PointerList *documents)
{
    int widest = 0;
    for (int i = 0; i < documents->length; i++)
    {
        int width = display_width_of_text(fs_file_name(document_display_name(documents->data[i])));
        if (width > widest)
        {
            widest = width;
        }
    }
    return widest < BUFFER_LIST_MAX_NAME_WIDTH ? widest : BUFFER_LIST_MAX_NAME_WIDTH;
}

static void buffer_list_items(void *context, StringList *items)
{
    FileCommands *self = context;
    Editor *editor = self->editor;
    PointerList ordered;
    ptrlist_init(&ordered);
    document_list_in_list_order(editor->documents, command_document(editor), &ordered);
    /* Both columns are as wide as their widest entry, so the names and paths line up. */
    int number_width = digit_count(ordered.length);
    int name_width = buffer_list_name_width(&ordered);
    for (int i = 0; i < ordered.length; i++)
    {
        Document *document = ordered.data[i];
        const char *path = document_full_path(document)[0] != '\0' ? document_full_path(document) : "(no file)";
        const char *name = fs_file_name(document_display_name(document));
        StringBuilder item;
        sb_init(&item);
        sb_append_format(&item, "%*d) %s %s", number_width, i + 1, document_is_modified(document) ? "*" : " ", name);
        int padding = name_width - display_width_of_text(name);
        sb_append_repeat(&item, ' ', padding > 0 ? padding : 0);
        sb_append_char(&item, ' ');
        sb_append(&item, path);
        strlist_add_owned(items, sb_take(&item));
    }
    ptrlist_free(&ordered);
}

static PopupResponse handle_buffer_list_key(void *context, const InputEvent *input, int selection)
{
    FileCommands *self = context;
    Editor *editor = self->editor;
    PointerList ordered;
    ptrlist_init(&ordered);
    document_list_in_list_order(editor->documents, command_document(editor), &ordered);
    Document *document = ordered.data[selection];
    Document *next = ordered.data[(selection + 1) % ordered.length];
    ptrlist_free(&ordered);
    char name[48];
    input_event_name(input, name, sizeof(name));
    if (input->key == KEY_ENTER || strcmp(name, "e") == 0 || strcmp(name, "E") == 0 || strcmp(name, "M-e") == 0)
    {
        editor_window_show(command_window(editor), document);
        return popup_response(1, selection);
    }
    if (strcmp(name, "d") == 0 || strcmp(name, "D") == 0 || strcmp(name, "C--") == 0 || input->key == KEY_DELETE)
    {
        /* The selection stays on its row, where the next buffer moves up, so holding the key deletes one after the other. */
        if (!has_only_an_empty_buffer(editor) && confirm_delete(self, document))
        {
            remove_document(self, document, next);
        }
        return popup_response(0, selection);
    }
    if (strcmp(name, "w") == 0 || strcmp(name, "W") == 0 || strcmp(name, "M-w") == 0)
    {
        if (files_save(self, document))
        {
            status_bar_show(&editor->status, "Write successful.");
        }
    }
    return popup_response(0, selection);
}

void files_buffer_list(void *context)
{
    FileCommands *self = context;
    popup_list_show(self->editor->popup, "Buffer List", buffer_list_items, 0,
                    "\xE2\x86\x91\xE2\x86\x93 select  E/Enter edit  D/Del delete  W write  Esc exit",
                    handle_buffer_list_key, self, NULL);
}

int files_save_all(FileCommands *self)
{
    PointerList modified;
    ptrlist_init(&modified);
    document_list_modified(self->editor->documents, &modified);
    int ok = 1;
    for (int i = 0; i < modified.length && ok; i++)
    {
        ok = files_save(self, modified.data[i]);
    }
    ptrlist_free(&modified);
    return ok;
}

void files_exit(void *context)
{
    FileCommands *self = context;
    Editor *editor = self->editor;
    PointerList modified;
    ptrlist_init(&modified);
    document_list_modified(editor->documents, &modified);
    int count = modified.length;
    ptrlist_free(&modified);
    if (count > 0)
    {
        char question[96];
        if (count == 1)
        {
            snprintf(question, sizeof(question), "1 buffer has not been saved. Exit [ynw]? ");
        }
        else
        {
            snprintf(question, sizeof(question), "%d buffers have not been saved. Exit [ynw]? ", count);
        }
        int answer = prompter_ask_letter(editor->prompter, question, "ynw");
        if (answer == 'w')
        {
            if (!files_save_all(self))
            {
                return;
            }
        }
        else if (answer != 'y')
        {
            return;
        }
    }
    editor_request_quit(editor);
}

void files_write_all_and_exit(void *context)
{
    FileCommands *self = context;
    if (files_save_all(self))
    {
        editor_request_quit(self->editor);
    }
}
