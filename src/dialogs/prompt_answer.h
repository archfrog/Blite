#ifndef BLITE_PROMPT_ANSWER_H
#define BLITE_PROMPT_ANSWER_H

#include <stdbool.h>

#include "foundation/rune_list.h"
#include "terminals/input_event.h"

/*
 * The text being typed at a prompt. While the default answer is still
 * "fresh", typing replaces it; editing keys keep it.
 */
typedef struct PromptAnswer
{
    RuneList text;
    int cursor;
    bool fresh;
} PromptAnswer;

void prompt_answer_init(PromptAnswer *self, const char *default_answer);
void prompt_answer_free(PromptAnswer *self);
/* The answer as a malloc'd UTF-8 string. */
char *prompt_answer_text(const PromptAnswer *self);
void prompt_answer_keep_editing(PromptAnswer *self);
void prompt_answer_replace(PromptAnswer *self, const char *text);
void prompt_answer_insert(PromptAnswer *self, const rune *characters, int count);
void prompt_answer_type(PromptAnswer *self, const rune *characters, int count);
void prompt_answer_edit(PromptAnswer *self, const InputEvent *input);

#endif
