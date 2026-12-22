#ifndef BLITE_TILE_NODE_H
#define BLITE_TILE_NODE_H

#include <stdbool.h>

#include "direction.h"
#include "editor_window.h"
#include "foundation/pointer_list.h"

#define MINIMUM_WINDOW_WIDTH 15
#define MINIMUM_WINDOW_HEIGHT 2

/*
 * A node of the window layout tree: either a window (leaf) or a split into
 * two children, side by side or one above the other, with the share of the
 * first child as a ratio.
 */
typedef struct TileNode
{
    EditorWindow *window; /* leaf only */
    bool side_by_side;
    double ratio;
    struct TileNode *first;
    struct TileNode *second;
    struct TileNode *parent;
    int x;
    int y;
    int width;
    int height;
} TileNode;

TileNode *tile_node_new(EditorWindow *window);
/*
 * A split with two children (taking ownership of them): side by side or one above the other, `ratio` (between 0 and 1) being
 * the first child's share.
 */
TileNode *tile_node_new_split(bool side_by_side, double ratio, TileNode *first, TileNode *second);
/* Frees the node and its children (not the windows). */
void tile_node_free(TileNode *self);
bool tile_node_is_leaf(const TileNode *self);
int tile_node_minimum_width(const TileNode *self);
int tile_node_minimum_height(const TileNode *self);
void tile_node_layout(TileNode *self, int x, int y, int width, int height);
/* Points every window of the tree at its leaf (EditorWindow.node). */
void tile_node_attach_windows(TileNode *self);
/* Adds the windows (EditorWindow*) in screen order. */
void tile_node_collect_windows(const TileNode *self, PointerList *windows);
/* Adds the separators (malloc'd Separator*). */
void tile_node_collect_separators(const TileNode *self, PointerList *separators);
void tile_node_move_border(TileNode *self, int delta);
/* Splits this leaf: `new_window` goes on `side` of the old one. */
void tile_node_split(TileNode *self, EditorWindow *new_window, Direction side);
TileNode *tile_node_sibling(const TileNode *self);
void tile_node_replace_child(TileNode *self, TileNode *child, TileNode *replacement);

#endif
