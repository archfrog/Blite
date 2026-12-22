#ifndef BLITE_TEXT_RANGE_H
#define BLITE_TEXT_RANGE_H

#include <stdbool.h>

#include "documents/text_position.h"

/* True if the character at (line, index) lies in [start, end). */
bool text_range_contains(TextPosition start, TextPosition end, int line, int index);

#endif
