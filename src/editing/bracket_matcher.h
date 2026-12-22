#ifndef BLITE_BRACKET_MATCHER_H
#define BLITE_BRACKET_MATCHER_H

#include <stdbool.h>

#include "documents/text_position.h"
#include "foundation/rune_list.h"

/*
 * Finds brackets for Alt+Shift+Left and Alt+Shift+Right: (), [] and {}. A bracket of one kind only pairs with one of the same
 * kind, and one without a partner on the way is passed over. Brackets in strings ("...", on one line, with \" inside) and
 * character literals ('(') don't count; those in comments do, as the syntax files don't say which colors comments are.
 */

/*
 * Forward from `from` (a place in `lines`, which has `line_count` lines): on an opening bracket, the bracket that closes it;
 * elsewhere, the closing bracket of the pair around `from`. Returns false, and leaves *found alone, if there is none.
 */
bool bracket_matcher_forward(const RuneList *lines, int line_count, TextPosition from, TextPosition *found);

/* True for a bracket that starts a pair in that direction: an opening one forward, a closing one backward. */
bool bracket_matcher_starts_pair(rune c, bool is_forward);

/* As bracket_matcher_forward, backward: from a closing bracket to the one that opens it, else to the opening of the pair. */
bool bracket_matcher_backward(const RuneList *lines, int line_count, TextPosition from, TextPosition *found);

#endif
