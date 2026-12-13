#ifndef BLITE_WINDOW_PAINTER_H
#define BLITE_WINDOW_PAINTER_H

#include "core/editor.h"

/*
 * Draws one window: its title line (double line when current), the text
 * with syntax colors, the marked block and the search highlight, tabs
 * expanded and control characters shown as letters.
 */
void window_painter_paint(Editor *editor, EditorWindow *window, int is_current);

#endif
