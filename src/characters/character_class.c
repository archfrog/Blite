#include "character_class.h"

#include "display_width.h"
#include "unicode.h"

int character_is_word(int code_point)
{
    if (code_point == '_')
    {
        return 1;
    }
    if (!unicode_is_valid(code_point))
    {
        return 0;
    }
    if (unicode_is_letter(code_point) || unicode_is_digit(code_point))
    {
        return 1;
    }
    return code_point != '\t' && display_width_of(code_point) == 0;
}

int character_is_blank(int code_point)
{
    return code_point == ' ' || code_point == '\t';
}

int character_is_white_space(int code_point)
{
    return unicode_is_white_space(code_point);
}

int character_leading_blanks(const int *line, int length)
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
