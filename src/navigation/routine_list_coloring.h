#ifndef BLITE_ROUTINE_LIST_COLORING_H
#define BLITE_ROUTINE_LIST_COLORING_H

#include "dialogs/popup_list.h"
#include "foundation/pointer_list.h"

/*
 * Colors the routine list like the buffer: drawn on the editing background,
 * line numbers in the window-title color and each declaration in its syntax colors.
 */
typedef struct RoutineListColoring
{
    const PointerList *routines; /* Routine* */
    int prefix_length;           /* characters before each declaration (the line number) */
    unsigned char *buffer;
    int buffer_size;
} RoutineListColoring;

void routine_list_coloring_init(RoutineListColoring *coloring, const PointerList *routines, int prefix_length);
void routine_list_coloring_free(RoutineListColoring *coloring);
/* The PopupColoring interface of this object. */
PopupColoring routine_list_coloring_as_popup_coloring(RoutineListColoring *coloring);

#endif
