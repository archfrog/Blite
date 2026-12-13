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
void undo_history_free(UndoHistory *history);
int undo_history_is_modified(const UndoHistory *history);
void undo_history_mark_saved(UndoHistory *history);
void undo_history_mark_unsaved(UndoHistory *history);
/* Takes ownership of `operation`. */
void undo_history_record(UndoHistory *history, EditOperation *operation, int command_sequence, CursorPosition cursor_before);
/* The step to undo (moved to the redo list; still owned by the history), or NULL. */
UndoStep *undo_history_take_undo(UndoHistory *history);
UndoStep *undo_history_take_redo(UndoHistory *history);

#endif
