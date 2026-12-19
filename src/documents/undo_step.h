#ifndef BLITE_UNDO_STEP_H
#define BLITE_UNDO_STEP_H

#include "cursor_position.h"
#include "edit_operation.h"
#include "foundation/pointer_list.h"

/* The changes made by one command sequence, undone together. */
typedef struct UndoStep
{
    int id;
    int command_sequence;
    CursorPosition cursor_before;
    PointerList operations; /* EditOperation*, owned */
} UndoStep;

UndoStep *undo_step_new(int id, int command_sequence, CursorPosition cursor_before);
void undo_step_free(UndoStep *self);

#endif
