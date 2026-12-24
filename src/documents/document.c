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
    LineEnding *endings;        /* owned, line_capacity long: each line's own line ending (see document_line_ending_of) */
    int line_count;
    int line_capacity;
    int ending_counts[LINE_ENDING_KINDS]; /* how many of the lines have each kind of ending, the last line included */
    char *file_name;
    char *full_path;
    char *disk_path;            /* for reading and writing the file; see fs_fixed_path */
    char *label;                /* owned; what a buffer without a file is called, "" for none */
    LineEnding line_ending;     /* the file's own: the one most of its lines have, or of new files; see document_line_ending */
    LineEnding new_line_ending; /* what a new file gets, and a file without any line ending (--line-ending) */
    DocumentAccess access;
    bool is_latin1;
    bool has_byte_order_mark;
    bool missing_final_newline;
    bool keeps_empty_line;      /* The file was one blank line with its line ending, not an empty file. */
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
    LineEnding *endings; /* owned; each line's line ending, one for each of `lines` */
    LineEnding line_ending;
    bool is_latin1;
    bool has_byte_order_mark;
    bool missing_final_newline;
    bool keeps_empty_line;
    FileStamp stamp;
    unsigned long long hash;
} FileText;

static void reserve_lines(Document *self, int count)
{
    if (count > self->line_capacity)
    {
        self->line_capacity = mem_grow(self->line_capacity, count);
        self->lines = mem_realloc(self->lines, sizeof(RuneList) * (size_t)self->line_capacity);
        self->endings = mem_realloc(self->endings, sizeof(LineEnding) * (size_t)self->line_capacity);
    }
}

/* Inserts `count` empty lines at `index`, each with `ending`. */
static void insert_empty_lines(Document *self, int index, int count, LineEnding ending)
{
    reserve_lines(self, self->line_count + count);
    memmove(self->lines + index + count, self->lines + index,
            sizeof(RuneList) * (size_t)(self->line_count - index));
    memmove(self->endings + index + count, self->endings + index,
            sizeof(LineEnding) * (size_t)(self->line_count - index));
    for (int i = 0; i < count; i++)
    {
        runelist_init(&self->lines[index + i]);
        self->endings[index + i] = ending;
    }
    self->ending_counts[ending] += count;
    self->line_count += count;
}

static void remove_lines(Document *self, int index, int count)
{
    for (int i = 0; i < count; i++)
    {
        runelist_free(&self->lines[index + i]);
        self->ending_counts[self->endings[index + i]]--;
    }
    memmove(self->lines + index, self->lines + index + count,
            sizeof(RuneList) * (size_t)(self->line_count - index - count));
    memmove(self->endings + index, self->endings + index + count,
            sizeof(LineEnding) * (size_t)(self->line_count - index - count));
    self->line_count -= count;
}

static void set_ending(Document *self, int line, LineEnding ending)
{
    self->ending_counts[self->endings[line]]--;
    self->endings[line] = ending;
    self->ending_counts[ending]++;
}

Document *document_new(DocumentHost *host, int tab_width, bool use_tabs, LineEnding line_ending)
{
    static int next_id;
    Document *self = mem_zalloc(sizeof(Document));
    self->id = ++next_id;
    self->host = host;
    self->history = undo_history_new();
    self->tab_width = tab_width;
    self->use_tabs = use_tabs;
    self->line_ending = line_ending;
    self->new_line_ending = line_ending;
    self->access = DOCUMENT_READ_WRITE;
    self->file_name = mem_strdup("");
    self->label = mem_strdup("");
    self->full_path = mem_strdup("");
    self->disk_path = mem_strdup("");
    highlight_state_init(&self->highlight);
    self->no_line.data = self->no_line_storage;
    insert_empty_lines(self, 0, 1, self->line_ending);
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
    free(self->endings);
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

/* Whether the last line's ending is written: not after a file that ends without one, nor in an empty buffer (an empty file). */
static bool writes_last_ending(const Document *self)
{
    bool is_empty_file = self->line_count == 1 && self->lines[0].length == 0 && !self->keeps_empty_line;
    return !self->missing_final_newline && !is_empty_file;
}

int document_line_ending_count(const Document *self, LineEnding line_ending)
{
    int count = self->ending_counts[line_ending];
    if (!writes_last_ending(self) && self->endings[self->line_count - 1] == line_ending)
    {
        count--;
    }
    return count;
}

bool document_has_mixed_line_endings(const Document *self)
{
    int kinds = 0;
    for (int kind = 0; kind < LINE_ENDING_KINDS; kind++)
    {
        if (document_line_ending_count(self, (LineEnding)kind) > 0)
        {
            kinds++;
        }
    }
    return kinds > 1;
}

LineEnding document_line_ending(const Document *self)
{
    for (int kind = 0; kind < LINE_ENDING_KINDS; kind++)
    {
        int count = document_line_ending_count(self, (LineEnding)kind);
        if (count > 0 && count == self->line_count - (writes_last_ending(self) ? 0 : 1))
        {
            return (LineEnding)kind; /* all the endings that are written */
        }
    }
    return self->line_ending;
}

const char *document_line_ending_name(const Document *self)
{
    return document_has_mixed_line_endings(self) ? "MIXED" : line_ending_name(document_line_ending(self));
}

LineEnding document_line_ending_of(const Document *self, int line)
{
    return line >= 0 && line < self->line_count ? self->endings[line] : self->line_ending;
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

static int line_breaks_in(const rune *text, int length)
{
    int count = 0;
    for (int i = 0; i < length; i++)
    {
        if (text[i] == '\n')
        {
            count++;
        }
    }
    return count;
}

/*
 * Inserts `text`; its lines, from at.line, get `endings` (one more than the line breaks in it), or, if `endings` is NULL, the
 * ending of the line the text goes into: new lines fit in with it.
 */
static void insert_without_undo(Document *self, TextPosition at, const rune *text, int length, const LineEnding *endings)
{
    touch(self, at.line);
    mark_adjust_for_insertion(&self->mark, at, text_position_after_insertion(at, text, length));
    int newlines = line_breaks_in(text, length);
    if (endings != NULL)
    {
        set_ending(self, at.line, endings[0]);
    }
    if (newlines == 0)
    {
        runelist_insert_range(&self->lines[at.line], at.index, text, length);
        return;
    }
    /* The tail of the line, and so its line ending, ends up on the last of the new lines. */
    LineEnding own = self->endings[at.line];
    insert_empty_lines(self, at.line + 1, newlines, own);
    for (int i = 1; endings != NULL && i <= newlines; i++)
    {
        set_ending(self, at.line + i, endings[i]);
    }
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

/*
 * Deletes from `start` to `end`, adding the text to `removed` and the endings of lines start.line to end.line to
 * `removed_endings` (either may be NULL). The line that is left keeps the ending of the last line it was joined with, as the
 * text after it is that line's: but when whole lines at the end of the document go, from the end of a line on, that line keeps
 * its own, so that removing the last lines changes nothing else.
 */
static void delete_without_undo(Document *self, TextPosition start, TextPosition end, RuneList *removed,
                                LineEnding *removed_endings)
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
    if (removed_endings != NULL)
    {
        memcpy(removed_endings, self->endings + start.line, sizeof(LineEnding) * (size_t)(end.line - start.line + 1));
    }
    RuneList *first = &self->lines[start.line];
    if (start.line == end.line)
    {
        runelist_remove_range(first, start.index, end.index - start.index);
        return;
    }
    const RuneList *last = &self->lines[end.line];
    bool removes_last_lines = end.line == self->line_count - 1 && end.index == last->length && start.index == first->length;
    if (!removes_last_lines)
    {
        set_ending(self, start.line, self->endings[end.line]);
    }
    runelist_set_length(first, start.index);
    runelist_add_range(first, last->data + end.index, last->length - end.index);
    remove_lines(self, start.line + 1, end.line - start.line);
    self->host->lines_changed(self->host->context, self, start.line, -(end.line - start.line));
}

/* Gives lines `first` to `first + count - 1` the `endings`, and the document its own `line_ending`. */
static void apply_endings(Document *self, int first, const LineEnding *endings, int count, LineEnding line_ending)
{
    touch(self, first);
    for (int i = 0; i < count; i++)
    {
        set_ending(self, first + i, endings[i]);
    }
    self->line_ending = line_ending;
}

/* ---- changes with undo ---- */

/*
 * Gives every line the ending `wanted[line]`, and the document its own `line_ending`, as one change with undo: only the lines
 * from the first to the last that differ are recorded. Does nothing if nothing differs.
 */
static void change_endings(Document *self, const LineEnding *wanted, LineEnding line_ending)
{
    int first = 0;
    while (first < self->line_count && self->endings[first] == wanted[first])
    {
        first++;
    }
    if (first == self->line_count && line_ending == self->line_ending)
    {
        return;
    }
    int last = self->line_count - 1;
    while (last > first && self->endings[last] == wanted[last])
    {
        last--;
    }
    int count = first < self->line_count ? last - first + 1 : 0;
    if (first == self->line_count)
    {
        first = 0;
    }
    ViewState before = view_before_change(self);
    EditOperation *operation = edit_operation_new_line_endings(first, self->endings + first, wanted + first, count,
                                                               self->line_ending, line_ending);
    apply_endings(self, first, wanted + first, count, line_ending);
    undo_history_record(self->history, operation, self->host->command_sequence(self->host->context), &before);
}

void document_set_line_ending(Document *self, LineEnding line_ending)
{
    LineEnding *wanted = mem_alloc(sizeof(LineEnding) * (size_t)self->line_count);
    for (int i = 0; i < self->line_count; i++)
    {
        wanted[i] = line_ending;
    }
    change_endings(self, wanted, line_ending);
    free(wanted);
}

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
    insert_without_undo(self, at, text, length, NULL);
    EditOperation *operation = edit_operation_new(EDIT_INSERTION, at, text, length, self->endings + at.line,
                                                  line_breaks_in(text, length) + 1);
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
    int line_count = end.line - start.line + 1;
    LineEnding *endings = mem_alloc(sizeof(LineEnding) * (size_t)line_count);
    delete_without_undo(self, start, end, &text, endings);
    if (removed != NULL)
    {
        runelist_add_range(removed, text.data, text.length);
    }
    EditOperation *operation = edit_operation_new(EDIT_DELETION, start, text.data, text.length, endings, line_count);
    free(endings);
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
        if (operation->kind == EDIT_INSERTION)
        {
            delete_without_undo(self, operation->position, edit_operation_end(operation), NULL, NULL);
        }
        else if (operation->kind == EDIT_DELETION)
        {
            insert_without_undo(self, operation->position, operation->text, operation->length, operation->endings);
        }
        else
        {
            apply_endings(self, operation->position.line, operation->endings, operation->line_count,
                          operation->line_ending_before);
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
        if (operation->kind == EDIT_INSERTION)
        {
            insert_without_undo(self, operation->position, operation->text, operation->length, operation->endings);
            last_change = edit_operation_end(operation);
        }
        else if (operation->kind == EDIT_DELETION)
        {
            delete_without_undo(self, operation->position, edit_operation_end(operation), NULL, NULL);
            last_change = operation->position;
        }
        else
        {
            apply_endings(self, operation->position.line, operation->new_endings, operation->line_count,
                          operation->line_ending_after);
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

/*
 * Splits the text into lines, each with its own line ending: CR LF, LF alone and CR alone all end a line, so any mixture is kept
 * byte for byte. The text after the last line ending gets the file's own line ending, which is only written if a line is added
 * after it.
 */
static void split_lines(FileText *self, const DecodedText *decoded)
{
    int capacity = 0;
    int start = 0;
    for (int i = 0; i <= decoded->length; i++)
    {
        rune c = i < decoded->length ? decoded->code_points[i] : -1;
        if (i == decoded->length || c == '\n' || c == '\r')
        {
            int end = i;
            LineEnding ending = self->line_ending;
            if (c == '\n')
            {
                ending = LINE_ENDING_LF;
            }
            else if (c == '\r' && i + 1 < decoded->length && decoded->code_points[i + 1] == '\n')
            {
                ending = LINE_ENDING_CRLF;
                i++; /* past the LF */
            }
            else if (c == '\r')
            {
                ending = LINE_ENDING_CR;
            }
            if (self->lines.length == capacity)
            {
                capacity = mem_grow(capacity, capacity + 1);
                self->endings = mem_realloc(self->endings, sizeof(LineEnding) * (size_t)capacity);
            }
            self->endings[self->lines.length] = ending;
            linelist_add(&self->lines, decoded->code_points + start, end - start);
            start = i + 1;
        }
    }
}

static void file_text_free(FileText *self)
{
    linelist_free(&self->lines);
    free(self->endings);
    self->endings = NULL;
}

/*
 * Splits a file's bytes into lines and finds its encoding and line endings, `line_ending` for a file without any; all but
 * text->stamp.
 */
static void decode_file_text(const char *data, size_t length, LineEnding line_ending, FileText *text)
{
    DecodedText decoded = file_codec_decode(data, length);
    text->hash = hash_of(data, length);
    text->is_latin1 = decoded.is_latin1;
    text->has_byte_order_mark = decoded.has_byte_order_mark;
    text->line_ending = line_ending_detect(data, length, line_ending);
    text->missing_final_newline = false;
    text->endings = NULL;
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

/* Reads and decodes a file; returns 0 (file_text_free the text), or -1 with *error set (static text). */
static int read_file(const char *path, LineEnding line_ending, FileText *text, const char **error)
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
    decode_file_text(data, length, line_ending, text);
    free(data);
    return 0;
}

/* Takes over all that is known about the file except its lines. */
static void take_file_properties(Document *self, const FileText *text)
{
    self->line_ending = text->line_ending;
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

/* Replaces the lines, and their endings, with the text's, without undo. */
static void take_lines(Document *self, const FileText *text)
{
    remove_lines(self, 0, self->line_count);
    insert_empty_lines(self, 0, text->lines.length, self->line_ending);
    for (int i = 0; i < text->lines.length; i++)
    {
        runelist_add_range(&self->lines[i], text->lines.data[i].data, text->lines.data[i].length);
        set_ending(self, i, text->endings[i]);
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
    if (read_file(self->disk_path, self->new_line_ending, &text, error) != 0)
    {
        return -1;
    }
    take_file_properties(self, &text);
    take_lines(self, &text);
    file_text_free(&text);
    return 0;
}

void document_set_text(Document *self, const char *data, size_t length)
{
    FileText text;
    decode_file_text(data, length, self->new_line_ending, &text);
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
    take_lines(self, &text);
    file_text_free(&text);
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
/* The lines that differ: in their text, or in their line endings, which change_endings gives them afterwards. */
static DocumentReload find_changed_lines(const Document *self, const FileText *text)
{
    const LineList *lines = &text->lines;
    int old_count = self->line_count;
    int new_count = lines->length;
    int shortest = old_count < new_count ? old_count : new_count;
    int first = 0;
    while (first < shortest && is_same_line(&self->lines[first], &lines->data[first]) &&
           self->endings[first] == text->endings[first])
    {
        first++;
    }
    int last = 0;
    while (last < shortest - first && is_same_line(&self->lines[old_count - 1 - last], &lines->data[new_count - 1 - last]) &&
           self->endings[old_count - 1 - last] == text->endings[new_count - 1 - last])
    {
        last++;
    }
    DocumentReload reload;
    reload.first_line = first;
    reload.old_end_line = old_count - last;
    reload.new_end_line = new_count - last;
    return reload;
}

/* Replaces the changed lines, and then the line endings, as ordinary changes with undo. */
/* Replaces the text of the changed lines, as ordinary changes with undo. */
static void replace_changed_text(Document *self, const DocumentReload *reload, const LineList *lines)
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

/* Replaces the changed lines, and then the line endings that differ, as ordinary changes with undo. */
static void replace_changed_lines(Document *self, const DocumentReload *reload, const FileText *text)
{
    replace_changed_text(self, reload, &text->lines);
    if (self->line_count == text->lines.length) /* as it is now, with the text's lines */
    {
        change_endings(self, text->endings, self->line_ending);
    }
}

int document_reload(Document *self, DocumentReload *reload, const char **error)
{
    FileText text;
    if (read_file(self->disk_path, self->new_line_ending, &text, error) != 0)
    {
        return -1;
    }
    *reload = find_changed_lines(self, &text);
    replace_changed_lines(self, reload, &text);
    take_file_properties(self, &text);
    undo_history_mark_saved(self->history);
    file_text_free(&text);
    return 0;
}

bool document_encode(const Document *self, const RuneList *lines, int line_count, const LineEnding *endings,
                     bool final_line_ending, StringBuilder *output)
{
    return file_codec_encode(lines, line_count, final_line_ending, endings, self->line_ending, self->is_latin1,
                             self->has_byte_order_mark, output);
}

/* Encodes the whole document as saving writes it, in Latin-1 if `latin1`; false if Latin-1 can't hold the text. */
static bool encode_whole(const Document *self, bool latin1, StringBuilder *output)
{
    if (self->line_count == 1 && self->lines[0].length == 0 && !self->keeps_empty_line)
    {
        /* An empty buffer is an empty file. */
        return file_codec_encode(self->lines, 0, false, NULL, self->line_ending, latin1, self->has_byte_order_mark, output);
    }
    return file_codec_encode(self->lines, self->line_count, !self->missing_final_newline, self->endings, self->line_ending, latin1,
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
    decode_file_text(data, length, self->new_line_ending, &text);
    DocumentReload change = find_changed_lines(self, &text);
    replace_changed_lines(self, &change, &text);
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
    file_text_free(&text);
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
    undo_history_mark_saved(self->history);
    self->is_new = false;
    return 0;
}
