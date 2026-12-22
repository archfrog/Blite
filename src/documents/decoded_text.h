#ifndef BLITE_DECODED_TEXT_H
#define BLITE_DECODED_TEXT_H

#include <stdbool.h>

#include "foundation/rune.h"

/* A file's text after decoding. Owns `code_points`. */
typedef struct DecodedText
{
    rune *code_points;
    int length;
    bool is_latin1;
    bool has_byte_order_mark;
} DecodedText;

#endif
