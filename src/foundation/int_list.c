#include "int_list.h"

#include <stdlib.h>
#include <string.h>

#include "memory.h"

void intlist_init(IntList *self)
{
    self->data = NULL;
    self->length = 0;
    self->capacity = 0;
}

void intlist_free(IntList *self)
{
    free(self->data);
    intlist_init(self);
}

void intlist_clear(IntList *self)
{
    self->length = 0;
}

void intlist_reserve(IntList *self, int capacity)
{
    if (capacity > self->capacity)
    {
        self->capacity = mem_grow(self->capacity, capacity);
        self->data = mem_realloc(self->data, sizeof(int) * (size_t)self->capacity);
    }
}

void intlist_add(IntList *self, int value)
{
    intlist_reserve(self, self->length + 1);
    self->data[self->length++] = value;
}

void intlist_add_range(IntList *self, const int *values, int count)
{
    if (count <= 0)
    {
        return;
    }
    intlist_reserve(self, self->length + count);
    memcpy(self->data + self->length, values, sizeof(int) * (size_t)count);
    self->length += count;
}

void intlist_add_repeat(IntList *self, int value, int count)
{
    intlist_reserve(self, self->length + count);
    for (int i = 0; i < count; i++)
    {
        self->data[self->length++] = value;
    }
}

void intlist_insert_range(IntList *self, int index, const int *values, int count)
{
    if (count <= 0)
    {
        return;
    }
    intlist_reserve(self, self->length + count);
    memmove(self->data + index + count, self->data + index, sizeof(int) * (size_t)(self->length - index));
    memcpy(self->data + index, values, sizeof(int) * (size_t)count);
    self->length += count;
}

void intlist_remove_range(IntList *self, int index, int count)
{
    if (count <= 0)
    {
        return;
    }
    memmove(self->data + index, self->data + index + count, sizeof(int) * (size_t)(self->length - index - count));
    self->length -= count;
}

void intlist_set_length(IntList *self, int length)
{
    intlist_reserve(self, length);
    for (int i = self->length; i < length; i++)
    {
        self->data[i] = 0;
    }
    self->length = length;
}

bool intlist_equals(const IntList *self, const IntList *other)
{
    return self->length == other->length &&
           (self->length == 0 || memcmp(self->data, other->data, sizeof(int) * (size_t)self->length) == 0);
}

int *intlist_take(IntList *self)
{
    int *data = self->data;
    if (data == NULL)
    {
        data = mem_alloc(sizeof(int));
    }
    intlist_init(self);
    return data;
}
