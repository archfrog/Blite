#ifndef BLITE_TAB_STOPS_H
#define BLITE_TAB_STOPS_H

#include <stdbool.h>

#include "foundation/string_builder.h"

/*
 * Where the tab stops are, as BRIEF's F10 tabs set them: a list of columns, then the distance between the last two again and
 * again (or, for one column, the distance from the left edge). "tabs 5 9 20" gives 5, 9, 20, 31, 42 ...; an even width, as
 * --tab-width gives it, is the list of one column, width + 1. A small value type, kept by each Document.
 *
 * Columns here count from 0, as the screen's do: the stop at column 5 (as the user counts) is 4. The user's columns, from 1,
 * are only taken and given by tab_stops_set_columns, tab_stops_describe and tab_stops_write.
 */

/* The most stops that can be given, and the highest column (as the user counts) one can be at: the ruler's limit. */
#define TAB_STOPS_MAX 32
#define TAB_STOPS_MAX_COLUMN 9999
/* The widest an even width, or the distance repeated after the last stop, can be. */
#define TAB_STOPS_MAX_WIDTH 32

typedef struct TabStops
{
    int stops[TAB_STOPS_MAX]; /* from 0, increasing; stops[0] is at least 1 */
    int count;                /* at least 1 */
    int distance;             /* repeated after the last stop: 1 to TAB_STOPS_MAX_WIDTH */
} TabStops;

/* Why a list of columns can't be tab stops. */
typedef enum TabStopsProblem
{
    TAB_STOPS_VALID,
    TAB_STOPS_NONE,           /* no columns */
    TAB_STOPS_TOO_MANY,       /* more than TAB_STOPS_MAX */
    TAB_STOPS_OUT_OF_RANGE,   /* a column below 2 or above TAB_STOPS_MAX_COLUMN */
    TAB_STOPS_NOT_INCREASING, /* a column not higher than the one before it */
    TAB_STOPS_TOO_FAR_APART,  /* the distance repeated after the last stop is above TAB_STOPS_MAX_WIDTH */
} TabStopsProblem;

/* Even stops `width` apart: 1 to TAB_STOPS_MAX_WIDTH, which the caller has checked. */
void tab_stops_init_width(TabStops *self, int width);
/*
 * Stops at `columns` (as the user counts, from 1), as F10 tabs takes them. Leaves `self` as it was unless they are valid. Stops
 * that are an even width apart from the left edge (tabs 5 9 13) become that width, so that they show as one.
 */
TabStopsProblem tab_stops_set_columns(TabStops *self, const int *columns, int count);

/* Whether the stops are an even width apart, from the left edge; that width is then tab_stops_width. */
bool tab_stops_is_even(const TabStops *self);
/* The width of even stops, or the distance repeated after the last stop of uneven ones. */
int tab_stops_width(const TabStops *self);

/* The first stop after `column` (from 0). */
int tab_stops_next(const TabStops *self, int column);
/* The last stop before `column` (from 0), or 0, the left edge, if there is none. */
int tab_stops_previous(const TabStops *self, int column);

/* Appends what a user reads: "5, 9, 13 ... (tab width 4)" or "5, 9, 20, 31, 42 ... (then every 11)". */
void tab_stops_describe(const TabStops *self, StringBuilder *text);
/* Appends the columns as F10 tabs and the session take them: "5 9 20", or "5" for even stops. */
void tab_stops_write(const TabStops *self, StringBuilder *text);
/* Whether two values give the same stops. */
bool tab_stops_equal(const TabStops *a, const TabStops *b);

#endif
