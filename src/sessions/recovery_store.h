#ifndef BLITE_RECOVERY_STORE_H
#define BLITE_RECOVERY_STORE_H

#include <stdbool.h>

#include "documents/document.h"
#include "foundation/pointer_list.h"
#include "recovered_text.h"

/*
 * Recovery files: copies of the text of modified buffers, written when Blite is stopped from outside (and by autosave), so that
 * the changes can be restored at the next start. The file itself is never touched. They are kept in a private folder, one for
 * each buffer and process, so that one Blite never writes over another's.
 *
 * A recovery file is the line "Blite recovery 1", then "key = value" lines (file: the buffer's full path, empty for a buffer
 * without a file; process: the id of the Blite that wrote it; saved: when, in seconds since 1970), an empty line, and then the
 * text as saving the buffer would write it, so that its encoding and line endings come back too. Unknown keys are ignored; a
 * later format that older versions must not read changes the number.
 */
typedef struct RecoveryStore RecoveryStore;

/* `folder`: where the files go, made when the first one is written; NULL for none (nothing is written or found). */
RecoveryStore *recovery_store_new(const char *folder);
void recovery_store_free(RecoveryStore *self);
/*
 * Brings this process's recovery files up to date with `documents` (Document *): writes those of modified documents that changed
 * since they were last written, and deletes those of documents that are no longer modified or no longer in the list. Returns the
 * number of documents whose text could not be written.
 */
int recovery_store_update(RecoveryStore *self, const PointerList *documents);
/* True if recovery_store_update would write or delete something. */
bool recovery_store_is_behind(const RecoveryStore *self, const PointerList *documents);
/* Deletes the recovery file of a document (it was saved, or is being deleted); nothing if it has none. */
void recovery_store_forget(RecoveryStore *self, const Document *document);
/* Deletes all of this process's recovery files (Blite exits as the user asked). */
void recovery_store_forget_all(RecoveryStore *self);
/*
 * Finds the recovery files left by Blites that are no longer running: those of the file at the full path `file_path`, or with ""
 * those of buffers without a file. Adds them to `found` as RecoveredText * (the caller frees them), the newest first.
 */
void recovery_store_find(const RecoveryStore *self, const char *file_path, PointerList *found);
/* Deletes a recovery file that recovery_store_find found; returns 0 or -1 (see fs_last_error). */
int recovery_store_delete(const RecoveredText *found);
/*
 * Makes a found recovery file the document's own, after its text was restored into it: it is written again (as this process's)
 * at the next update, and deleted when the document is saved. Until then it stays as it was, in case Blite stops again first.
 */
void recovery_store_adopt(RecoveryStore *self, const Document *document, const RecoveredText *found);

#endif
