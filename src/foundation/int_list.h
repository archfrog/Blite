#ifndef BLITE_INT_LIST_H
#define BLITE_INT_LIST_H

#include <stdbool.h>

/* A growable array of ints, such as positions or group numbers (text is a RuneList). */
typedef struct IntList
{
    int *data;
    int length;
    int capacity;
} IntList;

void intlist_init(IntList *self);
void intlist_free(IntList *self);
void intlist_clear(IntList *self);
void intlist_reserve(IntList *self, int capacity);
void intlist_add(IntList *self, int value);
void intlist_add_range(IntList *self, const int *values, int count);
void intlist_add_repeat(IntList *self, int value, int count);
void intlist_insert_range(IntList *self, int index, const int *values, int count);
void intlist_remove_range(IntList *self, int index, int count);
void intlist_set_length(IntList *self, int length);
bool intlist_equals(const IntList *self, const IntList *other);
/* Hands over the array (malloc'd, never NULL) and empties the list. */
int *intlist_take(IntList *self);

#endif
