#ifndef BLITE_WILDCARDS_H
#define BLITE_WILDCARDS_H

#include <stdbool.h>

#include "foundation/string_list.h"

/*
 * Expands file name patterns such as *.cs, also in folder names (all .cs
 * files in folders starting with A: A*, a separator, then *.cs):
 *   *       any characters        ?  one character
 *   [a-z]   one of these          [!a-z] one character not among these
 *   **      any number of folders (as a whole path segment)
 * Names starting with "." only match a pattern that starts with ".".
 * Matching ignores case on Windows. The shell expands patterns on Linux
 * before Blite sees them; CMD.EXE leaves that to the program.
 */
bool wildcards_has_wildcards(const char *pattern);
/* The files matching a pattern, sorted; adds nothing if none match. */
void wildcards_expand(const char *pattern, StringList *files);

#endif
