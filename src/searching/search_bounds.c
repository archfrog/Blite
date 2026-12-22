#include "search_bounds.h"

#include "characters/display_width.h"

static int minimum(int a, int b)
{
    return a < b ? a : b;
}

static SearchBounds bounds_between(const JoinedText *joined, TextPosition start, TextPosition end)
{
    SearchBounds bounds;
    bounds.start = joined_text_offset_of(joined, start);
    bounds.end = joined_text_offset_of(joined, end);
    return bounds;
}

SearchBounds search_bounds_of_block(const MarkedBlock *block, const Document *document, const JoinedText *joined, int line)
{
    if (block->kind != MARK_COLUMN)
    {
        return bounds_between(joined, block->start, block->end);
    }
    const RuneList *text = document_line(document, line);
    ColumnLocation first = document_locate(document, line, block->first_column);
    int start = minimum(first.offset > 0 ? first.index + 1 : first.index, text->length);
    int end = minimum(document_locate(document, line, block->last_column + 1).index, text->length);
    while (end > start && end < text->length && text->data[end] != '\t' && display_width_of(text->data[end]) == 0)
    {
        end++; /* Keep combining marks with their character. */
    }
    return bounds_between(joined, text_position(line, start), text_position(line, end > start ? end : start));
}
