#include "search_settings.h"

#include <stdlib.h>

#include "foundation/memory.h"

void search_settings_init(SearchSettings *settings)
{
    settings->regular_expressions = 1;
    settings->case_sensitive = 1;
    settings->search_pattern = mem_strdup("");
    settings->search_backward = 0;
    settings->translate_pattern = mem_strdup("");
    settings->replacement = mem_strdup("");
    settings->translate_backward = 0;
}

void search_settings_free(SearchSettings *settings)
{
    free(settings->search_pattern);
    free(settings->translate_pattern);
    free(settings->replacement);
}

void search_settings_set(char **field, const char *value)
{
    char *copy = mem_strdup(value);
    free(*field);
    *field = copy;
}
