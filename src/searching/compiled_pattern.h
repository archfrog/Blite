#ifndef BLITE_COMPILED_PATTERN_H
#define BLITE_COMPILED_PATTERN_H

#include <stdbool.h>

#include "foundation/int_list.h"
#include "regex/regex.h"
#include "search_settings.h"

/* A search pattern ready to use: the regex, plus what the BRIEF pattern said about groups and \c. */
typedef struct CompiledPattern
{
    Regex *regex;
    int cursor_group;
    IntList groups;
    bool can_match_newline;
} CompiledPattern;

/* Compiles a BRIEF pattern (or plain text); NULL with *error set (static text) if it is invalid. */
CompiledPattern *compiled_pattern_compile(const char *pattern, const SearchSettings *settings, const char **error);
void compiled_pattern_free(CompiledPattern *self);

#endif
