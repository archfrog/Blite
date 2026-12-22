#ifndef BLITE_REPLACEMENT_BUILDER_H
#define BLITE_REPLACEMENT_BUILDER_H

#include <stdbool.h>

#include "compiled_pattern.h"
#include "foundation/rune_list.h"
#include "search_match.h"

/*
 * Builds the replacement text for a match: \0..\9 insert BRIEF groups, \c
 * marks where the cursor goes (*cursor_index, -1 if not given), \t and \n
 * are tab and newline. Without regular expressions the text is taken as is.
 */
void replacement_build(const char *replacement, const CompiledPattern *pattern, const SearchMatch *match,
                       bool regular_expressions, RuneList *text, int *cursor_index);

#endif
