#ifndef BLITE_PROMPT_ANSWER_H
#define BLITE_PROMPT_ANSWER_H

#include "foundation/int_list.h"
#include "terminals/input_event.h"

/*
 * The text being typed at a prompt. While the default answer is still
 * "fresh", typing replaces it; editing keys keep it.
 */
typedef struct PromptAnswer
{
    IntList text;
    int cursor;
    int fresh;
} PromptAnswer;

void prompt_answer_init(PromptAnswer *answer, const char *default_answer);
void prompt_answer_free(PromptAnswer *answer);
/* The answer as a malloc'd UTF-8 string. */
char *prompt_answer_text(const PromptAnswer *answer);
void prompt_answer_keep_editing(PromptAnswer *answer);
void prompt_answer_replace(PromptAnswer *answer, const char *text);
void prompt_answer_insert(PromptAnswer *answer, const int *characters, int count);
void prompt_answer_type(PromptAnswer *answer, const int *characters, int count);
void prompt_answer_edit(PromptAnswer *answer, const InputEvent *input);

#endif
