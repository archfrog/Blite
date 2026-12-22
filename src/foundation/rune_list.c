#include "rune_list.h"

#include <stdlib.h>
#include <string.h>

#include "memory.h"

void runelist_init(RuneList *self)
{
    self->data = NULL;
    self->length = 0;
    self->capacity = 0;
}

void runelist_free(RuneList *self)
{
    free(self->data);
    runelist_init(self);
}

void runelist_clear(RuneList *self)
{
    self->length = 0;
}

void runelist_reserve(RuneList *self, int capacity)
{
    if (capacity > self->capacity)
    {
        self->capacity = mem_grow(self->capacity, capacity);
        self->data = mem_realloc(self->data, sizeof(rune) * (size_t)self->capacity);
    }
}

void runelist_add(RuneList *self, rune value)
{
    runelist_reserve(self, self->length + 1);
    self->data[self->length++] = value;
}

void runelist_add_range(RuneList *self, const rune *values, int count)
{
    if (count <= 0)
    {
        return;
    }
    runelist_reserve(self, self->length + count);
    memcpy(self->data + self->length, values, sizeof(rune) * (size_t)count);
    self->length += count;
}

void runelist_add_repeat(RuneList *self, rune value, int count)
{
    runelist_reserve(self, self->length + count);
    for (int i = 0; i < count; i++)
    {
        self->data[self->length++] = value;
    }
}

void runelist_insert_range(RuneList *self, int index, const rune *values, int count)
{
    if (count <= 0)
    {
        return;
    }
    runelist_reserve(self, self->length + count);
    memmove(self->data + index + count, self->data + index, sizeof(rune) * (size_t)(self->length - index));
    memcpy(self->data + index, values, sizeof(rune) * (size_t)count);
    self->length += count;
}

void runelist_remove_range(RuneList *self, int index, int count)
{
    if (count <= 0)
    {
        return;
    }
    memmove(self->data + index, self->data + index + count, sizeof(rune) * (size_t)(self->length - index - count));
    self->length -= count;
}

void runelist_set_length(RuneList *self, int length)
{
    runelist_reserve(self, length);
    for (int i = self->length; i < length; i++)
    {
        self->data[i] = 0;
    }
    self->length = length;
}

bool runelist_equals(const RuneList *self, const RuneList *other)
{
    return self->length == other->length &&
           (self->length == 0 || memcmp(self->data, other->data, sizeof(rune) * (size_t)self->length) == 0);
}

rune *runelist_take(RuneList *self)
{
    rune *data = self->data;
    if (data == NULL)
    {
        data = mem_alloc(sizeof(rune));
    }
    runelist_init(self);
    return data;
}
