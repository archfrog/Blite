#include "line_list.h"

#include <stdlib.h>

#include "memory.h"

void linelist_init(LineList *self)
{
    self->data = NULL;
    self->length = 0;
    self->capacity = 0;
}

void linelist_clear(LineList *self)
{
    for (int i = 0; i < self->length; i++)
    {
        runelist_free(&self->data[i]);
    }
    self->length = 0;
}

void linelist_free(LineList *self)
{
    linelist_clear(self);
    free(self->data);
    linelist_init(self);
}

static RuneList *append_empty(LineList *self)
{
    if (self->length >= self->capacity)
    {
        self->capacity = mem_grow(self->capacity, self->length + 1);
        self->data = mem_realloc(self->data, sizeof(RuneList) * (size_t)self->capacity);
    }
    RuneList *line = &self->data[self->length++];
    runelist_init(line);
    return line;
}

void linelist_add(LineList *self, const rune *code_points, int count)
{
    RuneList *line = append_empty(self);
    runelist_add_range(line, code_points, count);
}

void linelist_add_moved(LineList *self, RuneList *line)
{
    RuneList *target = append_empty(self);
    *target = *line;
    runelist_init(line);
}

void linelist_split(LineList *self, const rune *text, int length)
{
    int start = 0;
    for (int i = 0; i < length; i++)
    {
        if (text[i] == '\n')
        {
            linelist_add(self, text + start, i - start);
            start = i + 1;
        }
    }
    linelist_add(self, text + start, length - start);
}

void linelist_copy(LineList *self, const LineList *source)
{
    for (int i = 0; i < source->length; i++)
    {
        linelist_add(self, source->data[i].data, source->data[i].length);
    }
}
