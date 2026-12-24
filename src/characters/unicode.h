#ifndef BLITE_UNICODE_H
#define BLITE_UNICODE_H

#include <stdbool.h>

#include "foundation/rune.h"

/* Unicode character properties (the parts of .NET's Rune that Blite uses). */

bool unicode_is_valid(rune code_point);
bool unicode_is_letter(rune code_point);
/* Decimal digits (category Nd). */
bool unicode_is_digit(rune code_point);
/* Non-spacing and enclosing marks (Mn, Me): drawn on the previous character. */
bool unicode_is_mark(rune code_point);
/* Non-spacing marks (Mn), part of regex \w. */
bool unicode_is_nonspacing_mark(rune code_point);
/* Connector punctuation (Pc) such as '_', part of regex \w. */
bool unicode_is_connector(rune code_point);
bool unicode_is_white_space(rune code_point);
/*
 * General category test for regex \p{...}: name is one of L, Lu, Ll, M, Mn,
 * N, Nd, P, S, Z, Cc. Returns -1 for an unknown name.
 */
int unicode_in_category(rune code_point, const char *name);
rune unicode_to_lower(rune code_point);
rune unicode_to_upper(rune code_point);
/* True if the UTF-8 `text` starts with `character`, ignoring case: a list's selection by first letter. */
bool unicode_text_starts_with_ignoring_case(const char *text, rune character);
/* Where `pattern` is first found in `text`, ignoring case; 0 for an empty pattern, -1 if it isn't there. */
int unicode_find_ignoring_case(const rune *text, int length, const rune *pattern, int pattern_length);

#endif
