#ifndef BLITE_SYNTAX_DEFINITION_H
#define BLITE_SYNTAX_DEFINITION_H

#include "foundation/pointer_list.h"
#include "syntax_rule_definition.h"

/*
 * A language: the file-name and header patterns that select it, its color
 * rules, and its "routine" patterns for Go to routine (Ctrl+G).
 */
typedef struct SyntaxDefinition
{
    char *name;
    char *source;                 /* the file it came from */
    PointerList file_patterns;    /* Regex*, owned */
    PointerList header_patterns;  /* Regex*, owned */
    PointerList rule_definitions; /* SyntaxRuleDefinition*, owned */
    PointerList routine_patterns; /* Regex*, owned */
    PointerList extra_routine_patterns; /* from extendsyntax, used in addition */
    PointerList *compiled_rules;  /* SyntaxRule*, owned; NULL until needed */
} SyntaxDefinition;

SyntaxDefinition *syntax_definition_new(const char *name, const char *source);
void syntax_definition_free(SyntaxDefinition *definition);
/* Takes ownership of the rule. */
void syntax_definition_add_rule(SyntaxDefinition *definition, SyntaxRuleDefinition *rule);
void syntax_definition_forget_compiled_rules(SyntaxDefinition *definition);

#endif
