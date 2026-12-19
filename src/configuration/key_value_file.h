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
 * Lines end in LF, CRLF or CR; blank lines, and spaces and tabs around names, keys and values, are ignored. '#' and ';' start a
 * comment that runs to the end of the line: at the start of a line, after a section's name, after a quoted string, and in an
 * unquoted value at its start or after a blank ("a#b" is a value; quote one that needs " #"). Keys are letters, digits, '-'
 * and '_'. A line that doesn't fit (a bad key, an unterminated or badly escaped string, text other than a comment after the
 * closing quote, a key before the first section) is skipped and counted, so one damaged line costs only its own value.
 *
 * Each section also records where its text lies in the parsed text (from its "[name]" line up to the next one), so a program
 * can copy sections it does not understand back unchanged.
 */
typedef struct KeyValueFile KeyValueFile;

/* Parses `length` bytes of `text` (it need not be NUL-terminated). */
KeyValueFile *key_value_file_parse(const char *text, size_t length);
void key_value_file_free(KeyValueFile *self);
int key_value_file_section_count(const KeyValueFile *self);
/* The sections in file order; valid while the file lives. */
const KeyValueSection *key_value_file_section(const KeyValueFile *self, int index);
/* The length of the text before the first section (comments, blank and skipped lines): all of it if there is no section. */
size_t key_value_file_preamble_length(const KeyValueFile *self);
/* The number of lines that were skipped because they could not be parsed. */
int key_value_file_skipped_lines(const KeyValueFile *self);

#endif
