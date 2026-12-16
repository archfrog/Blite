#include "tile_node.h"

#include <math.h>
#include <stdlib.h>

#include "characters/character_class.h"
#include "foundation/memory.h"
#include "separator.h"

TileNode *tile_node_new(EditorWindow *window)
{
    TileNode *node = mem_zalloc(sizeof(TileNode));
    node->window = window;
    node->ratio = 0.5;
    return node;
}

TileNode *tile_node_new_split(int side_by_side, double ratio, TileNode *first, TileNode *second)
{
    TileNode *node = mem_zalloc(sizeof(TileNode));
    node->side_by_side = side_by_side;
    node->ratio = ratio;
    node->first = first;
    node->second = second;
    first->parent = node;
    second->parent = node;
    return node;
}

void tile_node_free(TileNode *node)
{
    if (node == NULL)
    {
        return;
    }
    tile_node_free(node->first);
    tile_node_free(node->second);
    free(node);
}

int tile_node_is_leaf(const TileNode *node)
{
    return node->window != NULL;
}

static int maximum(int a, int b)
{
    return a > b ? a : b;
}

/* Math.Round with MidpointRounding.AwayFromZero (for non-negative values). */
static int round_away(double value)
{
    return (int)floor(value + 0.5);
}

int tile_node_minimum_width(const TileNode *node)
{
    if (tile_node_is_leaf(node))
    {
        return MINIMUM_WINDOW_WIDTH;
    }
    if (node->side_by_side)
    {
        return tile_node_minimum_width(node->first) + 1 + tile_node_minimum_width(node->second);
    }
    return maximum(tile_node_minimum_width(node->first), tile_node_minimum_width(node->second));
}

int tile_node_minimum_height(const TileNode *node)
{
    if (tile_node_is_leaf(node))
    {
        return MINIMUM_WINDOW_HEIGHT;
    }
    if (!node->side_by_side)
    {
        return tile_node_minimum_height(node->first) + tile_node_minimum_height(node->second);
    }
    return maximum(tile_node_minimum_height(node->first), tile_node_minimum_height(node->second));
}

void tile_node_layout(TileNode *node, int x, int y, int width, int height)
{
    node->x = x;
    node->y = y;
    node->width = width;
    node->height = height;
    if (node->window != NULL)
    {
        node->window->x = x;
        node->window->y = y;
        node->window->width = width;
        node->window->height = height;
        return;
    }
    if (node->side_by_side)
    {
        int available = width - 1;
        int first_width = round_away(node->ratio * available);
        first_width = clamp(first_width, tile_node_minimum_width(node->first), available - tile_node_minimum_width(node->second));
        first_width = clamp(first_width, 1, maximum(1, available - 1));
        tile_node_layout(node->first, x, y, first_width, height);
        tile_node_layout(node->second, x + first_width + 1, y, available - first_width, height);
    }
    else
    {
        int first_height = round_away(node->ratio * height);
        first_height = clamp(first_height, tile_node_minimum_height(node->first), height - tile_node_minimum_height(node->second));
        first_height = clamp(first_height, 1, maximum(1, height - 1));
        tile_node_layout(node->first, x, y, width, first_height);
        tile_node_layout(node->second, x, y + first_height, width, height - first_height);
    }
}

void tile_node_attach_windows(TileNode *node)
{
    if (node->window != NULL)
    {
        node->window->node = node;
        return;
    }
    tile_node_attach_windows(node->first);
    tile_node_attach_windows(node->second);
}

void tile_node_collect_windows(const TileNode *node, PointerList *windows)
{
    if (node->window != NULL)
    {
        ptrlist_add(windows, node->window);
        return;
    }
    tile_node_collect_windows(node->first, windows);
    tile_node_collect_windows(node->second, windows);
}

void tile_node_collect_separators(const TileNode *node, PointerList *separators)
{
    if (tile_node_is_leaf(node))
    {
        return;
    }
    if (node->side_by_side)
    {
        Separator *separator = mem_alloc(sizeof(Separator));
        separator->x = node->first->x + node->first->width;
        separator->y = node->y;
        separator->height = node->height;
        ptrlist_add(separators, separator);
    }
    tile_node_collect_separators(node->first, separators);
    tile_node_collect_separators(node->second, separators);
}

void tile_node_move_border(TileNode *node, int delta)
{
    if (node->side_by_side)
    {
        int available = node->width - 1;
        int first_width = clamp(node->first->width + delta, tile_node_minimum_width(node->first),
                                available - tile_node_minimum_width(node->second));
        if (available > 0)
        {
            node->ratio = (double)first_width / available;
        }
    }
    else
    {
        int first_height = clamp(node->first->height + delta, tile_node_minimum_height(node->first),
                                 node->height - tile_node_minimum_height(node->second));
        if (node->height > 0)
        {
            node->ratio = (double)first_height / node->height;
        }
    }
    tile_node_layout(node, node->x, node->y, node->width, node->height);
}

void tile_node_split(TileNode *node, EditorWindow *new_window, Direction side)
{
    EditorWindow *old_window = node->window;
    TileNode *new_leaf = tile_node_new(new_window);
    TileNode *old_leaf = tile_node_new(old_window);
    new_leaf->parent = node;
    old_leaf->parent = node;
    new_window->node = new_leaf;
    old_window->node = old_leaf;
    node->window = NULL;
    node->side_by_side = side == DIRECTION_LEFT || side == DIRECTION_RIGHT;
    node->ratio = 0.5;
    if (side == DIRECTION_UP || side == DIRECTION_LEFT)
    {
        node->first = new_leaf;
        node->second = old_leaf;
    }
    else
    {
        node->first = old_leaf;
        node->second = new_leaf;
    }
}

TileNode *tile_node_sibling(const TileNode *node)
{
    TileNode *parent = node->parent;
    return parent->first == node ? parent->second : parent->first;
}

void tile_node_replace_child(TileNode *node, TileNode *child, TileNode *replacement)
{
    if (node->first == child)
    {
        node->first = replacement;
    }
    else
    {
        node->second = replacement;
    }
    replacement->parent = node;
}
