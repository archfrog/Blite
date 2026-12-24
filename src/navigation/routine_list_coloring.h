#ifndef BLITE_ROUTINE_LIST_COLORING_H
#define BLITE_ROUTINE_LIST_COLORING_H

#include "dialogs/list_filter.h"
#include "dialogs/popup_list.h"
#include "foundation/pointer_list.h"

/*
 * Colors the routine list like the buffer: drawn on the editing background, line numbers in the window-title color and each
 * declaration in its syntax colors, but its name a little brighter and the brackets with its modifiers quieter, in the line
 * numbers' color (Mikael's choice), and the text typed to filter the list in the names as search matches are.
 */
typedef struct RoutineListColoring
{
    const PointerList *routines; /* Routine*, all of them; not owned */
    const ListFilter *filter;    /* the routines shown; not owned */
    int prefix_length;           /* characters before each declaration (the line number) */
    unsigned char *buffer;
    int buffer_size;
} RoutineListColoring;

void routine_list_coloring_init(RoutineListColoring *self, const PointerList *routines, const ListFilter *filter,
                                 int prefix_length);
void routine_list_coloring_free(RoutineListColoring *self);
/* The PopupColoring interface of this object. */
PopupColoring routine_list_coloring_as_popup_coloring(RoutineListColoring *self);

#endif
