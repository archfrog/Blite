#include "undo_step.h"

#include <stdlib.h>

#include "foundation/memory.h"

UndoStep *undo_step_new(int id, int command_sequence, CursorPosition cursor_before)
{
    UndoStep *step = mem_alloc(sizeof(UndoStep));
    step->id = id;
    step->command_sequence = command_sequence;
    step->cursor_before = cursor_before;
    ptrlist_init(&step->operations);
    return step;
}

static void free_operation(void *operation)
{
    edit_operation_free(operation);
}

void undo_step_free(UndoStep *step)
{
    if (step == NULL)
    {
        return;
    }
    ptrlist_clear_with(&step->operations, free_operation);
    ptrlist_free(&step->operations);
    free(step);
}
