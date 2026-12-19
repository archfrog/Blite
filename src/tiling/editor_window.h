#ifndef BLITE_EDITOR_WINDOW_H
#define BLITE_EDITOR_WINDOW_H

#include "documents/cursor_position.h"
#include "documents/document.h"
#include "documents/text_position.h"

struct TileNode;

/* The rows of a window above its text: the title line. */
#define EDITOR_WINDOW_TITLE_ROWS 1

/*
 * A window on the screen showing a document, with its own cursor and
 * scroll position. The first row is the title line; the text is below it.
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
const IntList *editor_window_current_line(const EditorWindow *self);
int editor_window_cursor_index(const EditorWindow *self);
CursorPosition editor_window_cursor(const EditorWindow *self);
int editor_window_contains(const EditorWindow *self, int x, int y);
void editor_window_move_to(EditorWindow *self, TextPosition position);
void editor_window_move_to_index(EditorWindow *self, int line, int index);
void editor_window_move_cursor(EditorWindow *self, CursorPosition position);
void editor_window_clamp_to_document(EditorWindow *self);
void editor_window_scroll_to_cursor(EditorWindow *self, int text_rows);
/* Stores the cursor in the document, for when it is shown again. */
void editor_window_remember_position(EditorWindow *self);
/* Shows another document (remembering the position in this one). */
void editor_window_show(EditorWindow *self, Document *document);
void editor_window_restore_position(EditorWindow *self);

#endif
