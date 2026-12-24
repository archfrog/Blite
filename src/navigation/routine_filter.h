#ifndef BLITE_ROUTINE_FILTER_H
#define BLITE_ROUTINE_FILTER_H

#include "foundation/int_list.h"
#include "foundation/pointer_list.h"
#include "foundation/rune.h"
#include "foundation/rune_list.h"
#include "routine.h"

/*
 * The routine list's filter (Ctrl+G): the text typed, and the routines whose name holds it anywhere, ignoring case (Mikael's
 * choice), in the order of the routines. Only the names are searched, never the parameters or the type. With nothing typed,
 * every routine is shown; when nothing holds the text, none is.
 */
typedef struct RoutineFilter
{
    const PointerList *routines; /* Routine*, not owned */
    RuneList typed;
    IntList shown;               /* indexes into routines */
    IntList match_starts;        /* where the typed text is in each shown routine's declaration */
} RoutineFilter;

/* A filter of `routines` with nothing typed; `routines` must stay as it is while the filter is used. */
void routine_filter_init(RoutineFilter *self, const PointerList *routines);
void routine_filter_free(RoutineFilter *self);
void routine_filter_add(RoutineFilter *self, rune character);
/* Takes the last character typed back (nothing if none was). */
void routine_filter_remove_last(RoutineFilter *self);
/* The number of routines shown. */
int routine_filter_count(const RoutineFilter *self);
/* The shown routine at `index` (0 to routine_filter_count - 1). */
const Routine *routine_filter_routine(const RoutineFilter *self, int index);
/* Where the typed text is in the declaration of the shown routine at `index`, in characters; -1 when nothing is typed. */
int routine_filter_match_start(const RoutineFilter *self, int index);
/* The number of characters typed. */
int routine_filter_typed_length(const RoutineFilter *self);
/* The text typed (malloc'd UTF-8). */
char *routine_filter_text(const RoutineFilter *self);
/* The index of `routine` among the shown ones; -1 if it isn't shown. */
int routine_filter_index_of(const RoutineFilter *self, const Routine *routine);

#endif
