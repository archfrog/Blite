#ifndef BLITE_BLOCK_LINES_H
#define BLITE_BLOCK_LINES_H

#include <stdbool.h>

#include "foundation/line_list.h"

/* The lines of a marked block, for writing it to a file (Alt+W). */
typedef struct BlockLines
{
    LineList lines;
    bool ends_with_line_ending;
} BlockLines;

#endif
