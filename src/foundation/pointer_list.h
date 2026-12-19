#ifndef BLITE_POINTER_LIST_H
#define BLITE_POINTER_LIST_H

/* A growable array of pointers. The list does not own what the pointers point to. */
typedef struct PointerList
{
    void **data;
    int length;
    int capacity;
} PointerList;

void ptrlist_init(PointerList *self);
void ptrlist_free(PointerList *self);
void ptrlist_clear(PointerList *self);
void ptrlist_add(PointerList *self, void *item);
void ptrlist_insert(PointerList *self, int index, void *item);
void *ptrlist_remove_at(PointerList *self, int index);
/* Removes the first occurrence; returns its index or -1. */
int ptrlist_remove(PointerList *self, const void *item);
int ptrlist_index_of(const PointerList *self, const void *item);
void *ptrlist_get(const PointerList *self, int index);
void *ptrlist_last(const PointerList *self);
/* Calls `destroy` on every item, then empties the list. */
void ptrlist_clear_with(PointerList *self, void (*destroy)(void *item));

#endif
