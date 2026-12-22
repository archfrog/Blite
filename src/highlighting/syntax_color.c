#include "syntax_color.h"

#include <ctype.h>
#include <string.h>

static void copy_lower(char *target, size_t size, const char *source, size_t length)
{
    size_t used = 0;
    for (size_t i = 0; i < length && used + 1 < size; i++)
    {
        target[used++] = (char)tolower((unsigned char)source[i]);
    }
    target[used] = '\0';
}

SyntaxColor syntax_color_parse(const char *text)
{
    SyntaxColor color;
    color.bold = false;
    color.italic = false;
    for (;;)
    {
        if (strncmp(text, "bold,", 5) == 0)
        {
            color.bold = true;
            text += 5;
        }
        else if (strncmp(text, "italic,", 7) == 0)
        {
            color.italic = true;
            text += 7;
        }
        else
        {
            break;
        }
    }
    const char *comma = strchr(text, ',');
    if (comma == NULL)
    {
        copy_lower(color.foreground, sizeof(color.foreground), text, strlen(text));
        color.background[0] = '\0';
    }
    else
    {
        copy_lower(color.foreground, sizeof(color.foreground), text, (size_t)(comma - text));
        copy_lower(color.background, sizeof(color.background), comma + 1, strlen(comma + 1));
    }
    return color;
}

bool syntax_color_has_background(const SyntaxColor *self)
{
    return self->background[0] != '\0' && strcmp(self->background, "normal") != 0;
}
