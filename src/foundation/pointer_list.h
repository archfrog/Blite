#ifndef BLITE_POINTER_LIST_H
#define BLITE_POINTER_LIST_H

/* A growable array of pointers. The list does not own what the pointers point to. */
typedef struct PointerList
{
    void **data;
    int length;
    int capacity;
} PointerList;

void ptrlist_init(PointerList *list);
void ptrlist_free(PointerList *list);
void ptrlist_clear(PointerList *list);
void ptrlist_add(PointerList *list, void *item);
void ptrlist_insert(PointerList *list, int index, void *item);
void *ptrlist_remove_at(PointerList *list, int index);
/* Removes the first occurrence; returns its index or -1. */
int ptrlist_remove(PointerList *list, const void *item);
int ptrlist_index_of(const PointerList *list, const void *item);
void *ptrlist_get(const PointerList *list, int index);
void *ptrlist_last(const PointerList *list);
/* Calls `destroy` on every item, then empties the list. */
void ptrlist_clear_with(PointerList *list, void (*destroy)(void *item));

#endif
