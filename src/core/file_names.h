#ifndef BLITE_FILE_NAMES_H
#define BLITE_FILE_NAMES_H

/* "~/x" to the home folder's "x" (malloc'd copy otherwise). */
char *file_names_expand_home(const char *name);
/*
 * A path as Blite's configuration files write it ("/" separators, "~" for the home folder: "~/notes/TODO.md") to a native
 * path (malloc'd). Only "~" alone or followed by "/" or "\\" means the home folder; on Windows "/" becomes "\\".
 */
char *file_names_from_portable(const char *path);
/*
 * A full path the way Blite's configuration files write it (malloc'd): "~/..." for a path in the home folder, and "/"
 * separators on every system.
 */
char *file_names_to_portable(const char *full_path);
/* True if two full paths name the same file (ignoring case on Windows). */
int file_names_same_path(const char *first, const char *second);
/* Ordinal comparison, ignoring ASCII case on Windows (the order file lists are sorted in). */
int file_names_compare(const char *a, const char *b);

#endif
