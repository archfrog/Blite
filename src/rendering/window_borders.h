#ifndef BLITE_WINDOW_BORDERS_H
#define BLITE_WINDOW_BORDERS_H

#include "foundation/pointer_list.h"
#include "screen.h"
#include "tiling/editor_window.h"

/*
 * Draws the borders on all sides of `windows` (EditorWindow*), as BRIEF does. Neighboring windows share the border between them:
 * a window's left and right borders are in the columns next to it, its top border is its title row, and its bottom border is
 * in the row below it. The current window gets a double line all around. The titles are drawn on top of the borders afterwards
 * (window_painter_paint_title).
 */
void window_borders_draw(Screen *screen, const PointerList *windows, const EditorWindow *current);

#endif
