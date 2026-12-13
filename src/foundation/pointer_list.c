#include "pointer_list.h"

#include <stdlib.h>
#include <string.h>

#include "memory.h"

void ptrlist_init(PointerList *list)
{
    list->data = NULL;
    list->length = 0;
    list->capacity = 0;
}

void ptrlist_free(PointerList *list)
{
    free(list->data);
    ptrlist_init(list);
}

void ptrlist_clear(PointerList *list)
{
    list->length = 0;
}

static void reserve(PointerList *list, int capacity)
{
    if (capacity > list->capacity)
    {
        list->capacity = mem_grow(list->capacity, capacity);
        list->data = mem_realloc(list->data, sizeof(void *) * (size_t)list->capacity);
    }
}

void ptrlist_add(PointerList *list, void *item)
{
    reserve(list, list->length + 1);
    list->data[list->length++] = item;
}

void ptrlist_insert(PointerList *list, int index, void *item)
{
    reserve(list, list->length + 1);
    memmove(list->data + index + 1, list->data + index, sizeof(void *) * (size_t)(list->length - index));
    list->data[index] = item;
    list->length++;
}

void *ptrlist_remove_at(PointerList *list, int index)
{
    void *item = list->data[index];
    memmove(list->data + index, list->data + index + 1, sizeof(void *) * (size_t)(list->length - index - 1));
    list->length--;
    return item;
}

int ptrlist_remove(PointerList *list, const void *item)
{
    int index = ptrlist_index_of(list, item);
    if (index >= 0)
    {
        ptrlist_remove_at(list, index);
    }
    return index;
}

int ptrlist_index_of(const PointerList *list, const void *item)
{
    for (int i = 0; i < list->length; i++)
    {
        if (list->data[i] == item)
        {
            return i;
        }
    }
    return -1;
}

void *ptrlist_get(const PointerList *list, int index)
{
    if (index < 0 || index >= list->length)
    {
        return NULL;
    }
    return list->data[index];
}

void *ptrlist_last(const PointerList *list)
{
    if (list->length == 0)
    {
        return NULL;
    }
    return list->data[list->length - 1];
}

void ptrlist_clear_with(PointerList *list, void (*destroy)(void *item))
{
    for (int i = 0; i < list->length; i++)
    {
        destroy(list->data[i]);
    }
    list->length = 0;
}
