#ifndef BLITE_KEY_VALUE_SECTION_H
#define BLITE_KEY_VALUE_SECTION_H

#include <stdbool.h>
#include <stddef.h>

#include "foundation/string_list.h"

/*
 * One "[name]" section of a key = value file (see key_value_file.h): its keys and their values, in file order, with quoted
 * values already unescaped. Owns its strings.
 */
typedef struct KeyValueSection
{
    char *name;
    int line_number;  /* of the "[name]" line, for messages */
    size_t text_start; /* where the "[name]" line starts in the parsed text */
    size_t text_end;   /* where the next section's line starts, or the end of the text */
    StringList keys;
    StringList values;
} KeyValueSection;

void key_value_section_init(KeyValueSection *self, const char *name, int line_number);
void key_value_section_free(KeyValueSection *self);
void key_value_section_add(KeyValueSection *self, const char *key, const char *value);
/* The value of `key` (the last one if it is given more than once), or NULL if it is missing. */
const char *key_value_section_get(const KeyValueSection *self, const char *key);

/* What reading a value found. */
typedef enum KeyValueResult
{
    KEY_VALUE_MISSING,  /* The key is not in the section. */
    KEY_VALUE_VALID,
    KEY_VALUE_INVALID,  /* The key is there, but its value is not what was asked for. */
} KeyValueResult;

/* Reads a whole decimal number from `minimum` to `maximum`; *value is set only if it is valid. */
KeyValueResult key_value_section_get_int(const KeyValueSection *self, const char *key, int minimum, int maximum, int *value);
/* Reads "yes" or "no"; *value is set only if it is valid. */
KeyValueResult key_value_section_get_yes_no(const KeyValueSection *self, const char *key, bool *value);

#endif
