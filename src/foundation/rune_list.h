#ifndef BLITE_RUNE_LIST_H
#define BLITE_RUNE_LIST_H

#include <stdbool.h>

#include "rune.h"

/* A growable array of characters: a line, or any other text that is edited or searched. */
typedef struct RuneList
{
    rune *data;
    int length;
    int capacity;
} RuneList;

void runelist_init(RuneList *self);
void runelist_free(RuneList *self);
void runelist_clear(RuneList *self);
void runelist_reserve(RuneList *self, int capacity);
void runelist_add(RuneList *self, rune value);
void runelist_add_range(RuneList *self, const rune *values, int count);
void runelist_add_repeat(RuneList *self, rune value, int count);
void runelist_insert_range(RuneList *self, int index, const rune *values, int count);
void runelist_remove_range(RuneList *self, int index, int count);
void runelist_set_length(RuneList *self, int length);
bool runelist_equals(const RuneList *self, const RuneList *other);
/* Hands over the array (malloc'd, never NULL) and empties the list. */
rune *runelist_take(RuneList *self);

#endif
