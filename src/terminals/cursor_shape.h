#ifndef BLITE_CURSOR_SHAPE_H
#define BLITE_CURSOR_SHAPE_H

#include <stdbool.h>

/*
 * The cursor as the terminal shows it: its height tells insert from overstrike, and it stops blinking in virtual space, so that
 * the user sees where typing would first add spaces or lines.
 */
typedef struct CursorShape
{
    bool overstrike;       /* the overstrike cursor (a full block, as in BRIEF), else the insert cursor (an underline) */
    bool in_virtual_space; /* past the end of a line, inside a tab or below the end of the file: steady, not blinking */
} CursorShape;

#endif
