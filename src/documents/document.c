#include "document.h"

#include <stdlib.h>
#include <string.h>

#include "characters/character_class.h"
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
    int keeps_empty_line;       /* the file was one blank line with its line ending, not an empty file */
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

static void reserve_lines(Document *self, int count)
{
    if (count > self->line_capacity)
    {
        self->line_capacity = mem_grow(self->line_capacity, count);
        self->lines = mem_realloc(self->lines, sizeof(IntList) * (size_t)self->line_capacity);
    }
}

/* Inserts `count` empty lines at `index`. */
static void insert_empty_lines(Document *self, int index, int count)
{
    reserve_lines(self, self->line_count + count);
    memmove(self->lines + index + count, self->lines + index,
            sizeof(IntList) * (size_t)(self->line_count - index));
    for (int i = 0; i < count; i++)
    {
        intlist_init(&self->lines[index + i]);
    }
    self->line_count += count;
}

static void remove_lines(Document *self, int index, int count)
{
    for (int i = 0; i < count; i++)
    {
        intlist_free(&self->lines[index + i]);
    }
    memmove(self->lines + index, self->lines + index + count,
            sizeof(IntList) * (size_t)(self->line_count - index - count));
    self->line_count -= count;
}

Document *document_new(DocumentHost *host, int tab_width, int use_tabs)
{
    static int next_id;
    Document *self = mem_zalloc(sizeof(Document));
    self->id = ++next_id;
    self->host = host;
    self->history = undo_history_new();
    self->tab_width = tab_width;
    self->use_tabs = use_tabs;
    self->line_ending = line_ending_default();
    self->access = DOCUMENT_READ_WRITE;
    self->file_name = mem_strdup("");
    self->full_path = mem_strdup("");
    highlight_state_init(&self->highlight);
    insert_empty_lines(self, 0, 1);
    return self;
}

void document_free(Document *self)
{
    if (self == NULL)
    {
        return;
    }
    remove_lines(self, 0, self->line_count);
    free(self->lines);
    undo_history_free(self->history);
    free(self->file_name);
    free(self->full_path);
    highlight_state_free(&self->highlight);
    free(self);
}

int document_line_count(const Document *self)
{
    return self->line_count;
}

const IntList *document_line(const Document *self, int index)
{
    return &self->lines[index];
}

const IntList *document_lines(const Document *self)
{
    return self->lines;
}

const char *document_file_name(const Document *self)
{
    return self->file_name;
}

const char *document_full_path(const Document *self)
{
    return self->full_path;
}

const char *document_display_name(const Document *self)
{
    return self->file_name[0] == '\0' ? "[No file]" : self->file_name;
}

void document_rename(Document *self, const char *file_name)
{
    char *copy = mem_strdup(file_name);
    free(self->file_name);
    self->file_name = copy;
    free(self->full_path);
    self->full_path = file_name[0] == '\0' ? mem_strdup("") : fs_full_path(file_name);
}

LineEnding document_line_ending(const Document *self)
{
    return self->line_ending;
}

void document_set_line_ending(Document *self, LineEnding line_ending)
{
    self->line_ending = line_ending;
}

DocumentAccess document_access(const Document *self)
{
    return self->access;
}

void document_set_access(Document *self, DocumentAccess access)
{
    self->access = access;
}

int document_is_read_only(const Document *self)
{
    return self->access != DOCUMENT_READ_WRITE;
}

int document_is_latin1(const Document *self)
{
    return self->is_latin1;
}

int document_has_byte_order_mark(const Document *self)
{
    return self->has_byte_order_mark;
}

int document_is_new(const Document *self)
{
    return self->is_new;
}

int document_tab_width(const Document *self)
{
    return self->tab_width;
}

void document_set_tab_width(Document *self, int tab_width)
{
    self->tab_width = tab_width;
}

int document_use_tabs(const Document *self)
{
    return self->use_tabs;
}

void document_set_use_tabs(Document *self, int use_tabs)
{
    self->use_tabs = use_tabs;
}

int document_is_modified(const Document *self)
{
    return undo_history_is_modified(self->history);
}

void document_mark_modified(Document *self)
{
    undo_history_mark_unsaved(self->history);
}

int document_version(const Document *self)
{
    return self->version;
}

int document_id(const Document *self)
{
    return self->id;
}

Mark *document_mark(Document *self)
{
    return self->has_mark ? &self->mark : NULL;
}

void document_set_mark(Document *self, MarkKind kind, int line, int column)
{
    self->has_mark = 1;
    self->mark.kind = kind;
    self->mark.line = line;
    self->mark.column = column;
}

void document_clear_mark(Document *self)
{
    self->has_mark = 0;
}

CursorPosition document_saved_cursor(const Document *self)
{
    return self->saved_cursor;
}

void document_set_saved_cursor(Document *self, CursorPosition cursor)
{
    self->saved_cursor = cursor;
}

int document_saved_top_line(const Document *self)
{
    return self->saved_top_line;
}

void document_set_saved_top_line(Document *self, int line)
{
    self->saved_top_line = line;
}

int document_backup_done(const Document *self)
{
    return self->backup_done;
}

void document_set_backup_done(Document *self, int done)
{
    self->backup_done = done;
}

HighlightState *document_highlight(Document *self)
{
    return &self->highlight;
}

/* ---- columns ---- */

int document_line_width(const Document *self, int line)
{
    const IntList *text = &self->lines[line];
    return display_width_of_line(text->data, text->length, self->tab_width);
}

int document_column_of(const Document *self, int line, int index)
{
    const IntList *text = &self->lines[line];
    return display_width_column_of(text->data, text->length, index, self->tab_width);
}

ColumnLocation document_locate(const Document *self, int line, int column)
{
    const IntList *text = &self->lines[line];
    return display_width_locate(text->data, text->length, column, self->tab_width);
}

int document_index_at(const Document *self, int line, int column)
{
    const IntList *text = &self->lines[line];
    return display_width_index_at(text->data, text->length, column, self->tab_width);
}

/* ---- changes without undo ---- */

static void touch(Document *self, int line)
{
    self->version++;
    highlight_state_invalidate_from(&self->highlight, line);
}

static void insert_without_undo(Document *self, TextPosition at, const int *text, int length)
{
    touch(self, at.line);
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
        intlist_insert_range(&self->lines[at.line], at.index, text, length);
        return;
    }
    insert_empty_lines(self, at.line + 1, newlines);
    IntList *first = &self->lines[at.line];
    IntList *last = &self->lines[at.line + newlines];
    /* The tail of the original line moves to the end of the last new line. */
    intlist_add_range(last, first->data + at.index, first->length - at.index);
    intlist_set_length(first, at.index);
    int line = at.line;
    int start = 0;
    for (int i = 0; i <= length; i++)
    {
        if (i == length || text[i] == '\n')
        {
            IntList *target = &self->lines[line];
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
    self->host->lines_changed(self->host->context, self, at.line, newlines);
}

void document_text_between(const Document *self, TextPosition start, TextPosition end, IntList *text)
{
    const IntList *first = &self->lines[start.line];
    if (start.line == end.line)
    {
        intlist_add_range(text, first->data + start.index, end.index - start.index);
        return;
    }
    intlist_add_range(text, first->data + start.index, first->length - start.index);
    for (int line = start.line + 1; line < end.line; line++)
    {
        intlist_add(text, '\n');
        intlist_add_range(text, self->lines[line].data, self->lines[line].length);
    }
    intlist_add(text, '\n');
    intlist_add_range(text, self->lines[end.line].data, end.index);
}

static void delete_without_undo(Document *self, TextPosition start, TextPosition end, IntList *removed)
{
    touch(self, start.line);
    if (removed != NULL)
    {
        document_text_between(self, start, end, removed);
    }
    IntList *first = &self->lines[start.line];
    if (start.line == end.line)
    {
        intlist_remove_range(first, start.index, end.index - start.index);
        return;
    }
    const IntList *last = &self->lines[end.line];
    intlist_set_length(first, start.index);
    intlist_add_range(first, last->data + end.index, last->length - end.index);
    remove_lines(self, start.line + 1, end.line - start.line);
    self->host->lines_changed(self->host->context, self, start.line, -(end.line - start.line));
}

/* ---- changes with undo ---- */

void document_insert(Document *self, TextPosition at, const int *text, int length)
{
    if (length == 0)
    {
        return;
    }
    insert_without_undo(self, at, text, length);
    EditOperation *operation = edit_operation_new(1, at, text, length);
    undo_history_record(self->history, operation,
                        self->host->command_sequence(self->host->context),
                        self->host->command_start_cursor(self->host->context));
}

void document_insert_at(Document *self, int line, int index, const int *text, int length)
{
    document_insert(self, text_position(line, index), text, length);
}

void document_delete(Document *self, TextPosition start, TextPosition end, IntList *removed)
{
    if (start.line == end.line && start.index >= end.index)
    {
        return;
    }
    IntList text;
    intlist_init(&text);
    delete_without_undo(self, start, end, &text);
    if (removed != NULL)
    {
        intlist_add_range(removed, text.data, text.length);
    }
    EditOperation *operation = edit_operation_new(0, start, text.data, text.length);
    intlist_free(&text);
    undo_history_record(self->history, operation,
                        self->host->command_sequence(self->host->context),
                        self->host->command_start_cursor(self->host->context));
}

void document_delete_range(Document *self, int start_line, int start_index, int end_line, int end_index, IntList *removed)
{
    document_delete(self, text_position(start_line, start_index), text_position(end_line, end_index), removed);
}

int document_strip_trailing_whitespace(Document *self)
{
    int changed = 0;
    int line_count = document_line_count(self);
    for (int line = 0; line < line_count; line++)
    {
        const IntList *text = document_line(self, line);
        int end = text->length;
        while (end > 0 && (text->data[end - 1] == ' ' || text->data[end - 1] == '\t'))
        {
            end--;
        }
        if (end < text->length)
        {
            document_delete_range(self, line, end, line, text->length, NULL);
            changed++;
        }
    }
    return changed;
}

int document_undo(Document *self, CursorPosition *cursor_before)
{
    UndoStep *step = undo_history_take_undo(self->history);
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
            delete_without_undo(self, operation->position, edit_operation_end(operation), NULL);
        }
        else
        {
            insert_without_undo(self, operation->position, operation->text, operation->length);
        }
    }
    *cursor_before = step->cursor_before;
    return 1;
}

int document_redo(Document *self, TextPosition *position_after)
{
    UndoStep *step = undo_history_take_redo(self->history);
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
            insert_without_undo(self, operation->position, operation->text, operation->length);
            *position_after = edit_operation_end(operation);
        }
        else
        {
            delete_without_undo(self, operation->position, edit_operation_end(operation), NULL);
            *position_after = operation->position;
        }
    }
    return 1;
}

/* ---- editing helpers ---- */

void document_whitespace_between(const Document *self, int from_column, int to_column, IntList *whitespace)
{
    int column = from_column;
    if (self->use_tabs)
    {
        for (;;)
        {
            int next_stop = (column / self->tab_width + 1) * self->tab_width;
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

void document_pad_to(Document *self, int line, int column)
{
    int width = document_line_width(self, line);
    if (width < column)
    {
        IntList whitespace;
        intlist_init(&whitespace);
        document_whitespace_between(self, width, column, &whitespace);
        document_insert_at(self, line, self->lines[line].length, whitespace.data, whitespace.length);
        intlist_free(&whitespace);
    }
}

void document_expand_tab(Document *self, int line, int index)
{
    int width = display_width_at('\t', document_column_of(self, line, index), self->tab_width);
    document_delete_range(self, line, index, line, index + 1, NULL);
    IntList spaces;
    intlist_init(&spaces);
    intlist_add_repeat(&spaces, ' ', width);
    document_insert_at(self, line, index, spaces.data, spaces.length);
    intlist_free(&spaces);
}

int document_prepare_insert(Document *self, int line, int column)
{
    ColumnLocation location = document_locate(self, line, column);
    if (location.index >= self->lines[line].length)
    {
        if (location.offset > 0)
        {
            document_pad_to(self, line, column);
        }
        return self->lines[line].length;
    }
    if (location.offset > 0 && self->lines[line].data[location.index] == '\t')
    {
        document_expand_tab(self, line, location.index);
        return location.index + location.offset;
    }
    return location.index;
}

void document_split_tab_at(Document *self, int line, int column)
{
    ColumnLocation location = document_locate(self, line, column);
    if (location.index < self->lines[line].length && location.offset > 0 &&
        self->lines[line].data[location.index] == '\t')
    {
        document_expand_tab(self, line, location.index);
    }
}

/* ---- files ---- */

int document_load(Document *self, const char *file_name, const char **error)
{
    document_rename(self, file_name);
    if (fs_directory_exists(file_name))
    {
        *error = "is a directory";
        return -1;
    }
    if (!fs_file_exists(file_name))
    {
        self->is_new = 1;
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
    self->is_latin1 = decoded.is_latin1;
    self->has_byte_order_mark = decoded.has_byte_order_mark;
    self->line_ending = line_ending_detect(data, length);
    self->access = fs_is_read_only(file_name) ? DOCUMENT_READ_ONLY_DISK : DOCUMENT_READ_WRITE;
    free(data);

    remove_lines(self, 0, self->line_count);
    int last_character = self->line_ending == LINE_ENDING_CR ? '\r' : '\n'; /* of a line ending */
    int start = 0;
    for (int i = 0; i <= decoded.length; i++)
    {
        if (i == decoded.length || decoded.code_points[i] == last_character)
        {
            insert_empty_lines(self, self->line_count, 1);
            IntList *line = &self->lines[self->line_count - 1];
            int end = i;
            if (self->line_ending == LINE_ENDING_CRLF && end > start && decoded.code_points[end - 1] == '\r')
            {
                end--;
            }
            intlist_add_range(line, decoded.code_points + start, end - start);
            start = i + 1;
        }
    }
    if (self->line_count > 1 && self->lines[self->line_count - 1].length == 0)
    {
        remove_lines(self, self->line_count - 1, 1);
    }
    else if (decoded.length > 0)
    {
        self->missing_final_newline = 1;
    }
    self->keeps_empty_line = decoded.length > 0 && self->line_count == 1 && !self->missing_final_newline &&
                             character_leading_blanks(self->lines[0].data, self->lines[0].length) == self->lines[0].length;
    free(decoded.code_points);
    return 0;
}

void document_encode(const Document *self, const IntList *lines, int line_count, int final_line_ending, StringBuilder *output)
{
    file_codec_encode(lines, line_count, final_line_ending, self->line_ending, self->is_latin1,
                      self->has_byte_order_mark, output);
}

int document_save(Document *self, int create_backup, char **error)
{
    if (self->file_name[0] == '\0')
    {
        *error = mem_strdup("no file name");
        return -1;
    }
    StringBuilder data;
    sb_init(&data);
    if (self->line_count == 1 && self->lines[0].length == 0 && !self->keeps_empty_line)
    {
        /* An empty buffer is an empty file. */
        document_encode(self, self->lines, 0, 0, &data);
    }
    else
    {
        document_encode(self, self->lines, self->line_count, !self->missing_final_newline, &data);
    }
    if (create_backup && !self->backup_done)
    {
        if (fs_file_exists(self->file_name))
        {
            StringBuilder backup;
            sb_init(&backup);
            sb_append(&backup, self->file_name);
            sb_append(&backup, ".bak");
            int failed = fs_copy_file(self->file_name, sb_text(&backup)) != 0;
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
        self->backup_done = 1;
    }
    if (fs_write_all(self->file_name, data.data != NULL ? data.data : "", data.length) != 0)
    {
        *error = mem_strdup(fs_last_error());
        sb_free(&data);
        return -1;
    }
    sb_free(&data);
    undo_history_mark_saved(self->history);
    self->is_new = 0;
    return 0;
}
