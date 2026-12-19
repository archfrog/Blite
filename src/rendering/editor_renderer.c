#include "editor_renderer.h"

#include <stdlib.h>

#include "color_attributes.h"
#include "foundation/memory.h"
#include "tiling/separator.h"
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

int editor_renderer_title_rows(const EditorRenderer *self)
{
    return self->editor->settings->show_borders ? 1 : 0;
}

int editor_renderer_text_rows(const EditorRenderer *self, const EditorWindow *window)
{
    int rows = window->height - editor_renderer_title_rows(self);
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
                      window->y + editor_renderer_title_rows(self) + window->cursor_line - window->top_line);
    screen_set_cursor_visible(editor->screen, 1);
    screen_set_overstrike_cursor(editor->screen, !editor->insert_mode);
}

static void free_separator(void *separator)
{
    free(separator);
}

void editor_renderer_draw_all(EditorRenderer *self)
{
    Editor *editor = self->editor;
    editor_renderer_update_layout(self);
    screen_clear(editor->screen, COLOR_TEXT);
    WindowManager *windows = editor->windows;
    if (windows->is_zoomed)
    {
        window_painter_paint(editor, windows->current, 1);
    }
    else
    {
        PointerList list;
        ptrlist_init(&list);
        window_manager_list_windows(windows, &list);
        for (int i = 0; i < list.length; i++)
        {
            EditorWindow *window = list.data[i];
            window_painter_paint(editor, window, window == windows->current);
        }
        ptrlist_free(&list);
        PointerList separators;
        ptrlist_init(&separators);
        window_manager_separators(windows, &separators);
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
    status_bar_draw(&editor->status, editor->screen, editor_current_window(editor), editor->insert_mode,
                    &editor->input.recorder);
}

void editor_renderer_update_layout(EditorRenderer *self)
{
    Editor *editor = self->editor;
    TerminalSize size = terminal_get_size(editor->terminal);
    screen_resize(editor->screen, size.width, size.height);
    window_manager_layout(editor->windows, size.width, size.height - 1);
}
