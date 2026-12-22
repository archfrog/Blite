#include "key_value_section.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"

void key_value_section_init(KeyValueSection *self, const char *name, int line_number)
{
    self->name = mem_strdup(name);
    self->line_number = line_number;
    self->text_start = 0;
    self->text_end = 0;
    strlist_init(&self->keys);
    strlist_init(&self->values);
}

void key_value_section_free(KeyValueSection *self)
{
    free(self->name);
    self->name = NULL;
    strlist_free(&self->keys);
    strlist_free(&self->values);
}

void key_value_section_add(KeyValueSection *self, const char *key, const char *value)
{
    strlist_add(&self->keys, key);
    strlist_add(&self->values, value);
}

const char *key_value_section_get(const KeyValueSection *self, const char *key)
{
    for (int i = self->keys.length - 1; i >= 0; i--)
    {
        if (strcmp(self->keys.data[i], key) == 0)
        {
            return self->values.data[i];
        }
    }
    return NULL;
}

KeyValueResult key_value_section_get_int(const KeyValueSection *self, const char *key, int minimum, int maximum, int *value)
{
    const char *text = key_value_section_get(self, key);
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

KeyValueResult key_value_section_get_yes_no(const KeyValueSection *self, const char *key, bool *value)
{
    const char *text = key_value_section_get(self, key);
    if (text == NULL)
    {
        return KEY_VALUE_MISSING;
    }
    if (strcmp(text, "yes") == 0)
    {
        *value = true;
        return KEY_VALUE_VALID;
    }
    if (strcmp(text, "no") == 0)
    {
        *value = false;
        return KEY_VALUE_VALID;
    }
    return KEY_VALUE_INVALID;
}
