#ifndef BLITE_LINE_LIST_H
#define BLITE_LINE_LIST_H

#include "rune_list.h"

/* A growable list of lines (each an RuneList of code points), owning them. */
typedef struct LineList
{
    RuneList *data;
    int length;
    int capacity;
} LineList;

void linelist_init(LineList *self);
void linelist_free(LineList *self);
void linelist_clear(LineList *self);
/* Adds a copy of the code points. */
void linelist_add(LineList *self, const rune *code_points, int count);
/* Adds `line` itself (its contents move into the list; `line` is left empty). */
void linelist_add_moved(LineList *self, RuneList *line);
/* Splits text at '\n' into lines (always at least one). */
void linelist_split(LineList *self, const rune *text, int length);
void linelist_copy(LineList *self, const LineList *source);

#endif
