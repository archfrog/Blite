#ifndef BLITE_MANUAL_FILES_H
#define BLITE_MANUAL_FILES_H

#include <stddef.h>

/*
 * The files of the manual (manual/ in the repository) embedded in Blite: README.md, the front page, first, then the others by
 * name. tools/gen_manual.py ("make generate") turns them into manual_files.c.
 */
typedef struct ManualFile
{
    const char *name; /* "cursor.md" */
    const char *text; /* to be read without the NULs in it: they separate the string literals it is made of */
    size_t size;      /* with the NULs */
} ManualFile;

extern const ManualFile manual_files[];
extern const int manual_file_count;

#endif
