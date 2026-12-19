#ifndef BLITE_DOCUMENT_H
#define BLITE_DOCUMENT_H

#include "characters/display_width.h"
#include "cursor_position.h"
#include "document_host.h"
#include "foundation/int_list.h"
#include "foundation/string_builder.h"
#include "highlighting/highlight_state.h"
#include "line_ending.h"
#include "mark.h"
#include "text_position.h"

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

Document *document_new(DocumentHost *host, int tab_width, int use_tabs);
void document_free(Document *document);

int document_line_count(const Document *document);
const IntList *document_line(const Document *document, int index);
/* All lines (count = document_line_count). */
const IntList *document_lines(const Document *document);

const char *document_file_name(const Document *document);
const char *document_full_path(const Document *document);
/* The file name, or "[No file]". */
const char *document_display_name(const Document *document);
void document_rename(Document *document, const char *file_name);

LineEnding document_line_ending(const Document *document);
void document_set_line_ending(Document *document, LineEnding line_ending);
DocumentAccess document_access(const Document *document);
void document_set_access(Document *document, DocumentAccess access);
int document_is_read_only(const Document *document);
int document_is_latin1(const Document *document);
int document_has_byte_order_mark(const Document *document);
int document_is_new(const Document *document);
int document_tab_width(const Document *document);
void document_set_tab_width(Document *document, int tab_width);
int document_use_tabs(const Document *document);
void document_set_use_tabs(Document *document, int use_tabs);
int document_is_modified(const Document *document);
void document_mark_modified(Document *document);
/* Increases with every change. */
int document_version(const Document *document);
/* A number that identifies the document for as long as the program runs. */
int document_id(const Document *document);

/* The block mark, or NULL if no block is marked. */
Mark *document_mark(Document *document);
void document_set_mark(Document *document, MarkKind kind, int line, int column);
void document_clear_mark(Document *document);

CursorPosition document_saved_cursor(const Document *document);
void document_set_saved_cursor(Document *document, CursorPosition cursor);
int document_saved_top_line(const Document *document);
void document_set_saved_top_line(Document *document, int line);
int document_backup_done(const Document *document);
void document_set_backup_done(Document *document, int done);
HighlightState *document_highlight(Document *document);

/* ---- columns ---- */
int document_line_width(const Document *document, int line);
int document_column_of(const Document *document, int line, int index);
ColumnLocation document_locate(const Document *document, int line, int column);
int document_index_at(const Document *document, int line, int column);

/* ---- changes (recorded for undo) ---- */
void document_insert(Document *document, TextPosition at, const int *text, int length);
void document_insert_at(Document *document, int line, int index, const int *text, int length);
/* Deletes and returns the removed text in `removed` (if not NULL; caller frees with intlist_free). */
void document_delete(Document *document, TextPosition start, TextPosition end, IntList *removed);
void document_delete_range(Document *document, int start_line, int start_index, int end_line, int end_index, IntList *removed);
/*
 * Removes the spaces and tabs at the end of every line, with undo (one step with the rest of the current command). Returns the
 * number of lines changed.
 */
int document_strip_trailing_whitespace(Document *document);
/* The text between two positions, lines joined with '\n'. */
void document_text_between(const Document *document, TextPosition start, TextPosition end, IntList *text);
int document_undo(Document *document, CursorPosition *cursor_before);
int document_redo(Document *document, TextPosition *position_after);

/* ---- editing helpers ---- */
/* Tabs (if the document uses them) and spaces that fill fromColumn..toColumn. */
void document_whitespace_between(const Document *document, int from_column, int to_column, IntList *whitespace);
void document_pad_to(Document *document, int line, int column);
void document_expand_tab(Document *document, int line, int index);
/* Makes a column insertable (padding virtual space, splitting a tab); returns the index to insert at. */
int document_prepare_insert(Document *document, int line, int column);
void document_split_tab_at(Document *document, int line, int column);

/* ---- files ---- */
/* Loads a file (a missing file makes a new document). Returns 0, or -1 with *error set (static text). */
int document_load(Document *document, const char *file_name, const char **error);
/* Encodes the given lines as the file would be written. */
void document_encode(const Document *document, const IntList *lines, int line_count, int final_line_ending, StringBuilder *output);
/* Saves; returns 0 or -1 with a message in *error (malloc'd, caller frees). */
int document_save(Document *document, int create_backup, char **error);

#endif
