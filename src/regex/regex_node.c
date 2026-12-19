#include "regex_node.h"

#include <stdlib.h>

#include "foundation/memory.h"

RegexNode *regex_node_new(RegexNodeKind kind)
{
    RegexNode *self = mem_zalloc(sizeof(RegexNode));
    self->kind = kind;
    self->value = -1;
    return self;
}

void regex_node_add_child(RegexNode *self, RegexNode *child)
{
    self->children = mem_realloc(self->children, sizeof(RegexNode *) * (size_t)(self->child_count + 1));
    self->children[self->child_count++] = child;
}

void regex_node_free(RegexNode *self)
{
    if (self == NULL)
    {
        return;
    }
    for (int i = 0; i < self->child_count; i++)
    {
        regex_node_free(self->children[i]);
    }
    free(self->children);
    char_set_free(self->set);
    free(self);
}
