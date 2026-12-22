#ifndef BLITE_POSIX_REGEX_H
#define BLITE_POSIX_REGEX_H

#include <stdbool.h>

#include "regex/regex.h"

/* Converts the POSIX extended regular expressions used by nano to Blite's regex syntax. */

/* Compiles a nano pattern; returns NULL if it cannot be used. */
Regex *posix_regex_compile(const char *pattern, bool ignore_case);
/* The converted pattern (malloc'd). */
char *posix_regex_convert(const char *pattern);

#endif
