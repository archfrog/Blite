#ifndef BLITE_INT_LIST_H
#define BLITE_INT_LIST_H

/* A growable array of ints; used for lines of code points. */
typedef struct IntList
{
    int *data;
    int length;
    int capacity;
} IntList;

void intlist_init(IntList *list);
void intlist_free(IntList *list);
void intlist_clear(IntList *list);
void intlist_reserve(IntList *list, int capacity);
void intlist_add(IntList *list, int value);
void intlist_add_range(IntList *list, const int *values, int count);
void intlist_add_repeat(IntList *list, int value, int count);
void intlist_insert_range(IntList *list, int index, const int *values, int count);
void intlist_remove_range(IntList *list, int index, int count);
void intlist_set_length(IntList *list, int length);
/* Hands over the array (malloc'd, never NULL) and empties the list. */
int *intlist_take(IntList *list);

#endif
