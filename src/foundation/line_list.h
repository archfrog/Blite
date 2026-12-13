#ifndef BLITE_LINE_LIST_H
#define BLITE_LINE_LIST_H

#include "int_list.h"

/* A growable list of lines (each an IntList of code points), owning them. */
typedef struct LineList
{
    IntList *data;
    int length;
    int capacity;
} LineList;

void linelist_init(LineList *list);
void linelist_free(LineList *list);
void linelist_clear(LineList *list);
/* Adds a copy of the code points. */
void linelist_add(LineList *list, const int *code_points, int count);
/* Adds `line` itself (its contents move into the list; `line` is left empty). */
void linelist_add_moved(LineList *list, IntList *line);
/* Splits text at '\n' into lines (always at least one). */
void linelist_split(LineList *list, const int *text, int length);
void linelist_copy(LineList *target, const LineList *source);

#endif
