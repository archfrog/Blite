#include "line_start.h"

#include <stddef.h>
#include <string.h>

/* A longer number before a "." is more likely a year at the end of a sentence than a list item. */
#define MAX_LIST_DIGITS 3
#define BULLET 0x2022
#define FIRST_BOX_DRAWING 0x2500
#define LAST_BOX_DRAWING 0x257F

static bool is_ascii_digit(rune character)
{
    return character >= '0' && character <= '9';
}

static bool is_ascii_letter(rune character)
{
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
}

static bool is_end_of_word(const rune *text, int index, int end)
{
    return index >= end || line_start_is_blank(text[index]);
}

bool line_start_is_blank(rune character)
{
    return character == ' ' || character == '\t';
}

int line_start_skip_blanks(const rune *text, int start, int end)
{
    while (start < end && line_start_is_blank(text[start]))
    {
        start++;
    }
    return start;
}

bool line_start_has_words(const rune *text, int start, int end)
{
    for (int i = start; i < end; i++)
    {
        rune character = text[i];
        if (is_ascii_letter(character) || is_ascii_digit(character))
        {
            return true;
        }
        if (character >= 128 && character != BULLET && (character < FIRST_BOX_DRAWING || character > LAST_BOX_DRAWING))
        {
            return true;
        }
    }
    return false;
}

int line_start_list_marker(const rune *text, int start, int end)
{
    if (start >= end)
    {
        return 0;
    }
    rune first = text[start];
    if (first == '*' || first == '-' || first == '+' || first == BULLET)
    {
        return is_end_of_word(text, start + 1, end) ? 1 : 0;
    }
    int i = start;
    while (i < end && i - start < MAX_LIST_DIGITS && is_ascii_digit(text[i]))
    {
        i++;
    }
    bool is_number = i > start;
    if (!is_number && is_ascii_letter(first))
    {
        i++;
    }
    if (i == start || i >= end || !(text[i] == ')' || (is_number && text[i] == '.')))
    {
        return 0;
    }
    return is_end_of_word(text, i + 1, end) ? i + 1 - start : 0;
}

int line_start_fence(const rune *text, int start, int end)
{
    if (start >= end || (text[start] != '`' && text[start] != '~'))
    {
        return 0;
    }
    int i = start;
    while (i < end && text[i] == text[start])
    {
        i++;
    }
    int length = i - start;
    if (length < 3)
    {
        return 0;
    }
    for (; text[start] == '`' && i < end; i++)
    {
        if (text[i] == '`')
        {
            return 0; /* code inside a line of text: ```code``` */
        }
    }
    return length;
}

bool line_start_is_tag(const rune *text, int start, int end, bool is_comment)
{
    if (start + 1 >= end || !is_ascii_letter(text[start + 1]))
    {
        return false;
    }
    if (text[start] == '@' || text[start] == '\\')
    {
        return is_comment;
    }
    if (text[start] == ':')
    {
        for (int i = start + 1; i < end; i++)
        {
            if (text[i] == ':')
            {
                return is_end_of_word(text, i + 1, end);
            }
        }
    }
    return false;
}

bool line_start_is_link_definition(const rune *text, int start, int end)
{
    if (start >= end || text[start] != '[')
    {
        return false;
    }
    for (int i = start + 1; i < end; i++)
    {
        if (text[i] == ']')
        {
            return i + 1 < end && text[i + 1] == ':';
        }
    }
    return false;
}

static bool is_inline_tag(const char *name)
{
    static const char *const names[] =
    {
        "a", "abbr", "b", "br", "cite", "code", "del", "em", "i", "img", "ins", "kbd", "mark", "q", "s", "small", "span", "strong",
        "sub", "sup", "u", "var",
    };
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
    {
        if (strcmp(name, names[i]) == 0)
        {
            return true;
        }
    }
    return false;
}

bool line_start_is_html_block(const rune *text, int start, int end, bool is_after_empty)
{
    if (start + 1 >= end || text[start] != '<')
    {
        return false;
    }
    int i = start + 1;
    if (text[i] == '!' || text[i] == '?')
    {
        return true;
    }
    if (text[i] == '/')
    {
        i++;
    }
    char name[16];
    size_t length = 0;
    while (i < end && length + 1 < sizeof name && (is_ascii_letter(text[i]) || is_ascii_digit(text[i])))
    {
        name[length++] = (char)(is_ascii_letter(text[i]) ? text[i] | 0x20 : text[i]);
        i++;
    }
    name[length] = '\0';
    if (length == 0 || (i < end && !line_start_is_blank(text[i]) && text[i] != '>' && text[i] != '/'))
    {
        return false; /* such as <https://...> or <me@example.org> */
    }
    if (!is_inline_tag(name))
    {
        return true;
    }
    while (i < end && text[i] != '>')
    {
        i++;
    }
    return is_after_empty && i == end - 1;
}

bool line_start_allows_word(const rune *word, int length, bool is_markdown)
{
    if (!line_start_has_words(word, 0, length) || line_start_list_marker(word, 0, length) > 0 || word[0] == '|')
    {
        return false;
    }
    if (length >= 3 && (word[0] == '`' || word[0] == '~') && word[1] == word[0] && word[2] == word[0])
    {
        return false;
    }
    if (is_markdown)
    {
        return word[0] != '>' && !line_start_is_link_definition(word, 0, length) &&
               !line_start_is_html_block(word, 0, length, false);
    }
    if (length >= 2 && word[0] == '/' && (word[1] == '/' || word[1] == '*'))
    {
        return false;
    }
    /* ":param" is not one word with its second colon, so any word that starts with a colon is kept back. */
    return word[0] != ':' && !line_start_is_tag(word, 0, length, true);
}
