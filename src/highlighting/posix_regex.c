#include "posix_regex.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "foundation/string_builder.h"

/* Escape letters that mean something to the regex engine; other escaped letters are taken literally. */
static const char *engine_escapes = "abBtrvfnedDwWsSpPxucAzZG";

Regex *posix_regex_compile(const char *pattern, bool ignore_case)
{
    char *converted = posix_regex_convert(pattern);
    Regex *regex = regex_compile(converted, ignore_case ? REGEX_IGNORE_CASE : 0, NULL);
    free(converted);
    return regex;
}

/* `next` is the text after the escaped letter. */
static void convert_escape(char escaped, const char *next, StringBuilder *output)
{
    if (escaped == '<' || escaped == '>')
    {
        sb_append(output, "\\b");
        return;
    }
    if (escaped == '`')
    {
        sb_append(output, "\\G"); /* start of the searched text */
        return;
    }
    if (escaped == '\'')
    {
        sb_append(output, "\\z");
        return;
    }
    if (escaped >= '0' && escaped <= '9')
    {
        sb_append_char(output, '\\'); /* back-reference */
        sb_append_char(output, escaped);
        return;
    }
    if (escaped == 'x' && !(isxdigit((unsigned char)next[0]) && isxdigit((unsigned char)next[1])))
    {
        sb_append_char(output, escaped);
        return;
    }
    if ((isalpha((unsigned char)escaped) || escaped == '_') && strchr(engine_escapes, escaped) == NULL)
    {
        sb_append_char(output, escaped);
        return;
    }
    sb_append_char(output, '\\');
    sb_append_char(output, escaped);
}

static const char *character_class(const char *name)
{
    static const char *names[] =
    {
        "alpha", "\\p{L}", "digit", "0-9", "alnum", "\\p{L}\\p{Nd}", "upper", "\\p{Lu}",
        "lower", "\\p{Ll}", "space", "\\s", "blank", " \\t", "punct", "\\p{P}\\p{S}",
        "xdigit", "0-9A-Fa-f", "cntrl", "\\p{Cc}", "print", "\\P{Cc}",
        "graph", "\\p{L}\\p{M}\\p{N}\\p{P}\\p{S}", "word", "\\w", "<", "\\w", ">", "\\w",
    };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i += 2)
    {
        if (strcmp(names[i], name) == 0)
        {
            return names[i + 1];
        }
    }
    return "";
}

static void append_escaped(StringBuilder *output, const char *text, size_t length)
{
    for (size_t i = 0; i < length; i++)
    {
        if (strchr("\\*+?|{[()^$.# ", text[i]) != NULL)
        {
            sb_append_char(output, '\\');
        }
        sb_append_char(output, text[i]);
    }
}

/*
 * Converts a bracket expression starting at `start`; returns the index after
 * it. In POSIX a backslash inside brackets is literal.
 */
static size_t convert_bracket(const char *pattern, size_t start, StringBuilder *output)
{
    size_t length = strlen(pattern);
    size_t i = start + 1;
    StringBuilder set;
    sb_init(&set);
    sb_append_char(&set, '[');
    if (i < length && pattern[i] == '^')
    {
        sb_append_char(&set, '^');
        i++;
    }
    if (i < length && pattern[i] == ']')
    {
        sb_append(&set, "\\]");
        i++;
    }
    while (i < length)
    {
        char c = pattern[i];
        if (c == ']')
        {
            sb_append(output, sb_text(&set));
            sb_append_char(output, ']');
            sb_free(&set);
            return i + 1;
        }
        if (c == '[' && i + 1 < length && (pattern[i + 1] == ':' || pattern[i + 1] == '=' || pattern[i + 1] == '.'))
        {
            char kind = pattern[i + 1];
            char terminator[3] = { kind, ']', '\0' };
            const char *end = strstr(pattern + i + 2, terminator);
            if (end != NULL)
            {
                size_t name_length = (size_t)(end - (pattern + i + 2));
                if (kind == ':')
                {
                    char name[16];
                    size_t copy = name_length < sizeof(name) - 1 ? name_length : sizeof(name) - 1;
                    memcpy(name, pattern + i + 2, copy);
                    name[copy] = '\0';
                    sb_append(&set, character_class(name));
                }
                else
                {
                    append_escaped(&set, pattern + i + 2, name_length);
                }
                i = (size_t)(end - pattern) + 2;
                continue;
            }
        }
        if (c == '\\' || c == '[' || c == '^')
        {
            sb_append_char(&set, '\\');
        }
        sb_append_char(&set, c);
        i++;
    }
    /* No closing bracket: the "[" is literal. */
    sb_free(&set);
    sb_append(output, "\\[");
    return start + 1;
}

char *posix_regex_convert(const char *pattern)
{
    StringBuilder output;
    sb_init(&output);
    size_t length = strlen(pattern);
    int depth = 0;
    size_t i = 0;
    while (i < length)
    {
        char c = pattern[i];
        if (c == '(')
        {
            depth++;
            if (strncmp(pattern + i, "(?P<", 4) == 0)
            {
                sb_append(&output, "(?<"); /* Go/Python-style named group */
                i += 4;
            }
            else
            {
                sb_append_char(&output, c);
                i++;
            }
        }
        else if (c == ')')
        {
            if (depth == 0)
            {
                sb_append(&output, "\\)"); /* An unmatched ")" is literal in POSIX. */
            }
            else
            {
                depth--;
                sb_append_char(&output, c);
            }
            i++;
        }
        else if (c == '\\' && i + 1 < length)
        {
            convert_escape(pattern[i + 1], pattern + i + 2, &output);
            i += 2;
        }
        else if (c == '[')
        {
            i = convert_bracket(pattern, i, &output);
        }
        else
        {
            sb_append_char(&output, c);
            i++;
        }
    }
    return sb_take(&output);
}
