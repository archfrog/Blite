#include "string_list.h"

#include <stdlib.h>
#include <string.h>

#include "memory.h"

void strlist_init(StringList *self)
{
    self->data = NULL;
    self->length = 0;
    self->capacity = 0;
}

void strlist_clear(StringList *self)
{
    for (int i = 0; i < self->length; i++)
    {
        free(self->data[i]);
    }
    self->length = 0;
}

void strlist_free(StringList *self)
{
    strlist_clear(self);
    free(self->data);
    strlist_init(self);
}

static void reserve(StringList *self, int capacity)
{
    if (capacity > self->capacity)
    {
        self->capacity = mem_grow(self->capacity, capacity);
        self->data = mem_realloc(self->data, sizeof(char *) * (size_t)self->capacity);
    }
}

void strlist_add_owned(StringList *self, char *text)
{
    reserve(self, self->length + 1);
    self->data[self->length++] = text;
}

void strlist_add(StringList *self, const char *text)
{
    strlist_add_owned(self, mem_strdup(text));
}

void strlist_insert(StringList *self, int index, const char *text)
{
    reserve(self, self->length + 1);
    memmove(self->data + index + 1, self->data + index, sizeof(char *) * (size_t)(self->length - index));
    self->data[index] = mem_strdup(text);
    self->length++;
}

void strlist_remove_at(StringList *self, int index)
{
    free(self->data[index]);
    memmove(self->data + index, self->data + index + 1, sizeof(char *) * (size_t)(self->length - index - 1));
    self->length--;
}

int strlist_index_of(const StringList *self, const char *text)
{
    for (int i = 0; i < self->length; i++)
    {
        if (strcmp(self->data[i], text) == 0)
        {
            return i;
        }
    }
    return -1;
}

int strlist_compare_ordinal(const char *a, const char *b)
{
    return strcmp(a, b);
}

void strlist_sort(StringList *self, int (*compare)(const char *a, const char *b))
{
    /* Insertion sort: stable, and the lists sorted here are short (file names). */
    for (int i = 1; i < self->length; i++)
    {
        char *item = self->data[i];
        int j = i - 1;
        while (j >= 0 && compare(self->data[j], item) > 0)
        {
            self->data[j + 1] = self->data[j];
            j--;
        }
        self->data[j + 1] = item;
    }
}
