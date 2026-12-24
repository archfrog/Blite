#include "editor_window.h"

#include <stdlib.h>

#include "characters/character_class.h"
#include "foundation/memory.h"

EditorWindow *editor_window_new(Document *document)
{
    EditorWindow *self = mem_zalloc(sizeof(EditorWindow));
    self->document = document;
    return self;
}

void editor_window_free(EditorWindow *self)
{
    free(self);
}

const RuneList *editor_window_current_line(const EditorWindow *self)
{
    return document_line(self->document, self->cursor_line);
}

int editor_window_cursor_index(const EditorWindow *self)
{
    return document_index_at(self->document, self->cursor_line, self->cursor_column);
}

CursorPosition editor_window_cursor(const EditorWindow *self)
{
    return cursor_position(self->cursor_line, self->cursor_column);
}

bool editor_window_is_below_end(const EditorWindow *self)
{
    return self->cursor_line >= document_line_count(self->document);
}

TextPosition editor_window_cursor_in_text(const EditorWindow *self)
{
    if (editor_window_is_below_end(self))
    {
        int last = document_line_count(self->document) - 1;
        return text_position(last, document_line(self->document, last)->length);
    }
    return text_position(self->cursor_line, editor_window_cursor_index(self));
}

bool editor_window_cursor_in_virtual_space(const EditorWindow *self)
{
    if (editor_window_is_below_end(self))
    {
        return true;
    }
    ColumnLocation location = document_locate(self->document, self->cursor_line, self->cursor_column);
    const RuneList *line = document_line(self->document, self->cursor_line);
    if (location.index >= line->length)
    {
        return location.offset > 0; /* The end of the line itself, where Enter splits it, is not virtual. */
    }
    return location.offset > 0 && line->data[location.index] == '\t'; /* In a wide character's second cell it is not. */
}

int editor_window_text_rows(const EditorWindow *self)
{
    int rows = self->height - EDITOR_WINDOW_TITLE_ROWS;
    return rows < 1 ? 1 : rows;
}

int editor_window_last_cursor_line(const EditorWindow *self)
{
    return document_line_count(self->document) - 1 + editor_window_text_rows(self) - 1;
}

bool editor_window_contains(const EditorWindow *self, int x, int y)
{
    return x >= self->x && x < self->x + self->width && y >= self->y && y < self->y + self->height;
}

void editor_window_move_to(EditorWindow *self, TextPosition position)
{
    self->cursor_line = clamp(position.line, 0, editor_window_last_cursor_line(self));
    self->cursor_column = document_column_of(self->document, self->cursor_line, position.index);
}

void editor_window_move_to_index(EditorWindow *self, int line, int index)
{
    editor_window_move_to(self, text_position(line, index));
}

void editor_window_move_cursor(EditorWindow *self, CursorPosition position)
{
    self->cursor_line = position.line;
    self->cursor_column = position.column;
}

void editor_window_clamp_to_document(EditorWindow *self)
{
    if (self->cursor_line > editor_window_last_cursor_line(self))
    {
        self->cursor_line = editor_window_last_cursor_line(self);
    }
    if (self->cursor_line < 0)
    {
        self->cursor_line = 0;
    }
    if (self->cursor_column < 0)
    {
        self->cursor_column = 0;
    }
    if (self->top_line < 0)
    {
        self->top_line = 0;
    }
}

void editor_window_scroll_to_cursor(EditorWindow *self, int text_rows)
{
    editor_window_clamp_to_document(self);
    if (self->cursor_line < self->top_line)
    {
        if (self->top_line - self->cursor_line > text_rows)
        {
            self->top_line = self->cursor_line - text_rows / 2;
        }
        else
        {
            self->top_line = self->cursor_line;
        }
    }
    else if (self->cursor_line >= self->top_line + text_rows)
    {
        if (self->cursor_line - (self->top_line + text_rows) >= text_rows)
        {
            self->top_line = self->cursor_line - text_rows / 2;
        }
        else
        {
            self->top_line = self->cursor_line - text_rows + 1;
        }
    }
    int last_line = document_line_count(self->document) - 1;
    if (self->top_line > last_line)
    {
        self->top_line = last_line; /* The last line stays in the window; the cursor is at most text_rows - 1 below it. */
    }
    if (self->top_line < 0)
    {
        self->top_line = 0;
    }
    if (self->cursor_column < self->left_column)
    {
        self->left_column = self->cursor_column;
    }
    else if (self->cursor_column >= self->left_column + self->width)
    {
        self->left_column = self->cursor_column - self->width + 1;
    }
}

void editor_window_remember_position(EditorWindow *self)
{
    document_set_saved_cursor(self->document, editor_window_cursor(self));
    document_set_saved_top_line(self->document, self->top_line);
}

void editor_window_show(EditorWindow *self, Document *document)
{
    editor_window_remember_position(self);
    self->document = document;
    editor_window_restore_position(self);
}

void editor_window_restore_position(EditorWindow *self)
{
    CursorPosition saved = document_saved_cursor(self->document);
    self->cursor_line = saved.line;
    self->cursor_column = saved.column;
    self->top_line = document_saved_top_line(self->document);
    self->left_column = 0;
    editor_window_clamp_to_document(self);
}
