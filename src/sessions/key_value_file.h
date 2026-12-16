#ifndef BLITE_KEY_VALUE_FILE_H
#define BLITE_KEY_VALUE_FILE_H

#include <stddef.h>

#include "key_value_section.h"

/*
 * A parsed key = value file, as written by KeyValueWriter:
 *
 *     # comment
 *     [section]
 *     key = word
 *     key = "quoted \"text\" with \\ \t \n \r \xHH escapes"
 *
 * Lines end in LF, CRLF or CR; spaces and tabs around names, keys and values are ignored; blank lines and lines starting with
 * '#' or ';' are comments. Keys are letters, digits, '-' and '_'. A line that doesn't fit (a bad key, an unterminated or
 * badly escaped string, text after the closing quote, a key before the first section) is skipped and counted, so one damaged
 * line costs only its own value.
 */
typedef struct KeyValueFile KeyValueFile;

/* Parses `length` bytes of `text` (it need not be NUL-terminated). */
KeyValueFile *key_value_file_parse(const char *text, size_t length);
void key_value_file_free(KeyValueFile *file);
int key_value_file_section_count(const KeyValueFile *file);
/* The sections in file order; valid while the file lives. */
const KeyValueSection *key_value_file_section(const KeyValueFile *file, int index);
/* The number of lines that were skipped because they could not be parsed. */
int key_value_file_skipped_lines(const KeyValueFile *file);

#endif
