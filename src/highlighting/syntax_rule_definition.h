#ifndef BLITE_SYNTAX_RULE_DEFINITION_H
#define BLITE_SYNTAX_RULE_DEFINITION_H

#include "syntax_color.h"

/* A color rule as read from a nanorc file: a pattern, or start= and end= patterns. */
typedef struct SyntaxRuleDefinition
{
    SyntaxColor color;
    int ignore_case;
    char *pattern;       /* single-line rules */
    char *start_pattern; /* multi-line rules ("" otherwise) */
    char *end_pattern;
} SyntaxRuleDefinition;

SyntaxRuleDefinition *syntax_rule_definition_single(SyntaxColor color, int ignore_case, const char *pattern);
SyntaxRuleDefinition *syntax_rule_definition_multi(SyntaxColor color, int ignore_case, const char *start, const char *end);
void syntax_rule_definition_free(SyntaxRuleDefinition *rule);
int syntax_rule_definition_is_multi_line(const SyntaxRuleDefinition *rule);

#endif
