#ifndef BLITE_PROMPT_HISTORY_H
#define BLITE_PROMPT_HISTORY_H

#include "foundation/string_list.h"
#include "foundation/string_map.h"

/* Earlier answers to prompts, kept separately per kind (search, file name, ...). */
typedef struct PromptHistory
{
    StringMap *entries; /* kind -> StringList* (owned) */
    StringList kinds;
} PromptHistory;

void prompt_history_init(PromptHistory *self);
void prompt_history_free(PromptHistory *self);
StringList *prompt_history_for(PromptHistory *self, const char *kind);
void prompt_history_add(PromptHistory *self, const char *kind, const char *answer);

#endif
