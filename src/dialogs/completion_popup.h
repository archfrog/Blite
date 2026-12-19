#ifndef BLITE_COMPLETION_POPUP_H
#define BLITE_COMPLETION_POPUP_H

#include "completion_list.h"
#include "core/editor.h"

/*
 * Shows the completions of `answer` in a list to choose from. Typing more of the name shortens the list, and Backspace takes that
 * back. `label` is the question that is being answered. Returns the completed answer (malloc'd), or NULL if Esc was pressed.
 */
char *completion_popup_choose(Editor *editor, const char *label, const char *answer, const Completer *completer);

#endif
