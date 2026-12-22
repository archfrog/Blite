#ifndef BLITE_PROMPTER_H
#define BLITE_PROMPTER_H

#include <stdbool.h>

#include "completion_list.h"
#include "core/editor.h"
#include "foundation/rune.h"
#include "prompt_history.h"
#include "tiling/direction.h"

/*
 * Questions on the status line: a text answer (with history on Up/Down,
 * completion on Tab, Ins pastes the scrap's first line), a single
 * letter, or a direction (arrow key).
 */
typedef struct Prompter
{
    Editor *editor;
    PromptHistory history;
} Prompter;

Prompter *prompter_new(Editor *editor);
void prompter_free(Prompter *self);
void prompter_draw_prompt_line(Prompter *self, const char *label, const rune *answer, int length, int cursor);
/*
 * The answer (malloc'd), or NULL if Esc was pressed. With a `completer` (NULL: none), Tab completes the answer as far as possible,
 * and shows a list to choose from if it can't get any further.
 */
char *prompter_ask(Prompter *self, const char *label, const char *default_answer, const char *history_kind,
                   const Completer *completer);
/* One of the letters in `allowed` (lowercased), 'n' for Enter if allowed, or 0 for Esc. */
rune prompter_ask_letter(Prompter *self, const char *question, const char *allowed);
/* An arrow key; returns false for any other key. */
bool prompter_ask_direction(Prompter *self, const char *question, Direction *direction);

#endif
