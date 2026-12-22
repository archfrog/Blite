#ifndef BLITE_UNICODE_H
#define BLITE_UNICODE_H

#include <stdbool.h>

/* Unicode character properties (the parts of .NET's Rune that Blite uses). */

bool unicode_is_valid(int code_point);
bool unicode_is_letter(int code_point);
/* Decimal digits (category Nd). */
bool unicode_is_digit(int code_point);
/* Non-spacing and enclosing marks (Mn, Me): drawn on the previous character. */
bool unicode_is_mark(int code_point);
/* Non-spacing marks (Mn), part of regex \w. */
bool unicode_is_nonspacing_mark(int code_point);
/* Connector punctuation (Pc) such as '_', part of regex \w. */
bool unicode_is_connector(int code_point);
bool unicode_is_white_space(int code_point);
/*
 * General category test for regex \p{...}: name is one of L, Lu, Ll, M, Mn,
 * N, Nd, P, S, Z, Cc. Returns -1 for an unknown name.
 */
int unicode_in_category(int code_point, const char *name);
int unicode_to_lower(int code_point);
int unicode_to_upper(int code_point);

#endif
