#ifndef BLITE_CHAR_SET_H
#define BLITE_CHAR_SET_H

#include <stdbool.h>

/* A regex character class such as [a-z\d\p{L}] or [^"\\]. */
typedef struct CharSet CharSet;

typedef enum CharClassKind
{
    CHAR_CLASS_DIGIT,
    CHAR_CLASS_WORD,
    CHAR_CLASS_SPACE,
    CHAR_CLASS_CATEGORY,
} CharClassKind;

CharSet *char_set_new(void);
void char_set_free(CharSet *self);
void char_set_add_range(CharSet *self, int first, int last);
/* Adds \d, \w, \s or (with a category name) \p{..}; `negated` for \D, \W, \S, \P{..}. */
void char_set_add_class(CharSet *self, CharClassKind kind, const char *category, bool negated);
void char_set_negate(CharSet *self);
bool char_set_contains(const CharSet *self, int code_point, bool ignore_case);

/* The \w test used by \b, \w and \W: letters, non-spacing marks, decimal digits, connectors. */
bool char_set_is_word(int code_point);

#endif
