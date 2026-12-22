#ifndef BLITE_UNDO_HISTORY_H
#define BLITE_UNDO_HISTORY_H

#include <stdbool.h>

#include "undo_step.h"

/*
 * Undo and redo steps of a document: changes to the text, moves of the cursor and changes of the mark, as in BRIEF. Changes made
 * during the same command sequence (see Editor) are merged into one step. Also tracks whether the document differs from the saved
 * file.
 */
typedef struct UndoHistory UndoHistory;

UndoHistory *undo_history_new(void);
void undo_history_free(UndoHistory *self);
bool undo_history_is_modified(const UndoHistory *self);
void undo_history_mark_saved(UndoHistory *self);
void undo_history_mark_unsaved(UndoHistory *self);
/*
 * Takes ownership of `operation`. `before` is kept if it starts a new step. What was undone can't be redone after it.
 */
void undo_history_record(UndoHistory *self, EditOperation *operation, int command_sequence, const ViewState *before);
/*
 * Records where a command sequence started and ended: in its step if it changed the text, else in a step of its own, if anything
 * changed. What was undone can still be redone after that, as the text is the same. As in BRIEF, the latest moves are undone one
 * at a time, and older ones five at a time.
 */
void undo_history_record_view(UndoHistory *self, int command_sequence, const ViewState *before, const ViewState *after);
/* The step that would be undone or redone next, or NULL. */
const UndoStep *undo_history_next_undo(const UndoHistory *self);
const UndoStep *undo_history_next_redo(const UndoHistory *self);
/* The step to undo (moved to the redo list; still owned by the history), or NULL. */
UndoStep *undo_history_take_undo(UndoHistory *self);
UndoStep *undo_history_take_redo(UndoHistory *self);

#endif
