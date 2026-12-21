#ifndef BLITE_DECODED_TEXT_H
#define BLITE_DECODED_TEXT_H

/* A file's text after decoding. Owns `code_points`. */
typedef struct DecodedText
{
    int *code_points;
    int length;
    int is_latin1;
    int has_byte_order_mark;
} DecodedText;

#endif
