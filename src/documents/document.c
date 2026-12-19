#include "document.h"

#include <stdlib.h>
#include <string.h>

#include "edit_operation.h"
#include "file_codec.h"
#include "foundation/memory.h"
#include "platform/file_system.h"
#include "undo_history.h"

struct Document
{
    DocumentHost *host;
    UndoHistory *history;
    IntList *lines;
    int line_count;
    int line_capacity;
    char *file_name;
    char *full_path;
    LineEnding line_ending;
    DocumentAccess access;
    int is_latin1;
    int has_byte_order_mark;
    int missing_final_newline;
    int is_new;
    int tab_width;
    int use_tabs;
    int version;
    int id;
    int has_mark;
    Mark mark;
    CursorPosition saved_cursor;
    int saved_top_line;
    int backup_done;
    HighlightState highlight;
};

static void reserve_lines(Document *document, int count)
{
    if (count > document->line_capacity)
    {
        document->line_capacity = mem_grow(document->line_capacity, count);
        document->lines = mem_realloc(document->lines, sizeof(IntList) * (size_t)document->line_capacity);
    }
}

/* Inserts `count` empty lines at `index`. */
static void insert_empty_lines(Document *document, int index, int count)
{
    reserve_lines(document, document->line_count + count);
    memmove(document->lines + index + count, document->lines + index,
            sizeof(IntList) * (size_t)(document->line_count - index));
    for (int i = 0; i < count; i++)
    {
        intlist_init(&document->lines[index + i]);
    }
    document->line_count += count;
}

static void remove_lines(Document *document, int index, int count)
{
    for (int i = 0; i < count; i++)
    {
        intlist_free(&document->lines[index + i]);
    }
    memmove(document->lines + index, document->lines + index + count,
            sizeof(IntList) * (size_t)(document->line_count - index - count));
    document->line_count -= count;
}

Document *document_new(DocumentHost *host, int tab_width, int use_tabs)
{
    static int next_id;
    Document *document = mem_zalloc(sizeof(Document));
    document->id = ++next_id;
    document->host = host;
    document->history = undo_history_new();
    document->tab_width = tab_width;
    document->use_tabs = use_tabs;
    document->line_ending = line_ending_default();
    document->access = DOCUMENT_READ_WRITE;
    document->file_name = mem_strdup("");
    document->full_path = mem_strdup("");
    highlight_state_init(&document->highlight);
    insert_empty_lines(document, 0, 1);
    return document;
}

void document_free(Document *document)
{
    if (document == NULL)
    {
        return;
    }
    remove_lines(document, 0, document->line_count);
    free(document->lines);
    undo_history_free(document->history);
    free(document->file_name);
    free(document->full_path);
    highlight_state_free(&document->highlight);
    free(document);
}

int document_line_count(const Document *document)
{
    return document->line_count;
}

const IntList *document_line(const Document *document, int index)
{
    return &document->lines[index];
}

const IntList *document_lines(const Document *document)
{
    return document->lines;
}

const char *document_file_name(const Document *document)
{
    return document->file_name;
}

const char *document_full_path(const Document *document)
{
    return document->full_path;
}

const char *document_display_name(const Document *document)
{
    return document->file_name[0] == '\0' ? "[No file]" : document->file_name;
}

void document_rename(Document *document, const char *file_name)
{
    char *copy = mem_strdup(file_name);
    free(document->file_name);
    document->file_name = copy;
    free(document->full_path);
    document->full_path = file_name[0] == '\0' ? mem_strdup("") : fs_full_path(file_name);
}

LineEnding document_line_ending(const Document *document)
{
    return document->line_ending;
}

void document_set_line_ending(Document *document, LineEnding line_ending)
{
    document->line_ending = line_ending;
}

DocumentAccess document_access(const Document *document)
{
    return document->access;
}

void document_set_access(Document *document, DocumentAccess access)
{
    document->access = access;
}

int document_is_read_only(const Document *document)
{
    return document->access != DOCUMENT_READ_WRITE;
}

int document_is_latin1(const Document *document)
{
    return document->is_latin1;
}

int document_has_byte_order_mark(const Document *document)
{
    return document->has_byte_order_mark;
}

int document_is_new(const Document *document)
{
    return document->is_new;
}

int document_tab_width(const Document *document)
{
    return document->tab_width;
}

void document_set_tab_width(Document *document, int tab_width)
{
    document->tab_width = tab_width;
}

int document_use_tabs(const Document *document)
{
    return document->use_tabs;
}

void document_set_use_tabs(Document *document, int use_tabs)
{
    document->use_tabs = use_tabs;
}

int document_is_modified(const Document *document)
{
    return undo_history_is_modified(document->history);
}

void document_mark_modified(Document *document)
{
    undo_history_mark_unsaved(document->history);
}

int document_version(const Document *document)
{
    return document->version;
}

int document_id(const Document *document)
{
    return document->id;
}

Mark *document_mark(Document *document)
{
    return document->has_mark ? &document->mark : NULL;
}

void document_set_mark(Document *document, MarkKind kind, int line, int column)
{
    document->has_mark = 1;
    document->mark.kind = kind;
    document->mark.line = line;
    document->mark.column = column;
}

void document_clear_mark(Document *document)
{
    document->has_mark = 0;
}

CursorPosition document_saved_cursor(const Document *document)
{
    return document->saved_cursor;
}

void document_set_saved_cursor(Document *document, CursorPosition cursor)
{
    document->saved_cursor = cursor;
}

int document_saved_top_line(const Document *document)
{
    return document->saved_top_line;
}

void document_set_saved_top_line(Document *document, int line)
{
    document->saved_top_line = line;
}

int document_backup_done(const Document *document)
{
    return document->backup_done;
}

void document_set_backup_done(Document *document, int done)
{
    document->backup_done = done;
}

HighlightState *document_highlight(Document *document)
{
    return &document->highlight;
}

/* ---- columns ---- */

int document_line_width(const Document *document, int line)
{
    const IntList *text = &document->lines[line];
    return display_width_of_line(text->data, text->length, document->tab_width);
}

int document_column_of(const Document *document, int line, int index)
{
    const IntList *text = &document->lines[line];
    return display_width_column_of(text->data, text->length, index, document->tab_width);
}

ColumnLocation document_locate(const Document *document, int line, int column)
{
    const IntList *text = &document->lines[line];
    return display_width_locate(text->data, text->length, column, document->tab_width);
}

int document_index_at(const Document *document, int line, int column)
{
    const IntList *text = &document->lines[line];
    return display_width_index_at(text->data, text->length, column, document->tab_width);
}

/* ---- changes without undo ---- */

static void touch(Document *document, int line)
{
    document->version++;
    highlight_state_invalidate_from(&document->highlight, line);
}

static void insert_without_undo(Document *document, TextPosition at, const int *text, int length)
{
    touch(document, at.line);
    int newlines = 0;
    for (int i = 0; i < length; i++)
    {
        if (text[i] == '\n')
        {
            newlines++;
        }
    }
    if (newlines == 0)
    {
        intlist_insert_range(&document->lines[at.line], at.index, text, length);
        return;
    }
    insert_empty_lines(document, at.line + 1, newlines);
    IntList *first = &document->lines[at.line];
    IntList *last = &document->lines[at.line + newlines];
    /* The tail of the original line moves to the end of the last new line. */
    intlist_add_range(last, first->data + at.index, first->length - at.index);
    intlist_set_length(first, at.index);
    int line = at.line;
    int start = 0;
    for (int i = 0; i <= length; i++)
    {
        if (i == length || text[i] == '\n')
        {
            IntList *target = &document->lines[line];
            if (line == at.line + newlines)
            {
                intlist_insert_range(target, 0, text + start, i - start);
            }
            else
            {
                intlist_add_range(target, text + start, i - start);
            }
            line++;
            start = i + 1;
        }
    }
    document->host->lines_changed(document->host->context, document, at.line, newlines);
}

void document_text_between(const Document *document, TextPosition start, TextPosition end, IntList *text)
{
    const IntList *first = &document->lines[start.line];
    if (start.line == end.line)
    {
        intlist_add_range(text, first->data + start.index, end.index - start.index);
        return;
    }
    intlist_add_range(text, first->data + start.index, first->length - start.index);
    for (int line = start.line + 1; line < end.line; line++)
    {
        intlist_add(text, '\n');
        intlist_add_range(text, document->lines[line].data, document->lines[line].length);
    }
    intlist_add(text, '\n');
    intlist_add_range(text, document->lines[end.line].data, end.index);
}

static void delete_without_undo(Document *document, TextPosition start, TextPosition end, IntList *removed)
{
    touch(document, start.line);
    if (removed != NULL)
    {
        document_text_between(document, start, end, removed);
    }
    IntList *first = &document->lines[start.line];
    if (start.line == end.line)
    {
        intlist_remove_range(first, start.index, end.index - start.index);
        return;
    }
    const IntList *last = &document->lines[end.line];
    intlist_set_length(first, start.index);
    intlist_add_range(first, last->data + end.index, last->length - end.index);
    remove_lines(document, start.line + 1, end.line - start.line);
    document->host->lines_changed(document->host->context, document, start.line, -(end.line - start.line));
}

/* ---- changes with undo ---- */

void document_insert(Document *document, TextPosition at, const int *text, int length)
{
    if (length == 0)
    {
        return;
    }
    insert_without_undo(document, at, text, length);
    EditOperation *operation = edit_operation_new(1, at, text, length);
    undo_history_record(document->history, operation,
                        document->host->command_sequence(document->host->context),
                        document->host->command_start_cursor(document->host->context));
}

void document_insert_at(Document *document, int line, int index, const int *text, int length)
{
    document_insert(document, text_position(line, index), text, length);
}

void document_delete(Document *document, TextPosition start, TextPosition end, IntList *removed)
{
    if (start.line == end.line && start.index >= end.index)
    {
        return;
    }
    IntList text;
    intlist_init(&text);
    delete_without_undo(document, start, end, &text);
    if (removed != NULL)
    {
        intlist_add_range(removed, text.data, text.length);
    }
    EditOperation *operation = edit_operation_new(0, start, text.data, text.length);
    intlist_free(&text);
    undo_history_record(document->history, operation,
                        document->host->command_sequence(document->host->context),
                        document->host->command_start_cursor(document->host->context));
}

void document_delete_range(Document *document, int start_line, int start_index, int end_line, int end_index, IntList *removed)
{
    document_delete(document, text_position(start_line, start_index), text_position(end_line, end_index), removed);
}

int document_strip_trailing_whitespace(Document *document)
{
    int changed = 0;
    int line_count = document_line_count(document);
    for (int line = 0; line < line_count; line++)
    {
        const IntList *text = document_line(document, line);
        int end = text->length;
        while (end > 0 && (text->data[end - 1] == ' ' || text->data[end - 1] == '\t'))
        {
            end--;
        }
        if (end < text->length)
        {
            document_delete_range(document, line, end, line, text->length, NULL);
            changed++;
        }
    }
    return changed;
}

int document_undo(Document *document, CursorPosition *cursor_before)
{
    UndoStep *step = undo_history_take_undo(document->history);
    if (step == NULL)
    {
        *cursor_before = cursor_position(0, 0);
        return 0;
    }
    for (int i = step->operations.length - 1; i >= 0; i--)
    {
        EditOperation *operation = step->operations.data[i];
        if (operation->is_insertion)
        {
            delete_without_undo(document, operation->position, edit_operation_end(operation), NULL);
        }
        else
        {
            insert_without_undo(document, operation->position, operation->text, operation->length);
        }
    }
    *cursor_before = step->cursor_before;
    return 1;
}

int document_redo(Document *document, TextPosition *position_after)
{
    UndoStep *step = undo_history_take_redo(document->history);
    *position_after = text_position(0, 0);
    if (step == NULL)
    {
        return 0;
    }
    for (int i = 0; i < step->operations.length; i++)
    {
        EditOperation *operation = step->operations.data[i];
        if (operation->is_insertion)
        {
            insert_without_undo(document, operation->position, operation->text, operation->length);
            *position_after = edit_operation_end(operation);
        }
        else
        {
            delete_without_undo(document, operation->position, edit_operation_end(operation), NULL);
            *position_after = operation->position;
        }
    }
    return 1;
}

/* ---- editing helpers ---- */

void document_whitespace_between(const Document *document, int from_column, int to_column, IntList *whitespace)
{
    int column = from_column;
    if (document->use_tabs)
    {
        for (;;)
        {
            int next_stop = (column / document->tab_width + 1) * document->tab_width;
            if (next_stop > to_column)
            {
                break;
            }
            intlist_add(whitespace, '\t');
            column = next_stop;
        }
    }
    while (column < to_column)
    {
        intlist_add(whitespace, ' ');
        column++;
    }
}

void document_pad_to(Document *document, int line, int column)
{
    int width = document_line_width(document, line);
    if (width < column)
    {
        IntList whitespace;
        intlist_init(&whitespace);
        document_whitespace_between(document, width, column, &whitespace);
        document_insert_at(document, line, document->lines[line].length, whitespace.data, whitespace.length);
        intlist_free(&whitespace);
    }
}

void document_expand_tab(Document *document, int line, int index)
{
    int width = display_width_at('\t', document_column_of(document, line, index), document->tab_width);
    document_delete_range(document, line, index, line, index + 1, NULL);
    IntList spaces;
    intlist_init(&spaces);
    intlist_add_repeat(&spaces, ' ', width);
    document_insert_at(document, line, index, spaces.data, spaces.length);
    intlist_free(&spaces);
}

int document_prepare_insert(Document *document, int line, int column)
{
    ColumnLocation location = document_locate(document, line, column);
    if (location.index >= document->lines[line].length)
    {
        if (location.offset > 0)
        {
            document_pad_to(document, line, column);
        }
        return document->lines[line].length;
    }
    if (location.offset > 0 && document->lines[line].data[location.index] == '\t')
    {
        document_expand_tab(document, line, location.index);
        return location.index + location.offset;
    }
    return location.index;
}

void document_split_tab_at(Document *document, int line, int column)
{
    ColumnLocation location = document_locate(document, line, column);
    if (location.index < document->lines[line].length && location.offset > 0 &&
        document->lines[line].data[location.index] == '\t')
    {
        document_expand_tab(document, line, location.index);
    }
}

/* ---- files ---- */

int document_load(Document *document, const char *file_name, const char **error)
{
    document_rename(document, file_name);
    if (fs_directory_exists(file_name))
    {
        *error = "is a directory";
        return -1;
    }
    if (!fs_file_exists(file_name))
    {
        document->is_new = 1;
        return 0;
    }
    size_t length;
    char *data = fs_read_all(file_name, &length);
    if (data == NULL)
    {
        *error = fs_last_error();
        return -1;
    }
    DecodedText decoded = file_codec_decode(data, length);
    document->is_latin1 = decoded.is_latin1;
    document->has_byte_order_mark = decoded.has_byte_order_mark;
    document->line_ending = line_ending_detect(data, length);
    document->access = fs_is_read_only(file_name) ? DOCUMENT_READ_ONLY_DISK : DOCUMENT_READ_WRITE;
    free(data);

    remove_lines(document, 0, document->line_count);
    int last_character = document->line_ending == LINE_ENDING_CR ? '\r' : '\n'; /* of a line ending */
    int start = 0;
    for (int i = 0; i <= decoded.length; i++)
    {
        if (i == decoded.length || decoded.code_points[i] == last_character)
        {
            insert_empty_lines(document, document->line_count, 1);
            IntList *line = &document->lines[document->line_count - 1];
            int end = i;
            if (document->line_ending == LINE_ENDING_CRLF && end > start && decoded.code_points[end - 1] == '\r')
            {
                end--;
            }
            intlist_add_range(line, decoded.code_points + start, end - start);
            start = i + 1;
        }
    }
    if (document->line_count > 1 && document->lines[document->line_count - 1].length == 0)
    {
        remove_lines(document, document->line_count - 1, 1);
    }
    else if (decoded.length > 0)
    {
        document->missing_final_newline = 1;
    }
    free(decoded.code_points);
    return 0;
}

void document_encode(const Document *document, const IntList *lines, int line_count, int final_line_ending, StringBuilder *output)
{
    file_codec_encode(lines, line_count, final_line_ending, document->line_ending, document->is_latin1,
                      document->has_byte_order_mark, output);
}

int document_save(Document *document, int create_backup, char **error)
{
    if (document->file_name[0] == '\0')
    {
        *error = mem_strdup("no file name");
        return -1;
    }
    StringBuilder data;
    sb_init(&data);
    if (document->line_count == 1 && document->lines[0].length == 0)
    {
        document_encode(document, document->lines, 0, 0, &data);
    }
    else
    {
        document_encode(document, document->lines, document->line_count, !document->missing_final_newline, &data);
    }
    if (create_backup && !document->backup_done)
    {
        if (fs_file_exists(document->file_name))
        {
            StringBuilder backup;
            sb_init(&backup);
            sb_append(&backup, document->file_name);
            sb_append(&backup, ".bak");
            int failed = fs_copy_file(document->file_name, sb_text(&backup)) != 0;
            sb_free(&backup);
            if (failed)
            {
                StringBuilder message;
                sb_init(&message);
                sb_append(&message, "cannot create backup: ");
                sb_append(&message, fs_last_error());
                *error = sb_take(&message);
                sb_free(&data);
                return -1;
            }
        }
        document->backup_done = 1;
    }
    if (fs_write_all(document->file_name, data.data != NULL ? data.data : "", data.length) != 0)
    {
        *error = mem_strdup(fs_last_error());
        sb_free(&data);
        return -1;
    }
    sb_free(&data);
    undo_history_mark_saved(document->history);
    document->is_new = 0;
    return 0;
}
