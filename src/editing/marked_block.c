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
    const IntList *end_line = document_line(document, last.line);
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

int marked_block_of(const EditorWindow *window, MarkedBlock *block)
{
    Document *document = window->document;
    Mark *mark = document_mark(document);
    if (mark == NULL)
    {
        return 0;
    }
    CursorPosition anchor = cursor_position(clamp(mark->line, 0, document_line_count(document) - 1), mark->column);
    CursorPosition cursor = editor_window_cursor(window);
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
            return 1;
        case MARK_COLUMN:
            block->kind = mark->kind;
            block->start = text_position(first.line, 0);
            block->end = text_position(last.line, 0);
            block->first_column = minimum(mark->column, cursor.column);
            block->last_column = maximum(mark->column, cursor.column);
            return 1;
        default:
            character_block(document, mark->kind, first, last, block);
            return 1;
    }
}

int marked_block_is_character_block(const MarkedBlock *block)
{
    return block->kind == MARK_INCLUSIVE || block->kind == MARK_NON_INCLUSIVE;
}

int marked_block_first_line(const MarkedBlock *block)
{
    return block->start.line;
}

int marked_block_last_line(const MarkedBlock *block)
{
    return block->end.line;
}

int marked_block_contains_character(const MarkedBlock *block, int line, int index)
{
    return marked_block_is_character_block(block) && text_range_contains(block->start, block->end, line, index);
}

long long marked_block_character_count(const MarkedBlock *block, const Document *document)
{
    /* A line block is copied and written with the ending of its last line too. */
    int last_ending = block->kind == MARK_LINE ? 1 : 0;
    if (block->start.line == block->end.line)
    {
        return block->end.index - block->start.index + last_ending;
    }
    long long count = document_line(document, block->start.line)->length - block->start.index + 1;
    for (int line = block->start.line + 1; line < block->end.line; line++)
    {
        count += document_line(document, line)->length + 1;
    }
    return count + block->end.index + last_ending;
}
