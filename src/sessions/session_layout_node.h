#ifndef BLITE_SESSION_LAYOUT_NODE_H
#define BLITE_SESSION_LAYOUT_NODE_H

#include <stdbool.h>

/*
 * The window layout as a session remembers it: a tree like the live TileNode tree, where a split has two children and a
 * window has the file it shows and its own cursor and scroll position (0-based, as in EditorWindow).
 */
typedef struct SessionLayoutNode
{
    bool is_split;
    /* split */
    bool side_by_side;
    double ratio;                         /* the first child's share, between 0 and 1 */
    struct SessionLayoutNode *first;      /* owned */
    struct SessionLayoutNode *second;     /* owned */
    /* window */
    char *full_path;                      /* owned; "" for a buffer without a file */
    int line;
    int column;
    int top_line;
    int left_column;
    bool is_current;
} SessionLayoutNode;

/* Takes ownership of the children. */
SessionLayoutNode *session_layout_node_new_split(bool side_by_side, double ratio, SessionLayoutNode *first,
                                                 SessionLayoutNode *second);
SessionLayoutNode *session_layout_node_new_window(const char *full_path, int line, int column, int top_line, int left_column,
                                                  bool is_current);
/* Frees the node and its children. */
void session_layout_node_free(SessionLayoutNode *self);
/* The number of windows in the tree. */
int session_layout_node_window_count(const SessionLayoutNode *self);

#endif
