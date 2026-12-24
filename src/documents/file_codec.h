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
/*
 * Appends the lines to `output` as a file holds them, each followed by its own line ending, `endings[i]`, or by `line_ending` if
 * `endings` is NULL (the last line only if `final_line_ending`). Returns false, with `output` incomplete, if `latin1` is true and
 * a line holds a character above U+00FF, which Latin-1 can't hold: such a character is never written as something else.
 */
bool file_codec_encode(const RuneList *lines, int line_count, bool final_line_ending, const LineEnding *endings,
                       LineEnding line_ending, bool latin1, bool byte_order_mark, StringBuilder *output);
/* The index of the first line holding a character that Latin-1 can't hold (above U+00FF), or -1 if Latin-1 holds them all. */
int file_codec_first_line_beyond_latin1(const RuneList *lines, int line_count);

#endif
