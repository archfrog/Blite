#ifndef BLITE_CHARACTER_CLASS_H
#define BLITE_CHARACTER_CLASS_H

#include <stdbool.h>

#include "foundation/rune.h"

/* Classifies characters for word movement and indentation. */

/* Letters, digits, underscore, and marks attached to them. */
bool character_is_word(rune code_point);
/* Space or tab. */
bool character_is_blank(rune code_point);
bool character_is_white_space(rune code_point);
/* The number of blanks at the start of a line. */
int character_leading_blanks(const rune *line, int length);
/* Limits `value` to [low, high]; when low > high, low wins. */
int clamp(int value, int low, int high);

#endif
