#include "prompt_history.h"

#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"

void prompt_history_init(PromptHistory *history)
{
    history->entries = strmap_new();
    strlist_init(&history->kinds);
}

void prompt_history_free(PromptHistory *history)
{
    for (int i = 0; i < history->kinds.length; i++)
    {
        StringList *list = strmap_get(history->entries, history->kinds.data[i]);
        strlist_free(list);
        free(list);
    }
    strlist_free(&history->kinds);
    strmap_free(history->entries);
}

StringList *prompt_history_for(PromptHistory *history, const char *kind)
{
    StringList *list = strmap_get(history->entries, kind);
    if (list == NULL)
    {
        list = mem_alloc(sizeof(StringList));
        strlist_init(list);
        strmap_set(history->entries, kind, list);
        strlist_add(&history->kinds, kind);
    }
    return list;
}

void prompt_history_add(PromptHistory *history, const char *kind, const char *answer)
{
    StringList *list = prompt_history_for(history, kind);
    if (answer[0] != '\0' && (list->length == 0 || strcmp(list->data[list->length - 1], answer) != 0))
    {
        strlist_add(list, answer);
    }
}
