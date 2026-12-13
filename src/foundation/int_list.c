#include "int_list.h"

#include <stdlib.h>
#include <string.h>

#include "memory.h"

void intlist_init(IntList *list)
{
    list->data = NULL;
    list->length = 0;
    list->capacity = 0;
}

void intlist_free(IntList *list)
{
    free(list->data);
    intlist_init(list);
}

void intlist_clear(IntList *list)
{
    list->length = 0;
}

void intlist_reserve(IntList *list, int capacity)
{
    if (capacity > list->capacity)
    {
        list->capacity = mem_grow(list->capacity, capacity);
        list->data = mem_realloc(list->data, sizeof(int) * (size_t)list->capacity);
    }
}

void intlist_add(IntList *list, int value)
{
    intlist_reserve(list, list->length + 1);
    list->data[list->length++] = value;
}

void intlist_add_range(IntList *list, const int *values, int count)
{
    if (count <= 0)
    {
        return;
    }
    intlist_reserve(list, list->length + count);
    memcpy(list->data + list->length, values, sizeof(int) * (size_t)count);
    list->length += count;
}

void intlist_add_repeat(IntList *list, int value, int count)
{
    intlist_reserve(list, list->length + count);
    for (int i = 0; i < count; i++)
    {
        list->data[list->length++] = value;
    }
}

void intlist_insert_range(IntList *list, int index, const int *values, int count)
{
    if (count <= 0)
    {
        return;
    }
    intlist_reserve(list, list->length + count);
    memmove(list->data + index + count, list->data + index, sizeof(int) * (size_t)(list->length - index));
    memcpy(list->data + index, values, sizeof(int) * (size_t)count);
    list->length += count;
}

void intlist_remove_range(IntList *list, int index, int count)
{
    if (count <= 0)
    {
        return;
    }
    memmove(list->data + index, list->data + index + count, sizeof(int) * (size_t)(list->length - index - count));
    list->length -= count;
}

void intlist_set_length(IntList *list, int length)
{
    intlist_reserve(list, length);
    for (int i = list->length; i < length; i++)
    {
        list->data[i] = 0;
    }
    list->length = length;
}

int *intlist_take(IntList *list)
{
    int *data = list->data;
    if (data == NULL)
    {
        data = mem_alloc(sizeof(int));
    }
    intlist_init(list);
    return data;
}
