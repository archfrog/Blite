#ifndef BLITE_STRING_LIST_H
#define BLITE_STRING_LIST_H

/* A growable list of strings that owns copies of them. */
typedef struct StringList
{
    char **data;
    int length;
    int capacity;
} StringList;

void strlist_init(StringList *self);
void strlist_free(StringList *self);
void strlist_clear(StringList *self);
/* Adds a copy of `text`. */
void strlist_add(StringList *self, const char *text);
/* Adds `text` itself; the list frees it later. */
void strlist_add_owned(StringList *self, char *text);
void strlist_insert(StringList *self, int index, const char *text);
void strlist_remove_at(StringList *self, int index);
int strlist_index_of(const StringList *self, const char *text);
void strlist_sort(StringList *self, int (*compare)(const char *a, const char *b));
/* Ordinal (byte-wise) comparison, the default sort order. */
int strlist_compare_ordinal(const char *a, const char *b);

#endif
