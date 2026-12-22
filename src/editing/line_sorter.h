#ifndef BLITE_LINE_SORTER_H
#define BLITE_LINE_SORTER_H

#include <stdbool.h>

#include "foundation/rune_list.h"

typedef struct SortOrder
{
    bool ignore_case;
    bool is_reversed;
} SortOrder;

/* A line to sort, by the part of it from key_start up to key_end. */
typedef struct SortLine
{
    RuneList text; /* a copy, owned */
    int key_start;
    int key_end;
    int position; /* where it was */
    const SortOrder *order;
} SortLine;

/* Sorts lines by the Unicode code points of their keys. Lines with equal keys stay in the order they were added in. */
typedef struct LineSorter
{
    SortOrder order;
    SortLine *lines;
    int length;
    int capacity;
    bool has_non_ascii_keys; /* Code point order is not the alphabetical order of every language for these. */
} LineSorter;

void line_sorter_init(LineSorter *self, SortOrder order);
void line_sorter_free(LineSorter *self);
/* Copies the line. The key is the part from `key_start` up to, but not including, `key_end`. */
void line_sorter_add(LineSorter *self, const RuneList *text, int key_start, int key_end);
/* Sorts the lines added. Don't copy or move the sorter before this. */
void line_sorter_sort(LineSorter *self);

#endif
