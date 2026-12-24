#include "list_filter.h"

#include <stdlib.h>

#include "characters/unicode.h"
#include "foundation/utf8.h"
#include "rendering/color_attributes.h"
#include "terminals/key_code.h"

void list_filter_init(ListFilter *self)
{
    runelist_init(&self->typed);
    intlist_init(&self->shown);
    intlist_init(&self->match_starts);
}

void list_filter_free(ListFilter *self)
{
    runelist_free(&self->typed);
    intlist_free(&self->shown);
    intlist_free(&self->match_starts);
}

bool list_filter_handle_key(ListFilter *self, const InputEvent *input)
{
    if (input->key == KEY_BACKSPACE)
    {
        if (self->typed.length == 0)
        {
            return false;
        }
        runelist_set_length(&self->typed, self->typed.length - 1);
        return true;
    }
    if (input_event_is_plain_character(input))
    {
        runelist_add(&self->typed, input->character);
        return true;
    }
    return false;
}

void list_filter_apply(ListFilter *self, int count, ListFilterText text_of, void *context)
{
    intlist_clear(&self->shown);
    intlist_clear(&self->match_starts);
    for (int i = 0; i < count; i++)
    {
        if (self->typed.length == 0)
        {
            intlist_add(&self->shown, i);
            intlist_add(&self->match_starts, -1);
            continue;
        }
        int length = 0;
        rune *text = utf8_code_points(text_of(context, i), &length);
        int found = unicode_find_ignoring_case(text, length, self->typed.data, self->typed.length);
        free(text);
        if (found >= 0)
        {
            intlist_add(&self->shown, i);
            intlist_add(&self->match_starts, found);
        }
    }
}

int list_filter_typed_length(const ListFilter *self)
{
    return self->typed.length;
}

bool list_filter_typed_holds(const ListFilter *self, rune character)
{
    for (int i = 0; i < self->typed.length; i++)
    {
        if (self->typed.data[i] == character)
        {
            return true;
        }
    }
    return false;
}

char *list_filter_text(const ListFilter *self)
{
    return utf8_from_code_points(self->typed.data, self->typed.length);
}

int list_filter_count(const ListFilter *self)
{
    return self->shown.length;
}

int list_filter_item(const ListFilter *self, int index)
{
    return self->shown.data[index];
}

int list_filter_match_start(const ListFilter *self, int index)
{
    return self->match_starts.data[index];
}

int list_filter_index_of(const ListFilter *self, int item)
{
    for (int i = 0; i < self->shown.length; i++)
    {
        if (self->shown.data[i] == item)
        {
            return i;
        }
    }
    return -1;
}

void list_filter_mark_match(const ListFilter *self, int index, unsigned char *colors, int count, int offset)
{
    int start = list_filter_match_start(self, index);
    if (start < 0)
    {
        return;
    }
    for (int i = offset + start; i < offset + start + self->typed.length && i < count; i++)
    {
        if (i >= 0)
        {
            colors[i] = COLOR_SEARCH_MATCH;
        }
    }
}
