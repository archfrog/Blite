#include "file_commands.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "block_commands.h"
#include "characters/display_width.h"
#include "characters/unicode.h"
#include "command_group.h"
#include "core/document_list.h"
#include "core/file_names.h"
#include "dialogs/error_popup.h"
#include "dialogs/file_name_completer.h"
#include "dialogs/popup_list.h"
#include "documents/document_kind.h"
#include "documents/file_codec.h"
#include "file_reloader.h"
#include "foundation/memory.h"
#include "foundation/rune.h"
#include "foundation/string_builder.h"
#include "foundation/utf8.h"
#include "platform/file_system.h"
#include "rendering/color_attributes.h"
#include "rendering/status_bar.h"
#include "sessions/recovery_store.h"

FileCommands *file_commands_new(Editor *editor)
{
    FileCommands *self = mem_zalloc(sizeof(FileCommands));
    self->editor = editor;
    ptrlist_init(&self->buffer_order);
    list_filter_init(&self->buffer_filter);
    return self;
}

void file_commands_free(FileCommands *self)
{
    if (self == NULL)
        return;
    ptrlist_free(&self->buffer_order);
    list_filter_free(&self->buffer_filter);
    free(self->searched_text);
    free(self->colors);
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
    FILE_TO_READ,  /* Choosing a file answers at once: opening or reading one can do no harm. */
    FILE_TO_WRITE  /* The chosen name only goes into the answer, as writing can replace the file. */
} FileQuestion;

char *files_answer_folder(Editor *editor)
{
    const char *path = document_disk_path(command_document(editor));
    if (path[0] == '\0')
        return NULL;
    char *full_path = fs_full_path(path);
    char *folder = fs_folder_of(full_path);
    free(full_path);
    return folder;
}

/*
 * Asks for a file name; NULL if canceled or empty (malloc'd, trimmed, as typed: see file_names_from_answer). Tab lists the names
 * in the folder the answer starts from (files_answer_folder).
 */
static char *ask_file_name(FileCommands *self, const char *label, const char *default_name, FileQuestion question)
{
    char *folder = files_answer_folder(self->editor);
    Completer completer = { folder, file_name_complete, question == FILE_TO_READ, true, folder };
    char *answer = prompter_ask(self->editor->prompter, label, default_name, "file", &completer);
    free(folder);
    if (answer == NULL)
        return NULL;
    char *start = answer;
    while (*start == ' ' || *start == '\t')
        start++;
    size_t length = strlen(start);
    while (length > 0 && (start[length - 1] == ' ' || start[length - 1] == '\t'))
        length--;
    char *trimmed = length > 0 ? mem_strndup(start, length) : NULL;
    free(answer);
    return trimmed;
}

static void join_messages(const StringList *messages, StringBuilder *output)
{
    for (int i = 0; i < messages->length; i++)
    {
        if (i > 0)
            sb_append(output, "  ");
        sb_append(output, messages->data[i]);
    }
}

static void drop_replaced_buffer(FileCommands *self, Document *replaced, Document *shown);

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
        ptrlist_add(&open_before, document_list_get(editor->documents, i));
    Document *replaced = command_document(editor);
    char *error = NULL;
    char *folder = files_answer_folder(editor);
    bool opened_all = document_list_open_matching(editor->documents, file_name, folder, &opened, &messages, &error);
    free(folder);
    if (!opened_all)
    {
        error_popup_show(editor, error, "Enter/Esc=close"); /* as at the start: no buffer would show it */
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
        drop_replaced_buffer(self, replaced, opened.data[0]);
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
                files_offer_recovery(self, opened.data[i]); /* the first one last, so that it ends up shown */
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
    StringBuilder details; /* after the name, which is shortened to leave room for them */
    sb_init(&details);
    if (document_is_modified(document))
        sb_append_char(&details, '*');
    sb_append_format(&details, "  (%d lines, %s, %s", document_line_count(document),
                     document_line_ending_name(document), document_is_latin1(document) ? "Latin-1" : "UTF-8");
    if (document_has_byte_order_mark(document))
        sb_append(&details, ", BOM");
    if (document_is_read_only(document))
        sb_append(&details, document_access(document) == DOCUMENT_READ_ONLY_DISK ? ", read-only on disk" : ", read-only");
    sb_append_format(&details, ", syntax: %s)", syntax_highlighter_name_for(editor->highlighter, document));
    const char *label = "File: ";
    StringBuilder text;
    sb_init(&text);
    sb_append(&text, label);
    if (document_full_path(document)[0] != '\0')
    {
        int room = status_bar_path_room(editor->screen, sb_text(&details)) - display_width_of_text(label);
        char *shown = file_names_for_display_within(document_full_path(document), room);
        sb_append(&text, shown);
        free(shown);
    }
    else
    {
        sb_append(&text, document_display_name(document));
    }
    sb_append(&text, sb_text(&details));
    status_bar_show(&editor->status, sb_text(&text));
    sb_free(&text);
    sb_free(&details);
}

/* Writing a marked block failed: says why in an error popup, like a save that failed. */
static void show_write_failed(Editor *editor, const char *reason)
{
    StringBuilder message;
    sb_init(&message);
    sb_append_format(&message, "Write failed: %s. The block is not written.", reason);
    error_popup_show(editor, sb_text(&message), "Enter/Esc=close");
    sb_free(&message);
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
            editor_window_clamp_to_document(window);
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

/*
 * Asks about one recovery file in a popup, as text is at risk (Mikael's choice over the status line): 'y', 'n' or 'd'. Esc means
 * 'n', which loses nothing: the file stays and is offered again. Enter answers nothing, so that one out of habit can't.
 */
static int ask_about(FileCommands *self, const RecoveredText *found, const char *name)
{
    char when[32];
    recovered_text_time(found, when, sizeof(when));
    StringBuilder question;
    sb_init(&question);
    if (name != NULL)
        sb_append_format(&question, "%s has unsaved changes from %s. Restore them?", name, when);
    else
        sb_append_format(&question, "A buffer without a file had unsaved text at %s. Restore it?", when);
    rune answer = error_popup_ask(self->editor, "Recovery", sb_text(&question), "y=restore  n=not now  d=delete", "ynd");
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
        status_bar_show_error(&editor->status, "The recovery file could not be deleted.");
    else
        status_bar_show(&editor->status, "Recovery file deleted.");
}

void files_offer_recovery(FileCommands *self, Document *document)
{
    Editor *editor = self->editor;
    if (document_file_name(document)[0] == '\0')
        return;
    PointerList found;
    ptrlist_init(&found);
    recovery_store_find(editor->recovery, document_disk_path(document), &found);
    bool asking = true;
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
                asking = false; /* Older ones are kept: they can be restored after this one is deleted. */
            }
            else if (answer == 'd')
            {
                delete_recovery_file(editor, recovered);
            }
            else
            {
                asking = false;
            }
        }
        recovered_text_free(recovered);
    }
    ptrlist_free(&found);
}

/* An unchanged buffer without a file, which restored text can go into instead of a new buffer. */
static bool is_unused(const Document *document)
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
    bool asking = true;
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
                asking = false;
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
    PointerList documents; /* A copy: restoring text without a file can add buffers. */
    ptrlist_init(&documents);
    for (int i = 0; i < document_list_count(editor->documents); i++)
        ptrlist_add(&documents, document_list_get(editor->documents, i));
    for (int i = 0; i < documents.length; i++)
        files_offer_recovery(self, documents.data[i]);
    ptrlist_free(&documents);
    if (command_document(editor) != shown && ptrlist_index_of(&editor->documents->documents, shown) >= 0)
        editor_window_show(command_window(editor), shown); /* back to the buffer the start showed */
    offer_unnamed_recovery(self);
}

/*
 * Removes what the settings say before saving. In Markdown, two spaces at the end of a line are a line break; in a patch, an
 * unchanged empty line is a single space, and every line counts.
 */
static void strip_before_saving(Editor *editor, Document *document)
{
    const EditorSettings *settings = editor->settings;
    if ((!settings->strip_trailing && !settings->strip_empty_lines) || document_kind_is_patch(document))
        return;
    if (settings->strip_trailing && !document_kind_is_markdown(document))
        document_strip_trailing_whitespace(document);
    if (settings->strip_empty_lines && document_strip_empty_last_lines(document) > 0)
        clamp_windows_of(editor, document);
}

/*
 * Asks whether to write text that Latin-1 can't hold as UTF-8; `what` names it ("Line 12" or "Line 3 of the block"). True for
 * yes. Never writes such characters as something else (as 2.2.0 wrote them as ?).
 */
static bool agree_to_utf8(Editor *editor, const char *what, const char *verb)
{
    char question[160];
    snprintf(question, sizeof(question), "%s has characters that Latin-1 can't hold.  %s as UTF-8 [yn]? ", what, verb);
    return prompter_ask_letter(editor->prompter, question, "yn") == 'y';
}

/*
 * True, with the reason on the status line, if a name the user gave (`path`, `~` expanded) is one that Windows keeps for a device
 * (file_names_device_message), which can be neither read nor written as a file.
 */
static bool refuse_device(Editor *editor, const char *path)
{
    char *message = file_names_device_message(path);
    if (message == NULL)
        return false;
    status_bar_show_error(&editor->status, message);
    free(message);
    return true;
}

/*
 * For a name the user gave to write to (`path`, `~` expanded; `given` as typed, for the question): true if no file has it, or the
 * user agrees to replace the file (y); false for a device's name (refuse_device), or n or Esc, with "Not written." on the status
 * line. BRIEF 3.1 replaced it without asking; Blite asks, as the old file is lost otherwise (Mikael's choice).
 */
static bool may_write_over(Editor *editor, const char *path, const char *given)
{
    if (refuse_device(editor, path))
        return false;
    if (!fs_file_exists(path))
        return true;
    const char *asked = " already exists.  Overwrite it [yn]? ";
    char *shown = file_names_for_display_within(given, status_bar_path_room(editor->screen, asked));
    StringBuilder question;
    sb_init(&question);
    sb_append_format(&question, "%s%s", shown, asked);
    free(shown);
    bool agreed = prompter_ask_letter(editor->prompter, sb_text(&question), "yn") == 'y';
    sb_free(&question);
    if (!agreed)
        status_bar_show(&editor->status, "Not written.");
    return agreed;
}

/*
 * For a Latin-1 document with characters Latin-1 can't hold: asks, and makes it UTF-8 if the user agrees. False to save nothing.
 */
static bool ready_for_encoding(Editor *editor, Document *document)
{
    int line = document_first_line_beyond_latin1(document);
    if (line < 0)
        return true;
    char what[40];
    snprintf(what, sizeof(what), "Line %d", line + 1);
    if (!agree_to_utf8(editor, what, "Save"))
    {
        status_bar_show(&editor->status, "Not saved.");
        return false;
    }
    document_convert_to_utf8(document);
    return true;
}

/* What came of asking for a new output file name. */
typedef enum OutputFileAnswer
{
    OUTPUT_FILE_CHANGED,  /* the document has the new name */
    OUTPUT_FILE_SAME,     /* the user kept the name it has */
    OUTPUT_FILE_CANCELED, /* Esc, no name, or a name that is taken: nothing changed */
} OutputFileAnswer;

static OutputFileAnswer change_output_file(FileCommands *self, Document *document);

/*
 * A save failed: says why in an error popup, as the text is at risk, and on Enter asks for another name to save it under, as
 * BRIEF did; true to save again, under the new name or, if the user kept it, the same one. Esc, or no name, leaves the buffer
 * modified and unsaved.
 */
static bool offer_another_name(FileCommands *self, Document *document, const char *reason)
{
    StringBuilder message;
    sb_init(&message);
    sb_append_format(&message, "Write failed: %s. The buffer is not saved.", reason);
    ErrorPopupAnswer answer = error_popup_show(self->editor, sb_text(&message), "Enter=another name  Esc=close");
    sb_free(&message);
    return answer == ERROR_POPUP_ENTER && change_output_file(self, document) != OUTPUT_FILE_CANCELED;
}

bool files_save(FileCommands *self, Document *document)
{
    Editor *editor = self->editor;
    if (document_is_read_only(document))
    {
        status_bar_show_error(&editor->status, "Buffer is read-only.");
        return false;
    }
    if (document_file_name(document)[0] == '\0')
    {
        char *name = ask_file_name(self, "Write as: ", "", FILE_TO_WRITE);
        if (name == NULL)
            return false;
        char *folder = files_answer_folder(editor);
        char *expanded = file_names_from_answer(name, folder); /* a buffer without a file: from the current folder */
        free(folder);
        bool may_write = true;
        if (document_list_find(editor->documents, expanded) != NULL)
        {
            status_bar_show_error(&editor->status, "That file is already in the buffer list.");
            may_write = false;
        }
        else
        {
            may_write = may_write_over(editor, expanded, name);
        }
        free(name);
        if (!may_write)
        {
            free(expanded);
            return false;
        }
        document_rename(document, expanded);
        free(expanded);
        syntax_highlighter_attach(editor->highlighter, document);
    }
    else
    {
        ReloadResult reloaded = file_reloader_check_before_saving(editor->reloader, document);
        if (reloaded == RELOAD_DONE || reloaded == RELOAD_CANCELED)
            return false;
    }
    if (!ready_for_encoding(editor, document))
        return false;
    strip_before_saving(editor, document);
    char *error = NULL;
    while (document_save(document, editor->settings->create_backups, &error) != 0)
    {
        bool has_new_name = offer_another_name(self, document, error);
        free(error);
        error = NULL;
        if (!has_new_name)
            return false;
    }
    recovery_store_forget(editor->recovery, document);
    return true;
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
        return;
    char *folder = files_answer_folder(editor);
    char *expanded = file_names_from_answer(name, folder);
    free(folder);
    bool may_write = may_write_over(editor, expanded, name);
    free(name);
    if (!may_write)
    {
        free(expanded);
        return;
    }
    BlockLines block;
    blocks_lines_of_block(editor->blocks, &block);
    bool final_line_ending = block.ends_with_line_ending || block.lines.length > 0;
    /* Each line is written with the line ending of the line it comes from. */
    LineEnding *endings = mem_alloc(sizeof(LineEnding) * (size_t)(block.lines.length > 0 ? block.lines.length : 1));
    for (int i = 0; i < block.lines.length; i++)
        endings[i] = document_line_ending_of(document, block.first_line + i);
    StringBuilder data;
    sb_init(&data);
    if (!document_encode(document, block.lines.data, block.lines.length, endings, final_line_ending, &data))
    {
        char what[48];
        snprintf(what, sizeof(what), "Line %d of the block",
                 file_codec_first_line_beyond_latin1(block.lines.data, block.lines.length) + 1);
        if (!agree_to_utf8(editor, what, "Write it"))
        {
            status_bar_show(&editor->status, "Not written.");
            linelist_free(&block.lines);
            free(endings);
            sb_free(&data);
            free(expanded);
            return;
        }
        sb_truncate(&data, 0);
        file_codec_encode(block.lines.data, block.lines.length, final_line_ending, endings, document_line_ending(document), false,
                          false, &data);
    }
    linelist_free(&block.lines);
    free(endings);
    /* Saved as a buffer is, so that a full disk leaves no half file, and a file the user agreed to replace whole if it fails. */
    bool failed = fs_save_file(expanded, data.data != NULL ? data.data : "", data.length) != 0;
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

/*
 * Whether Alt+W should write the buffer: only if it was changed, as in BRIEF ("File has not been modified -- not written."), but
 * also a buffer without a file (which asks for a name, so that an empty file can be made) and one whose file is gone from the disk
 * (Blite reports that and keeps the text, so Alt+W writes it back).
 */
static bool needs_writing(Document *document)
{
    return document_is_modified(document) || document_file_name(document)[0] == '\0' ||
           !fs_file_exists(document_disk_path(document));
}

/*
 * True, with `message` or the reloader's on the status line, if Alt+W writes nothing as the buffer hasn't changed
 * (needs_writing). A read-only buffer is left to files_save, which says so; and the file is checked first, as before saving, for
 * changes by other programs that the watch missed, so that the buffer is reloaded then.
 */
static bool refuse_unmodified(FileCommands *self, Document *document, const char *message)
{
    if (needs_writing(document) || document_is_read_only(document))
        return false;
    ReloadResult reloaded = file_reloader_check_before_saving(self->editor->reloader, document);
    if (reloaded != RELOAD_DONE && reloaded != RELOAD_CANCELED)
        status_bar_show(&self->editor->status, message);
    return true;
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
    if (refuse_unmodified(self, document, "File has not been modified -- not written."))
        return;
    if (files_save(self, document))
        status_bar_show(&self->editor->status, "Write successful.");
}

/*
 * Asks for a new output file name for the document (Alt+O) and gives it that name; a read-only buffer can be changed then. Nothing
 * changes if the user keeps the name it has (as the question shows it), gives none, or gives one that a file or another buffer
 * has already.
 */
static OutputFileAnswer change_output_file(FileCommands *self, Document *document)
{
    Editor *editor = self->editor;
    /* The name alone, as the answer starts from the buffer's folder (files_answer_folder): "a.txt" is the same file. */
    char *answer = ask_file_name(self, "Enter new output file name: ", fs_file_name(document_disk_path(document)), FILE_TO_WRITE);
    if (answer == NULL)
        return OUTPUT_FILE_CANCELED;
    char *folder = files_answer_folder(editor);
    char *name = file_names_from_answer(answer, folder);
    free(folder);
    bool is_device = refuse_device(editor, name);
    free(answer);
    if (is_device)
    {
        free(name);
        return OUTPUT_FILE_CANCELED;
    }
    Document *other = document_list_find(editor->documents, name);
    if (other == document)
    {
        free(name);
        return OUTPUT_FILE_SAME;
    }
    if (fs_file_exists(name))
    {
        status_bar_show_error(&editor->status, "File already exists.");
        free(name);
        return OUTPUT_FILE_CANCELED;
    }
    if (other != NULL)
    {
        status_bar_show_error(&editor->status, "That file is already in the buffer list.");
        free(name);
        return OUTPUT_FILE_CANCELED;
    }
    bool was_read_only = document_is_read_only(document);
    document_rename(document, name);
    free(name);
    document_set_access(document, DOCUMENT_READ_WRITE); /* a new file, so neither the user's nor the disk's read-only applies */
    document_mark_modified(document);
    document_set_backup_done(document, true);
    syntax_highlighter_attach(editor->highlighter, document);
    const char *message = was_read_only ? "Output file changed; the buffer can be changed now." : "Output file changed.";
    status_bar_show(&editor->status, message);
    return OUTPUT_FILE_CHANGED;
}

/* Also in a read-only buffer: the new name is a file of its own, which the buffer may change. */
void files_change_output_file(void *context)
{
    FileCommands *self = context;
    change_output_file(self, command_document(self->editor)); /* the same name, or none, ends Alt+O without a word */
}

/* The text of a file (or open buffer) with '\n' line ends; returns false if it cannot be read. `typed`: the name for messages. */
static bool read_text(FileCommands *self, const char *name, const char *typed, RuneList *text)
{
    Editor *editor = self->editor;
    Document *source = document_list_find(editor->documents, name);
    if (source != NULL)
    {
        if (source == command_document(editor))
        {
            status_bar_show_error(&editor->status, "Can't read a file into itself.");
            return false;
        }
        for (int i = 0; i < document_line_count(source); i++)
        {
            const RuneList *line = document_line(source, i);
            runelist_add_range(text, line->data, line->length);
            runelist_add(text, '\n');
        }
        return true;
    }
    if (refuse_device(editor, name))
        return false;
    StringBuilder message;
    sb_init(&message);
    size_t length;
    char *data = NULL;
    char *missing = file_names_missing_message(typed, name, "read", status_bar_path_room(editor->screen, ""));
    if (missing != NULL)
    {
        sb_append(&message, missing);
    }
    else if (fs_directory_exists(name))
    {
        char *shown = file_names_for_display_within(typed, status_bar_path_room(editor->screen, " is a folder."));
        sb_append_format(&message, "%s is a folder.", shown);
        free(shown);
    }
    else if ((data = fs_read_all(name, &length)) == NULL)
    {
        StringBuilder words;
        sb_init(&words);
        sb_append_format(&words, "Unable to read : %s.", fs_last_error());
        char *shown = file_names_for_display_within(typed, status_bar_path_room(editor->screen, sb_text(&words)));
        sb_append_format(&message, "Unable to read %s: %s.", shown, fs_last_error());
        free(shown);
        sb_free(&words);
    }
    free(missing);
    if (data == NULL)
    {
        status_bar_show_error(&editor->status, sb_text(&message));
        sb_free(&message);
        return false;
    }
    sb_free(&message);
    DecodedText decoded = file_codec_decode(data, length);
    free(data);
    for (int i = 0; i < decoded.length; i++) /* CR LF, LF and CR all end a line, as when a file is opened */
    {
        if (decoded.code_points[i] == '\r' && i + 1 < decoded.length && decoded.code_points[i + 1] == '\n')
            continue;
        runelist_add(text, decoded.code_points[i] == '\r' ? '\n' : decoded.code_points[i]);
    }
    free(decoded.code_points);
    return true;
}

void files_read_file(void *context)
{
    if (!command_can_change(((FileCommands *)context)->editor))
        return;
    FileCommands *self = context;
    Editor *editor = self->editor;
    char *answer = ask_file_name(self, "File to read: ", "", FILE_TO_READ);
    if (answer == NULL)
        return;
    char *folder = files_answer_folder(editor);
    char *name = file_names_from_answer(answer, folder);
    free(folder);
    RuneList text;
    runelist_init(&text);
    if (read_text(self, name, answer, &text))
    {
        EditorWindow *window = command_window(editor);
        int index = document_prepare_insert(window->document, window->cursor_line, window->cursor_column);
        document_insert_at(window->document, window->cursor_line, index, text.data, text.length);
        status_bar_show(&editor->status, "File read.");
    }
    runelist_free(&text);
    free(name);
    free(answer);
}

static bool confirm_delete(FileCommands *self, Document *document)
{
    if (!document_is_modified(document))
        return true;
    rune answer = prompter_ask_letter(self->editor->prompter, "This buffer has not been saved.  Delete [ynw]? ", "ynw");
    if (answer == 'y')
        return true;
    if (answer == 'w')
        return files_save(self, document);
    return false;
}

/* True if the only buffer is an unchanged one without a file: what deleting the last buffer leaves. */
static bool has_only_an_empty_buffer(const Editor *editor)
{
    if (document_list_count(editor->documents) > 1)
        return false;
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
        editor_clear_highlight(editor);
    recovery_store_forget(editor->recovery, document); /* The user chose to lose the changes. */
    document_free(document);
}

/*
 * Deletes the buffer that an opened file has replaced in the current window, if it is an empty buffer without a file or a label,
 * never changed (so that nothing can be lost), and no other window shows it: Blite's start without files gives one, and it would
 * only be in the way. BRIEF had none to delete: it asked for a file at such a start.
 */
static void drop_replaced_buffer(FileCommands *self, Document *replaced, Document *shown)
{
    Editor *editor = self->editor;
    if (replaced == shown || !is_unused(replaced) || document_label(replaced)[0] != '\0' ||
        document_list_index_of(editor->documents, replaced) < 0)
        return;
    PointerList windows;
    ptrlist_init(&windows);
    window_manager_list_windows(editor->windows, &windows);
    bool is_shown = false;
    for (int i = 0; i < windows.length; i++)
    {
        const EditorWindow *window = windows.data[i];
        if (window->document == replaced)
            is_shown = true;
    }
    ptrlist_free(&windows);
    if (!is_shown)
        remove_document(self, replaced, shown);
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
        return;
    remove_document(self, document, document_list_neighbor(editor->documents, document, 1));
    status_bar_show(&editor->status, "Buffer deleted.");
}

/* Names wider than this don't widen the name column; their path moves right instead. */
#define BUFFER_LIST_MAX_NAME_WIDTH 40
/* Between a name and its folder: two spaces, as one is easy to miss (Mikael's choice). */
#define BUFFER_LIST_GAP "  "
#define BUFFER_LIST_GAP_WIDTH 2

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

/*
 * The name in the buffer list: the last part of the file's full path, as in the title (so a long name, never the short one it was
 * given by on Windows), or a buffer's label as it is (it can hold a "/").
 */
static const char *list_name_of(const Document *document)
{
    const char *path = document_full_path(document);
    return path[0] != '\0' ? fs_file_name(path) : document_display_name(document);
}

/* The widest file name in the list (in screen columns), up to BUFFER_LIST_MAX_NAME_WIDTH. */
static int buffer_list_name_width(const PointerList *documents)
{
    int widest = 0;
    for (int i = 0; i < documents->length; i++)
    {
        int width = display_width_of_text(list_name_of(documents->data[i]));
        if (width > widest)
            widest = width;
    }
    return widest < BUFFER_LIST_MAX_NAME_WIDTH ? widest : BUFFER_LIST_MAX_NAME_WIDTH;
}

/* The path the buffer list shows for a buffer (malloc'd): "~" for the home folder, or "(no file)". */
static char *list_path_of(const Document *document)
{
    const char *path = document_full_path(document);
    return path[0] != '\0' ? file_names_for_display(path) : mem_strdup("(no file)");
}

/*
 * The folder the buffer list shows for a buffer (malloc'd), in a column of its own after the name (Mikael's choice, so that the
 * name isn't shown twice and the folder has the room): list_path_of's without the name and the separator before it, "~" for
 * the home folder itself, the root's separator kept ("/", "C:\\"), or "(no file)". It is always the start of list_path_of's.
 */
static char *list_folder_of(const Document *document)
{
    char *path = list_path_of(document);
    if (document_full_path(document)[0] == '\0')
        return path;
    size_t end = (size_t)(fs_file_name(path) - path);
    bool is_root = end == 1 || (end == 3 && path[1] == ':');
    if (end > 0 && !is_root)
        end--;
    path[end] = '\0';
    return path;
}

/* Where the folder starts in the buffer list's item for `document`, in screen columns: after its number, mark and name. */
static int list_path_column(const FileCommands *self, const Document *document)
{
    int name_width = display_width_of_text(list_name_of(document));
    /* "12) *name  " */
    return self->number_width + 3 + (name_width > self->name_width ? name_width : self->name_width) + BUFFER_LIST_GAP_WIDTH;
}

/*
 * The folder the buffer list shows for a buffer (malloc'd): list_folder_of's, shortened as the window title's path
 * (file_names_shorten) when the list at its widest, the screen's less 4, has no room for it, so that its end stays in sight.
 */
static char *list_shown_folder_of(const FileCommands *self, const Document *document)
{
    char *path = list_folder_of(document);
    int room = screen_width(self->editor->screen) - 8 - list_path_column(self, document); /* the frame and its margins */
    char *shown = file_names_shorten(path, room > 10 ? room : 10);
    free(path);
    return shown;
}

/* True if the buffer list's filter searches the paths: once a folder separator is typed (Mikael's choice). */
static bool filter_searches_paths(const FileCommands *self)
{
    return list_filter_typed_holds(&self->buffer_filter, '/') || list_filter_typed_holds(&self->buffer_filter, fs_separator());
}

/* The text the buffer list's filter searches in: the buffer's name, or its path. */
static const char *searched_text_of(void *context, int index)
{
    FileCommands *self = context;
    const Document *document = self->buffer_order.data[index];
    free(self->searched_text);
    self->searched_text = filter_searches_paths(self) ? list_path_of(document) : mem_strdup(list_name_of(document));
    return self->searched_text;
}

/* Orders the buffers for the list (the current one first) and filters them; again after every key, as a buffer can be deleted. */
static void order_and_filter_buffers(FileCommands *self)
{
    ptrlist_clear(&self->buffer_order);
    document_list_in_list_order(self->editor->documents, command_document(self->editor), &self->buffer_order);
    list_filter_apply(&self->buffer_filter, self->buffer_order.length, searched_text_of, self);
}

/* The buffer shown at `selection`; NULL when the filter has left none. */
static Document *shown_buffer(const FileCommands *self, int selection)
{
    if (selection < 0 || selection >= list_filter_count(&self->buffer_filter))
        return NULL;
    return self->buffer_order.data[list_filter_item(&self->buffer_filter, selection)];
}

static void buffer_list_items(void *context, StringList *items)
{
    FileCommands *self = context;
    order_and_filter_buffers(self);
    /* Both columns are as wide as their widest entry among all buffers, so the names and paths line up, also when filtered. */
    self->number_width = digit_count(self->buffer_order.length);
    self->name_width = buffer_list_name_width(&self->buffer_order);
    for (int i = 0; i < list_filter_count(&self->buffer_filter); i++)
    {
        int number = list_filter_item(&self->buffer_filter, i);
        Document *document = self->buffer_order.data[number];
        char *path = list_shown_folder_of(self, document);
        const char *name = list_name_of(document);
        StringBuilder item;
        sb_init(&item);
        /* A modified buffer's "*" is right before its name (Mikael's choice), where it is easy to see in a long list. */
        sb_append_format(&item, "%*d) %s%s", self->number_width, number + 1, document_is_modified(document) ? "*" : " ", name);
        int padding = self->name_width - display_width_of_text(name);
        sb_append_repeat(&item, ' ', padding > 0 ? padding : 0);
        sb_append(&item, BUFFER_LIST_GAP);
        sb_append(&item, path);
        free(path);
        strlist_add_owned(items, sb_take(&item));
    }
}

/*
 * Marks in `colors` the characters of `shown` (one color each) that are marked in `full[0..length)` (`marked`), where `shown` is
 * `full`, or `full` shortened by file_names_shorten: then those in its kept start and end are in their places, and those left
 * out on the "…".
 */
static void mark_in_shortened(const unsigned char *marked, const rune *full, int length, const char *shown, unsigned char *colors)
{
    int shown_length = 0;
    rune *shown_runes = utf8_code_points(shown, &shown_length);
    int head = 0; /* the characters kept at the start: up to the "…", where the two differ */
    while (head < shown_length && head < length && shown_runes[head] == full[head])
        head++;
    int tail = shown_length == length ? 0 : shown_length - head - 1; /* those kept at the end, after the "…" */
    for (int i = 0; i < length; i++)
    {
        if (marked[i] == 0)
            continue;
        int at = i;
        if (shown_length != length)
            at = i < head ? i : (i >= length - tail ? head + 1 + i - (length - tail) : head);
        if (at >= 0 && at < shown_length)
            colors[at] = marked[i];
    }
    free(shown_runes);
}

/*
 * Marks the typed text in a row of the list when the filter searches paths. It found the text in the whole path (list_path_of),
 * folder and name, so its characters are marked where they are shown: those of the name in the name (`name_colors`), and those
 * of the folder in the folder the list shows (`shown`, list_shown_folder_of; `folder_colors`). The separator between them is in
 * neither.
 */
static void mark_path_match(FileCommands *self, int index, const Document *document, const char *shown, unsigned char *name_colors,
                            unsigned char *folder_colors)
{
    char *path = list_path_of(document);
    int path_length = 0;
    rune *path_runes = utf8_code_points(path, &path_length);
    unsigned char *marked = mem_zalloc((size_t)(path_length > 0 ? path_length : 1));
    list_filter_mark_match(&self->buffer_filter, index, marked, path_length, 0);
    if (document_full_path(document)[0] == '\0')
    {
        mark_in_shortened(marked, path_runes, path_length, shown, folder_colors); /* "(no file)" */
    }
    else
    {
        int name_start = path_length - utf8_length(fs_file_name(path));
        for (int i = name_start; i < path_length; i++)
            name_colors[i - name_start] = marked[i];
        char *folder = list_folder_of(document);
        mark_in_shortened(marked, path_runes, utf8_length(folder), shown, folder_colors);
        free(folder);
    }
    free(marked);
    free(path_runes);
    free(path);
}

/* The buffer list's colors: the popup's, with the typed text marked in the names, or names and folders, as a search match. */
static void buffer_list_colors_of(void *context, int index, const unsigned char **colors, int *count)
{
    FileCommands *self = context;
    const Document *document = shown_buffer(self, index);
    if (document == NULL)
    {
        *colors = NULL;
        *count = 0;
        return;
    }
    const char *name = list_name_of(document);
    int name_start = self->number_width + 3; /* "12) *" */
    int padding = self->name_width - display_width_of_text(name);
    int path_start = name_start + utf8_length(name) + (padding > 0 ? padding : 0) + BUFFER_LIST_GAP_WIDTH;
    char *shown = list_shown_folder_of(self, document);
    int size = path_start + utf8_length(shown);
    if (size > self->colors_size)
    {
        self->colors = mem_realloc(self->colors, (size_t)size);
        self->colors_size = size;
    }
    memset(self->colors, 0, (size_t)size);
    if (filter_searches_paths(self))
        mark_path_match(self, index, document, shown, self->colors + name_start, self->colors + path_start);
    else
        list_filter_mark_match(&self->buffer_filter, index, self->colors, size, name_start);
    free(shown);
    *colors = self->colors;
    *count = size;
}

/*
 * Typing filters the list (as in the routine list), so the commands are on Alt+E, Alt+D and Alt+W, not on BRIEF's plain E, D
 * and W (Mikael's choice); keypad minus deletes too, as BRIEF's did, but "-" is typed into the filter, as file names hold it.
 */
static PopupResponse handle_buffer_list_key(void *context, const InputEvent *input, int selection)
{
    FileCommands *self = context;
    Editor *editor = self->editor;
    Document *document = shown_buffer(self, selection);
    int selected = document != NULL ? list_filter_item(&self->buffer_filter, selection) : -1;
    if (list_filter_handle_key(&self->buffer_filter, input))
    {
        order_and_filter_buffers(self);
        return popup_list_filter_changed(editor->popup, &self->buffer_filter, selected);
    }
    if (document == NULL)
        return popup_response(false, selection); /* no buffer is left to act on: Backspace or Esc */
    Document *next = self->buffer_order.data[(selected + 1) % self->buffer_order.length];
    char name[48];
    input_event_name(input, name, sizeof(name));
    if (input->key == KEY_ENTER || strcmp(name, "M-e") == 0)
    {
        editor_window_show(command_window(editor), document);
        return popup_response(true, selection);
    }
    if (strcmp(name, "M-d") == 0 || strcmp(name, "Pad-") == 0 || input->key == KEY_DELETE)
    {
        /* The selection stays on its row, where the next buffer moves up, so holding the key deletes one after the other. */
        if (!has_only_an_empty_buffer(editor) && confirm_delete(self, document))
            remove_document(self, document, next);
        return popup_response(false, selection);
    }
    if (strcmp(name, "M-w") == 0)
    {
        if (!refuse_unmodified(self, document, "Buffer not modified.")) /* BRIEF's words in its buffer list */
        {
            if (files_save(self, document))
                status_bar_show(&editor->status, "Write successful.");
        }
    }
    return popup_response(false, selection);
}

void files_buffer_list(void *context)
{
    FileCommands *self = context;
    list_filter_free(&self->buffer_filter);
    list_filter_init(&self->buffer_filter);
    PopupColoring coloring;
    coloring.context = self;
    coloring.background_attribute = COLOR_POPUP;
    coloring.frame_attribute = COLOR_POPUP;
    coloring.colors_of = buffer_list_colors_of;
    popup_list_set_filter(self->editor->popup, "");
    popup_list_show(self->editor->popup, "Buffer List", buffer_list_items, 0,
                    "\xE2\x86\x91\xE2\x86\x93=select  typing=filter  Enter=edit  Alt+D/Del=delete  Alt+W=write  Esc=exit",
                    handle_buffer_list_key, self, &coloring);
    ptrlist_clear(&self->buffer_order);
}

bool files_save_all(FileCommands *self)
{
    PointerList modified;
    ptrlist_init(&modified);
    document_list_modified(self->editor->documents, &modified);
    bool ok = true;
    for (int i = 0; i < modified.length && ok; i++)
        ok = files_save(self, modified.data[i]);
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
            snprintf(question, sizeof(question), "1 buffer has not been saved. Exit [ynw]? ");
        else
            snprintf(question, sizeof(question), "%d buffers have not been saved. Exit [ynw]? ", count);
        rune answer = prompter_ask_letter(editor->prompter, question, "ynw");
        if (answer == 'w')
        {
            if (!files_save_all(self))
                return;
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
        editor_request_quit(self->editor);
}
