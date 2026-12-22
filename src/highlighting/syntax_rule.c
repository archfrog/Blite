#include "syntax_rule.h"

#include <stdlib.h>

#include "foundation/memory.h"

static SyntaxRule *create(unsigned char attribute, Regex *pattern, Regex *start, Regex *end, int state_bit)
{
    SyntaxRule *self = mem_alloc(sizeof(SyntaxRule));
    self->attribute = attribute;
    self->pattern = pattern;
    self->start = start;
    self->end = end;
    self->state_bit = state_bit;
    self->paint_group = pattern != NULL ? regex_group_number(pattern, "paint") : -1;
    self->start_paint_group = start != NULL ? regex_group_number(start, "paint") : -1;
    self->end_paint_group = end != NULL ? regex_group_number(end, "paint") : -1;
    return self;
}

SyntaxRule *syntax_rule_single(unsigned char attribute, Regex *pattern)
{
    return create(attribute, pattern, NULL, NULL, -1);
}

SyntaxRule *syntax_rule_multi(unsigned char attribute, Regex *start, Regex *end, int state_bit)
{
    return create(attribute, NULL, start, end, state_bit);
}

void syntax_rule_free(SyntaxRule *self)
{
    if (self == NULL)
    {
        return;
    }
    regex_free(self->pattern);
    regex_free(self->start);
    regex_free(self->end);
    free(self);
}

bool syntax_rule_is_multi_line(const SyntaxRule *self)
{
    return self->state_bit >= 0;
}

uint64_t syntax_rule_state_mask(const SyntaxRule *self)
{
    return (uint64_t)1 << self->state_bit;
}
