#include "replacement_builder.h"

#include <stdlib.h>

#include "foundation/utf8.h"

static void append_group(IntList *output, int brief_group, const CompiledPattern *pattern, const SearchMatch *match)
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
        const IntList *group = &match->group_texts.data[regex_group];
        intlist_add_range(output, group->data, group->length);
    }
}

void replacement_build(const char *replacement, const CompiledPattern *pattern, const SearchMatch *match,
                       bool regular_expressions, IntList *text, int *cursor_index)
{
    int length;
    int *source = utf8_code_points(replacement, &length);
    *cursor_index = -1;
    if (!regular_expressions)
    {
        intlist_add_range(text, source, length);
        free(source);
        return;
    }
    for (int i = 0; i < length; i++)
    {
        int c = source[i];
        if (c != '\\' || i + 1 >= length)
        {
            intlist_add(text, c);
            continue;
        }
        i++;
        int escaped = source[i];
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
            intlist_add(text, '\t');
        }
        else if (escaped == 'n')
        {
            intlist_add(text, '\n');
        }
        else
        {
            intlist_add(text, escaped);
        }
    }
    free(source);
}
