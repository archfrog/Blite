#ifndef BLITE_EDITOR_RENDERER_H
#define BLITE_EDITOR_RENDERER_H

#include "core/editor.h"

/* Draws the whole editor: windows, separators and the status line, then places the cursor. */
typedef struct EditorRenderer
{
    Editor *editor;
} EditorRenderer;

EditorRenderer *editor_renderer_new(Editor *editor);
void editor_renderer_free(EditorRenderer *renderer);
/* 1 if windows have a title line (Alt+F1 toggles borders), else 0. */
int editor_renderer_title_rows(const EditorRenderer *renderer);
int editor_renderer_text_rows(const EditorRenderer *renderer, const EditorWindow *window);
void editor_renderer_render(EditorRenderer *renderer);
void editor_renderer_prepare_frame(EditorRenderer *renderer);
void editor_renderer_draw_all(EditorRenderer *renderer);
void editor_renderer_update_layout(EditorRenderer *renderer);

#endif
