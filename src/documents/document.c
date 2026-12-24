#include "document.h"

#include <stdlib.h>
#include <string.h>

#include "characters/character_class.h"
#include "edit_operation.h"
#include "file_codec.h"
#include "foundation/line_list.h"
#include "foundation/memory.h"
#include "platform/file_system.h"
#include "undo_history.h"

struct Document
{
    DocumentHost *host;
    UndoHistory *history;
    RuneList *lines;
    int line_count;
    int line_capacity;
    char *file_name;
    char *full_path;
    char *disk_path;            /* for reading and writing the file; see fs_fixed_path */
    char *label;                /* owned; what a buffer without a file is called, "" for none */
    LineEnding line_ending;
    DocumentAccess access;
    bool is_latin1;
    bool has_byte_order_mark;
    bool missing_final_newline;
    bool keeps_empty_line;      /* The file was one blank line with its line ending, not an empty file. */
    int other_endings;          /* lines read with an ending saving changes (LF alone in a CRLF file); 0 after saving */
    bool is_new;
    int tab_width;
    bool use_tabs;
    bool wraps;       /* F10 wrap: typing breaks the lines of the paragraph at the margin */
    int wrap_margin;  /* the last column of wrapped lines; 0: the column before the ruler, or 70 without one */
    int version;
    int id;
    bool has_mark;
    Mark mark;
    CursorPosition saved_cursor;
    int saved_top_line;
    bool backup_done;
    FileStamp file_stamp;       /* of the file as last read or written */
    unsigned long long file_hash;
    FileStamp noticed_stamp;    /* see document_is_new_change */
    RuneList no_line;           /* every line below the end: empty, never changed, and never with a NULL data pointer */
    int no_line_storage[1];
    HighlightState highlight;
};

/* The contents of a file as a document has them. */
typedef struct FileText
{
    LineList lines; /* owned; at least one */
    LineEnding line_ending;
    bool is_latin1;
    bool has_byte_order_mark;
    bool missing_final_newline;
    bool keeps_empty_line;
    int other_endings; /* lines that end in LF alone in a CRLF file: saving gives them CRLF */
    FileStamp stamp;
    unsigned long long hash;
} FileText;

static void reserve_lines(Document *self, int count)
{
    if (count > self->line_capacity)
    {
        self->line_capacity = mem_grow(self->line_capacity, count);
        self->lines = mem_realloc(self->lines, sizeof(RuneList) * (size_t)self->line_capacity);
    }
}

/* Inserts `count` empty lines at `index`. */
static void insert_empty_lines(Document *self, int index, int count)
{
    reserve_lines(self, self->line_count + count);
    memmove(self->lines + index + count, self->lines + index,
            sizeof(RuneList) * (size_t)(self->line_count - index));
    for (int i = 0; i < count; i++)
    {
        runelist_init(&self->lines[index + i]);
    }
    self->line_count += count;
}

static void remove_lines(Document *self, int index, int count)
{
    for (int i = 0; i < count; i++)
    {
        runelist_free(&self->lines[index + i]);
    }
    memmove(self->lines + index, self->lines + index + count,
            sizeof(RuneList) * (size_t)(self->line_count - index - count));
    self->line_count -= count;
}

Document *document_new(DocumentHost *host, int tab_width, bool use_tabs)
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
    self->label = mem_strdup("");
    self->full_path = mem_strdup("");
    self->disk_path = mem_strdup("");
    highlight_state_init(&self->highlight);
    self->no_line.data = self->no_line_storage;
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
    free(self->disk_path);
    free(self->label);
    highlight_state_free(&self->highlight);
    free(self);
}

int document_line_count(const Document *self)
{
    return self->line_count;
}

const RuneList *document_line(const Document *self, int index)
{
    if (index >= self->line_count)
    {
        return &self->no_line;
    }
    return &self->lines[index];
}

const RuneList *document_lines(const Document *self)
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

const char *document_disk_path(const Document *self)
{
    return self->disk_path;
}

const char *document_display_name(const Document *self)
{
    if (self->file_name[0] != '\0')
    {
        return self->file_name;
    }
    return self->label[0] != '\0' ? self->label : "[No file]";
}

const char *document_label(const Document *self)
{
    return self->label;
}

void document_set_label(Document *self, const char *label)
{
    char *copy = mem_strdup(label);
    free(self->label);
    self->label = copy;
}

void document_rename(Document *self, const char *file_name)
{
    char *copy = mem_strdup(file_name);
    free(self->file_name);
    self->file_name = copy;
    free(self->full_path);
    self->full_path = file_name[0] == '\0' ? mem_strdup("") : fs_full_path(file_name);
    free(self->disk_path);
    self->disk_path = file_name[0] == '\0' ? mem_strdup("") : fs_fixed_path(file_name);
    memset(&self->file_stamp, 0, sizeof(self->file_stamp)); /* Nothing is known about the new file. */
    self->file_hash = 0;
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

bool document_is_read_only(const Document *self)
{
    return self->access != DOCUMENT_READ_WRITE;
}

int document_other_line_endings(const Document *self)
{
    return self->other_endings;
}

bool document_is_latin1(const Document *self)
{
    return self->is_latin1;
}

bool document_has_byte_order_mark(const Document *self)
{
    return self->has_byte_order_mark;
}

bool document_is_new(const Document *self)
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

bool document_use_tabs(const Document *self)
{
    return self->use_tabs;
}

void document_set_use_tabs(Document *self, bool use_tabs)
{
    self->use_tabs = use_tabs;
}

bool document_wraps(const Document *self)
{
    return self->wraps;
}

int document_wrap_margin(const Document *self)
{
    return self->wrap_margin;
}

void document_set_wrap(Document *self, bool wraps, int margin)
{
    self->wraps = wraps;
    self->wrap_margin = wraps && margin > 0 ? margin : 0;
}

bool document_is_modified(const Document *self)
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
    self->has_mark = true;
    self->mark.kind = kind;
    self->mark.line = line;
    self->mark.column = column;
    self->mark.is_locked = false;
}

void document_clear_mark(Document *self)
{
    self->has_mark = false;
    self->mark.is_locked = false;
}

/* The cursor when the current command started, and the mark now. */
static ViewState view_before_change(const Document *self)
{
    return view_state(self->host->command_start_cursor(self->host->context), self->has_mark ? &self->mark : NULL);
}

static void show_mark_of(Document *self, const ViewState *view)
{
    self->has_mark = view->has_mark;
    self->mark = view->mark;
}

void document_record_view(Document *self, const ViewState *before, const ViewState *after)
{
    undo_history_record_view(self->history, self->host->command_sequence(self->host->context), before, after);
}

void document_move_mark_columns(Document *self, int columns)
{
    if (self->has_mark)
    {
        mark_move_columns(&self->mark, columns);
    }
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

bool document_backup_done(const Document *self)
{
    return self->backup_done;
}

void document_set_backup_done(Document *self, bool done)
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
    const RuneList *text = document_line(self, line);
    return display_width_of_line(text->data, text->length, self->tab_width);
}

int document_column_of(const Document *self, int line, int index)
{
    const RuneList *text = document_line(self, line);
    return display_width_column_of(text->data, text->length, index, self->tab_width);
}

ColumnLocation document_locate(const Document *self, int line, int column)
{
    const RuneList *text = document_line(self, line);
    return display_width_locate(text->data, text->length, column, self->tab_width);
}

int document_index_at(const Document *self, int line, int column)
{
    const RuneList *text = document_line(self, line);
    return display_width_index_at(text->data, text->length, column, self->tab_width);
}

/* ---- changes without undo ---- */

static void touch(Document *self, int line)
{
    self->version++;
    highlight_state_invalidate_from(&self->highlight, line);
}

static void insert_without_undo(Document *self, TextPosition at, const rune *text, int length)
{
    touch(self, at.line);
    mark_adjust_for_insertion(&self->mark, at, text_position_after_insertion(at, text, length));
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
        runelist_insert_range(&self->lines[at.line], at.index, text, length);
        return;
    }
    insert_empty_lines(self, at.line + 1, newlines);
    RuneList *first = &self->lines[at.line];
    RuneList *last = &self->lines[at.line + newlines];
    /* The tail of the original line moves to the end of the last new line. */
    runelist_add_range(last, first->data + at.index, first->length - at.index);
    runelist_set_length(first, at.index);
    int line = at.line;
    int start = 0;
    for (int i = 0; i <= length; i++)
    {
        if (i == length || text[i] == '\n')
        {
            RuneList *target = &self->lines[line];
            if (line == at.line + newlines)
            {
                runelist_insert_range(target, 0, text + start, i - start);
            }
            else
            {
                runelist_add_range(target, text + start, i - start);
            }
            line++;
            start = i + 1;
        }
    }
    self->host->lines_changed(self->host->context, self, at.line, newlines);
}

void document_text_between(const Document *self, TextPosition start, TextPosition end, RuneList *text)
{
    const RuneList *first = document_line(self, start.line);
    if (start.line == end.line)
    {
        runelist_add_range(text, first->data + start.index, end.index - start.index);
        return;
    }
    runelist_add_range(text, first->data + start.index, first->length - start.index);
    for (int line = start.line + 1; line < end.line; line++)
    {
        const RuneList *middle = document_line(self, line);
        runelist_add(text, '\n');
        runelist_add_range(text, middle->data, middle->length);
    }
    runelist_add(text, '\n');
    runelist_add_range(text, document_line(self, end.line)->data, end.index);
}

static void delete_without_undo(Document *self, TextPosition start, TextPosition end, RuneList *removed)
{
    touch(self, start.line);
    if (self->has_mark && !mark_adjust_for_deletion(&self->mark, start, end))
    {
        document_clear_mark(self);
    }
    if (removed != NULL)
    {
        document_text_between(self, start, end, removed);
    }
    RuneList *first = &self->lines[start.line];
    if (start.line == end.line)
    {
        runelist_remove_range(first, start.index, end.index - start.index);
        return;
    }
    const RuneList *last = &self->lines[end.line];
    runelist_set_length(first, start.index);
    runelist_add_range(first, last->data + end.index, last->length - end.index);
    remove_lines(self, start.line + 1, end.line - start.line);
    self->host->lines_changed(self->host->context, self, start.line, -(end.line - start.line));
}

/* ---- changes with undo ---- */

static void insert_below_end(Document *self, TextPosition at, const rune *text, int length);

void document_insert(Document *self, TextPosition at, const rune *text, int length)
{
    if (length == 0)
    {
        return;
    }
    if (at.line >= self->line_count)
    {
        insert_below_end(self, at, text, length);
        return;
    }
    ViewState before = view_before_change(self); /* The change may move the mark. */
    insert_without_undo(self, at, text, length);
    EditOperation *operation = edit_operation_new(true, at, text, length);
    undo_history_record(self->history, operation, self->host->command_sequence(self->host->context), &before);
}

/*
 * Inserts on a line below the end, which is empty: the text goes at the end of the last line, after the line endings that make the
 * lines up to `at.line`. A line ending at the end of the text is left out, as the line after it is there anyway, below the end:
 * pasting lines there adds no empty line.
 */
static void insert_below_end(Document *self, TextPosition at, const rune *text, int length)
{
    int added_lines = at.line - self->line_count + 1;
    if (text[length - 1] == '\n')
    {
        length--;
    }
    RuneList moved;
    runelist_init(&moved);
    runelist_add_repeat(&moved, '\n', added_lines);
    runelist_add_range(&moved, text, length);
    int last = self->line_count - 1;
    document_insert(self, text_position(last, self->lines[last].length), moved.data, moved.length);
    runelist_free(&moved);
}

void document_insert_at(Document *self, int line, int index, const rune *text, int length)
{
    document_insert(self, text_position(line, index), text, length);
}

void document_delete(Document *self, TextPosition start, TextPosition end, RuneList *removed)
{
    int last = self->line_count - 1;
    if (end.line > last)
    {
        end = text_position(last, self->lines[last].length); /* The lines below the end are empty: nothing to delete there. */
    }
    if (start.line > end.line || (start.line == end.line && start.index >= end.index))
    {
        return;
    }
    ViewState before = view_before_change(self); /* The change may move the mark. */
    RuneList text;
    runelist_init(&text);
    delete_without_undo(self, start, end, &text);
    if (removed != NULL)
    {
        runelist_add_range(removed, text.data, text.length);
    }
    EditOperation *operation = edit_operation_new(false, start, text.data, text.length);
    runelist_free(&text);
    undo_history_record(self->history, operation, self->host->command_sequence(self->host->context), &before);
}

void document_delete_range(Document *self, int start_line, int start_index, int end_line, int end_index, RuneList *removed)
{
    document_delete(self, text_position(start_line, start_index), text_position(end_line, end_index), removed);
}

int document_strip_trailing_whitespace(Document *self)
{
    int changed = 0;
    int line_count = document_line_count(self);
    for (int line = 0; line < line_count; line++)
    {
        const RuneList *text = document_line(self, line);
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

int document_strip_empty_last_lines(Document *self)
{
    int last = document_line_count(self) - 1;
    int kept = last;
    while (kept > 0 && document_line(self, kept)->length == 0)
    {
        kept--;
    }
    if (self->missing_final_newline && kept < last)
    {
        kept++; /* An empty last line without an ending of its own is what gives the line before it one. */
    }
    if (kept < last)
    {
        document_delete_range(self, kept, document_line(self, kept)->length, last, 0, NULL);
    }
    return last - kept;
}

bool document_undo_changes_text(const Document *self)
{
    const UndoStep *step = undo_history_next_undo(self->history);
    return step != NULL && undo_step_changes_text(step);
}

bool document_redo_changes_text(const Document *self)
{
    const UndoStep *step = undo_history_next_redo(self->history);
    return step != NULL && undo_step_changes_text(step);
}

bool document_undo(Document *self, CursorPosition *cursor_before)
{
    UndoStep *step = undo_history_take_undo(self->history);
    if (step == NULL)
    {
        *cursor_before = cursor_position(0, 0);
        return false;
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
    *cursor_before = step->before.cursor;
    show_mark_of(self, &step->before);
    return true;
}

bool document_redo(Document *self, CursorPosition *cursor_after)
{
    UndoStep *step = undo_history_take_redo(self->history);
    *cursor_after = cursor_position(0, 0);
    if (step == NULL)
    {
        return false;
    }
    TextPosition last_change = text_position(0, 0);
    for (int i = 0; i < step->operations.length; i++)
    {
        EditOperation *operation = step->operations.data[i];
        if (operation->is_insertion)
        {
            insert_without_undo(self, operation->position, operation->text, operation->length);
            last_change = edit_operation_end(operation);
        }
        else
        {
            delete_without_undo(self, operation->position, edit_operation_end(operation), NULL);
            last_change = operation->position;
        }
    }
    if (step->has_after)
    {
        *cursor_after = step->after.cursor;
        show_mark_of(self, &step->after);
    }
    else
    {
        *cursor_after = cursor_position(last_change.line, document_column_of(self, last_change.line, last_change.index));
        document_clear_mark(self); /* as the file reloader did */
    }
    return true;
}

/* ---- editing helpers ---- */

void document_whitespace_between(const Document *self, int from_column, int to_column, RuneList *whitespace)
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
            runelist_add(whitespace, '\t');
            column = next_stop;
        }
    }
    while (column < to_column)
    {
        runelist_add(whitespace, ' ');
        column++;
    }
}

void document_pad_to(Document *self, int line, int column)
{
    int width = document_line_width(self, line);
    if (width < column)
    {
        RuneList whitespace;
        runelist_init(&whitespace);
        document_whitespace_between(self, width, column, &whitespace);
        document_insert_at(self, line, document_line(self, line)->length, whitespace.data, whitespace.length);
        runelist_free(&whitespace);
    }
}

void document_expand_tab(Document *self, int line, int index)
{
    int width = display_width_at('\t', document_column_of(self, line, index), self->tab_width);
    document_delete_range(self, line, index, line, index + 1, NULL);
    RuneList spaces;
    runelist_init(&spaces);
    runelist_add_repeat(&spaces, ' ', width);
    document_insert_at(self, line, index, spaces.data, spaces.length);
    runelist_free(&spaces);
}

int document_prepare_insert(Document *self, int line, int column)
{
    ColumnLocation location = document_locate(self, line, column);
    if (location.index >= document_line(self, line)->length)
    {
        if (location.offset > 0)
        {
            document_pad_to(self, line, column);
        }
        return document_line(self, line)->length;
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
    if (location.index < document_line(self, line)->length && location.offset > 0 &&
        self->lines[line].data[location.index] == '\t')
    {
        document_expand_tab(self, line, location.index);
    }
}

/* ---- files ---- */

/* A 64-bit FNV-1a hash, to tell a file with new contents from one that was only written again. */
static unsigned long long hash_of(const char *data, size_t length)
{
    unsigned long long hash = 14695981039346656037ULL;
    for (size_t i = 0; i < length; i++)
    {
        hash = (hash ^ (unsigned char)data[i]) * 1099511628211ULL;
    }
    return hash;
}

static void split_lines(FileText *self, const DecodedText *decoded)
{
    rune last_character = self->line_ending == LINE_ENDING_CR ? '\r' : '\n'; /* of a line ending */
    int start = 0;
    for (int i = 0; i <= decoded->length; i++)
    {
        if (i == decoded->length || decoded->code_points[i] == last_character)
        {
            int end = i;
            if (self->line_ending == LINE_ENDING_CRLF && end > start && decoded->code_points[end - 1] == '\r')
            {
                end--;
            }
            else if (self->line_ending == LINE_ENDING_CRLF && i < decoded->length)
            {
                self->other_endings++;
            }
            linelist_add(&self->lines, decoded->code_points + start, end - start);
            start = i + 1;
        }
    }
}

/* Splits a file's bytes into lines and finds its encoding and line endings; all but text->stamp. */
static void decode_file_text(const char *data, size_t length, FileText *text)
{
    DecodedText decoded = file_codec_decode(data, length);
    text->hash = hash_of(data, length);
    text->is_latin1 = decoded.is_latin1;
    text->has_byte_order_mark = decoded.has_byte_order_mark;
    text->line_ending = line_ending_detect(data, length);
    text->missing_final_newline = false;
    text->other_endings = 0;
    linelist_init(&text->lines);
    split_lines(text, &decoded);
    LineList *lines = &text->lines;
    if (lines->length > 1 && lines->data[lines->length - 1].length == 0)
    {
        runelist_free(&lines->data[--lines->length]);
    }
    else if (decoded.length > 0)
    {
        text->missing_final_newline = true;
    }
    text->keeps_empty_line = decoded.length > 0 && lines->length == 1 && !text->missing_final_newline &&
                             character_leading_blanks(lines->data[0].data, lines->data[0].length) == lines->data[0].length;
    free(decoded.code_points);
}

/* Reads and decodes a file; returns 0 (free text->lines), or -1 with *error set (static text). */
static int read_file(const char *path, FileText *text, const char **error)
{
    /* Before reading: if the file is written to meanwhile, its stamp is another one afterwards. */
    text->stamp = fs_file_stamp(path);
    size_t length;
    char *data = fs_read_all(path, &length);
    if (data == NULL)
    {
        *error = fs_last_error();
        return -1;
    }
    decode_file_text(data, length, text);
    free(data);
    return 0;
}

/* Takes over all that is known about the file except its lines. */
static void take_file_properties(Document *self, const FileText *text)
{
    self->line_ending = text->line_ending;
    self->other_endings = text->other_endings;
    self->is_latin1 = text->is_latin1;
    self->has_byte_order_mark = text->has_byte_order_mark;
    self->missing_final_newline = text->missing_final_newline;
    self->keeps_empty_line = text->keeps_empty_line;
    self->file_stamp = text->stamp;
    self->file_hash = text->hash;
    self->is_new = false;
    if (self->access != DOCUMENT_READ_ONLY)
    {
        self->access = fs_is_read_only(self->disk_path) ? DOCUMENT_READ_ONLY_DISK : DOCUMENT_READ_WRITE;
    }
}

int document_load(Document *self, const char *file_name, const char **error)
{
    document_rename(self, file_name);
    if (fs_directory_exists(self->disk_path))
    {
        *error = "is a directory";
        return -1;
    }
    if (!fs_file_exists(self->disk_path))
    {
        self->is_new = true;
        return 0;
    }
    FileText text;
    if (read_file(self->disk_path, &text, error) != 0)
    {
        return -1;
    }
    take_file_properties(self, &text);
    remove_lines(self, 0, self->line_count);
    insert_empty_lines(self, 0, text.lines.length);
    for (int i = 0; i < text.lines.length; i++)
    {
        runelist_add_range(&self->lines[i], text.lines.data[i].data, text.lines.data[i].length);
    }
    linelist_free(&text.lines);
    return 0;
}

void document_set_text(Document *self, const char *data, size_t length)
{
    FileText text;
    decode_file_text(data, length, &text);
    touch(self, 0);
    undo_history_free(self->history);
    self->history = undo_history_new();
    document_clear_mark(self);
    /* Not take_file_properties: there is no file whose stamp, hash or permissions would count. */
    self->line_ending = text.line_ending;
    self->is_latin1 = text.is_latin1;
    self->has_byte_order_mark = text.has_byte_order_mark;
    self->missing_final_newline = text.missing_final_newline;
    self->keeps_empty_line = text.keeps_empty_line;
    remove_lines(self, 0, self->line_count);
    insert_empty_lines(self, 0, text.lines.length);
    for (int i = 0; i < text.lines.length; i++)
    {
        runelist_add_range(&self->lines[i], text.lines.data[i].data, text.lines.data[i].length);
    }
    linelist_free(&text.lines);
}

DocumentFileState document_file_state(Document *self)
{
    if (self->disk_path[0] == '\0')
    {
        return DOCUMENT_FILE_SAME;
    }
    FileStamp stamp = fs_file_stamp(self->disk_path);
    if (fs_same_stamp(&stamp, &self->file_stamp))
    {
        return DOCUMENT_FILE_SAME;
    }
    if (!stamp.exists)
    {
        return DOCUMENT_FILE_MISSING;
    }
    if (self->file_stamp.exists && stamp.size != self->file_stamp.size)
    {
        return DOCUMENT_FILE_CHANGED;
    }
    size_t length;
    char *data = fs_read_all(self->disk_path, &length);
    bool is_same = data != NULL && hash_of(data, length) == self->file_hash;
    free(data);
    if (is_same)
    {
        self->file_stamp = stamp; /* only written again, or back after it was missing */
        return DOCUMENT_FILE_SAME;
    }
    return DOCUMENT_FILE_CHANGED;
}

bool document_is_new_change(Document *self)
{
    FileStamp stamp = fs_file_stamp(self->disk_path);
    if (fs_same_stamp(&stamp, &self->noticed_stamp))
    {
        return false;
    }
    self->noticed_stamp = stamp;
    return true;
}

void document_accept_file(Document *self)
{
    self->file_stamp = fs_file_stamp(self->disk_path);
    if (!self->file_stamp.exists)
    {
        return; /* The hash stays, so the same file is recognized if it comes back. */
    }
    size_t length;
    char *data = fs_read_all(self->disk_path, &length);
    self->file_hash = data != NULL ? hash_of(data, length) : 0;
    free(data);
}

static bool is_same_line(const RuneList *a, const RuneList *b)
{
    return a->length == b->length && (a->length == 0 || memcmp(a->data, b->data, sizeof(int) * (size_t)a->length) == 0);
}

/* The lines that differ: what is left without the equal lines at the beginning and at the end. */
static DocumentReload find_changed_lines(const Document *self, const LineList *lines)
{
    int old_count = self->line_count;
    int new_count = lines->length;
    int shortest = old_count < new_count ? old_count : new_count;
    int first = 0;
    while (first < shortest && is_same_line(&self->lines[first], &lines->data[first]))
    {
        first++;
    }
    int last = 0;
    while (last < shortest - first && is_same_line(&self->lines[old_count - 1 - last], &lines->data[new_count - 1 - last]))
    {
        last++;
    }
    DocumentReload reload;
    reload.first_line = first;
    reload.old_end_line = old_count - last;
    reload.new_end_line = new_count - last;
    return reload;
}

/* Replaces the changed lines, as ordinary changes with undo. */
static void replace_changed_lines(Document *self, const DocumentReload *reload, const LineList *lines)
{
    int first = reload->first_line;
    bool has_old = reload->old_end_line > first;
    bool has_new = reload->new_end_line > first;
    if (!has_old && !has_new)
    {
        return;
    }
    RuneList text;
    runelist_init(&text);
    for (int i = first; i < reload->new_end_line; i++)
    {
        if (i > first)
        {
            runelist_add(&text, '\n');
        }
        runelist_add_range(&text, lines->data[i].data, lines->data[i].length);
    }
    TextPosition start = text_position(first, 0);
    if (has_old && has_new)
    {
        int last = reload->old_end_line - 1;
        document_delete(self, start, text_position(last, self->lines[last].length), NULL);
    }
    else if (has_old && first > 0)
    {
        /* Whole lines are gone, with the line ending before them. */
        int last = reload->old_end_line - 1;
        document_delete(self, text_position(first - 1, self->lines[first - 1].length),
                        text_position(last, self->lines[last].length), NULL);
    }
    else if (has_old)
    {
        document_delete(self, start, text_position(reload->old_end_line, 0), NULL);
    }
    else if (first > 0)
    {
        /* Only new lines, after the line before them. */
        rune newline = '\n';
        runelist_insert_range(&text, 0, &newline, 1);
        start = text_position(first - 1, self->lines[first - 1].length);
    }
    else
    {
        runelist_add(&text, '\n');
    }
    if (has_new)
    {
        document_insert(self, start, text.data, text.length);
    }
    runelist_free(&text);
}

int document_reload(Document *self, DocumentReload *reload, const char **error)
{
    FileText text;
    if (read_file(self->disk_path, &text, error) != 0)
    {
        return -1;
    }
    *reload = find_changed_lines(self, &text.lines);
    replace_changed_lines(self, reload, &text.lines);
    take_file_properties(self, &text);
    undo_history_mark_saved(self->history);
    linelist_free(&text.lines);
    return 0;
}

bool document_encode(const Document *self, const RuneList *lines, int line_count, bool final_line_ending, StringBuilder *output)
{
    return file_codec_encode(lines, line_count, final_line_ending, self->line_ending, self->is_latin1, self->has_byte_order_mark,
                             output);
}

/* Encodes the whole document as saving writes it, in Latin-1 if `latin1`; false if Latin-1 can't hold the text. */
static bool encode_whole(const Document *self, bool latin1, StringBuilder *output)
{
    if (self->line_count == 1 && self->lines[0].length == 0 && !self->keeps_empty_line)
    {
        /* An empty buffer is an empty file. */
        return file_codec_encode(self->lines, 0, false, self->line_ending, latin1, self->has_byte_order_mark, output);
    }
    return file_codec_encode(self->lines, self->line_count, !self->missing_final_newline, self->line_ending, latin1,
                             self->has_byte_order_mark, output);
}

bool document_encode_for_saving(const Document *self, StringBuilder *output)
{
    return encode_whole(self, self->is_latin1, output);
}

void document_encode_for_recovery(const Document *self, StringBuilder *output)
{
    size_t start = output->length;
    if (!encode_whole(self, self->is_latin1, output))
    {
        sb_truncate(output, start);
        encode_whole(self, false, output);
    }
}

int document_first_line_beyond_latin1(const Document *self)
{
    if (!self->is_latin1)
    {
        return -1;
    }
    return file_codec_first_line_beyond_latin1(self->lines, self->line_count);
}

void document_convert_to_utf8(Document *self)
{
    self->is_latin1 = false;
    self->has_byte_order_mark = false;
}

void document_restore_text(Document *self, const char *data, size_t length)
{
    FileText text;
    decode_file_text(data, length, &text);
    DocumentReload change = find_changed_lines(self, &text.lines);
    replace_changed_lines(self, &change, &text.lines);
    /* How the file is written, but not what is known about the file on disk: the document stays modified. */
    if (self->line_ending != text.line_ending || self->is_latin1 != text.is_latin1 ||
        self->has_byte_order_mark != text.has_byte_order_mark || self->missing_final_newline != text.missing_final_newline)
    {
        undo_history_mark_unsaved(self->history); /* Only how it is written differs: saving must still write it. */
    }
    self->line_ending = text.line_ending;
    self->is_latin1 = text.is_latin1;
    self->has_byte_order_mark = text.has_byte_order_mark;
    self->missing_final_newline = text.missing_final_newline;
    self->keeps_empty_line = text.keeps_empty_line;
    linelist_free(&text.lines);
}

int document_save(Document *self, bool create_backup, char **error)
{
    if (self->file_name[0] == '\0')
    {
        *error = mem_strdup("no file name");
        return -1;
    }
    StringBuilder data;
    sb_init(&data);
    if (!document_encode_for_saving(self, &data))
    {
        StringBuilder message;
        sb_init(&message);
        sb_append_format(&message, "line %d has characters that Latin-1 can't hold",
                         document_first_line_beyond_latin1(self) + 1);
        *error = sb_take(&message);
        sb_free(&data);
        return -1;
    }
    if (create_backup && !self->backup_done)
    {
        if (fs_file_exists(self->disk_path))
        {
            StringBuilder backup;
            sb_init(&backup);
            sb_append(&backup, self->disk_path);
            sb_append(&backup, ".bak");
            bool failed = fs_copy_file(self->disk_path, sb_text(&backup)) != 0;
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
        self->backup_done = true;
    }
    if (fs_save_file(self->disk_path, data.data != NULL ? data.data : "", data.length) != 0)
    {
        *error = mem_strdup(fs_last_error());
        sb_free(&data);
        return -1;
    }
    self->file_stamp = fs_file_stamp(self->disk_path);
    self->file_hash = hash_of(data.data != NULL ? data.data : "", data.length);
    sb_free(&data);
    self->other_endings = 0;
    undo_history_mark_saved(self->history);
    self->is_new = false;
    return 0;
}
