#ifndef BLITE_WINDOW_MANAGER_H
#define BLITE_WINDOW_MANAGER_H

#include "direction.h"
#include "editor_window.h"
#include "foundation/pointer_list.h"
#include "tile_node.h"

/* The tiled windows: the layout tree, the current window and zoom. Owns the windows. */
typedef struct WindowManager
{
    TileNode *root;
    EditorWindow *current;
    int is_zoomed;
} WindowManager;

WindowManager *window_manager_new(EditorWindow *first_window);
/*
 * A window manager for a whole layout tree (taking ownership of it and its windows); `current` must be one of its windows.
 * Zooming is ignored when there is only one window.
 */
WindowManager *window_manager_new_from_tree(TileNode *root, EditorWindow *current, int is_zoomed);
void window_manager_free(WindowManager *manager);
int window_manager_has_single_window(const WindowManager *manager);
/* Fills `windows` (EditorWindow*) in screen order. */
void window_manager_list_windows(const WindowManager *manager, PointerList *windows);
/* Fills `separators` with malloc'd Separator* (free them). */
void window_manager_separators(const WindowManager *manager, PointerList *separators);
void window_manager_layout(WindowManager *manager, int width, int height);
EditorWindow *window_manager_window_at(const WindowManager *manager, int x, int y);
EditorWindow *window_manager_neighbor(const WindowManager *manager, const EditorWindow *window, Direction direction);
/* The split whose border is on the given edge of the window, or NULL. */
TileNode *window_manager_split_at_edge(const WindowManager *manager, const EditorWindow *window, Direction edge);
int window_manager_can_split(const WindowManager *manager, Direction side);
void window_manager_split_current(WindowManager *manager, Direction side);
/* Removes and frees a window (not the last one). */
void window_manager_remove(WindowManager *manager, EditorWindow *window);
void window_manager_replace_document(WindowManager *manager, Document *document, Document *replacement);

#endif
