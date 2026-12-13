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
    UndoHistory *history = mem_zalloc(sizeof(UndoHistory));
    ptrlist_init(&history->undo_steps);
    ptrlist_init(&history->redo_steps);
    return history;
}

static void free_step(void *step)
{
    undo_step_free(step);
}

void undo_history_free(UndoHistory *history)
{
    if (history == NULL)
    {
        return;
    }
    ptrlist_clear_with(&history->undo_steps, free_step);
    ptrlist_clear_with(&history->redo_steps, free_step);
    ptrlist_free(&history->undo_steps);
    ptrlist_free(&history->redo_steps);
    free(history);
}

int undo_history_is_modified(const UndoHistory *history)
{
    return history->current_state_id != history->saved_state_id;
}

void undo_history_mark_saved(UndoHistory *history)
{
    history->saved_state_id = history->current_state_id;
}

void undo_history_mark_unsaved(UndoHistory *history)
{
    history->saved_state_id = -1;
}

void undo_history_record(UndoHistory *history, EditOperation *operation, int command_sequence, CursorPosition cursor_before)
{
    ptrlist_clear_with(&history->redo_steps, free_step);
    UndoStep *last = ptrlist_last(&history->undo_steps);
    UndoStep *step;
    if (last != NULL && command_sequence != 0 && last->command_sequence == command_sequence)
    {
        step = last;
    }
    else
    {
        next_step_id++;
        step = undo_step_new(next_step_id, command_sequence, cursor_before);
        ptrlist_add(&history->undo_steps, step);
        if (history->undo_steps.length > MAX_STEPS)
        {
            for (int i = 0; i < STEPS_DROPPED_WHEN_FULL; i++)
            {
                undo_step_free(ptrlist_remove_at(&history->undo_steps, 0));
            }
        }
    }
    ptrlist_add(&step->operations, operation);
    history->current_state_id = step->id;
}

UndoStep *undo_history_take_undo(UndoHistory *history)
{
    if (history->undo_steps.length == 0)
    {
        return NULL;
    }
    UndoStep *step = ptrlist_remove_at(&history->undo_steps, history->undo_steps.length - 1);
    ptrlist_add(&history->redo_steps, step);
    UndoStep *previous = ptrlist_last(&history->undo_steps);
    history->current_state_id = previous != NULL ? previous->id : 0;
    return step;
}

UndoStep *undo_history_take_redo(UndoHistory *history)
{
    if (history->redo_steps.length == 0)
    {
        return NULL;
    }
    UndoStep *step = ptrlist_remove_at(&history->redo_steps, history->redo_steps.length - 1);
    ptrlist_add(&history->undo_steps, step);
    history->current_state_id = step->id;
    return step;
}
