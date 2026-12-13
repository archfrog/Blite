#ifndef BLITE_INDENTATION_H
#define BLITE_INDENTATION_H

#include "foundation/int_list.h"

/* The leading whitespace of a line and the column it reaches (-1 for a blank line). */
typedef struct Indentation
{
    IntList whitespace;
    int column;
} Indentation;

void indentation_free(Indentation *indentation);

#endif
