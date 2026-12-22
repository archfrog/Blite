#ifndef BLITE_KEY_VALUE_WRITER_H
#define BLITE_KEY_VALUE_WRITER_H

#include <stdbool.h>
#include <stddef.h>

#include "foundation/string_builder.h"

/*
 * Builds the text of a key = value file (the format is described in key_value_file.h). Sections are separated by a blank
 * line. Strings are always quoted, with '"', '\\', tab, LF and CR escaped and other control characters written as \xHH, so
 * every value stays on one line whatever bytes it holds.
 */
typedef struct KeyValueWriter
{
    StringBuilder text;
} KeyValueWriter;

void key_value_writer_init(KeyValueWriter *self);
void key_value_writer_free(KeyValueWriter *self);
/* A "# text" line; `text` must be a single line. */
void key_value_writer_comment(KeyValueWriter *self, const char *text);
void key_value_writer_section(KeyValueWriter *self, const char *name);
void key_value_writer_string(KeyValueWriter *self, const char *key, const char *value);
void key_value_writer_int(KeyValueWriter *self, const char *key, int value);
/* An unquoted word such as "yes" or "side-by-side"; it must not need quoting. */
void key_value_writer_word(KeyValueWriter *self, const char *key, const char *word);
void key_value_writer_yes_no(KeyValueWriter *self, const char *key, int value);
/*
 * Copies `length` bytes of lines taken from another key = value file (a section that is kept as it was), after a blank line
 * if text precedes it. Line ends become LF and blank lines at the end are dropped, so copying a file's blocks again and again
 * does not make it grow. Returns true, or false if the block was blank and nothing was written.
 */
bool key_value_writer_block(KeyValueWriter *self, const char *text, size_t length);
/* The text so far; valid until the writer changes. */
const char *key_value_writer_text(const KeyValueWriter *self);
size_t key_value_writer_length(const KeyValueWriter *self);

#endif
