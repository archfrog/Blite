#ifndef BLITE_WORD_STOPS_H
#define BLITE_WORD_STOPS_H

#include "foundation/rune_list.h"

/*
 * Where the cursor stops when it moves by words, as BRIEF does in C files: at the start of every word (letters, digits and "_"),
 * and at the start of every run of punctuation ("->", "]++;", "//"). White space is never a stop.
 */

/* The first stop at or after `index`, which must not be inside a word; the line's length if there is none. */
int word_stops_first(const RuneList *line, int index);
/* The first stop after `index`, which may be inside a word; the line's length if there is none. */
int word_stops_next(const RuneList *line, int index);
/* The last stop before `index`; -1 if there is none. */
int word_stops_previous(const RuneList *line, int index);

#endif
