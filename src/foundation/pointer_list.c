#include "pointer_list.h"

#include <stdlib.h>
#include <string.h>

#include "memory.h"

void ptrlist_init(PointerList *self)
{
    self->data = NULL;
    self->length = 0;
    self->capacity = 0;
}

void ptrlist_free(PointerList *self)
{
    free(self->data);
    ptrlist_init(self);
}

void ptrlist_clear(PointerList *self)
{
    self->length = 0;
}

static void reserve(PointerList *self, int capacity)
{
    if (capacity > self->capacity)
    {
        self->capacity = mem_grow(self->capacity, capacity);
        self->data = mem_realloc(self->data, sizeof(void *) * (size_t)self->capacity);
    }
}

void ptrlist_add(PointerList *self, void *item)
{
    reserve(self, self->length + 1);
    self->data[self->length++] = item;
}

void ptrlist_insert(PointerList *self, int index, void *item)
{
    reserve(self, self->length + 1);
    memmove(self->data + index + 1, self->data + index, sizeof(void *) * (size_t)(self->length - index));
    self->data[index] = item;
    self->length++;
}

void *ptrlist_remove_at(PointerList *self, int index)
{
    void *item = self->data[index];
    memmove(self->data + index, self->data + index + 1, sizeof(void *) * (size_t)(self->length - index - 1));
    self->length--;
    return item;
}

int ptrlist_remove(PointerList *self, const void *item)
{
    int index = ptrlist_index_of(self, item);
    if (index >= 0)
    {
        ptrlist_remove_at(self, index);
    }
    return index;
}

int ptrlist_index_of(const PointerList *self, const void *item)
{
    for (int i = 0; i < self->length; i++)
    {
        if (self->data[i] == item)
        {
            return i;
        }
    }
    return -1;
}

void *ptrlist_get(const PointerList *self, int index)
{
    if (index < 0 || index >= self->length)
    {
        return NULL;
    }
    return self->data[index];
}

void *ptrlist_last(const PointerList *self)
{
    if (self->length == 0)
    {
        return NULL;
    }
    return self->data[self->length - 1];
}

void ptrlist_clear_with(PointerList *self, void (*destroy)(void *item))
{
    for (int i = 0; i < self->length; i++)
    {
        destroy(self->data[i]);
    }
    self->length = 0;
}
