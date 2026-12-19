#include "session_entry.h"

#include <stdlib.h>

#include "foundation/memory.h"

void session_entry_list_init(SessionEntryList *self)
{
    self->data = NULL;
    self->length = 0;
    self->capacity = 0;
}

void session_entry_list_clear(SessionEntryList *self)
{
    for (int i = 0; i < self->length; i++)
    {
        free(self->data[i].full_path);
    }
    self->length = 0;
}

void session_entry_list_free(SessionEntryList *self)
{
    session_entry_list_clear(self);
    free(self->data);
    session_entry_list_init(self);
}

void session_entry_list_add(SessionEntryList *self, const char *full_path, int line, int column, int top_line,
                            DocumentAccess access)
{
    if (self->length >= self->capacity)
    {
        self->capacity = mem_grow(self->capacity, self->length + 1);
        self->data = mem_realloc(self->data, sizeof(SessionEntry) * (size_t)self->capacity);
    }
    SessionEntry *entry = &self->data[self->length];
    self->length++;
    entry->full_path = mem_strdup(full_path);
    entry->line = line;
    entry->column = column;
    entry->top_line = top_line;
    entry->access = access;
}
