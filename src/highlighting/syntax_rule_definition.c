#include "syntax_rule_definition.h"

#include <stdlib.h>

#include "foundation/memory.h"

static SyntaxRuleDefinition *create(SyntaxColor color, bool ignore_case, const char *pattern, const char *start, const char *end)
{
    SyntaxRuleDefinition *self = mem_alloc(sizeof(SyntaxRuleDefinition));
    self->color = color;
    self->ignore_case = ignore_case;
    self->pattern = mem_strdup(pattern);
    self->start_pattern = mem_strdup(start);
    self->end_pattern = mem_strdup(end);
    return self;
}

SyntaxRuleDefinition *syntax_rule_definition_single(SyntaxColor color, bool ignore_case, const char *pattern)
{
    return create(color, ignore_case, pattern, "", "");
}

SyntaxRuleDefinition *syntax_rule_definition_multi(SyntaxColor color, bool ignore_case, const char *start, const char *end)
{
    return create(color, ignore_case, "", start, end);
}

void syntax_rule_definition_free(SyntaxRuleDefinition *self)
{
    if (self == NULL)
    {
        return;
    }
    free(self->pattern);
    free(self->start_pattern);
    free(self->end_pattern);
    free(self);
}

bool syntax_rule_definition_is_multi_line(const SyntaxRuleDefinition *self)
{
    return self->start_pattern[0] != '\0';
}
