#ifndef BLITE_SYNTAX_RULE_H
#define BLITE_SYNTAX_RULE_H

#include <stdbool.h>
#include <stdint.h>

#include "regex/regex.h"

/*
 * A compiled color rule with its screen color. Multi-line rules have a
 * state bit, set in a line's state while the construct is open. A group
 * named "paint" limits what is colored to that group.
 */
typedef struct SyntaxRule
{
    unsigned char attribute;
    Regex *pattern;
    Regex *start;
    Regex *end;
    int state_bit; /* -1 for single-line rules */
    int paint_group;
    int start_paint_group;
    int end_paint_group;
} SyntaxRule;

/* Takes ownership of the regexes. */
SyntaxRule *syntax_rule_single(unsigned char attribute, Regex *pattern);
SyntaxRule *syntax_rule_multi(unsigned char attribute, Regex *start, Regex *end, int state_bit);
void syntax_rule_free(SyntaxRule *self);
bool syntax_rule_is_multi_line(const SyntaxRule *self);
uint64_t syntax_rule_state_mask(const SyntaxRule *self);

#endif
