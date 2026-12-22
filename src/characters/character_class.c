#include "character_class.h"

#include "display_width.h"
#include "unicode.h"

bool character_is_word(rune code_point)
{
    if (code_point == '_')
    {
        return true;
    }
    if (!unicode_is_valid(code_point))
    {
        return false;
    }
    if (unicode_is_letter(code_point) || unicode_is_digit(code_point))
    {
        return true;
    }
    return code_point != '\t' && display_width_of(code_point) == 0;
}

bool character_is_blank(rune code_point)
{
    return code_point == ' ' || code_point == '\t';
}

bool character_is_white_space(rune code_point)
{
    return unicode_is_white_space(code_point);
}

int character_leading_blanks(const rune *line, int length)
{
    int count = 0;
    while (count < length && character_is_blank(line[count]))
    {
        count++;
    }
    return count;
}

int clamp(int value, int low, int high)
{
    if (value > high)
    {
        value = high;
    }
    if (value < low)
    {
        value = low;
    }
    return value;
}
