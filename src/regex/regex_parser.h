#ifndef BLITE_REGEX_PARSER_H
#define BLITE_REGEX_PARSER_H

#include <stdbool.h>

#include "foundation/rune.h"
#include "foundation/string_list.h"
#include "regex_node.h"

/*
 * Parses the .NET-style regex syntax Blite uses: literals and escapes, ".",
 * [sets], \d \w \s \p{..}, anchors ^ $ \A \z \Z \G \b \B, groups ( ) (?: )
 * (?<name> ) (?P<name> ), look-around (?= ) (?! ) (?<= ) (?<! ), inline
 * options (?i) (?-i) (?i: ), quantifiers * + ? {n,m} with lazy forms, and
 * back-references \1 \k<name>.
 */
typedef struct RegexParseResult
{
    RegexNode *root;      /* NULL on error */
    int group_count;      /* capturing groups, not counting group 0 */
    StringList names;     /* name of each group 1..group_count ("" if unnamed), index = group - 1 */
    char error[96];
} RegexParseResult;

/* Parses a pattern given as code points. */
void regex_parse(const rune *pattern, int length, bool ignore_case, RegexParseResult *result);

#endif
