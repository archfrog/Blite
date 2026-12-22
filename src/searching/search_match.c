#include "search_match.h"

#include <stdlib.h>

void search_match_free(SearchMatch *self)
{
    if (self == NULL)
    {
        return;
    }
    linelist_free(&self->group_texts);
    intlist_free(&self->group_found);
    free(self);
}

bool search_match_is_empty(const SearchMatch *self)
{
    return self->start.line == self->end.line && self->start.index == self->end.index;
}
