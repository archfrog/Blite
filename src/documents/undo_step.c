#include "undo_step.h"

#include <stdlib.h>

#include "foundation/memory.h"

UndoStep *undo_step_new(int id, int command_sequence, const ViewState *before)
{
    UndoStep *self = mem_zalloc(sizeof(UndoStep));
    self->id = id;
    self->command_sequence = command_sequence;
    self->before = *before;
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

bool undo_step_changes_text(const UndoStep *self)
{
    return self->operations.length > 0;
}

bool undo_step_is_move(const UndoStep *self)
{
    return !undo_step_changes_text(self) && self->has_after && view_state_has_same_mark(&self->before, &self->after);
}
