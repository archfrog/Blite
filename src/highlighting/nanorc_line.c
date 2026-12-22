#include "nanorc_line.h"

#include <stdbool.h>
#include <string.h>

#include "foundation/string_builder.h"

static bool is_blank(char c)
{
    return c == ' ' || c == '\t';
}

static bool is_closing_quote(const char *line, size_t length, size_t i)
{
    return line[i] == '"' && (i + 1 == length || is_blank(line[i + 1]));
}

void nanorc_line_split(const char *line, StringList *words)
{
    size_t length = strlen(line);
    size_t i = 0;
    while (i < length)
    {
        while (i < length && is_blank(line[i]))
        {
            i++;
        }
        if (i >= length)
        {
            break;
        }
        StringBuilder word;
        sb_init(&word);
        while (i < length && !is_blank(line[i]))
        {
            if (line[i] == '"')
            {
                i++;
                while (i < length && !is_closing_quote(line, length, i))
                {
                    sb_append_char(&word, line[i]);
                    i++;
                }
                i++;
            }
            else
            {
                sb_append_char(&word, line[i]);
                i++;
            }
        }
        strlist_add_owned(words, sb_take(&word));
    }
}
