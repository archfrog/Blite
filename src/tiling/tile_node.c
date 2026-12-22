#include "tile_node.h"

#include <math.h>
#include <stdlib.h>

#include "characters/character_class.h"
#include "foundation/memory.h"
#include "separator.h"

TileNode *tile_node_new(EditorWindow *window)
{
    TileNode *self = mem_zalloc(sizeof(TileNode));
    self->window = window;
    self->ratio = 0.5;
    return self;
}

TileNode *tile_node_new_split(bool side_by_side, double ratio, TileNode *first, TileNode *second)
{
    TileNode *self = mem_zalloc(sizeof(TileNode));
    self->side_by_side = side_by_side;
    self->ratio = ratio;
    self->first = first;
    self->second = second;
    first->parent = self;
    second->parent = self;
    return self;
}

void tile_node_free(TileNode *self)
{
    if (self == NULL)
    {
        return;
    }
    tile_node_free(self->first);
    tile_node_free(self->second);
    free(self);
}

bool tile_node_is_leaf(const TileNode *self)
{
    return self->window != NULL;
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

int tile_node_minimum_width(const TileNode *self)
{
    if (tile_node_is_leaf(self))
    {
        return MINIMUM_WINDOW_WIDTH;
    }
    if (self->side_by_side)
    {
        return tile_node_minimum_width(self->first) + 1 + tile_node_minimum_width(self->second);
    }
    return maximum(tile_node_minimum_width(self->first), tile_node_minimum_width(self->second));
}

int tile_node_minimum_height(const TileNode *self)
{
    if (tile_node_is_leaf(self))
    {
        return MINIMUM_WINDOW_HEIGHT;
    }
    if (!self->side_by_side)
    {
        return tile_node_minimum_height(self->first) + tile_node_minimum_height(self->second);
    }
    return maximum(tile_node_minimum_height(self->first), tile_node_minimum_height(self->second));
}

void tile_node_layout(TileNode *self, int x, int y, int width, int height)
{
    self->x = x;
    self->y = y;
    self->width = width;
    self->height = height;
    if (self->window != NULL)
    {
        self->window->x = x;
        self->window->y = y;
        self->window->width = width;
        self->window->height = height;
        return;
    }
    if (self->side_by_side)
    {
        int available = width - 1;
        int first_width = round_away(self->ratio * available);
        first_width = clamp(first_width, tile_node_minimum_width(self->first), available - tile_node_minimum_width(self->second));
        first_width = clamp(first_width, 1, maximum(1, available - 1));
        tile_node_layout(self->first, x, y, first_width, height);
        tile_node_layout(self->second, x + first_width + 1, y, available - first_width, height);
    }
    else
    {
        int first_height = round_away(self->ratio * height);
        first_height = clamp(first_height, tile_node_minimum_height(self->first), height - tile_node_minimum_height(self->second));
        first_height = clamp(first_height, 1, maximum(1, height - 1));
        tile_node_layout(self->first, x, y, width, first_height);
        tile_node_layout(self->second, x, y + first_height, width, height - first_height);
    }
}

void tile_node_attach_windows(TileNode *self)
{
    if (self->window != NULL)
    {
        self->window->node = self;
        return;
    }
    tile_node_attach_windows(self->first);
    tile_node_attach_windows(self->second);
}

void tile_node_collect_windows(const TileNode *self, PointerList *windows)
{
    if (self->window != NULL)
    {
        ptrlist_add(windows, self->window);
        return;
    }
    tile_node_collect_windows(self->first, windows);
    tile_node_collect_windows(self->second, windows);
}

void tile_node_collect_separators(const TileNode *self, PointerList *separators)
{
    if (tile_node_is_leaf(self))
    {
        return;
    }
    if (self->side_by_side)
    {
        Separator *separator = mem_alloc(sizeof(Separator));
        separator->x = self->first->x + self->first->width;
        separator->y = self->y;
        separator->height = self->height;
        ptrlist_add(separators, separator);
    }
    tile_node_collect_separators(self->first, separators);
    tile_node_collect_separators(self->second, separators);
}

void tile_node_move_border(TileNode *self, int delta)
{
    if (self->side_by_side)
    {
        int available = self->width - 1;
        int first_width = clamp(self->first->width + delta, tile_node_minimum_width(self->first),
                                available - tile_node_minimum_width(self->second));
        if (available > 0)
        {
            self->ratio = (double)first_width / available;
        }
    }
    else
    {
        int first_height = clamp(self->first->height + delta, tile_node_minimum_height(self->first),
                                 self->height - tile_node_minimum_height(self->second));
        if (self->height > 0)
        {
            self->ratio = (double)first_height / self->height;
        }
    }
    tile_node_layout(self, self->x, self->y, self->width, self->height);
}

void tile_node_split(TileNode *self, EditorWindow *new_window, Direction side)
{
    EditorWindow *old_window = self->window;
    TileNode *new_leaf = tile_node_new(new_window);
    TileNode *old_leaf = tile_node_new(old_window);
    new_leaf->parent = self;
    old_leaf->parent = self;
    new_window->node = new_leaf;
    old_window->node = old_leaf;
    self->window = NULL;
    self->side_by_side = side == DIRECTION_LEFT || side == DIRECTION_RIGHT;
    self->ratio = 0.5;
    if (side == DIRECTION_UP || side == DIRECTION_LEFT)
    {
        self->first = new_leaf;
        self->second = old_leaf;
    }
    else
    {
        self->first = old_leaf;
        self->second = new_leaf;
    }
}

TileNode *tile_node_sibling(const TileNode *self)
{
    TileNode *parent = self->parent;
    return parent->first == self ? parent->second : parent->first;
}

void tile_node_replace_child(TileNode *self, TileNode *child, TileNode *replacement)
{
    if (self->first == child)
    {
        self->first = replacement;
    }
    else
    {
        self->second = replacement;
    }
    replacement->parent = self;
}
