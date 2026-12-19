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
/* 1 if windows have a title line (Alt+F1 toggles borders), else 0. */
int editor_renderer_title_rows(const EditorRenderer *self);
int editor_renderer_text_rows(const EditorRenderer *self, const EditorWindow *window);
void editor_renderer_render(EditorRenderer *self);
void editor_renderer_prepare_frame(EditorRenderer *self);
void editor_renderer_draw_all(EditorRenderer *self);
void editor_renderer_update_layout(EditorRenderer *self);

#endif
