#ifndef BLITE_WINDOW_PAINTER_H
#define BLITE_WINDOW_PAINTER_H

#include <stdbool.h>

#include "core/editor.h"

/*
 * Draws one window's text with syntax colors, the marked block, the search highlight and the ruler, tabs expanded and control
 * characters shown as letters.
 */
void window_painter_paint_text(Editor *editor, EditorWindow *window, bool is_current);
/* Draws the line across the title row (double when current), for windows without borders on all sides (see window_borders.h). */
void window_painter_paint_title_line(Editor *editor, const EditorWindow *window, bool is_current);
/* Writes the title on the title row. */
void window_painter_paint_title(Editor *editor, EditorWindow *window, bool is_current);

#endif
