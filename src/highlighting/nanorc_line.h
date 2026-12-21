#ifndef BLITE_NANORC_LINE_H
#define BLITE_NANORC_LINE_H

#include "foundation/string_list.h"

/*
 * Splits a nanorc line into words. A word may contain quoted parts; as in
 * nano, a quote only ends a quoted part when followed by a blank or the end
 * of the line, so patterns may contain quotes.
 */
void nanorc_line_split(const char *line, StringList *words);

#endif
