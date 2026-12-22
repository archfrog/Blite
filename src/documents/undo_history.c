#include "undo_history.h"

#include <stdlib.h>

#include "foundation/memory.h"

#define MAX_STEPS 20000
#define STEPS_DROPPED_WHEN_FULL 1000
/* As in BRIEF: when there are so many single moves in a row, the oldest ones are joined into one step. */
#define MOVES_IN_A_ROW 10
#define MOVES_JOINED 5

static int next_step_id;

struct UndoHistory
{
    PointerList undo_steps; /* UndoStep*, owned */
    PointerList redo_steps;
    int oldest_state_id; /* of the text when everything is undone */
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

bool undo_history_is_modified(const UndoHistory *self)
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

static UndoStep *step_of(const UndoHistory *self, int command_sequence)
{
    UndoStep *last = ptrlist_last(&self->undo_steps);
    return last != NULL && command_sequence != 0 && last->command_sequence == command_sequence ? last : NULL;
}

/* Forgets steps when there are too many: those that don't change the text first, except the latest, and then the oldest. */
static void drop_steps_when_full(UndoHistory *self)
{
    PointerList *steps = &self->undo_steps;
    if (steps->length <= MAX_STEPS)
    {
        return;
    }
    int kept = 0;
    int latest = steps->length - STEPS_DROPPED_WHEN_FULL;
    for (int i = 0; i < steps->length; i++)
    {
        UndoStep *step = steps->data[i];
        if (i >= latest || undo_step_changes_text(step))
        {
            steps->data[kept++] = step;
        }
        else
        {
            undo_step_free(step);
        }
    }
    steps->length = kept;
    while (steps->length > MAX_STEPS - STEPS_DROPPED_WHEN_FULL)
    {
        UndoStep *oldest = ptrlist_remove_at(steps, 0);
        self->oldest_state_id = oldest->id;
        undo_step_free(oldest);
    }
}

void undo_history_record(UndoHistory *self, EditOperation *operation, int command_sequence, const ViewState *before)
{
    ptrlist_clear_with(&self->redo_steps, free_step);
    UndoStep *step = step_of(self, command_sequence);
    if (step == NULL || !undo_step_changes_text(step))
    {
        next_step_id++;
        step = undo_step_new(next_step_id, command_sequence, before);
        ptrlist_add(&self->undo_steps, step);
    }
    step->has_after = false; /* It was for the changes before this one. */
    ptrlist_add(&step->operations, operation);
    self->current_state_id = step->id;
    drop_steps_when_full(self);
}

static void join_older_moves(UndoHistory *self)
{
    PointerList *steps = &self->undo_steps;
    int first = steps->length - MOVES_IN_A_ROW;
    if (first < 0)
    {
        return;
    }
    for (int i = first; i < steps->length; i++)
    {
        const UndoStep *step = steps->data[i];
        if (step->is_joined || !undo_step_is_move(step))
        {
            return;
        }
    }
    UndoStep *joined = steps->data[first];
    joined->is_joined = true;
    for (int i = 1; i < MOVES_JOINED; i++)
    {
        UndoStep *step = ptrlist_remove_at(steps, first + 1);
        joined->after = step->after;
        undo_step_free(step);
    }
}

void undo_history_record_view(UndoHistory *self, int command_sequence, const ViewState *before, const ViewState *after)
{
    UndoStep *step = step_of(self, command_sequence);
    if (step == NULL)
    {
        if (view_state_equals(before, after))
        {
            return;
        }
        step = undo_step_new(self->current_state_id, command_sequence, before);
        ptrlist_add(&self->undo_steps, step);
    }
    step->before = *before;
    step->has_after = true;
    step->after = *after;
    join_older_moves(self);
    drop_steps_when_full(self);
}

const UndoStep *undo_history_next_undo(const UndoHistory *self)
{
    return ptrlist_last(&self->undo_steps);
}

const UndoStep *undo_history_next_redo(const UndoHistory *self)
{
    return ptrlist_last(&self->redo_steps);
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
    self->current_state_id = previous != NULL ? previous->id : self->oldest_state_id;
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
