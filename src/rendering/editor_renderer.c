#include "editor_renderer.h"

#include <stdbool.h>
#include <stdlib.h>

#include "color_attributes.h"
#include "foundation/memory.h"
#include "highlighting/syntax_highlighter.h"
#include "tiling/separator.h"
#include "window_borders.h"
#include "window_painter.h"

EditorRenderer *editor_renderer_new(Editor *editor)
{
    EditorRenderer *self = mem_zalloc(sizeof(EditorRenderer));
    self->editor = editor;
    return self;
}

void editor_renderer_free(EditorRenderer *self)
{
    free(self);
}

int editor_renderer_text_rows(const EditorRenderer *self, const EditorWindow *window)
{
    (void)self;
    int rows = window->height - EDITOR_WINDOW_TITLE_ROWS;
    return rows < 1 ? 1 : rows;
}

void editor_renderer_render(EditorRenderer *self)
{
    editor_renderer_prepare_frame(self);
    screen_flush(self->editor->screen, self->editor->terminal);
}

void editor_renderer_prepare_frame(EditorRenderer *self)
{
    Editor *editor = self->editor;
    editor_renderer_draw_all(self);
    EditorWindow *window = editor_current_window(editor);
    screen_set_cursor(editor->screen, window->x + window->cursor_column - window->left_column,
                      window->y + EDITOR_WINDOW_TITLE_ROWS + window->cursor_line - window->top_line);
    screen_set_cursor_visible(editor->screen, 1);
    CursorShape shape;
    shape.overstrike = !editor->insert_mode;
    shape.in_virtual_space = editor_window_cursor_in_virtual_space(window);
    screen_set_cursor_shape(editor->screen, shape);
}

static void free_separator(void *separator)
{
    free(separator);
}

/* True if the windows have borders on all sides: if turned on, and the terminal is not too small for them. */
static bool has_borders(const EditorRenderer *self, TerminalSize size)
{
    return self->editor->settings->show_borders && size.width >= MINIMUM_WINDOW_WIDTH + 2 &&
           size.height >= MINIMUM_WINDOW_HEIGHT + 2; /* the bottom border and the status line */
}

/* Without borders, side-by-side windows still have a line between them. */
static void draw_separators(EditorRenderer *self)
{
    Editor *editor = self->editor;
    PointerList separators;
    ptrlist_init(&separators);
    window_manager_separators(editor->windows, &separators);
    for (int i = 0; i < separators.length; i++)
    {
        Separator *separator = separators.data[i];
        for (int k = 0; k < separator->height; k++)
        {
            screen_set(editor->screen, separator->x, separator->y + k, 0x2502, COLOR_SEPARATOR); /* │ */
        }
    }
    ptrlist_clear_with(&separators, free_separator);
    ptrlist_free(&separators);
}

void editor_renderer_draw_all(EditorRenderer *self)
{
    Editor *editor = self->editor;
    editor_renderer_update_layout(self);
    screen_clear(editor->screen, COLOR_TEXT);
    WindowManager *windows = editor->windows;
    PointerList shown;
    ptrlist_init(&shown);
    if (windows->is_zoomed)
    {
        ptrlist_add(&shown, windows->current);
    }
    else
    {
        window_manager_list_windows(windows, &shown);
    }
    for (int i = 0; i < shown.length; i++)
    {
        window_painter_paint_text(editor, shown.data[i], shown.data[i] == windows->current);
    }
    if (has_borders(self, terminal_get_size(editor->terminal)))
    {
        window_borders_draw(editor->screen, &shown, windows->current);
    }
    else
    {
        for (int i = 0; i < shown.length; i++)
        {
            window_painter_paint_title_line(editor, shown.data[i], shown.data[i] == windows->current);
        }
        if (!windows->is_zoomed)
        {
            draw_separators(self);
        }
    }
    for (int i = 0; i < shown.length; i++)
    {
        window_painter_paint_title(editor, shown.data[i], shown.data[i] == windows->current);
    }
    ptrlist_free(&shown);
    EditorWindow *current = windows->current;
    status_bar_draw(&editor->status, editor->screen, current, syntax_highlighter_name_for(editor->highlighter, current->document),
                    editor->insert_mode, &editor->input.recorder);
}

void editor_renderer_update_layout(EditorRenderer *self)
{
    Editor *editor = self->editor;
    TerminalSize size = terminal_get_size(editor->terminal);
    screen_resize(editor->screen, size.width, size.height);
    if (has_borders(self, size))
    {
        window_manager_layout(editor->windows, 1, 0, size.width - 2, size.height - 2);
    }
    else
    {
        window_manager_layout(editor->windows, 0, 0, size.width, size.height - 1);
    }
}
