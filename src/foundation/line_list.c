#include "line_list.h"

#include <stdlib.h>

#include "memory.h"

void linelist_init(LineList *list)
{
    list->data = NULL;
    list->length = 0;
    list->capacity = 0;
}

void linelist_clear(LineList *list)
{
    for (int i = 0; i < list->length; i++)
    {
        intlist_free(&list->data[i]);
    }
    list->length = 0;
}

void linelist_free(LineList *list)
{
    linelist_clear(list);
    free(list->data);
    linelist_init(list);
}

static IntList *append_empty(LineList *list)
{
    if (list->length >= list->capacity)
    {
        list->capacity = mem_grow(list->capacity, list->length + 1);
        list->data = mem_realloc(list->data, sizeof(IntList) * (size_t)list->capacity);
    }
    IntList *line = &list->data[list->length++];
    intlist_init(line);
    return line;
}

void linelist_add(LineList *list, const int *code_points, int count)
{
    IntList *line = append_empty(list);
    intlist_add_range(line, code_points, count);
}

void linelist_add_moved(LineList *list, IntList *line)
{
    IntList *target = append_empty(list);
    *target = *line;
    intlist_init(line);
}

void linelist_split(LineList *list, const int *text, int length)
{
    int start = 0;
    for (int i = 0; i < length; i++)
    {
        if (text[i] == '\n')
        {
            linelist_add(list, text + start, i - start);
            start = i + 1;
        }
    }
    linelist_add(list, text + start, length - start);
}

void linelist_copy(LineList *target, const LineList *source)
{
    for (int i = 0; i < source->length; i++)
    {
        linelist_add(target, source->data[i].data, source->data[i].length);
    }
}
