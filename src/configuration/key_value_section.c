#include "key_value_section.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"

void key_value_section_init(KeyValueSection *section, const char *name, int line_number)
{
    section->name = mem_strdup(name);
    section->line_number = line_number;
    section->text_start = 0;
    section->text_end = 0;
    strlist_init(&section->keys);
    strlist_init(&section->values);
}

void key_value_section_free(KeyValueSection *section)
{
    free(section->name);
    section->name = NULL;
    strlist_free(&section->keys);
    strlist_free(&section->values);
}

void key_value_section_add(KeyValueSection *section, const char *key, const char *value)
{
    strlist_add(&section->keys, key);
    strlist_add(&section->values, value);
}

const char *key_value_section_get(const KeyValueSection *section, const char *key)
{
    for (int i = section->keys.length - 1; i >= 0; i--)
    {
        if (strcmp(section->keys.data[i], key) == 0)
        {
            return section->values.data[i];
        }
    }
    return NULL;
}

KeyValueResult key_value_section_get_int(const KeyValueSection *section, const char *key, int minimum, int maximum, int *value)
{
    const char *text = key_value_section_get(section, key);
    if (text == NULL)
    {
        return KEY_VALUE_MISSING;
    }
    /* Only plain digits with an optional minus: strtol alone would also accept leading spaces and a plus sign. */
    const char *digits = text[0] == '-' ? text + 1 : text;
    if (digits[0] < '0' || digits[0] > '9')
    {
        return KEY_VALUE_INVALID;
    }
    char *end;
    errno = 0;
    long parsed = strtol(text, &end, 10);
    if (*end != '\0' || errno == ERANGE || parsed < minimum || parsed > maximum)
    {
        return KEY_VALUE_INVALID;
    }
    *value = (int)parsed;
    return KEY_VALUE_VALID;
}

KeyValueResult key_value_section_get_yes_no(const KeyValueSection *section, const char *key, int *value)
{
    const char *text = key_value_section_get(section, key);
    if (text == NULL)
    {
        return KEY_VALUE_MISSING;
    }
    if (strcmp(text, "yes") == 0)
    {
        *value = 1;
        return KEY_VALUE_VALID;
    }
    if (strcmp(text, "no") == 0)
    {
        *value = 0;
        return KEY_VALUE_VALID;
    }
    return KEY_VALUE_INVALID;
}
