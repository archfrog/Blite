#ifndef BLITE_WORD_STOPS_H
#define BLITE_WORD_STOPS_H

#include "foundation/int_list.h"

/*
 * Where the cursor stops when it moves by words: at the start of every word (letters, digits and "_"), and at every punctuation
 * character, with the same character repeated ("==", "----") as one stop. White space is never a stop.
 */

/* The first stop at or after `index`, which must not be inside a word; the line's length if there is none. */
int word_stops_first(const IntList *line, int index);
/* The first stop after `index`, which may be inside a word; the line's length if there is none. */
int word_stops_next(const IntList *line, int index);
/* The last stop before `index`; -1 if there is none. */
int word_stops_previous(const IntList *line, int index);

#endif
