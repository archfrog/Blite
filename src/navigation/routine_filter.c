#include "routine_filter.h"

#include <stdlib.h>

#include "characters/unicode.h"
#include "foundation/utf8.h"

/* Shows the routines whose name holds the typed text, and where. */
static void apply(RoutineFilter *self)
{
    intlist_clear(&self->shown);
    intlist_clear(&self->match_starts);
    for (int i = 0; i < self->routines->length; i++)
    {
        const Routine *routine = self->routines->data[i];
        if (self->typed.length == 0)
        {
            intlist_add(&self->shown, i);
            intlist_add(&self->match_starts, -1);
            continue;
        }
        int count = 0;
        rune *declaration = utf8_code_points(routine->declaration, &count);
        int name_start = routine->name_start < count ? routine->name_start : count;
        int name_length = name_start + routine->name_length <= count ? routine->name_length : count - name_start;
        int found = unicode_find_ignoring_case(declaration + name_start, name_length, self->typed.data, self->typed.length);
        free(declaration);
        if (found >= 0)
        {
            intlist_add(&self->shown, i);
            intlist_add(&self->match_starts, name_start + found);
        }
    }
}

void routine_filter_init(RoutineFilter *self, const PointerList *routines)
{
    self->routines = routines;
    runelist_init(&self->typed);
    intlist_init(&self->shown);
    intlist_init(&self->match_starts);
    apply(self);
}

void routine_filter_free(RoutineFilter *self)
{
    runelist_free(&self->typed);
    intlist_free(&self->shown);
    intlist_free(&self->match_starts);
}

void routine_filter_add(RoutineFilter *self, rune character)
{
    runelist_add(&self->typed, character);
    apply(self);
}

void routine_filter_remove_last(RoutineFilter *self)
{
    if (self->typed.length == 0)
    {
        return;
    }
    runelist_set_length(&self->typed, self->typed.length - 1);
    apply(self);
}

int routine_filter_count(const RoutineFilter *self)
{
    return self->shown.length;
}

const Routine *routine_filter_routine(const RoutineFilter *self, int index)
{
    return self->routines->data[self->shown.data[index]];
}

int routine_filter_match_start(const RoutineFilter *self, int index)
{
    return self->match_starts.data[index];
}

int routine_filter_typed_length(const RoutineFilter *self)
{
    return self->typed.length;
}

char *routine_filter_text(const RoutineFilter *self)
{
    return utf8_from_code_points(self->typed.data, self->typed.length);
}

int routine_filter_index_of(const RoutineFilter *self, const Routine *routine)
{
    for (int i = 0; i < self->shown.length; i++)
    {
        if (self->routines->data[self->shown.data[i]] == routine)
        {
            return i;
        }
    }
    return -1;
}
