#ifndef BLITE_SCREEN_CELL_H
#define BLITE_SCREEN_CELL_H

#include <stdbool.h>

#include "foundation/rune.h"

#define SCREEN_CELL_MAX_COMBINING 4

/*
 * One character cell: the character (0 for the right half of a wide
 * character, -1 for "unknown"), combining marks drawn on it, and its color.
 */
typedef struct ScreenCell
{
    rune character;
    rune combining[SCREEN_CELL_MAX_COMBINING];
    unsigned char combining_count;
    unsigned char attribute;
} ScreenCell;

ScreenCell screen_cell(rune character, unsigned char attribute);
bool screen_cell_equals(const ScreenCell *a, const ScreenCell *b);

#endif
