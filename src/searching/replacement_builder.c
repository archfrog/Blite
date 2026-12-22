#include "replacement_builder.h"

#include <stdlib.h>

#include "foundation/utf8.h"

static void append_group(RuneList *output, int brief_group, const CompiledPattern *pattern, const SearchMatch *match)
{
    if (brief_group >= pattern->groups.length)
    {
        return;
    }
    int regex_group = pattern->groups.data[brief_group];
    if (regex_group >= match->group_texts.length)
    {
        return;
    }
    if (match->group_found.data[regex_group])
    {
        const RuneList *group = &match->group_texts.data[regex_group];
        runelist_add_range(output, group->data, group->length);
    }
}

void replacement_build(const char *replacement, const CompiledPattern *pattern, const SearchMatch *match,
                       bool regular_expressions, RuneList *text, int *cursor_index)
{
    int length;
    rune *source = utf8_code_points(replacement, &length);
    *cursor_index = -1;
    if (!regular_expressions)
    {
        runelist_add_range(text, source, length);
        free(source);
        return;
    }
    for (int i = 0; i < length; i++)
    {
        rune c = source[i];
        if (c != '\\' || i + 1 >= length)
        {
            runelist_add(text, c);
            continue;
        }
        i++;
        rune escaped = source[i];
        if (escaped >= '0' && escaped <= '9')
        {
            append_group(text, escaped - '0', pattern, match);
        }
        else if (escaped == 'c')
        {
            *cursor_index = text->length;
        }
        else if (escaped == 't')
        {
            runelist_add(text, '\t');
        }
        else if (escaped == 'n')
        {
            runelist_add(text, '\n');
        }
        else
        {
            runelist_add(text, escaped);
        }
    }
    free(source);
}
