#include "joined_text.h"

#include <stdlib.h>

#include "foundation/int_list.h"
#include "foundation/memory.h"

JoinedText *joined_text_new(Document *document)
{
    JoinedText *self = mem_zalloc(sizeof(JoinedText));
    self->document_id = document_id(document);
    self->version = document_version(document);
    self->line_count = document_line_count(document);
    self->line_starts = mem_alloc(sizeof(int) * (size_t)self->line_count);
    IntList text;
    intlist_init(&text);
    for (int i = 0; i < self->line_count; i++)
    {
        self->line_starts[i] = text.length;
        const IntList *line = document_line(document, i);
        intlist_add_range(&text, line->data, line->length);
        if (i < self->line_count - 1)
        {
            intlist_add(&text, '\n');
        }
    }
    self->length = text.length;
    self->text = intlist_take(&text);
    return self;
}

void joined_text_free(JoinedText *self)
{
    if (self == NULL)
    {
        return;
    }
    free(self->text);
    free(self->line_starts);
    free(self);
}

int joined_text_line_start(const JoinedText *self, int line)
{
    return self->line_starts[line];
}

int joined_text_line_end(const JoinedText *self, int line)
{
    if (line + 1 < self->line_count)
    {
        return self->line_starts[line + 1] - 1;
    }
    return self->length;
}

int joined_text_line_at(const JoinedText *self, int offset)
{
    int low = 0;
    int high = self->line_count - 1;
    while (low < high)
    {
        int middle = (low + high + 1) / 2;
        if (self->line_starts[middle] <= offset)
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

TextPosition joined_text_position_at(const JoinedText *self, int offset)
{
    int line = joined_text_line_at(self, offset);
    return text_position(line, offset - self->line_starts[line]);
}

int joined_text_offset_of(const JoinedText *self, TextPosition position)
{
    int line_length = joined_text_line_end(self, position.line) - self->line_starts[position.line];
    int index = position.index < line_length ? position.index : line_length;
    return self->line_starts[position.line] + index;
}
