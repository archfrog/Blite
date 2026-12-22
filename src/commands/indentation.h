#ifndef BLITE_INDENTATION_H
#define BLITE_INDENTATION_H

#include "foundation/rune_list.h"

/* The leading whitespace of a line and the column it reaches (-1 for a blank line). */
typedef struct Indentation
{
    RuneList whitespace;
    int column;
} Indentation;

void indentation_free(Indentation *self);

#endif
