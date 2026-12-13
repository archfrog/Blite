#include "editor_window.h"

#include <stdlib.h>

#include "characters/character_class.h"
#include "foundation/memory.h"

EditorWindow *editor_window_new(Document *document)
{
    EditorWindow *window = mem_zalloc(sizeof(EditorWindow));
    window->document = document;
    return window;
}

void editor_window_free(EditorWindow *window)
{
    free(window);
}

const IntList *editor_window_current_line(const EditorWindow *window)
{
    return document_line(window->document, window->cursor_line);
}

int editor_window_cursor_index(const EditorWindow *window)
{
    return document_index_at(window->document, window->cursor_line, window->cursor_column);
}

CursorPosition editor_window_cursor(const EditorWindow *window)
{
    return cursor_position(window->cursor_line, window->cursor_column);
}

int editor_window_contains(const EditorWindow *window, int x, int y)
{
    return x >= window->x && x < window->x + window->width && y >= window->y && y < window->y + window->height;
}

void editor_window_move_to(EditorWindow *window, TextPosition position)
{
    window->cursor_line = clamp(position.line, 0, document_line_count(window->document) - 1);
    window->cursor_column = document_column_of(window->document, window->cursor_line, position.index);
}

void editor_window_move_to_index(EditorWindow *window, int line, int index)
{
    editor_window_move_to(window, text_position(line, index));
}

void editor_window_move_cursor(EditorWindow *window, CursorPosition position)
{
    window->cursor_line = position.line;
    window->cursor_column = position.column;
}

void editor_window_clamp_to_document(EditorWindow *window)
{
    if (window->cursor_line >= document_line_count(window->document))
    {
        window->cursor_line = document_line_count(window->document) - 1;
    }
    if (window->cursor_line < 0)
    {
        window->cursor_line = 0;
    }
    if (window->cursor_column < 0)
    {
        window->cursor_column = 0;
    }
    if (window->top_line < 0)
    {
        window->top_line = 0;
    }
}

void editor_window_scroll_to_cursor(EditorWindow *window, int text_rows)
{
    if (window->cursor_line < window->top_line)
    {
        if (window->top_line - window->cursor_line > text_rows)
        {
            window->top_line = window->cursor_line - text_rows / 2;
        }
        else
        {
            window->top_line = window->cursor_line;
        }
    }
    else if (window->cursor_line >= window->top_line + text_rows)
    {
        if (window->cursor_line - (window->top_line + text_rows) >= text_rows)
        {
            window->top_line = window->cursor_line - text_rows / 2;
        }
        else
        {
            window->top_line = window->cursor_line - text_rows + 1;
        }
    }
    if (window->top_line < 0)
    {
        window->top_line = 0;
    }
    if (window->cursor_column < window->left_column)
    {
        window->left_column = window->cursor_column;
    }
    else if (window->cursor_column >= window->left_column + window->width)
    {
        window->left_column = window->cursor_column - window->width + 1;
    }
}

void editor_window_remember_position(EditorWindow *window)
{
    document_set_saved_cursor(window->document, editor_window_cursor(window));
    document_set_saved_top_line(window->document, window->top_line);
}

void editor_window_show(EditorWindow *window, Document *document)
{
    editor_window_remember_position(window);
    window->document = document;
    editor_window_restore_position(window);
}

void editor_window_restore_position(EditorWindow *window)
{
    CursorPosition saved = document_saved_cursor(window->document);
    window->cursor_line = saved.line;
    window->cursor_column = saved.column;
    window->top_line = document_saved_top_line(window->document);
    window->left_column = 0;
    editor_window_clamp_to_document(window);
}
