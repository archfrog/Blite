#include "regex_node.h"

#include <stdlib.h>

#include "foundation/memory.h"

RegexNode *regex_node_new(RegexNodeKind kind)
{
    RegexNode *node = mem_zalloc(sizeof(RegexNode));
    node->kind = kind;
    node->value = -1;
    return node;
}

void regex_node_add_child(RegexNode *node, RegexNode *child)
{
    node->children = mem_realloc(node->children, sizeof(RegexNode *) * (size_t)(node->child_count + 1));
    node->children[node->child_count++] = child;
}

void regex_node_free(RegexNode *node)
{
    if (node == NULL)
    {
        return;
    }
    for (int i = 0; i < node->child_count; i++)
    {
        regex_node_free(node->children[i]);
    }
    free(node->children);
    char_set_free(node->set);
    free(node);
}
