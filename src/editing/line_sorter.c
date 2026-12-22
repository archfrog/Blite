#include "line_sorter.h"

#include <stdlib.h>

#include "characters/unicode.h"
#include "foundation/memory.h"

void line_sorter_init(LineSorter *self, SortOrder order)
{
    self->order = order;
    self->lines = NULL;
    self->length = 0;
    self->capacity = 0;
    self->has_non_ascii_keys = false;
}

void line_sorter_free(LineSorter *self)
{
    for (int i = 0; i < self->length; i++)
    {
        runelist_free(&self->lines[i].text);
    }
    free(self->lines);
    self->lines = NULL;
    self->length = 0;
    self->capacity = 0;
}

void line_sorter_add(LineSorter *self, const RuneList *text, int key_start, int key_end)
{
    if (self->length == self->capacity)
    {
        self->capacity = self->capacity == 0 ? 64 : self->capacity * 2;
        self->lines = mem_realloc(self->lines, sizeof(SortLine) * (size_t)self->capacity);
    }
    SortLine *line = &self->lines[self->length];
    runelist_init(&line->text);
    runelist_add_range(&line->text, text->data, text->length);
    line->key_start = key_start;
    line->key_end = key_end;
    line->position = self->length;
    line->order = &self->order;
    self->length++;
    for (int i = key_start; i < key_end; i++)
    {
        if (text->data[i] > 127)
        {
            self->has_non_ascii_keys = true;
        }
    }
}

static int compare_keys(const SortLine *a, const SortLine *b)
{
    int i = a->key_start;
    int j = b->key_start;
    while (i < a->key_end && j < b->key_end)
    {
        rune first = a->text.data[i];
        rune second = b->text.data[j];
        if (a->order->ignore_case)
        {
            first = unicode_to_lower(first);
            second = unicode_to_lower(second);
        }
        if (first != second)
        {
            return first < second ? -1 : 1;
        }
        i++;
        j++;
    }
    int a_is_longer = i < a->key_end;
    int b_is_longer = j < b->key_end;
    return a_is_longer - b_is_longer;
}

static int compare_lines(const void *a, const void *b)
{
    const SortLine *first = a;
    const SortLine *second = b;
    int result = compare_keys(first, second);
    if (result != 0)
    {
        return first->order->is_reversed ? -result : result;
    }
    return first->position < second->position ? -1 : first->position > second->position;
}

void line_sorter_sort(LineSorter *self)
{
    if (self->length > 1)
    {
        qsort(self->lines, (size_t)self->length, sizeof(SortLine), compare_lines);
    }
}
