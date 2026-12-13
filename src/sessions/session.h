#ifndef BLITE_SESSION_H
#define BLITE_SESSION_H

#include "documents/document.h"
#include "foundation/pointer_list.h"
#include "session_entry.h"

#define SESSION_FILE_NAME ".blite-session"

/*
 * The open buffers and cursor positions of one folder, kept in
 * ".blite-session" in that folder (the folder blite was started in). Paths
 * are stored relative to the folder with "/" separators, so a project can
 * be moved. Positions of up to 200 files are remembered, also after they
 * were closed.
 */
typedef struct Session Session;

/* Reads the session of a folder (an empty session if there is none). */
Session *session_load(const char *folder);
void session_free(Session *session);
const SessionEntryList *session_buffers(const Session *session);
const char *session_current_path(const Session *session);
/* Puts the remembered cursor position into a document being opened. */
void session_restore_position(const Session *session, Document *document);
/* Remembers the open documents (Document*) and their saved cursor positions. */
void session_update(Session *session, const PointerList *documents, const Document *current);
/* Writes the session file; failures are ignored. */
void session_save(const Session *session);

#endif
