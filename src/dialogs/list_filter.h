#ifndef BLITE_LIST_FILTER_H
#define BLITE_LIST_FILTER_H

#include <stdbool.h>

#include "foundation/int_list.h"
#include "foundation/rune.h"
#include "foundation/rune_list.h"
#include "terminals/input_event.h"

/*
 * The filter of a popup list that typing narrows (the routine list, the buffer list): the text typed, and which items hold it,
 * anywhere and ignoring case (Mikael's choice), in the items' order, and where in them. With nothing typed every item is
 * shown; when no item holds the text, none is. The list's owner says what text each item is searched in.
 */
typedef struct ListFilter
{
    RuneList typed;
    IntList shown;        /* the indexes of the items shown */
    IntList match_starts; /* where the typed text is in each shown item's text, in characters; -1 while nothing is typed */
} ListFilter;

/* The text an item is searched in (UTF-8); owned by `context`, and valid until the next call. */
typedef const char *(*ListFilterText)(void *context, int index);

void list_filter_init(ListFilter *self);
void list_filter_free(ListFilter *self);
/*
 * Takes a key for the filter: a character is added to the typed text, and Backspace takes the last one back. Returns true if the
 * typed text changed, after which the owner applies the filter again. Other keys are left to the owner.
 */
bool list_filter_handle_key(ListFilter *self, const InputEvent *input);
/* Shows those of the `count` items whose text holds the typed text; again after the text or the items have changed. */
void list_filter_apply(ListFilter *self, int count, ListFilterText text_of, void *context);
/* The number of characters typed. */
int list_filter_typed_length(const ListFilter *self);
/* True if `character` is in the typed text. */
bool list_filter_typed_holds(const ListFilter *self, rune character);
/* The text typed (malloc'd UTF-8). */
char *list_filter_text(const ListFilter *self);
/* The number of items shown. */
int list_filter_count(const ListFilter *self);
/* The index among all items of the one shown at `index` (0 to list_filter_count - 1). */
int list_filter_item(const ListFilter *self, int index);
/* Where the typed text is in the text of the item shown at `index`, in characters; -1 while nothing is typed. */
int list_filter_match_start(const ListFilter *self, int index);
/* Where the item `item` (an index among all items) is among those shown; -1 if it isn't shown. */
int list_filter_index_of(const ListFilter *self, int item);
/*
 * Colors the typed text in the item shown at `index` as a search match: in `colors`, one for each character of the item as the
 * list draws it, where the searched text starts at character `offset`.
 */
void list_filter_mark_match(const ListFilter *self, int index, unsigned char *colors, int count, int offset);

#endif
