#ifndef BLITE_FILE_NAMES_H
#define BLITE_FILE_NAMES_H

/* "~/x" to the home folder's "x" (malloc'd copy otherwise). */
char *file_names_expand_home(const char *name);
/* True if two full paths name the same file (ignoring case on Windows). */
int file_names_same_path(const char *first, const char *second);
/* Ordinal comparison, ignoring ASCII case on Windows (the order file lists are sorted in). */
int file_names_compare(const char *a, const char *b);

#endif
