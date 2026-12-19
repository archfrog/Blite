#include "file_commands.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "block_commands.h"
#include "characters/display_width.h"
#include "command_group.h"
#include "core/document_list.h"
#include "core/file_names.h"
#include "dialogs/popup_list.h"
#include "documents/file_codec.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "foundation/utf8.h"
#include "highlighting/syntax_definition.h"
#include "platform/file_system.h"

FileCommands *file_commands_new(Editor *editor)
{
    FileCommands *commands = mem_zalloc(sizeof(FileCommands));
    commands->editor = editor;
    return commands;
}

void file_commands_free(FileCommands *commands)
{
    free(commands);
}

void file_commands_register(FileCommands *commands, Keymap *keymap)
{
    keymap_bind(keymap, "M-e", files_edit_file, commands);
    keymap_bind(keymap, "M-n", files_next_buffer, commands);
    keymap_bind(keymap, "M--", files_previous_buffer, commands);
    keymap_bind(keymap, "M-f", files_display_file_name, commands);
    keymap_bind(keymap, "M-w", files_write, commands);
    keymap_bind(keymap, "M-o", files_change_output_file, commands);
    keymap_bind(keymap, "M-r", files_read_file, commands);
    keymap_bind(keymap, "C--", files_delete_current_buffer, commands);
    keymap_bind(keymap, "M-b", files_buffer_list, commands);
    keymap_bind(keymap, "M-x", files_exit, commands);
    keymap_bind(keymap, "C-x", files_write_all_and_exit, commands);
}

/* Asks for a file name; NULL if canceled or empty (malloc'd, trimmed). */
static char *ask_file_name(FileCommands *commands, const char *label, const char *default_name)
{
    char *answer = prompter_ask(commands->editor->prompter, label, default_name, "file", 1);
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

void files_edit(FileCommands *commands, const char *file_name)
{
    Editor *editor = commands->editor;
    StringList messages;
    PointerList opened;
    strlist_init(&messages);
    ptrlist_init(&opened);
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
    }
    strlist_free(&messages);
    ptrlist_free(&opened);
}

void files_edit_file(void *context)
{
    FileCommands *commands = context;
    char *name = ask_file_name(commands, "File: ", "");
    if (name != NULL)
    {
        files_edit(commands, name);
        free(name);
    }
}

static void show_neighbor_buffer(FileCommands *commands, int step)
{
    Editor *editor = commands->editor;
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

/*
 * True for the files whose trailing whitespace means something and is kept when saving: Markdown (two trailing spaces are a
 * line break) and diff/patch files (an unchanged empty line is a single space). Decided by the buffer's syntax, and by the file
 * name too, so that it holds when the syntax file is missing or a user's own syntax has another name.
 */
static int keeps_trailing_whitespace(Document *document)
{
    static const char *const syntaxes[] = { "markdown", "patch" };
    static const char *const extensions[] = {
        ".md", ".mkd", ".mkdn", ".markdown", ".diff", ".patch", ".debdiff", ".rej",
    };
    const SyntaxDefinition *syntax = document_highlight(document)->syntax;
    for (size_t i = 0; syntax != NULL && i < sizeof syntaxes / sizeof syntaxes[0]; i++)
    {
        if (strcmp(syntax->name, syntaxes[i]) == 0)
        {
            return 1;
        }
    }
    for (size_t i = 0; i < sizeof extensions / sizeof extensions[0]; i++)
    {
        if (ends_with_ignoring_case(document_file_name(document), extensions[i]))
        {
            return 1;
        }
    }
    return 0;
}

int files_save(FileCommands *commands, Document *document)
{
    Editor *editor = commands->editor;
    if (document_is_read_only(document))
    {
        status_bar_show_error(&editor->status, "Buffer is read-only.");
        return 0;
    }
    if (document_file_name(document)[0] == '\0')
    {
        char *name = ask_file_name(commands, "Write as: ", "");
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
    if (editor->settings->strip_trailing && !keeps_trailing_whitespace(document))
    {
        document_strip_trailing_whitespace(document);
    }
    char *error = NULL;
    if (document_save(document, editor->settings->create_backups, &error) != 0)
    {
        show_write_failed(editor, error);
        free(error);
        return 0;
    }
    return 1;
}

static void write_marked_block(FileCommands *commands)
{
    Editor *editor = commands->editor;
    Document *document = command_document(editor);
    Mark *mark = document_mark(document);
    if (mark != NULL && mark->kind == MARK_COLUMN)
    {
        status_bar_show_error(&editor->status, "Can't write column blocks.");
        return;
    }
    char *name = ask_file_name(commands, "Write marked area as: ", "");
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
    FileCommands *commands = context;
    Document *document = command_document(commands->editor);
    if (document_mark(document) != NULL)
    {
        write_marked_block(commands);
        return;
    }
    if (files_save(commands, document))
    {
        status_bar_show(&commands->editor->status, "Write successful.");
    }
}

void files_change_output_file(void *context)
{
    if (!command_can_change(((FileCommands *)context)->editor))
    {
        return;
    }
    FileCommands *commands = context;
    Editor *editor = commands->editor;
    Document *document = command_document(editor);
    char *answer = ask_file_name(commands, "Enter new output file name: ", document_file_name(document));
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
static int read_text(FileCommands *commands, const char *name, IntList *text)
{
    Editor *editor = commands->editor;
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
    FileCommands *commands = context;
    Editor *editor = commands->editor;
    char *answer = ask_file_name(commands, "File to read: ", "");
    if (answer == NULL)
    {
        return;
    }
    char *name = file_names_expand_home(answer);
    free(answer);
    IntList text;
    intlist_init(&text);
    if (read_text(commands, name, &text))
    {
        EditorWindow *window = command_window(editor);
        int index = document_prepare_insert(window->document, window->cursor_line, window->cursor_column);
        document_insert_at(window->document, window->cursor_line, index, text.data, text.length);
        status_bar_show(&editor->status, "File read.");
    }
    intlist_free(&text);
    free(name);
}

static int confirm_delete(FileCommands *commands, Document *document)
{
    if (!document_is_modified(document))
    {
        return 1;
    }
    int answer = prompter_ask_letter(commands->editor->prompter, "This buffer has not been saved.  Delete [ynw]? ", "ynw");
    if (answer == 'y')
    {
        return 1;
    }
    if (answer == 'w')
    {
        return files_save(commands, document);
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
static void remove_document(FileCommands *commands, Document *document, Document *next)
{
    Editor *editor = commands->editor;
    Document *replacement = next != document ? next : document_list_create_empty(editor->documents);
    document_list_remove(editor->documents, document);
    window_manager_replace_document(editor->windows, document, replacement);
    bookmark_table_remove_document(&editor->bookmarks, document);
    if (editor->has_highlight && editor->highlight.document == document)
    {
        editor_clear_highlight(editor);
    }
    document_free(document);
}

void files_delete_current_buffer(void *context)
{
    FileCommands *commands = context;
    Editor *editor = commands->editor;
    if (has_only_an_empty_buffer(editor))
    {
        status_bar_show_error(&editor->status, "No buffer to delete.");
        return;
    }
    Document *document = command_document(editor);
    if (!confirm_delete(commands, document))
    {
        return;
    }
    remove_document(commands, document, document_list_neighbor(editor->documents, document, 1));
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
    FileCommands *commands = context;
    Editor *editor = commands->editor;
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
    FileCommands *commands = context;
    Editor *editor = commands->editor;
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
        if (!has_only_an_empty_buffer(editor) && confirm_delete(commands, document))
        {
            remove_document(commands, document, next);
        }
        return popup_response(0, selection);
    }
    if (strcmp(name, "w") == 0 || strcmp(name, "W") == 0 || strcmp(name, "M-w") == 0)
    {
        if (files_save(commands, document))
        {
            status_bar_show(&editor->status, "Write successful.");
        }
    }
    return popup_response(0, selection);
}

void files_buffer_list(void *context)
{
    FileCommands *commands = context;
    popup_list_show(commands->editor->popup, "Buffer List", buffer_list_items, 0,
                    "\xE2\x86\x91\xE2\x86\x93 select  E/Enter edit  D/Del delete  W write  Esc exit",
                    handle_buffer_list_key, commands, NULL);
}

int files_save_all(FileCommands *commands)
{
    PointerList modified;
    ptrlist_init(&modified);
    document_list_modified(commands->editor->documents, &modified);
    int ok = 1;
    for (int i = 0; i < modified.length && ok; i++)
    {
        ok = files_save(commands, modified.data[i]);
    }
    ptrlist_free(&modified);
    return ok;
}

void files_exit(void *context)
{
    FileCommands *commands = context;
    Editor *editor = commands->editor;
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
            if (!files_save_all(commands))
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
    FileCommands *commands = context;
    if (files_save_all(commands))
    {
        editor_request_quit(commands->editor);
    }
}
