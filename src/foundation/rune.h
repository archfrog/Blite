#ifndef BLITE_RUNE_H
#define BLITE_RUNE_H

#include <stdint.h>

/*
 * One character: a Unicode code point (0 to 0x10FFFF), as Go's rune and C#'s Rune. Signed, as some functions give -1 for "no
 * character".
 */
typedef int32_t rune;

#endif
