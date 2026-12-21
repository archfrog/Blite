#ifndef BLITE_VIEW_STATE_H
#define BLITE_VIEW_STATE_H

#include "cursor_position.h"
#include "mark.h"

/* What a command can change besides the text, and undo takes back: where the cursor is, and what is marked. */
typedef struct ViewState
{
    CursorPosition cursor;
    int has_mark;
    Mark mark; /* only if has_mark */
} ViewState;

/* `mark` is NULL if nothing is marked. */
ViewState view_state(CursorPosition cursor, const Mark *mark);
int view_state_has_same_mark(const ViewState *self, const ViewState *other);
int view_state_equals(const ViewState *self, const ViewState *other);

#endif
