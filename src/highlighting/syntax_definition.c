#include "syntax_definition.h"

#include <stdlib.h>

#include "foundation/memory.h"
#include "regex/regex.h"
#include "syntax_rule.h"

SyntaxDefinition *syntax_definition_new(const char *name, const char *source)
{
    SyntaxDefinition *self = mem_zalloc(sizeof(SyntaxDefinition));
    self->name = mem_strdup(name);
    self->source = mem_strdup(source);
    ptrlist_init(&self->file_patterns);
    ptrlist_init(&self->header_patterns);
    ptrlist_init(&self->rule_definitions);
    ptrlist_init(&self->routine_patterns);
    ptrlist_init(&self->extra_routine_patterns);
    return self;
}

static void free_regex(void *regex)
{
    regex_free(regex);
}

static void free_rule_definition(void *rule)
{
    syntax_rule_definition_free(rule);
}

static void free_rule(void *rule)
{
    syntax_rule_free(rule);
}

void syntax_definition_forget_compiled_rules(SyntaxDefinition *self)
{
    if (self->compiled_rules != NULL)
    {
        ptrlist_clear_with(self->compiled_rules, free_rule);
        ptrlist_free(self->compiled_rules);
        free(self->compiled_rules);
        self->compiled_rules = NULL;
    }
}

void syntax_definition_free(SyntaxDefinition *self)
{
    if (self == NULL)
    {
        return;
    }
    syntax_definition_forget_compiled_rules(self);
    PointerList *pattern_lists[] =
    {
        &self->file_patterns, &self->header_patterns,
        &self->routine_patterns, &self->extra_routine_patterns,
    };
    for (size_t i = 0; i < sizeof(pattern_lists) / sizeof(pattern_lists[0]); i++)
    {
        ptrlist_clear_with(pattern_lists[i], free_regex);
        ptrlist_free(pattern_lists[i]);
    }
    ptrlist_clear_with(&self->rule_definitions, free_rule_definition);
    ptrlist_free(&self->rule_definitions);
    free(self->name);
    free(self->source);
    free(self);
}

void syntax_definition_add_rule(SyntaxDefinition *self, SyntaxRuleDefinition *rule)
{
    ptrlist_add(&self->rule_definitions, rule);
    syntax_definition_forget_compiled_rules(self);
}
