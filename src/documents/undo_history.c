#include "undo_history.h"

#include <stdlib.h>

#include "foundation/memory.h"

#define MAX_STEPS 20000
#define STEPS_DROPPED_WHEN_FULL 1000

static int next_step_id;

struct UndoHistory
{
    PointerList undo_steps; /* UndoStep*, owned */
    PointerList redo_steps;
    int current_state_id;
    int saved_state_id;
};

UndoHistory *undo_history_new(void)
{
    UndoHistory *self = mem_zalloc(sizeof(UndoHistory));
    ptrlist_init(&self->undo_steps);
    ptrlist_init(&self->redo_steps);
    return self;
}

static void free_step(void *step)
{
    undo_step_free(step);
}

void undo_history_free(UndoHistory *self)
{
    if (self == NULL)
    {
        return;
    }
    ptrlist_clear_with(&self->undo_steps, free_step);
    ptrlist_clear_with(&self->redo_steps, free_step);
    ptrlist_free(&self->undo_steps);
    ptrlist_free(&self->redo_steps);
    free(self);
}

int undo_history_is_modified(const UndoHistory *self)
{
    return self->current_state_id != self->saved_state_id;
}

void undo_history_mark_saved(UndoHistory *self)
{
    self->saved_state_id = self->current_state_id;
}

void undo_history_mark_unsaved(UndoHistory *self)
{
    self->saved_state_id = -1;
}

UndoStep *undo_history_step_of(UndoHistory *self, int command_sequence)
{
    UndoStep *last = ptrlist_last(&self->undo_steps);
    return last != NULL && command_sequence != 0 && last->command_sequence == command_sequence ? last : NULL;
}

void undo_history_record(UndoHistory *self, EditOperation *operation, int command_sequence, CursorPosition cursor_before,
                         const Mark *mark_before)
{
    ptrlist_clear_with(&self->redo_steps, free_step);
    UndoStep *step = undo_history_step_of(self, command_sequence);
    if (step == NULL)
    {
        next_step_id++;
        step = undo_step_new(next_step_id, command_sequence, cursor_before, mark_before);
        ptrlist_add(&self->undo_steps, step);
        if (self->undo_steps.length > MAX_STEPS)
        {
            for (int i = 0; i < STEPS_DROPPED_WHEN_FULL; i++)
            {
                undo_step_free(ptrlist_remove_at(&self->undo_steps, 0));
            }
        }
    }
    step->has_cursor_after = 0; /* it was for the changes before this one */
    ptrlist_add(&step->operations, operation);
    self->current_state_id = step->id;
}

UndoStep *undo_history_take_undo(UndoHistory *self)
{
    if (self->undo_steps.length == 0)
    {
        return NULL;
    }
    UndoStep *step = ptrlist_remove_at(&self->undo_steps, self->undo_steps.length - 1);
    ptrlist_add(&self->redo_steps, step);
    UndoStep *previous = ptrlist_last(&self->undo_steps);
    self->current_state_id = previous != NULL ? previous->id : 0;
    return step;
}

UndoStep *undo_history_take_redo(UndoHistory *self)
{
    if (self->redo_steps.length == 0)
    {
        return NULL;
    }
    UndoStep *step = ptrlist_remove_at(&self->redo_steps, self->redo_steps.length - 1);
    ptrlist_add(&self->undo_steps, step);
    self->current_state_id = step->id;
    return step;
}
