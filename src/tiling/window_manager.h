#ifndef BLITE_WINDOW_MANAGER_H
#define BLITE_WINDOW_MANAGER_H

#include <stdbool.h>

#include "direction.h"
#include "editor_window.h"
#include "foundation/pointer_list.h"
#include "tile_node.h"

/* The tiled windows: the layout tree, the current window and zoom. Owns the windows. */
typedef struct WindowManager
{
    TileNode *root;
    EditorWindow *current;
    bool is_zoomed;
} WindowManager;

WindowManager *window_manager_new(EditorWindow *first_window);
/*
 * A window manager for a whole layout tree (taking ownership of it and its windows); `current` must be one of its windows.
 * Zooming is ignored when there is only one window.
 */
WindowManager *window_manager_new_from_tree(TileNode *root, EditorWindow *current, bool is_zoomed);
void window_manager_free(WindowManager *self);
bool window_manager_has_single_window(const WindowManager *self);
/* Fills `windows` (EditorWindow*) in screen order. */
void window_manager_list_windows(const WindowManager *self, PointerList *windows);
/* Fills `separators` with malloc'd Separator* (free them). */
void window_manager_separators(const WindowManager *self, PointerList *separators);
/* Lays out the windows (the current one alone when zoomed) in an area of the screen. */
void window_manager_layout(WindowManager *self, int x, int y, int width, int height);
EditorWindow *window_manager_window_at(const WindowManager *self, int x, int y);
EditorWindow *window_manager_neighbor(const WindowManager *self, const EditorWindow *window, Direction direction);
/* The split whose border is on the given edge of the window, or NULL. */
TileNode *window_manager_split_at_edge(const WindowManager *self, const EditorWindow *window, Direction edge);
bool window_manager_can_split(const WindowManager *self, Direction side);
void window_manager_split_current(WindowManager *self, Direction side);
/* Removes and frees a window (not the last one). */
void window_manager_remove(WindowManager *self, EditorWindow *window);
void window_manager_replace_document(WindowManager *self, Document *document, Document *replacement);

#endif
