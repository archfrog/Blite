#include "undo_step.h"

#include <stdlib.h>

#include "foundation/memory.h"

UndoStep *undo_step_new(int id, int command_sequence, CursorPosition cursor_before)
{
    UndoStep *self = mem_alloc(sizeof(UndoStep));
    self->id = id;
    self->command_sequence = command_sequence;
    self->cursor_before = cursor_before;
    ptrlist_init(&self->operations);
    return self;
}

static void free_operation(void *operation)
{
    edit_operation_free(operation);
}

void undo_step_free(UndoStep *self)
{
    if (self == NULL)
    {
        return;
    }
    ptrlist_clear_with(&self->operations, free_operation);
    ptrlist_free(&self->operations);
    free(self);
}
