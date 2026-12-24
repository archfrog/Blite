#include "edit_operation.h"

#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"

static LineEnding *copy_endings(const LineEnding *endings, int count)
{
    LineEnding *copy = mem_alloc(sizeof(LineEnding) * (size_t)(count > 0 ? count : 1));
    if (count > 0)
    {
        memcpy(copy, endings, sizeof(LineEnding) * (size_t)count);
    }
    return copy;
}

EditOperation *edit_operation_new(EditKind kind, TextPosition position, const rune *text, int length, const LineEnding *endings,
                                  int line_count)
{
    EditOperation *self = mem_zalloc(sizeof(EditOperation));
    self->kind = kind;
    self->position = position;
    self->text = mem_runedup(text, length);
    self->length = length;
    self->endings = copy_endings(endings, line_count);
    self->line_count = line_count;
    return self;
}

EditOperation *edit_operation_new_line_endings(int first_line, const LineEnding *old_endings, const LineEnding *new_endings,
                                               int line_count, LineEnding before, LineEnding after)
{
    EditOperation *self = mem_zalloc(sizeof(EditOperation));
    self->kind = EDIT_LINE_ENDINGS;
    self->position = text_position(first_line, 0);
    self->text = mem_runedup(NULL, 0);
    self->endings = copy_endings(old_endings, line_count);
    self->new_endings = copy_endings(new_endings, line_count);
    self->line_count = line_count;
    self->line_ending_before = before;
    self->line_ending_after = after;
    return self;
}

void edit_operation_free(EditOperation *self)
{
    if (self == NULL)
    {
        return;
    }
    free(self->text);
    free(self->endings);
    free(self->new_endings);
    free(self);
}

TextPosition edit_operation_end(const EditOperation *self)
{
    if (self->kind == EDIT_LINE_ENDINGS)
    {
        return self->position;
    }
    return text_position_after_insertion(self->position, self->text, self->length);
}
