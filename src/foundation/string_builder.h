#ifndef BLITE_STRING_BUILDER_H
#define BLITE_STRING_BUILDER_H

#include <stddef.h>

#include "rune.h"

/* A growable UTF-8 string. Always NUL-terminated once anything was added. */
typedef struct StringBuilder
{
    char *data;
    size_t length;
    size_t capacity;
} StringBuilder;

void sb_init(StringBuilder *self);
void sb_free(StringBuilder *self);
void sb_clear(StringBuilder *self);
void sb_append(StringBuilder *self, const char *text);
void sb_append_n(StringBuilder *self, const char *text, size_t length);
void sb_append_char(StringBuilder *self, char character);
void sb_append_repeat(StringBuilder *self, char character, int count);
void sb_append_code_point(StringBuilder *self, rune code_point);
void sb_append_code_points(StringBuilder *self, const rune *code_points, int count);
void sb_append_int(StringBuilder *self, long value);
/*
 * Appends printf-style formatted text; format must not be NULL. gcc and clang check the arguments against the format at every
 * call.
 */
#ifdef __GNUC__
__attribute__((format(printf, 2, 3), nonnull(2)))
#endif
void sb_append_format(StringBuilder *self, const char *format, ...);
void sb_truncate(StringBuilder *self, size_t length);
/* The text so far ("" if empty); valid until the next change. */
const char *sb_text(const StringBuilder *self);
/* Hands over the text as a malloc'd string and empties the builder. */
char *sb_take(StringBuilder *self);

#endif
