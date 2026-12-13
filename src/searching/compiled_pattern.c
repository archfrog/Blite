#include "compiled_pattern.h"

#include <stdlib.h>

#include "brief_pattern_translator.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"

CompiledPattern *compiled_pattern_compile(const char *pattern, const SearchSettings *settings, const char **error)
{
    CompiledPattern *compiled = mem_zalloc(sizeof(CompiledPattern));
    compiled->cursor_group = -1;
    intlist_init(&compiled->groups);
    char *regex;
    if (settings->regular_expressions)
    {
        TranslatedPattern translated;
        brief_pattern_translate(pattern, &translated);
        if (translated.pattern == NULL)
        {
            *error = translated.error;
            translated_pattern_free(&translated);
            free(compiled);
            return NULL;
        }
        regex = translated.pattern;
        translated.pattern = NULL;
        compiled->cursor_group = translated.cursor_group;
        compiled->groups = translated.groups;
        intlist_init(&translated.groups);
        compiled->can_match_newline = translated.can_match_newline;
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
    compiled->regex = regex_compile(regex, options, error);
    free(regex);
    if (compiled->regex == NULL)
    {
        intlist_free(&compiled->groups);
        free(compiled);
        return NULL;
    }
    return compiled;
}

void compiled_pattern_free(CompiledPattern *pattern)
{
    if (pattern == NULL)
    {
        return;
    }
    regex_free(pattern->regex);
    intlist_free(&pattern->groups);
    free(pattern);
}
