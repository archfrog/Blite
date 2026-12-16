#ifndef BLITE_SESSION_H
#define BLITE_SESSION_H

#include "documents/document.h"
#include "editing/bookmark_table.h"
#include "foundation/pointer_list.h"
#include "session_bookmark.h"
#include "session_entry.h"
#include "session_layout_node.h"
#include "tiling/window_manager.h"

#define SESSION_FILE_NAME ".blite.cfg"
#define SESSION_FORMAT_VERSION 2

/*
 * What blite remembers about one project, kept in its project file ".blite.cfg". The user creates that file (an empty one
 * will do) in the project's top folder; blite never creates it. blite uses the first one it finds in the folder it starts in
 * or a folder above, and without one it keeps no session.
 *
 * The session holds the open buffers and the current one, the window layout (splits, sizes, zoom, and each window's file and
 * position), the bookmarks, and the cursor position of every file edited in the project that still exists. Only files inside
 * the project folder or its subfolders are recorded, and a path in the file that leads outside them is ignored, so a session
 * cannot open files elsewhere. Paths are stored relative to the project folder with "/" separators, so a project can be moved.
 *
 * The file is a key = value file (see key_value_file.h). The session is its [session] section with "version = 2" and the
 * [buffer], [file], [bookmark], [split] and [window] sections; a file without such a [session] section (a new, empty one, or
 * one from another version) has no session yet. A damaged [buffer], [file] or [bookmark] section is skipped on its own; a
 * damaged layout ([split] and [window] sections) is dropped as a whole. The file is shared with other things (per-project
 * settings): saving rewrites the session's sections and keeps every other section, and the comments before the first section,
 * as they were. Comments within the session's sections are not kept.
 */
typedef struct Session Session;

/*
 * Finds the project file in `folder` or the nearest folder above it that has one, and reads its session. Returns NULL if
 * there is none. If the file cannot be read, the session is empty and session_problem says why.
 */
Session *session_find(const char *folder);
void session_free(Session *session);
/* The project folder, which holds the project file. */
const char *session_folder(const Session *session);
/* A message saying why the project file could not be read (it is then never written), or NULL. */
const char *session_problem(const Session *session);
const SessionEntryList *session_buffers(const Session *session);
/* The full path of the current buffer ("" if none). */
const char *session_current_path(const Session *session);
/* The remembered window layout, or NULL for a single window. */
const SessionLayoutNode *session_layout(const Session *session);
int session_is_zoomed(const Session *session);
/* Bookmark `number` (1..BOOKMARK_COUNT), or NULL if it is not set. */
const SessionBookmark *session_bookmark(const Session *session, int number);
/* Puts the remembered cursor position into a document being opened. */
void session_restore_position(const Session *session, Document *document);
/* Remembers the saved cursor position of a document whose buffer is being deleted (if it is a file on disk). */
void session_remember(Session *session, const Document *document);
/*
 * Remembers the open documents (Document*) and their saved cursor positions, the current document, the window layout and
 * the bookmarks. Documents without a file on disk are left out.
 */
void session_update(Session *session, const PointerList *documents, const Document *current, const WindowManager *windows,
                    const BookmarkTable *bookmarks);
/*
 * Writes the project file, through a temporary file that replaces it in one step, so a failed save leaves the old file as it
 * was. Nothing is written if the file was deleted while blite ran (a session is kept only on request) or could not be read.
 * Returns 0, or -1 with a message in *error (malloc'd).
 */
int session_save(const Session *session, char **error);

#endif
