#ifndef BLITE_EDITOR_RENDERER_H
#define BLITE_EDITOR_RENDERER_H

#include "core/editor.h"

/* Draws the whole editor: windows, separators and the status line, then places the cursor. */
typedef struct EditorRenderer
{
    Editor *editor;
} EditorRenderer;

EditorRenderer *editor_renderer_new(Editor *editor);
void editor_renderer_free(EditorRenderer *self);
int editor_renderer_text_rows(const EditorRenderer *self, const EditorWindow *window);
void editor_renderer_render(EditorRenderer *self);
void editor_renderer_prepare_frame(EditorRenderer *self);
void editor_renderer_draw_all(EditorRenderer *self);
void editor_renderer_update_layout(EditorRenderer *self);
/* True if the windows are drawn with borders on all sides (turned on, and the screen is large enough for them). */
bool editor_renderer_has_borders(const EditorRenderer *self);

#endif
