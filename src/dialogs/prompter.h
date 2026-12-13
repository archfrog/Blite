#ifndef BLITE_PROMPTER_H
#define BLITE_PROMPTER_H

#include "core/editor.h"
#include "prompt_history.h"
#include "tiling/direction.h"

/*
 * Questions on the status line: a text answer (with history on Up/Down,
 * Tab file name completion, Ins pastes the scrap's first line), a single
 * letter, or a direction (arrow key).
 */
typedef struct Prompter
{
    Editor *editor;
    PromptHistory history;
} Prompter;

Prompter *prompter_new(Editor *editor);
void prompter_free(Prompter *prompter);
void prompter_draw_prompt_line(Prompter *prompter, const char *label, const int *answer, int length, int cursor);
/* The answer (malloc'd), or NULL if Esc was pressed. */
char *prompter_ask(Prompter *prompter, const char *label, const char *default_answer, const char *history_kind,
                   int complete_file_names);
/* One of the letters in `allowed` (lowercased), 'n' for Enter if allowed, or 0 for Esc. */
int prompter_ask_letter(Prompter *prompter, const char *question, const char *allowed);
/* An arrow key; returns 0 for any other key. */
int prompter_ask_direction(Prompter *prompter, const char *question, Direction *direction);

#endif
