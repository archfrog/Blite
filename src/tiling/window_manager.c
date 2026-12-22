#include "window_manager.h"

#include <stdlib.h>

#include "characters/character_class.h"
#include "foundation/memory.h"

WindowManager *window_manager_new(EditorWindow *first_window)
{
    WindowManager *self = mem_zalloc(sizeof(WindowManager));
    self->root = tile_node_new(first_window);
    first_window->node = self->root;
    self->current = first_window;
    return self;
}

WindowManager *window_manager_new_from_tree(TileNode *root, EditorWindow *current, bool is_zoomed)
{
    WindowManager *self = mem_zalloc(sizeof(WindowManager));
    root->parent = NULL;
    tile_node_attach_windows(root);
    self->root = root;
    self->current = current;
    self->is_zoomed = is_zoomed && !tile_node_is_leaf(root);
    return self;
}

void window_manager_free(WindowManager *self)
{
    if (self == NULL)
    {
        return;
    }
    PointerList windows;
    ptrlist_init(&windows);
    window_manager_list_windows(self, &windows);
    for (int i = 0; i < windows.length; i++)
    {
        editor_window_free(windows.data[i]);
    }
    ptrlist_free(&windows);
    tile_node_free(self->root);
    free(self);
}

bool window_manager_has_single_window(const WindowManager *self)
{
    return tile_node_is_leaf(self->root);
}

void window_manager_list_windows(const WindowManager *self, PointerList *windows)
{
    tile_node_collect_windows(self->root, windows);
}

void window_manager_separators(const WindowManager *self, PointerList *separators)
{
    tile_node_collect_separators(self->root, separators);
}

void window_manager_layout(WindowManager *self, int x, int y, int width, int height)
{
    if (self->is_zoomed)
    {
        self->current->x = x;
        self->current->y = y;
        self->current->width = width;
        self->current->height = height;
    }
    else
    {
        tile_node_layout(self->root, x, y, width, height);
    }
}

EditorWindow *window_manager_window_at(const WindowManager *self, int x, int y)
{
    EditorWindow *found = NULL;
    PointerList windows;
    ptrlist_init(&windows);
    window_manager_list_windows(self, &windows);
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

EditorWindow *window_manager_neighbor(const WindowManager *self, const EditorWindow *window, Direction direction)
{
    int cursor_x = clamp(window->x + window->cursor_column - window->left_column, window->x, window->x + window->width - 1);
    int cursor_y = clamp(window->y + EDITOR_WINDOW_TITLE_ROWS + window->cursor_line - window->top_line, window->y, window->y + window->height - 1);
    switch (direction)
    {
        case DIRECTION_UP:
            return window_manager_window_at(self, cursor_x, window->y - 1);
        case DIRECTION_DOWN:
            return window_manager_window_at(self, cursor_x, window->y + window->height);
        case DIRECTION_LEFT:
            return window_manager_window_at(self, window->x - 2, cursor_y);
        default:
            return window_manager_window_at(self, window->x + window->width + 1, cursor_y);
    }
}

TileNode *window_manager_split_at_edge(const WindowManager *self, const EditorWindow *window, Direction edge)
{
    (void)self;
    TileNode *child = window->node;
    TileNode *parent = child->parent;
    while (parent != NULL)
    {
        bool child_is_first = parent->first == child;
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

bool window_manager_can_split(const WindowManager *self, Direction side)
{
    if (side == DIRECTION_LEFT || side == DIRECTION_RIGHT)
    {
        return self->current->width >= 2 * MINIMUM_WINDOW_WIDTH + 1;
    }
    return self->current->height >= 2 * MINIMUM_WINDOW_HEIGHT;
}

void window_manager_split_current(WindowManager *self, Direction side)
{
    EditorWindow *old = self->current;
    EditorWindow *created = editor_window_new(old->document);
    created->cursor_line = old->cursor_line;
    created->cursor_column = old->cursor_column;
    created->top_line = old->top_line;
    created->left_column = old->left_column;
    tile_node_split(old->node, created, side);
    self->current = created;
}

void window_manager_remove(WindowManager *self, EditorWindow *window)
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
        self->root = sibling;
    }
    else
    {
        tile_node_replace_child(grandparent, parent, sibling);
    }
    parent->first = NULL;
    parent->second = NULL;
    tile_node_free(parent);
    tile_node_free(leaf);
    if (self->current == window)
    {
        self->current = NULL;
    }
    editor_window_free(window);
}

void window_manager_replace_document(WindowManager *self, Document *document, Document *replacement)
{
    PointerList windows;
    ptrlist_init(&windows);
    window_manager_list_windows(self, &windows);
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
