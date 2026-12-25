#ifndef BLITE_DISPLAY_WIDTH_H
#define BLITE_DISPLAY_WIDTH_H

#include "characters/tab_stops.h"
#include "foundation/rune.h"

/*
 * How many screen cells text takes. Tabs expand to the next tab stop, East
 * Asian wide characters and emoji take two cells, and combining marks and
 * other zero-width characters take none.
 */

/* Where a display column falls in a line: the character covering it and how far into it.
   Beyond the end, index is the line length and offset the distance past the end. */
typedef struct ColumnLocation
{
    int index;
    int offset;
} ColumnLocation;

/* Cells taken by one character (not a tab): 0, 1 or 2. */
int display_width_of(rune code_point);
/* Cells taken by a character at `column`; a tab reaches the next tab stop. */
int display_width_at(rune code_point, int column, const TabStops *tabs);
/* Width of a UTF-8 string (no tabs expected). */
int display_width_of_text(const char *text);
int display_width_of_line(const rune *line, int length, const TabStops *tabs);
/* The display column where the character at `index` starts. */
int display_width_column_of(const rune *line, int length, int index, const TabStops *tabs);
ColumnLocation display_width_locate(const rune *line, int length, int column, const TabStops *tabs);
/* The index of the character covering `column`, at most the line length. */
int display_width_index_at(const rune *line, int length, int column, const TabStops *tabs);
/* The index after the character at `index` and any zero-width marks attached to it. */
int display_width_cluster_end(const rune *line, int length, int index);

#endif
