#include "marked_block.h"

#include "characters/character_class.h"
#include "characters/display_width.h"
#include "text_range.h"

static int minimum(int a, int b)
{
    return a < b ? a : b;
}

static int maximum(int a, int b)
{
    return a > b ? a : b;
}

static void character_block(Document *document, MarkKind kind, CursorPosition first, CursorPosition last, MarkedBlock *block)
{
    block->kind = kind;
    block->first_column = 0;
    block->last_column = 0;
    block->start = text_position(first.line, document_index_at(document, first.line, first.column));
    const RuneList *end_line = document_line(document, last.line);
    int end_index = document_locate(document, last.line, last.column).index;
    if (kind == MARK_NON_INCLUSIVE)
    {
        block->end = text_position(last.line, minimum(end_index, end_line->length));
    }
    else if (end_index < end_line->length)
    {
        block->end = text_position(last.line, display_width_cluster_end(end_line->data, end_line->length, end_index));
    }
    else if (last.line + 1 < document_line_count(document))
    {
        block->end = text_position(last.line + 1, 0); /* includes the line ending */
    }
    else
    {
        block->end = text_position(last.line, end_line->length);
    }
}

/* The first and the last line of a line or column block as marked: below the end of the document too. */
typedef struct MarkedLines
{
    int first;
    int last;
} MarkedLines;

static MarkedLines marked_lines_of(const EditorWindow *window, const Mark *mark)
{
    MarkedLines lines;
    if (mark->is_locked)
    {
        lines.first = mark->locked_start.line;
        lines.last = mark->locked_end.line;
        return lines;
    }
    int anchor = maximum(mark->line, 0);
    lines.first = minimum(anchor, window->cursor_line);
    lines.last = maximum(anchor, window->cursor_line);
    return lines;
}

/* Notes which of the block's lines are below the end of the document; see marked_block.h. */
static void note_lines_below_end(const Document *document, MarkedLines lines, MarkedBlock *block)
{
    int last_line = document_line_count(document) - 1;
    block->is_below_end = lines.first > last_line;
    block->first_line_below_end = maximum(lines.first, last_line + 1);
    block->lines_below_end = lines.last >= block->first_line_below_end ? lines.last - block->first_line_below_end + 1 : 0;
}

static TextPosition existing_position(Document *document, TextPosition position)
{
    int line = clamp(position.line, 0, document_line_count(document) - 1);
    return text_position(line, clamp(position.index, 0, document_line(document, line)->length));
}

static void locked_block(Document *document, const Mark *mark, MarkedBlock *block)
{
    block->kind = mark->kind;
    block->start = existing_position(document, mark->locked_start);
    block->end = existing_position(document, mark->locked_end);
    block->first_column = mark->locked_first_column;
    block->last_column = mark->locked_last_column;
    if (mark->kind == MARK_LINE)
    {
        block->end.index = document_line(document, block->end.line)->length;
    }
}

/* A place below the end of the document counts as the end of the last line; a column block keeps its column. */
static CursorPosition in_text(Document *document, CursorPosition position, MarkKind kind)
{
    int last = document_line_count(document) - 1;
    if (position.line <= last)
    {
        return position;
    }
    return cursor_position(last, kind == MARK_COLUMN ? position.column : document_line_width(document, last));
}

bool marked_block_of(const EditorWindow *window, MarkedBlock *block)
{
    Document *document = window->document;
    Mark *mark = document_mark(document);
    if (mark == NULL)
    {
        return false;
    }
    block->first_line_below_end = document_line_count(document);
    block->lines_below_end = 0;
    block->is_below_end = false;
    if (mark->kind == MARK_LINE || mark->kind == MARK_COLUMN)
    {
        note_lines_below_end(document, marked_lines_of(window, mark), block);
    }
    if (mark->is_locked)
    {
        locked_block(document, mark, block);
        return true;
    }
    CursorPosition anchor = in_text(document, cursor_position(maximum(mark->line, 0), mark->column), mark->kind);
    CursorPosition cursor = in_text(document, editor_window_cursor(window), mark->kind);
    CursorPosition first = anchor;
    CursorPosition last = cursor;
    if (cursor.line < anchor.line || (cursor.line == anchor.line && cursor.column < anchor.column))
    {
        first = cursor;
        last = anchor;
    }
    switch (mark->kind)
    {
        case MARK_LINE:
            block->kind = mark->kind;
            block->start = text_position(first.line, 0);
            block->end = text_position(last.line, document_line(document, last.line)->length);
            block->first_column = 0;
            block->last_column = 0;
            return true;
        case MARK_COLUMN:
            block->kind = mark->kind;
            block->start = text_position(first.line, 0);
            block->end = text_position(last.line, 0);
            block->first_column = minimum(mark->column, cursor.column);
            block->last_column = maximum(mark->column, cursor.column);
            return true;
        default:
            character_block(document, mark->kind, first, last, block);
            return true;
    }
}

void marked_block_lock(EditorWindow *window)
{
    MarkedBlock block;
    if (!marked_block_of(window, &block))
    {
        return;
    }
    Mark *mark = document_mark(window->document);
    MarkedLines lines = marked_lines_of(window, mark);
    mark->is_locked = true;
    mark->locked_start = block.start;
    mark->locked_end = block.end;
    mark->locked_first_column = block.first_column;
    mark->locked_last_column = block.last_column;
    if (block.kind == MARK_LINE || block.kind == MARK_COLUMN)
    {
        mark->locked_start.line = lines.first; /* Its lines below the end of the document stay in it. */
        mark->locked_end.line = lines.last;
    }
}

bool marked_block_is_character_block(const MarkedBlock *self)
{
    return self->kind == MARK_INCLUSIVE || self->kind == MARK_NON_INCLUSIVE;
}

int marked_block_first_line(const MarkedBlock *self)
{
    return self->start.line;
}

int marked_block_last_line(const MarkedBlock *self)
{
    return self->end.line;
}

int marked_block_line_count(const MarkedBlock *self)
{
    int text_lines = self->is_below_end ? 0 : self->end.line - self->start.line + 1;
    return text_lines + self->lines_below_end;
}

bool marked_block_covers_line(const MarkedBlock *self, int line)
{
    if (marked_block_is_character_block(self))
    {
        return false;
    }
    if (!self->is_below_end && line >= self->start.line && line <= self->end.line)
    {
        return true;
    }
    return self->lines_below_end > 0 && line >= self->first_line_below_end &&
           line < self->first_line_below_end + self->lines_below_end;
}

bool marked_block_contains_position(const MarkedBlock *self, TextPosition position)
{
    if (!marked_block_is_character_block(self))
    {
        return position.line >= self->start.line && position.line <= self->end.line;
    }
    return text_position_compare(position, self->start) >= 0 && text_position_compare(position, self->end) <= 0;
}

bool marked_block_contains_character(const MarkedBlock *self, int line, int index)
{
    return marked_block_is_character_block(self) && text_range_contains(self->start, self->end, line, index);
}

long long marked_block_character_count(const MarkedBlock *self, const Document *document)
{
    if (self->is_below_end)
    {
        return self->lines_below_end;
    }
    /* A line block is copied and written with the ending of its last line too, and one for each of its lines below the end. */
    int last_ending = self->kind == MARK_LINE ? 1 + self->lines_below_end : 0;
    if (self->start.line == self->end.line)
    {
        return self->end.index - self->start.index + last_ending;
    }
    long long count = document_line(document, self->start.line)->length - self->start.index + 1;
    for (int line = self->start.line + 1; line < self->end.line; line++)
    {
        count += document_line(document, line)->length + 1;
    }
    return count + self->end.index + last_ending;
}
