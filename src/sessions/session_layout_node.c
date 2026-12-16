#include "session_layout_node.h"

#include <stdlib.h>

#include "foundation/memory.h"

SessionLayoutNode *session_layout_node_new_split(int side_by_side, double ratio, SessionLayoutNode *first,
                                                 SessionLayoutNode *second)
{
    SessionLayoutNode *node = mem_zalloc(sizeof(SessionLayoutNode));
    node->is_split = 1;
    node->side_by_side = side_by_side;
    node->ratio = ratio;
    node->first = first;
    node->second = second;
    node->full_path = mem_strdup("");
    return node;
}

SessionLayoutNode *session_layout_node_new_window(const char *full_path, int line, int column, int top_line, int left_column,
                                                  int is_current)
{
    SessionLayoutNode *node = mem_zalloc(sizeof(SessionLayoutNode));
    node->full_path = mem_strdup(full_path);
    node->line = line;
    node->column = column;
    node->top_line = top_line;
    node->left_column = left_column;
    node->is_current = is_current;
    return node;
}

void session_layout_node_free(SessionLayoutNode *node)
{
    if (node == NULL)
    {
        return;
    }
    session_layout_node_free(node->first);
    session_layout_node_free(node->second);
    free(node->full_path);
    free(node);
}

int session_layout_node_window_count(const SessionLayoutNode *node)
{
    if (!node->is_split)
    {
        return 1;
    }
    return session_layout_node_window_count(node->first) + session_layout_node_window_count(node->second);
}
