#ifndef BLITE_HELPER_PROGRAM_H
#define BLITE_HELPER_PROGRAM_H

#ifndef _WIN32

#include <stdbool.h>
#include <stddef.h>

#include "foundation/string_builder.h"

/*
 * Runs a program (found with PATH; `arguments` starts with its name and ends with NULL) apart from the terminal, and waits for it
 * to end, at most `timeout_ms` milliseconds. It gets `input` on its standard input; what it writes is added to `output` (NULL: not
 * wanted). Returns true if it ended in time and without an error. A program that is too slow is stopped. Children it leaves
 * running are left alone.
 */
bool helper_program_run(const char *const arguments[], const char *input, size_t length, StringBuilder *output, int timeout_ms);

#endif

#endif
