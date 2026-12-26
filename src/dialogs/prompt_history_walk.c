#include "prompt_history_walk.h"

#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"

void prompt_history_walk_init(PromptHistoryWalk *self, const StringList *answers)
{
    self->answers = answers;
    self->index = answers->length;
    self->kept_at = answers->length;
    self->kept = NULL;
}

void prompt_history_walk_free(PromptHistoryWalk *self)
{
    free(self->kept);
    self->kept = NULL;
}

const char *prompt_history_walk_older(PromptHistoryWalk *self, const char *shown)
{
    if (self->kept != NULL && self->index == self->kept_at)
    {
        /* Back at the kept text, which may have been changed since: start again from what is shown now. */
        free(self->kept);
        self->kept = NULL;
    }
    if (self->kept == NULL)
    {
        int count = self->answers->length;
        int kept_at = count;
        if (count > 0 && strcmp(self->answers->data[count - 1], shown) == 0)
            kept_at = count - 1;
        if (kept_at == 0)
            return NULL;
        self->kept = mem_strdup(shown);
        self->kept_at = kept_at;
        self->index = kept_at;
    }
    if (self->index == 0)
        return NULL;
    self->index--;
    return self->answers->data[self->index];
}

const char *prompt_history_walk_newer(PromptHistoryWalk *self)
{
    if (self->kept == NULL || self->index == self->kept_at)
        return NULL;
    self->index++;
    return self->index == self->kept_at ? self->kept : self->answers->data[self->index];
}
