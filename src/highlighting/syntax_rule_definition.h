#ifndef BLITE_SYNTAX_RULE_DEFINITION_H
#define BLITE_SYNTAX_RULE_DEFINITION_H

#include <stdbool.h>

#include "syntax_color.h"

/* A color rule as read from a nanorc file: a pattern, or start= and end= patterns. */
typedef struct SyntaxRuleDefinition
{
    SyntaxColor color;
    bool ignore_case;
    char *pattern;       /* single-line rules */
    char *start_pattern; /* multi-line rules ("" otherwise) */
    char *end_pattern;
} SyntaxRuleDefinition;

SyntaxRuleDefinition *syntax_rule_definition_single(SyntaxColor color, bool ignore_case, const char *pattern);
SyntaxRuleDefinition *syntax_rule_definition_multi(SyntaxColor color, bool ignore_case, const char *start, const char *end);
void syntax_rule_definition_free(SyntaxRuleDefinition *self);
bool syntax_rule_definition_is_multi_line(const SyntaxRuleDefinition *self);

#endif
