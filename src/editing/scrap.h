#ifndef BLITE_SCRAP_H
#define BLITE_SCRAP_H

#include <stdbool.h>

#include "documents/mark.h"
#include "foundation/line_list.h"
#include "foundation/rune_list.h"
#include "foundation/string_builder.h"

/*
 * The scrap (clipboard): characters (Alt+M/Alt+A blocks), whole lines
 * (Alt+L) or a column block (Alt+C) with its width.
 */
typedef struct Scrap
{
    MarkKind kind;
    RuneList text;  /* character scraps */
    LineList lines; /* line and column scraps */
    int width;      /* column scraps */
} Scrap;

Scrap *scrap_of_characters(MarkKind kind, const rune *text, int length);
/* Takes over the lines (the list is left empty). */
Scrap *scrap_of_lines(LineList *lines);
Scrap *scrap_of_columns(LineList *lines, int width);
void scrap_free(Scrap *self);
bool scrap_is_character_scrap(const Scrap *self);
/* Adds the scrap as UTF-8 text: whole lines with a line ending each, columns with one between them. */
void scrap_append_text(const Scrap *self, StringBuilder *output);
/* The first line of the scrap. */
void scrap_first_line(const Scrap *self, const rune **text, int *length);

#endif
