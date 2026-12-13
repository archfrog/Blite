#include "search_match.h"

#include <stdlib.h>

void search_match_free(SearchMatch *match)
{
    if (match == NULL)
    {
        return;
    }
    linelist_free(&match->group_texts);
    intlist_free(&match->group_found);
    free(match);
}

int search_match_is_empty(const SearchMatch *match)
{
    return match->start.line == match->end.line && match->start.index == match->end.index;
}
