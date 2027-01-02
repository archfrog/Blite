#ifndef BLITE_COMPLETION_POPUP_H
#define BLITE_COMPLETION_POPUP_H

#include <stdbool.h>

#include "completion_list.h"
#include "core/editor.h"

/* What was chosen from the list. */
typedef struct CompletionChoice
{
    char *answer;         /* the completed answer (malloc'd), or NULL if Esc was pressed */
    bool answers_question; /* A complete name was chosen, and the completer's chooses_answer is set. */
} CompletionChoice;

/*
 * Shows the completions of `answer` in a list to choose from. Typing more of the name shortens the list, and Backspace takes that
 * back. With a completer that lists folders, it is a navigator, as a panel of Midnight Commander: choosing a folder shows what
 * is in it, and ".." at the top (or Backspace with no letters typed) goes to the folder above, any folder up to the root. A folder
 * with nothing to list stays open, with a line that says so: Enter there makes the folder the answer. `label` is the question
 * that is being answered; `selected` is the name to select at first, or NULL for the first one.
 */
CompletionChoice completion_popup_choose(Editor *editor, const char *label, const char *answer, const Completer *completer,
                                         const char *selected);

#endif
