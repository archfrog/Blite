#ifndef BLITE_UNDO_STEP_H
#define BLITE_UNDO_STEP_H

#include <stdbool.h>

#include "edit_operation.h"
#include "foundation/pointer_list.h"
#include "view_state.h"

/*
 * What one command sequence did, undone together: changes to the text, or, without any, only a move of the cursor or a change of
 * the mark.
 */
typedef struct UndoStep
{
    int id;                 /* of the text after the step: a step that doesn't change the text has the id of the one before */
    int command_sequence;
    ViewState before;
    bool has_after;          /* without it, redoing the step puts the cursor at the end of the last change */
    ViewState after;
    bool is_joined;          /* several moves of the cursor, undone as one */
    PointerList operations; /* EditOperation*, owned */
} UndoStep;

UndoStep *undo_step_new(int id, int command_sequence, const ViewState *before);
void undo_step_free(UndoStep *self);
bool undo_step_changes_text(const UndoStep *self);
/* True if the step only moves the cursor. */
bool undo_step_is_move(const UndoStep *self);

#endif
