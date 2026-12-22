#ifndef BLITE_FILE_CODEC_H
#define BLITE_FILE_CODEC_H

#include <stdbool.h>
#include <stddef.h>

#include "decoded_text.h"
#include "foundation/rune_list.h"
#include "foundation/string_builder.h"
#include "line_ending.h"

/*
 * Reads and writes file contents: UTF-8 (with or without a byte order mark);
 * files that are not valid UTF-8 are read and written as Latin-1, byte for byte.
 */
DecodedText file_codec_decode(const char *data, size_t length);
void file_codec_encode(const RuneList *lines, int line_count, bool final_line_ending, LineEnding line_ending, bool latin1,
                       bool byte_order_mark, StringBuilder *output);

#endif
