#include "prompt_history.h"

#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"

void prompt_history_init(PromptHistory *self)
{
    self->entries = strmap_new();
    strlist_init(&self->kinds);
}

void prompt_history_free(PromptHistory *self)
{
    for (int i = 0; i < self->kinds.length; i++)
    {
        StringList *list = strmap_get(self->entries, self->kinds.data[i]);
        strlist_free(list);
        free(list);
    }
    strlist_free(&self->kinds);
    strmap_free(self->entries);
}

StringList *prompt_history_for(PromptHistory *self, const char *kind)
{
    StringList *list = strmap_get(self->entries, kind);
    if (list == NULL)
    {
        list = mem_alloc(sizeof(StringList));
        strlist_init(list);
        strmap_set(self->entries, kind, list);
        strlist_add(&self->kinds, kind);
    }
    return list;
}

void prompt_history_add(PromptHistory *self, const char *kind, const char *answer)
{
    StringList *list = prompt_history_for(self, kind);
    if (answer[0] != '\0' && (list->length == 0 || strcmp(list->data[list->length - 1], answer) != 0))
    {
        strlist_add(list, answer);
    }
}
