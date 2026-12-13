#include "syntax_definition.h"

#include <stdlib.h>

#include "foundation/memory.h"
#include "regex/regex.h"
#include "syntax_rule.h"

SyntaxDefinition *syntax_definition_new(const char *name, const char *source)
{
    SyntaxDefinition *definition = mem_zalloc(sizeof(SyntaxDefinition));
    definition->name = mem_strdup(name);
    definition->source = mem_strdup(source);
    ptrlist_init(&definition->file_patterns);
    ptrlist_init(&definition->header_patterns);
    ptrlist_init(&definition->rule_definitions);
    ptrlist_init(&definition->routine_patterns);
    ptrlist_init(&definition->extra_routine_patterns);
    return definition;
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

void syntax_definition_forget_compiled_rules(SyntaxDefinition *definition)
{
    if (definition->compiled_rules != NULL)
    {
        ptrlist_clear_with(definition->compiled_rules, free_rule);
        ptrlist_free(definition->compiled_rules);
        free(definition->compiled_rules);
        definition->compiled_rules = NULL;
    }
}

void syntax_definition_free(SyntaxDefinition *definition)
{
    if (definition == NULL)
    {
        return;
    }
    syntax_definition_forget_compiled_rules(definition);
    PointerList *pattern_lists[] =
    {
        &definition->file_patterns, &definition->header_patterns,
        &definition->routine_patterns, &definition->extra_routine_patterns,
    };
    for (size_t i = 0; i < sizeof(pattern_lists) / sizeof(pattern_lists[0]); i++)
    {
        ptrlist_clear_with(pattern_lists[i], free_regex);
        ptrlist_free(pattern_lists[i]);
    }
    ptrlist_clear_with(&definition->rule_definitions, free_rule_definition);
    ptrlist_free(&definition->rule_definitions);
    free(definition->name);
    free(definition->source);
    free(definition);
}

void syntax_definition_add_rule(SyntaxDefinition *definition, SyntaxRuleDefinition *rule)
{
    ptrlist_add(&definition->rule_definitions, rule);
    syntax_definition_forget_compiled_rules(definition);
}
