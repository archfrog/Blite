#include "compiled_pattern.h"

#include <stdlib.h>

#include "brief_pattern_translator.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"

CompiledPattern *compiled_pattern_compile(const char *pattern, const SearchSettings *settings, const char **error)
{
    CompiledPattern *self = mem_zalloc(sizeof(CompiledPattern));
    self->cursor_group = -1;
    intlist_init(&self->groups);
    char *regex;
    if (settings->regular_expressions)
    {
        TranslatedPattern translated;
        brief_pattern_translate(pattern, &translated);
        if (translated.pattern == NULL)
        {
            *error = translated.error;
            translated_pattern_free(&translated);
            free(self);
            return NULL;
        }
        regex = translated.pattern;
        translated.pattern = NULL;
        self->cursor_group = translated.cursor_group;
        self->groups = translated.groups;
        intlist_init(&translated.groups);
        self->can_match_newline = translated.can_match_newline;
        translated_pattern_free(&translated);
    }
    else
    {
        StringBuilder escaped;
        sb_init(&escaped);
        regex_escape(pattern, &escaped);
        regex = sb_take(&escaped);
    }
    int options = REGEX_MULTILINE;
    if (!settings->case_sensitive)
    {
        options |= REGEX_IGNORE_CASE;
    }
    self->regex = regex_compile(regex, options, error);
    free(regex);
    if (self->regex == NULL)
    {
        intlist_free(&self->groups);
        free(self);
        return NULL;
    }
    return self;
}

void compiled_pattern_free(CompiledPattern *self)
{
    if (self == NULL)
    {
        return;
    }
    regex_free(self->regex);
    intlist_free(&self->groups);
    free(self);
}
