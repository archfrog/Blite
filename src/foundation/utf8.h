#ifndef BLITE_UTF8_H
#define BLITE_UTF8_H

#include <stdbool.h>
#include <stddef.h>

#include "rune_list.h"

#define UTF8_REPLACEMENT 0xFFFD

/* Writes a code point as UTF-8 (1-4 bytes); invalid values become U+FFFD. */
int utf8_encode(rune code_point, char *buffer);

/*
 * Decodes one code point from text[0..length). Returns the number of bytes used
 * (at least 1); malformed input gives U+FFFD for one byte. *complete is set to
 * 0 if the sequence is cut off by the end of the buffer (when not NULL).
 */
int utf8_decode(const char *text, size_t length, rune *code_point, int *complete);

/* True if the bytes are valid UTF-8. */
bool utf8_is_valid(const char *text, size_t length);

/* Appends the code points of a UTF-8 string to a list. */
void utf8_to_code_points(const char *text, RuneList *out);

/* A malloc'd array of the code points of `text`; *count receives the length. */
rune *utf8_code_points(const char *text, int *count);

/* A malloc'd UTF-8 string of code points. */
char *utf8_from_code_points(const rune *code_points, int count);

/* Number of code points in a UTF-8 string. */
int utf8_length(const char *text);

#endif
