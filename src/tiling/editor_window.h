#ifndef BLITE_EDITOR_WINDOW_H
#define BLITE_EDITOR_WINDOW_H

#include <stdbool.h>

#include "documents/cursor_position.h"
#include "documents/document.h"
#include "documents/text_position.h"

struct TileNode;

/* The rows of a window above its text: the title line. */
#define EDITOR_WINDOW_TITLE_ROWS 1

/*
 * A window on the screen showing a document, with its own cursor and
 * scroll position. The first row is the title line; the text is below it.
 * The cursor can be on a line below the end of the document (see editor_window_last_cursor_line).
 */
typedef struct EditorWindow
{
    Document *document;
    int cursor_line;
    int cursor_column;
    int top_line;
    int left_column;
    struct TileNode *node;
    int x;
    int y;
    int width;
    int height;
} EditorWindow;

EditorWindow *editor_window_new(Document *document);
void editor_window_free(EditorWindow *self);
const RuneList *editor_window_current_line(const EditorWindow *self);
int editor_window_cursor_index(const EditorWindow *self);
CursorPosition editor_window_cursor(const EditorWindow *self);
/* Whether the cursor is on a line below the end of the document. */
bool editor_window_is_below_end(const EditorWindow *self);
/* The cursor's place in the text: the end of the last line when the cursor is below the end. */
TextPosition editor_window_cursor_in_text(const EditorWindow *self);
/* True if the cursor is in virtual space: past the end of its line, inside a tab, or below the end of the document. */
bool editor_window_cursor_in_virtual_space(const EditorWindow *self);
/* The number of rows of text the window shows, below its title: at least one. */
int editor_window_text_rows(const EditorWindow *self);
/*
 * The last line the cursor can go to. As in BRIEF, the lines below the end of the document are empty lines that only the cursor
 * uses, until text is inserted there (see document_line); the cursor can go a window's height less one below the last line, so
 * that the last line can still be on the window's top row. (BRIEF used the screen's height, also in a smaller window.)
 */
int editor_window_last_cursor_line(const EditorWindow *self);
bool editor_window_contains(const EditorWindow *self, int x, int y);
/* Moves the cursor to a place in the text, or below the end: a line below it is empty, so the index there is 0. */
void editor_window_move_to(EditorWindow *self, TextPosition position);
void editor_window_move_to_index(EditorWindow *self, int line, int index);
void editor_window_move_cursor(EditorWindow *self, CursorPosition position);
/* Keeps the cursor where it can be after a change: not before the start, and not further below the end than allowed. */
void editor_window_clamp_to_document(EditorWindow *self);
/*
 * Scrolls the window so that the cursor is in it, and never further down than the document's last line on its top row; first
 * brings the cursor back to editor_window_last_cursor_line if it is beyond it (after the window got smaller, or lines were
 * removed).
 */
void editor_window_scroll_to_cursor(EditorWindow *self, int text_rows);
/* Stores the cursor in the document, for when it is shown again. */
void editor_window_remember_position(EditorWindow *self);
/* Shows another document (remembering the position in this one). */
void editor_window_show(EditorWindow *self, Document *document);
void editor_window_restore_position(EditorWindow *self);

#endif
