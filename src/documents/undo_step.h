#ifndef BLITE_UNDO_STEP_H
#define BLITE_UNDO_STEP_H

#include "cursor_position.h"
#include "edit_operation.h"
#include "foundation/pointer_list.h"
#include "mark.h"

/* The changes made by one command sequence, undone together. */
typedef struct UndoStep
{
    int id;
    int command_sequence;
    CursorPosition cursor_before;
    int has_mark_before;
    Mark mark_before;       /* the mark when the first change was made */
    int removed_mark;       /* the step deleted the marked block: undoing it brings back the mark, and redoing it removes it */
    int moved_mark;         /* the step moved the marked block with its text: undo and redo move it too, if it is still marked */
    Mark mark_after;        /* the mark after moving it */
    int has_cursor_after;   /* redoing the step puts the cursor at cursor_after, not at the end of the last change */
    CursorPosition cursor_after;
    PointerList operations; /* EditOperation*, owned */
} UndoStep;

/* `mark_before` is NULL if nothing was marked. */
UndoStep *undo_step_new(int id, int command_sequence, CursorPosition cursor_before, const Mark *mark_before);
void undo_step_free(UndoStep *self);

#endif
