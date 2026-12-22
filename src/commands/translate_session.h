#ifndef BLITE_TRANSLATE_SESSION_H
#define BLITE_TRANSLATE_SESSION_H

#include <stdbool.h>

#include "core/editor.h"
#include "searching/compiled_pattern.h"
#include "searching/search_settings.h"

/*
 * One translate (search and replace) run: asks "Change [Yes|No|Global|One]?"
 * for each match (unless Global was chosen), stays inside a marked block (which
 * it locks, so that it can be translated again), and reports how many occurrences were changed.
 */
void translate_session_run(Editor *editor, const CompiledPattern *pattern, const SearchSettings *options, bool backward);

#endif
