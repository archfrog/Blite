#include "joined_text.h"

#include <stdlib.h>

#include "foundation/int_list.h"
#include "foundation/memory.h"

JoinedText *joined_text_new(Document *document)
{
    JoinedText *joined = mem_zalloc(sizeof(JoinedText));
    joined->document_id = document_id(document);
    joined->version = document_version(document);
    joined->line_count = document_line_count(document);
    joined->line_starts = mem_alloc(sizeof(int) * (size_t)joined->line_count);
    IntList text;
    intlist_init(&text);
    for (int i = 0; i < joined->line_count; i++)
    {
        joined->line_starts[i] = text.length;
        const IntList *line = document_line(document, i);
        intlist_add_range(&text, line->data, line->length);
        if (i < joined->line_count - 1)
        {
            intlist_add(&text, '\n');
        }
    }
    joined->length = text.length;
    joined->text = intlist_take(&text);
    return joined;
}

void joined_text_free(JoinedText *joined)
{
    if (joined == NULL)
    {
        return;
    }
    free(joined->text);
    free(joined->line_starts);
    free(joined);
}

int joined_text_line_start(const JoinedText *joined, int line)
{
    return joined->line_starts[line];
}

int joined_text_line_end(const JoinedText *joined, int line)
{
    if (line + 1 < joined->line_count)
    {
        return joined->line_starts[line + 1] - 1;
    }
    return joined->length;
}

int joined_text_line_at(const JoinedText *joined, int offset)
{
    int low = 0;
    int high = joined->line_count - 1;
    while (low < high)
    {
        int middle = (low + high + 1) / 2;
        if (joined->line_starts[middle] <= offset)
        {
            low = middle;
        }
        else
        {
            high = middle - 1;
        }
    }
    return low;
}

TextPosition joined_text_position_at(const JoinedText *joined, int offset)
{
    int line = joined_text_line_at(joined, offset);
    return text_position(line, offset - joined->line_starts[line]);
}

int joined_text_offset_of(const JoinedText *joined, TextPosition position)
{
    int line_length = joined_text_line_end(joined, position.line) - joined->line_starts[position.line];
    int index = position.index < line_length ? position.index : line_length;
    return joined->line_starts[position.line] + index;
}
