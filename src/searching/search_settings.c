#include "search_settings.h"

#include <stdlib.h>

#include "foundation/memory.h"

void search_settings_init(SearchSettings *self)
{
    self->regular_expressions = 1;
    self->case_sensitive = 1;
    self->search_pattern = mem_strdup("");
    self->search_backward = 0;
    self->translate_pattern = mem_strdup("");
    self->replacement = mem_strdup("");
    self->translate_backward = 0;
}

void search_settings_free(SearchSettings *self)
{
    free(self->search_pattern);
    free(self->translate_pattern);
    free(self->replacement);
}

void search_settings_set(char **field, const char *value)
{
    char *copy = mem_strdup(value);
    free(*field);
    *field = copy;
}
