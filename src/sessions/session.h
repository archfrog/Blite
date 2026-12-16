#ifndef BLITE_SESSION_H
#define BLITE_SESSION_H

#include "configuration/config_file.h"
#include "documents/document.h"
#include "editing/bookmark_table.h"
#include "foundation/pointer_list.h"
#include "session_bookmark.h"
#include "session_entry.h"
#include "session_layout_node.h"
#include "tiling/window_manager.h"

#define SESSION_FORMAT_VERSION 2

/*
 * What Blite remembers about one project, kept in its project file ".blite.cfg" (see config_file.h). Without a project file
 * there is no session.
 *
 * The session holds the open buffers and the current one, the window layout (splits, sizes, zoom, and each window's file and
 * position), the bookmarks, and the cursor position of every file edited in the project that still exists. Only files inside
 * the project folder or its subfolders are recorded, and a path in the file that leads outside them is ignored, so a session
 * cannot open files elsewhere. Paths are stored relative to the project folder with "/" separators, so a project can be moved.
 *
 * The session is the file's [session] section with "version = 2" and its [buffer], [file], [bookmark], [split] and [window]
 * sections; a file without such a [session] section (a new, empty one, or one from another version) has no session yet. A
 * damaged [buffer], [file] or [bookmark] section is skipped on its own; a damaged layout ([split] and [window] sections) is
 * dropped as a whole. Saving rewrites the session's sections and keeps every other section, and the comments before the first
 * section, as the file holds them at that moment. Comments within the session's sections are not kept.
 */
typedef struct Session Session;

/* The session of a project file, or NULL if there is no project file or it could not be read. */
Session *session_new(const ConfigFile *project);
void session_free(Session *session);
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
 * Writes the session into the project file, through a temporary file that replaces it in one step, so a failed save leaves
 * the old file as it was. Nothing is written if the file was deleted while Blite ran (a session is kept only on request); a
 * file that can no longer be read is left alone, with an error. Returns 0, or -1 with a message in *error (malloc'd).
 */
int session_save(const Session *session, char **error);

#endif
