#include "syntax_rule_definition.h"

#include <stdlib.h>

#include "foundation/memory.h"

static SyntaxRuleDefinition *create(SyntaxColor color, int ignore_case, const char *pattern, const char *start, const char *end)
{
    SyntaxRuleDefinition *rule = mem_alloc(sizeof(SyntaxRuleDefinition));
    rule->color = color;
    rule->ignore_case = ignore_case;
    rule->pattern = mem_strdup(pattern);
    rule->start_pattern = mem_strdup(start);
    rule->end_pattern = mem_strdup(end);
    return rule;
}

SyntaxRuleDefinition *syntax_rule_definition_single(SyntaxColor color, int ignore_case, const char *pattern)
{
    return create(color, ignore_case, pattern, "", "");
}

SyntaxRuleDefinition *syntax_rule_definition_multi(SyntaxColor color, int ignore_case, const char *start, const char *end)
{
    return create(color, ignore_case, "", start, end);
}

void syntax_rule_definition_free(SyntaxRuleDefinition *rule)
{
    if (rule == NULL)
    {
        return;
    }
    free(rule->pattern);
    free(rule->start_pattern);
    free(rule->end_pattern);
    free(rule);
}

int syntax_rule_definition_is_multi_line(const SyntaxRuleDefinition *rule)
{
    return rule->start_pattern[0] != '\0';
}
