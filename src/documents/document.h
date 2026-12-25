#ifndef BLITE_DOCUMENT_H
#define BLITE_DOCUMENT_H

#include <stdbool.h>

#include "characters/display_width.h"
#include "cursor_position.h"
#include "document_host.h"
#include "foundation/rune_list.h"
#include "foundation/string_builder.h"
#include "highlighting/highlight_state.h"
#include "line_ending.h"
#include "mark.h"
#include "text_position.h"
#include "view_state.h"

/*
 * The text of one buffer as lines of code points, with undo, file loading and
 * saving. Line pointers returned by document_line stay valid only until the
 * next change.
 */
typedef struct Document Document;

/* Whether the user may change a document. The commands check it (command_can_change); the functions here do not. */
typedef enum DocumentAccess
{
    DOCUMENT_READ_WRITE,
    DOCUMENT_READ_ONLY,      /* because the user asked for it */
    DOCUMENT_READ_ONLY_DISK, /* because the file could not be written when it was opened */
} DocumentAccess;

/*
 * A new, empty document, with even tab stops `tab_width` apart; `line_ending` is what it gets, and a file without any line ending
 * that it reads (--line-ending).
 */
Document *document_new(DocumentHost *host, int tab_width, bool use_tabs, LineEnding line_ending);
void document_free(Document *self);

int document_line_count(const Document *self);
/*
 * Line `index`. The lines below the end (index >= document_line_count) are empty and can't be changed: the cursor can be there, as
 * in BRIEF, and inserting there (document_insert) first adds the lines up to it. Deleting there deletes nothing.
 */
const RuneList *document_line(const Document *self, int index);
/* All lines (count = document_line_count). */
const RuneList *document_lines(const Document *self);

const char *document_file_name(const Document *self);
const char *document_full_path(const Document *self);
/* The path its file is read and written by; also right for "link/..", where the full path is not. */
const char *document_disk_path(const Document *self);
/* The file name; for a buffer without a file its label, or "[No file]" without one. */
const char *document_display_name(const Document *self);
/* What a buffer without a file is called ("(run: make)"), shown instead of a path; "" for none. */
const char *document_label(const Document *self);
void document_set_label(Document *self, const char *label);
void document_rename(Document *self, const char *file_name);

/*
 * Each line has its own line ending, kept from the file it was read from, so that saving changes none of them; a new line gets
 * the ending of the line it is made from (see document_insert). The document's own line ending is the one most of the file's
 * lines had, or the default for a new file: the ending of every line that has one written, if they are all the same, else the
 * document's own.
 */
LineEnding document_line_ending(const Document *self);
/* Whether the lines have more than one kind of line ending (of those that are written: see document_line_ending_count). */
bool document_has_mixed_line_endings(const Document *self);
/* "MIXED" for mixed line endings, else line_ending_name of document_line_ending: what the status line shows. */
const char *document_line_ending_name(const Document *self);
/*
 * How many lines end in `line_ending`, counting only endings that are written: not the last line's after a file that ended
 * without one, nor that of the empty line of an empty buffer.
 */
int document_line_ending_count(const Document *self, LineEnding line_ending);
/* The line ending of `line`; the document's own for a line below the end. */
LineEnding document_line_ending_of(const Document *self, int line);
/* Gives every line `line_ending`, and makes it the document's own, as one change with undo (F10 line_ending). */
void document_set_line_ending(Document *self, LineEnding line_ending);
DocumentAccess document_access(const Document *self);
void document_set_access(Document *self, DocumentAccess access);
bool document_is_read_only(const Document *self);
/*
 * Whether the file could not be written when Blite last looked: when it was read, named, or checked for changes by others. A
 * modified buffer keeps its access when its file becomes read-only, so this is what tells a new change from one already reported.
 */
bool document_file_is_read_only(const Document *self);
void document_set_file_read_only(Document *self, bool read_only);
bool document_is_latin1(const Document *self);
bool document_has_byte_order_mark(const Document *self);
bool document_is_new(const Document *self);
/* The tab stops (F10 tabs and tab_width; --tab-width at first); valid while the document lives. */
const TabStops *document_tab_stops(const Document *self);
/* Sets the stops the user chose (F10 tabs and tab_width, or the session): from then on, the session keeps them. */
void document_set_tab_stops(Document *self, const TabStops *stops);
/* Whether the user chose the stops, rather than having those of --tab-width. */
bool document_tab_stops_chosen(const Document *self);
bool document_use_tabs(const Document *self);
void document_set_use_tabs(Document *self, bool use_tabs);
/* F10 wrap: whether typing breaks the lines of the paragraph at the margin, off for a new document. */
bool document_wraps(const Document *self);
/* The last column of wrapped lines, or 0 to follow the ruler (see paragraphs_margin). */
int document_wrap_margin(const Document *self);
/* Turns wrapping on or off; `margin` is a column, or 0 to follow the ruler. */
void document_set_wrap(Document *self, bool wraps, int margin);
bool document_is_modified(const Document *self);
void document_mark_modified(Document *self);
/* Increases with every change. */
int document_version(const Document *self);
/* A number that identifies the document for as long as the program runs. */
int document_id(const Document *self);

/* The block mark, or NULL if no block is marked. */
Mark *document_mark(Document *self);
void document_set_mark(Document *self, MarkKind kind, int line, int column);
void document_clear_mark(Document *self);
/* Moves the marked column block to the right, after the current command moved its text. */
void document_move_mark_columns(Document *self, int columns);
/*
 * Records for undo and redo what the current command did to the cursor and the mark: `before` is where it started, `after` where
 * it ended. To be called once, at its end; a command that changed neither these nor the text is not recorded.
 */
void document_record_view(Document *self, const ViewState *before, const ViewState *after);

CursorPosition document_saved_cursor(const Document *self);
void document_set_saved_cursor(Document *self, CursorPosition cursor);
int document_saved_top_line(const Document *self);
void document_set_saved_top_line(Document *self, int line);
bool document_backup_done(const Document *self);
void document_set_backup_done(Document *self, bool done);
HighlightState *document_highlight(Document *self);

/* ---- columns ---- */
int document_line_width(const Document *self, int line);
int document_column_of(const Document *self, int line, int index);
ColumnLocation document_locate(const Document *self, int line, int column);
int document_index_at(const Document *self, int line, int column);

/* ---- changes (recorded for undo) ---- */
/*
 * Inserts `text`, with '\n' between lines. Its new lines get the line ending of the line it goes into. Undo and redo bring back
 * every line's ending as it was.
 */
void document_insert(Document *self, TextPosition at, const rune *text, int length);
void document_insert_at(Document *self, int line, int index, const rune *text, int length);
/*
 * Deletes and returns the removed text in `removed` (if not NULL; caller frees with runelist_free). A line left joined with lines
 * below it gets the line ending of the last of them; removing whole lines at the end leaves the line above with its own.
 */
void document_delete(Document *self, TextPosition start, TextPosition end, RuneList *removed);
void document_delete_range(Document *self, int start_line, int start_index, int end_line, int end_index, RuneList *removed);
/*
 * Removes the spaces and tabs at the end of every line, with undo (one step with the rest of the current command). Returns the
 * number of lines changed.
 */
int document_strip_trailing_whitespace(Document *self);
/*
 * Removes the empty lines at the end, with undo (as above). The last line that is left ends with a line ending if it did before.
 * Returns the number of lines removed.
 */
int document_strip_empty_last_lines(Document *self);
/* The text between two positions, lines joined with '\n'. */
void document_text_between(const Document *self, TextPosition start, TextPosition end, RuneList *text);
/* Whether the next undo or redo changes the text, not only the cursor or the mark. */
bool document_undo_changes_text(const Document *self);
bool document_redo_changes_text(const Document *self);
/* Undo and redo one step, and the mark with it; the caller moves the cursor. They return false if there is no step left. */
bool document_undo(Document *self, CursorPosition *cursor_before);
bool document_redo(Document *self, CursorPosition *cursor_after);

/* ---- editing helpers ---- */
/* Tabs (if the document uses them) and spaces that fill fromColumn..toColumn. */
void document_whitespace_between(const Document *self, int from_column, int to_column, RuneList *whitespace);
void document_pad_to(Document *self, int line, int column);
void document_expand_tab(Document *self, int line, int index);
/* Makes a column insertable (padding virtual space, splitting a tab); returns the index to insert at. */
int document_prepare_insert(Document *self, int line, int column);
void document_split_tab_at(Document *self, int line, int column);

/* ---- files ---- */
/* Whether the document's file is still as Blite last read or wrote it. */
typedef enum DocumentFileState
{
    DOCUMENT_FILE_SAME,
    DOCUMENT_FILE_CHANGED, /* Also: a file that was missing is there now. */
    DOCUMENT_FILE_MISSING, /* It has been deleted or renamed. */
} DocumentFileState;

/* The lines that a reload replaced: the old lines first_line..old_end_line - 1 are now first_line..new_end_line - 1. */
typedef struct DocumentReload
{
    int first_line;
    int old_end_line;
    int new_end_line;
} DocumentReload;

/* Loads a file (a missing file makes a new document). Returns 0, or -1 with *error set (static text). */
int document_load(Document *self, const char *file_name, const char **error);
/*
 * Replaces the text of a document without a file with text as a file holds it (UTF-8, else Latin-1, with its own line endings), as
 * loading does: not undoable, and not modified. Its undo history and its mark are forgotten; read-only does not stop it.
 */
void document_set_text(Document *self, const char *data, size_t length);
/* Looks at the file on disk (reading it only if its time or size differs); a document without a file is always the same. */
DocumentFileState document_file_state(Document *self);
/* True the first time it is called for a change of the file, so that the user is told only once. */
bool document_is_new_change(Document *self);
/* Takes the file on disk as known, without reading it into the document: its state is "same" until it changes again. */
void document_accept_file(Document *self);
/*
 * Reads the document's file again and makes the text the same as the file's, as one change that undo takes back; the document is
 * then not modified. Returns 0 with the replaced lines in *reload, or -1 with *error set (static text) and nothing changed.
 */
int document_reload(Document *self, DocumentReload *reload, const char **error);
/* Encodes the given lines as the file would be written. */
/*
 * Appends `lines` to `output` in the document's encoding, each with its line ending from `endings` (the document's own for all if
 * NULL). Returns false, with `output` incomplete, if the document is Latin-1 and a line holds a character that Latin-1 can't hold
 * (document_first_line_beyond_latin1).
 */
bool document_encode(const Document *self, const RuneList *lines, int line_count, const LineEnding *endings,
                     bool final_line_ending, StringBuilder *output);
/* Encodes the whole document as saving writes it; false as for document_encode. */
bool document_encode_for_saving(const Document *self, StringBuilder *output);
/*
 * Encodes the whole document for a recovery file, which must never lose a character: as saving writes it, but in UTF-8 if the
 * document is Latin-1 and Latin-1 can't hold its text. document_restore_text takes the encoding from the bytes.
 */
void document_encode_for_recovery(const Document *self, StringBuilder *output);
/* For a Latin-1 document: the index of the first line holding a character Latin-1 can't hold, or -1. Always -1 for UTF-8. */
int document_first_line_beyond_latin1(const Document *self);
/* Makes a Latin-1 document UTF-8 (without a byte order mark), so that saving can write every character. The text stays. */
void document_convert_to_utf8(Document *self);
/*
 * Makes the text the same as `data`, which holds a file's bytes (as document_encode_for_saving gives them), taking its encoding
 * and line endings too; for recovered text. One change that undo takes back, and the document is modified (unless nothing
 * changed). What is known about the file on disk stays as it was.
 */
void document_restore_text(Document *self, const char *data, size_t length);
/* Saves; returns 0 or -1 with a message in *error (malloc'd, caller frees). */
int document_save(Document *self, bool create_backup, char **error);

#endif
