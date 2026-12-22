#include "edit_operation.h"

#include <stdlib.h>

#include "foundation/memory.h"

EditOperation *edit_operation_new(bool is_insertion, TextPosition position, const rune *text, int length)
{
    EditOperation *self = mem_alloc(sizeof(EditOperation));
    self->is_insertion = is_insertion;
    self->position = position;
    self->text = mem_runedup(text, length);
    self->length = length;
    return self;
}

void edit_operation_free(EditOperation *self)
{
    if (self == NULL)
    {
        return;
    }
    free(self->text);
    free(self);
}

TextPosition edit_operation_end(const EditOperation *self)
{
    return text_position_after_insertion(self->position, self->text, self->length);
}
