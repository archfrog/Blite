#ifndef BLITE_SEARCH_MATCH_H
#define BLITE_SEARCH_MATCH_H

#include <stdbool.h>

#include "documents/text_position.h"
#include "foundation/int_list.h"
#include "foundation/line_list.h"

/* A match in a document: where it is, where the cursor goes (\c), and the text of each regex group. */
typedef struct SearchMatch
{
    TextPosition start;
    TextPosition end;
    TextPosition cursor;
    LineList group_texts;  /* one entry per regex group (index = group number) */
    IntList group_found;   /* 1 if the group took part in the match */
} SearchMatch;

void search_match_free(SearchMatch *self);
bool search_match_is_empty(const SearchMatch *self);

#endif
