#ifndef BLITE_REGEX_NODE_H
#define BLITE_REGEX_NODE_H

#include <stdbool.h>

#include "char_set.h"

/* The parsed form of a regular expression: a tree of nodes. */

typedef enum RegexNodeKind
{
    NODE_EMPTY,
    NODE_CHAR,
    NODE_ANY,
    NODE_SET,
    NODE_CONCAT,
    NODE_ALTERNATION,
    NODE_GROUP,
    NODE_REPEAT,
    NODE_ASSERT,
    NODE_LOOK,
    NODE_BACKREF,
} RegexNodeKind;

typedef enum RegexAssertion
{
    ASSERT_LINE_START,      /* ^ */
    ASSERT_LINE_END,        /* $ */
    ASSERT_TEXT_START,      /* \A */
    ASSERT_TEXT_END,        /* \z */
    ASSERT_TEXT_END_NEWLINE, /* \Z */
    ASSERT_SEARCH_START,    /* \G */
    ASSERT_WORD_BOUNDARY,   /* \b */
    ASSERT_NOT_WORD_BOUNDARY, /* \B */
} RegexAssertion;

#define REPEAT_UNLIMITED (-1)

typedef struct RegexNode
{
    RegexNodeKind kind;
    int value;       /* character, assertion, group number (-1: not capturing), back-reference */
    bool ignore_case;
    int min;         /* repeat */
    int max;
    bool lazy;
    bool behind;      /* look-around */
    bool negate;
    CharSet *set;
    struct RegexNode **children;
    int child_count;
} RegexNode;

RegexNode *regex_node_new(RegexNodeKind kind);
void regex_node_add_child(RegexNode *self, RegexNode *child);
void regex_node_free(RegexNode *self);

#endif
