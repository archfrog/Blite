#include "unicode.h"

#include <string.h>

#include "foundation/utf8.h"
#include "unicode_tables.h"

static bool in_ranges(rune code_point, const UnicodeRange *ranges, int count)
{
    int low = 0;
    int high = count - 1;
    while (low <= high)
    {
        int middle = (low + high) / 2;
        if (code_point < ranges[middle].first)
        {
            high = middle - 1;
        }
        else if (code_point > ranges[middle].last)
        {
            low = middle + 1;
        }
        else
        {
            return true;
        }
    }
    return false;
}

static rune mapped(rune code_point, const UnicodeMapping *mappings, int count)
{
    int low = 0;
    int high = count - 1;
    while (low <= high)
    {
        int middle = (low + high) / 2;
        if (code_point < mappings[middle].from)
        {
            high = middle - 1;
        }
        else if (code_point > mappings[middle].from)
        {
            low = middle + 1;
        }
        else
        {
            return mappings[middle].to;
        }
    }
    return code_point;
}

bool unicode_is_valid(rune code_point)
{
    return code_point >= 0 && code_point <= 0x10FFFF && !(code_point >= 0xD800 && code_point <= 0xDFFF);
}

bool unicode_is_letter(rune code_point)
{
    if (code_point < 0x80)
    {
        return (code_point >= 'a' && code_point <= 'z') || (code_point >= 'A' && code_point <= 'Z');
    }
    return in_ranges(code_point, unicode_letters, unicode_letters_count);
}

bool unicode_is_digit(rune code_point)
{
    if (code_point < 0x80)
    {
        return code_point >= '0' && code_point <= '9';
    }
    return in_ranges(code_point, unicode_digits, unicode_digits_count);
}

bool unicode_is_mark(rune code_point)
{
    return code_point >= 0x300 && in_ranges(code_point, unicode_marks, unicode_marks_count);
}

bool unicode_is_nonspacing_mark(rune code_point)
{
    return code_point >= 0x300 && in_ranges(code_point, unicode_nonspacing, unicode_nonspacing_count);
}

bool unicode_is_connector(rune code_point)
{
    if (code_point < 0x80)
    {
        return code_point == '_';
    }
    return in_ranges(code_point, unicode_connectors, unicode_connectors_count);
}

bool unicode_is_white_space(rune code_point)
{
    if (code_point < 0x80)
    {
        return code_point == ' ' || (code_point >= '\t' && code_point <= '\r');
    }
    return in_ranges(code_point, unicode_spaces, unicode_spaces_count);
}

int unicode_in_category(rune code_point, const char *name)
{
    if (strcmp(name, "L") == 0)
    {
        return unicode_is_letter(code_point);
    }
    if (strcmp(name, "Lu") == 0)
    {
        return in_ranges(code_point, unicode_uppercase, unicode_uppercase_count);
    }
    if (strcmp(name, "Ll") == 0)
    {
        return in_ranges(code_point, unicode_lowercase, unicode_lowercase_count);
    }
    if (strcmp(name, "M") == 0)
    {
        return in_ranges(code_point, unicode_all_marks, unicode_all_marks_count);
    }
    if (strcmp(name, "Mn") == 0)
    {
        return unicode_is_nonspacing_mark(code_point);
    }
    if (strcmp(name, "N") == 0)
    {
        return in_ranges(code_point, unicode_numbers, unicode_numbers_count);
    }
    if (strcmp(name, "Nd") == 0)
    {
        return unicode_is_digit(code_point);
    }
    if (strcmp(name, "P") == 0)
    {
        return in_ranges(code_point, unicode_punctuation, unicode_punctuation_count);
    }
    if (strcmp(name, "S") == 0)
    {
        return in_ranges(code_point, unicode_symbols, unicode_symbols_count);
    }
    if (strcmp(name, "Z") == 0)
    {
        return in_ranges(code_point, unicode_separators, unicode_separators_count);
    }
    if (strcmp(name, "Cc") == 0)
    {
        return (code_point >= 0 && code_point < 0x20) || (code_point >= 0x7F && code_point < 0xA0);
    }
    return -1;
}

rune unicode_to_lower(rune code_point)
{
    if (code_point < 0x80)
    {
        if (code_point >= 'A' && code_point <= 'Z')
        {
            return code_point + 32;
        }
        return code_point;
    }
    return mapped(code_point, unicode_lower, unicode_lower_count);
}

rune unicode_to_upper(rune code_point)
{
    if (code_point < 0x80)
    {
        if (code_point >= 'a' && code_point <= 'z')
        {
            return code_point - 32;
        }
        return code_point;
    }
    return mapped(code_point, unicode_upper, unicode_upper_count);
}

bool unicode_text_starts_with_ignoring_case(const char *text, rune character)
{
    if (text[0] == '\0')
    {
        return false;
    }
    rune first;
    utf8_decode(text, strlen(text), &first, NULL);
    return unicode_to_lower(first) == unicode_to_lower(character);
}

int unicode_find_ignoring_case(const rune *text, int length, const rune *pattern, int pattern_length)
{
    for (int start = 0; start + pattern_length <= length; start++)
    {
        int matched = 0;
        while (matched < pattern_length && unicode_to_lower(text[start + matched]) == unicode_to_lower(pattern[matched]))
        {
            matched++;
        }
        if (matched == pattern_length)
        {
            return start;
        }
    }
    return -1;
}
