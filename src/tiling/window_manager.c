#include "window_manager.h"

#include <stdlib.h>

#include "characters/character_class.h"
#include "foundation/memory.h"

WindowManager *window_manager_new(EditorWindow *first_window)
{
    WindowManager *manager = mem_zalloc(sizeof(WindowManager));
    manager->root = tile_node_new(first_window);
    first_window->node = manager->root;
    manager->current = first_window;
    return manager;
}

WindowManager *window_manager_new_from_tree(TileNode *root, EditorWindow *current, int is_zoomed)
{
    WindowManager *manager = mem_zalloc(sizeof(WindowManager));
    root->parent = NULL;
    tile_node_attach_windows(root);
    manager->root = root;
    manager->current = current;
    manager->is_zoomed = is_zoomed && !tile_node_is_leaf(root);
    return manager;
}

void window_manager_free(WindowManager *manager)
{
    if (manager == NULL)
    {
        return;
    }
    PointerList windows;
    ptrlist_init(&windows);
    window_manager_list_windows(manager, &windows);
    for (int i = 0; i < windows.length; i++)
    {
        editor_window_free(windows.data[i]);
    }
    ptrlist_free(&windows);
    tile_node_free(manager->root);
    free(manager);
}

int window_manager_has_single_window(const WindowManager *manager)
{
    return tile_node_is_leaf(manager->root);
}

void window_manager_list_windows(const WindowManager *manager, PointerList *windows)
{
    tile_node_collect_windows(manager->root, windows);
}

void window_manager_separators(const WindowManager *manager, PointerList *separators)
{
    tile_node_collect_separators(manager->root, separators);
}

void window_manager_layout(WindowManager *manager, int width, int height)
{
    if (manager->is_zoomed)
    {
        manager->current->x = 0;
        manager->current->y = 0;
        manager->current->width = width;
        manager->current->height = height;
    }
    else
    {
        tile_node_layout(manager->root, 0, 0, width, height);
    }
}

EditorWindow *window_manager_window_at(const WindowManager *manager, int x, int y)
{
    EditorWindow *found = NULL;
    PointerList windows;
    ptrlist_init(&windows);
    window_manager_list_windows(manager, &windows);
    for (int i = 0; i < windows.length; i++)
    {
        EditorWindow *window = windows.data[i];
        if (editor_window_contains(window, x, y))
        {
            found = window;
        }
    }
    ptrlist_free(&windows);
    return found;
}

EditorWindow *window_manager_neighbor(const WindowManager *manager, const EditorWindow *window, Direction direction)
{
    int cursor_x = clamp(window->x + window->cursor_column - window->left_column, window->x, window->x + window->width - 1);
    int cursor_y = clamp(window->y + 1 + window->cursor_line - window->top_line, window->y, window->y + window->height - 1);
    switch (direction)
    {
        case DIRECTION_UP:
            return window_manager_window_at(manager, cursor_x, window->y - 1);
        case DIRECTION_DOWN:
            return window_manager_window_at(manager, cursor_x, window->y + window->height);
        case DIRECTION_LEFT:
            return window_manager_window_at(manager, window->x - 2, cursor_y);
        default:
            return window_manager_window_at(manager, window->x + window->width + 1, cursor_y);
    }
}

TileNode *window_manager_split_at_edge(const WindowManager *manager, const EditorWindow *window, Direction edge)
{
    (void)manager;
    TileNode *child = window->node;
    TileNode *parent = child->parent;
    while (parent != NULL)
    {
        int child_is_first = parent->first == child;
        switch (edge)
        {
            case DIRECTION_UP:
                if (!parent->side_by_side && !child_is_first)
                {
                    return parent;
                }
                break;
            case DIRECTION_DOWN:
                if (!parent->side_by_side && child_is_first)
                {
                    return parent;
                }
                break;
            case DIRECTION_LEFT:
                if (parent->side_by_side && !child_is_first)
                {
                    return parent;
                }
                break;
            case DIRECTION_RIGHT:
                if (parent->side_by_side && child_is_first)
                {
                    return parent;
                }
                break;
        }
        child = parent;
        parent = parent->parent;
    }
    return NULL;
}

int window_manager_can_split(const WindowManager *manager, Direction side)
{
    if (side == DIRECTION_LEFT || side == DIRECTION_RIGHT)
    {
        return manager->current->width >= 2 * MINIMUM_WINDOW_WIDTH + 1;
    }
    return manager->current->height >= 2 * MINIMUM_WINDOW_HEIGHT;
}

void window_manager_split_current(WindowManager *manager, Direction side)
{
    EditorWindow *old = manager->current;
    EditorWindow *created = editor_window_new(old->document);
    created->cursor_line = old->cursor_line;
    created->cursor_column = old->cursor_column;
    created->top_line = old->top_line;
    created->left_column = old->left_column;
    tile_node_split(old->node, created, side);
    manager->current = created;
}

void window_manager_remove(WindowManager *manager, EditorWindow *window)
{
    TileNode *leaf = window->node;
    TileNode *parent = leaf->parent;
    if (parent == NULL)
    {
        return;
    }
    editor_window_remember_position(window);
    TileNode *sibling = tile_node_sibling(leaf);
    TileNode *grandparent = parent->parent;
    if (grandparent == NULL)
    {
        sibling->parent = NULL;
        manager->root = sibling;
    }
    else
    {
        tile_node_replace_child(grandparent, parent, sibling);
    }
    parent->first = NULL;
    parent->second = NULL;
    tile_node_free(parent);
    tile_node_free(leaf);
    if (manager->current == window)
    {
        manager->current = NULL;
    }
    editor_window_free(window);
}

void window_manager_replace_document(WindowManager *manager, Document *document, Document *replacement)
{
    PointerList windows;
    ptrlist_init(&windows);
    window_manager_list_windows(manager, &windows);
    for (int i = 0; i < windows.length; i++)
    {
        EditorWindow *window = windows.data[i];
        if (window->document == document)
        {
            editor_window_show(window, replacement);
        }
    }
    ptrlist_free(&windows);
}
