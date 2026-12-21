#ifndef BLITE_UNDO_HISTORY_H
#define BLITE_UNDO_HISTORY_H

#include "undo_step.h"

/*
 * Undo and redo steps of a document. Changes made during the same command
 * sequence (see Editor) are merged into one step. Also tracks whether the
 * document differs from the saved file.
 */
typedef struct UndoHistory UndoHistory;

UndoHistory *undo_history_new(void);
void undo_history_free(UndoHistory *self);
int undo_history_is_modified(const UndoHistory *self);
void undo_history_mark_saved(UndoHistory *self);
void undo_history_mark_unsaved(UndoHistory *self);
/*
 * Takes ownership of `operation`. `cursor_before` and `mark_before` (NULL if nothing was marked) are kept if it starts a new
 * step.
 */
void undo_history_record(UndoHistory *self, EditOperation *operation, int command_sequence, CursorPosition cursor_before,
                         const Mark *mark_before);
/* The step that changes of `command_sequence` are merged into, or NULL if there is none yet. */
UndoStep *undo_history_step_of(UndoHistory *self, int command_sequence);
/* The step to undo (moved to the redo list; still owned by the history), or NULL. */
UndoStep *undo_history_take_undo(UndoHistory *self);
UndoStep *undo_history_take_redo(UndoHistory *self);

#endif
