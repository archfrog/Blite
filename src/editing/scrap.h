#ifndef BLITE_SCRAP_H
#define BLITE_SCRAP_H

#include "documents/mark.h"
#include "foundation/int_list.h"
#include "foundation/line_list.h"

/*
 * The scrap (clipboard): characters (Alt+M/Alt+A blocks), whole lines
 * (Alt+L) or a column block (Alt+C) with its width.
 */
typedef struct Scrap
{
    MarkKind kind;
    IntList text;   /* character scraps */
    LineList lines; /* line and column scraps */
    int width;      /* column scraps */
} Scrap;

Scrap *scrap_of_characters(MarkKind kind, const int *text, int length);
/* Takes over the lines (the list is left empty). */
Scrap *scrap_of_lines(LineList *lines);
Scrap *scrap_of_columns(LineList *lines, int width);
void scrap_free(Scrap *scrap);
int scrap_is_character_scrap(const Scrap *scrap);
/* The first line of the scrap. */
void scrap_first_line(const Scrap *scrap, const int **text, int *length);

#endif
