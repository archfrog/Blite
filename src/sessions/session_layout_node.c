#include "session_layout_node.h"

#include <stdlib.h>

#include "foundation/memory.h"

SessionLayoutNode *session_layout_node_new_split(bool side_by_side, double ratio, SessionLayoutNode *first,
                                                 SessionLayoutNode *second)
{
    SessionLayoutNode *self = mem_zalloc(sizeof(SessionLayoutNode));
    self->is_split = true;
    self->side_by_side = side_by_side;
    self->ratio = ratio;
    self->first = first;
    self->second = second;
    self->full_path = mem_strdup("");
    return self;
}

SessionLayoutNode *session_layout_node_new_window(const char *full_path, int line, int column, int top_line, int left_column,
                                                  bool is_current)
{
    SessionLayoutNode *self = mem_zalloc(sizeof(SessionLayoutNode));
    self->full_path = mem_strdup(full_path);
    self->line = line;
    self->column = column;
    self->top_line = top_line;
    self->left_column = left_column;
    self->is_current = is_current;
    return self;
}

void session_layout_node_free(SessionLayoutNode *self)
{
    if (self == NULL)
    {
        return;
    }
    session_layout_node_free(self->first);
    session_layout_node_free(self->second);
    free(self->full_path);
    free(self);
}

int session_layout_node_window_count(const SessionLayoutNode *self)
{
    if (!self->is_split)
    {
        return 1;
    }
    return session_layout_node_window_count(self->first) + session_layout_node_window_count(self->second);
}
