#ifndef BLITE_STRING_LIST_H
#define BLITE_STRING_LIST_H

/* A growable list of strings that owns copies of them. */
typedef struct StringList
{
    char **data;
    int length;
    int capacity;
} StringList;

void strlist_init(StringList *list);
void strlist_free(StringList *list);
void strlist_clear(StringList *list);
/* Adds a copy of `text`. */
void strlist_add(StringList *list, const char *text);
/* Adds `text` itself; the list frees it later. */
void strlist_add_owned(StringList *list, char *text);
void strlist_insert(StringList *list, int index, const char *text);
void strlist_remove_at(StringList *list, int index);
int strlist_index_of(const StringList *list, const char *text);
void strlist_sort(StringList *list, int (*compare)(const char *a, const char *b));
/* Ordinal (byte-wise) comparison, the default sort order. */
int strlist_compare_ordinal(const char *a, const char *b);

#endif
