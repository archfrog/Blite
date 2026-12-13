#ifndef BLITE_CHARACTER_CLASS_H
#define BLITE_CHARACTER_CLASS_H

/* Classifies characters for word movement and indentation. */

/* Letters, digits, underscore, and marks attached to them. */
int character_is_word(int code_point);
/* Space or tab. */
int character_is_blank(int code_point);
int character_is_white_space(int code_point);
/* The number of blanks at the start of a line. */
int character_leading_blanks(const int *line, int length);
/* Limits `value` to [low, high]; when low > high, low wins. */
int clamp(int value, int low, int high);

#endif
