#include "session_entry.h"

#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"

void session_entry_list_init(SessionEntryList *list)
{
    list->data = NULL;
    list->length = 0;
    list->capacity = 0;
}

void session_entry_list_clear(SessionEntryList *list)
{
    for (int i = 0; i < list->length; i++)
    {
        free(list->data[i].full_path);
    }
    list->length = 0;
}

void session_entry_list_free(SessionEntryList *list)
{
    session_entry_list_clear(list);
    free(list->data);
    session_entry_list_init(list);
}

void session_entry_list_add(SessionEntryList *list, const char *full_path, int line, int column, int top_line)
{
    session_entry_list_insert(list, list->length, full_path, line, column, top_line);
}

void session_entry_list_insert(SessionEntryList *list, int index, const char *full_path, int line, int column, int top_line)
{
    if (list->length >= list->capacity)
    {
        list->capacity = mem_grow(list->capacity, list->length + 1);
        list->data = mem_realloc(list->data, sizeof(SessionEntry) * (size_t)list->capacity);
    }
    memmove(&list->data[index + 1], &list->data[index], sizeof(SessionEntry) * (size_t)(list->length - index));
    list->length++;
    SessionEntry *entry = &list->data[index];
    entry->full_path = mem_strdup(full_path);
    entry->line = line;
    entry->column = column;
    entry->top_line = top_line;
}

void session_entry_list_remove_at(SessionEntryList *list, int index)
{
    free(list->data[index].full_path);
    memmove(&list->data[index], &list->data[index + 1], sizeof(SessionEntry) * (size_t)(list->length - index - 1));
    list->length--;
}
