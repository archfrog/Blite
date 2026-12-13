#include "string_list.h"

#include <stdlib.h>
#include <string.h>

#include "memory.h"

void strlist_init(StringList *list)
{
    list->data = NULL;
    list->length = 0;
    list->capacity = 0;
}

void strlist_clear(StringList *list)
{
    for (int i = 0; i < list->length; i++)
    {
        free(list->data[i]);
    }
    list->length = 0;
}

void strlist_free(StringList *list)
{
    strlist_clear(list);
    free(list->data);
    strlist_init(list);
}

static void reserve(StringList *list, int capacity)
{
    if (capacity > list->capacity)
    {
        list->capacity = mem_grow(list->capacity, capacity);
        list->data = mem_realloc(list->data, sizeof(char *) * (size_t)list->capacity);
    }
}

void strlist_add_owned(StringList *list, char *text)
{
    reserve(list, list->length + 1);
    list->data[list->length++] = text;
}

void strlist_add(StringList *list, const char *text)
{
    strlist_add_owned(list, mem_strdup(text));
}

void strlist_insert(StringList *list, int index, const char *text)
{
    reserve(list, list->length + 1);
    memmove(list->data + index + 1, list->data + index, sizeof(char *) * (size_t)(list->length - index));
    list->data[index] = mem_strdup(text);
    list->length++;
}

void strlist_remove_at(StringList *list, int index)
{
    free(list->data[index]);
    memmove(list->data + index, list->data + index + 1, sizeof(char *) * (size_t)(list->length - index - 1));
    list->length--;
}

int strlist_index_of(const StringList *list, const char *text)
{
    for (int i = 0; i < list->length; i++)
    {
        if (strcmp(list->data[i], text) == 0)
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

void strlist_sort(StringList *list, int (*compare)(const char *a, const char *b))
{
    /* Insertion sort: stable, and the lists sorted here are short (file names). */
    for (int i = 1; i < list->length; i++)
    {
        char *item = list->data[i];
        int j = i - 1;
        while (j >= 0 && compare(list->data[j], item) > 0)
        {
            list->data[j + 1] = list->data[j];
            j--;
        }
        list->data[j + 1] = item;
    }
}
