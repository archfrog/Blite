#include "syntax_rule.h"

#include <stdlib.h>

#include "foundation/memory.h"

static SyntaxRule *create(unsigned char attribute, Regex *pattern, Regex *start, Regex *end, int state_bit)
{
    SyntaxRule *rule = mem_alloc(sizeof(SyntaxRule));
    rule->attribute = attribute;
    rule->pattern = pattern;
    rule->start = start;
    rule->end = end;
    rule->state_bit = state_bit;
    rule->paint_group = pattern != NULL ? regex_group_number(pattern, "paint") : -1;
    rule->start_paint_group = start != NULL ? regex_group_number(start, "paint") : -1;
    rule->end_paint_group = end != NULL ? regex_group_number(end, "paint") : -1;
    return rule;
}

SyntaxRule *syntax_rule_single(unsigned char attribute, Regex *pattern)
{
    return create(attribute, pattern, NULL, NULL, -1);
}

SyntaxRule *syntax_rule_multi(unsigned char attribute, Regex *start, Regex *end, int state_bit)
{
    return create(attribute, NULL, start, end, state_bit);
}

void syntax_rule_free(SyntaxRule *rule)
{
    if (rule == NULL)
    {
        return;
    }
    regex_free(rule->pattern);
    regex_free(rule->start);
    regex_free(rule->end);
    free(rule);
}

int syntax_rule_is_multi_line(const SyntaxRule *rule)
{
    return rule->state_bit >= 0;
}

uint64_t syntax_rule_state_mask(const SyntaxRule *rule)
{
    return (uint64_t)1 << rule->state_bit;
}
