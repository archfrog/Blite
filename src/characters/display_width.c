#include "display_width.h"

#include <stdbool.h>
#include <string.h>

#include "foundation/utf8.h"
#include "unicode.h"

static const int wide_starts[] =
{
    0x1100, 0x231A, 0x2329, 0x23E9, 0x23F0, 0x23F3, 0x25FD, 0x2614, 0x2648, 0x267F,
    0x2693, 0x26A1, 0x26AA, 0x26BD, 0x26C4, 0x26CE, 0x26D4, 0x26EA, 0x26F2, 0x26F5,
    0x26FA, 0x26FD, 0x2705, 0x270A, 0x2728, 0x274C, 0x274E, 0x2753, 0x2757, 0x2795,
    0x27B0, 0x27BF, 0x2B1B, 0x2B50, 0x2B55, 0x2E80, 0x3041, 0x3400, 0x4E00, 0xA000,
    0xA960, 0xAC00, 0xF900, 0xFE10, 0xFE30, 0xFF00, 0xFFE0, 0x16FE0, 0x17000, 0x1B000,
    0x1F004, 0x1F0CF, 0x1F18E, 0x1F191, 0x1F200, 0x1F300, 0x1F32D, 0x1F337, 0x1F37E, 0x1F3A0,
    0x1F3CF, 0x1F3E0, 0x1F3F4, 0x1F3F8, 0x1F440, 0x1F442, 0x1F4FF, 0x1F54B, 0x1F550, 0x1F57A,
    0x1F595, 0x1F5A4, 0x1F5FB, 0x1F680, 0x1F6CC, 0x1F6D0, 0x1F6D5, 0x1F6EB, 0x1F6F4, 0x1F7E0,
    0x1F90C, 0x1F93C, 0x1F947, 0x1FA70, 0x20000, 0x30000,
};

static const int wide_ends[] =
{
    0x115F, 0x231B, 0x232A, 0x23EC, 0x23F0, 0x23F3, 0x25FE, 0x2615, 0x2653, 0x267F,
    0x2693, 0x26A1, 0x26AB, 0x26BE, 0x26C5, 0x26CE, 0x26D4, 0x26EA, 0x26F3, 0x26F5,
    0x26FA, 0x26FD, 0x2705, 0x270B, 0x2728, 0x274C, 0x274E, 0x2755, 0x2757, 0x2797,
    0x27B0, 0x27BF, 0x2B1C, 0x2B50, 0x2B55, 0x303E, 0x33FF, 0x4DBF, 0x9FFF, 0xA4CF,
    0xA97F, 0xD7A3, 0xFAFF, 0xFE19, 0xFE6F, 0xFF60, 0xFFE6, 0x16FE4, 0x18CFF, 0x1B2FF,
    0x1F004, 0x1F0CF, 0x1F18E, 0x1F19A, 0x1F251, 0x1F320, 0x1F335, 0x1F37C, 0x1F393, 0x1F3CA,
    0x1F3D3, 0x1F3F0, 0x1F3F4, 0x1F43E, 0x1F440, 0x1F4FC, 0x1F53D, 0x1F54E, 0x1F567, 0x1F57A,
    0x1F596, 0x1F5A4, 0x1F64F, 0x1F6C5, 0x1F6CC, 0x1F6D2, 0x1F6D7, 0x1F6EC, 0x1F6FC, 0x1F7EB,
    0x1F93A, 0x1F945, 0x1F9FF, 0x1FAFF, 0x2FFFD, 0x3FFFD,
};

static bool is_zero_width(rune code_point)
{
    if (code_point == 0x200B || code_point == 0x200C || code_point == 0x200D || code_point == 0x2060 || code_point == 0xFEFF)
    {
        return true;
    }
    if ((code_point >= 0xFE00 && code_point <= 0xFE0F) || (code_point >= 0x1160 && code_point <= 0x11FF))
    {
        return true;
    }
    return unicode_is_mark(code_point);
}

static bool is_wide(rune code_point)
{
    int low = 0;
    int high = (int)(sizeof(wide_starts) / sizeof(wide_starts[0])) - 1;
    while (low <= high)
    {
        int middle = (low + high) / 2;
        if (code_point < wide_starts[middle])
        {
            high = middle - 1;
        }
        else if (code_point > wide_ends[middle])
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

int display_width_of(rune code_point)
{
    if (code_point < 0x300 || !unicode_is_valid(code_point))
    {
        return 1;
    }
    if (is_zero_width(code_point))
    {
        return 0;
    }
    if (code_point < 0x1100)
    {
        return 1;
    }
    if (is_wide(code_point))
    {
        return 2;
    }
    return 1;
}

int display_width_at(rune code_point, int column, int tab_width)
{
    if (code_point == '\t')
    {
        return tab_width - column % tab_width;
    }
    return display_width_of(code_point);
}

int display_width_of_text(const char *text)
{
    size_t length = strlen(text);
    size_t position = 0;
    int width = 0;
    while (position < length)
    {
        rune code_point;
        position += (size_t)utf8_decode(text + position, length - position, &code_point, NULL);
        width += display_width_of(code_point);
    }
    return width;
}

int display_width_of_line(const rune *line, int length, int tab_width)
{
    int column = 0;
    for (int i = 0; i < length; i++)
    {
        column += display_width_at(line[i], column, tab_width);
    }
    return column;
}

int display_width_column_of(const rune *line, int length, int index, int tab_width)
{
    if (index > length)
    {
        index = length;
    }
    int column = 0;
    for (int i = 0; i < index; i++)
    {
        column += display_width_at(line[i], column, tab_width);
    }
    return column;
}

ColumnLocation display_width_locate(const rune *line, int length, int column, int tab_width)
{
    ColumnLocation location;
    int start = 0;
    for (int i = 0; i < length; i++)
    {
        int width = display_width_at(line[i], start, tab_width);
        if (width == 0)
        {
            continue;
        }
        if (column < start + width)
        {
            location.index = i;
            location.offset = column - start;
            return location;
        }
        start += width;
    }
    location.index = length;
    location.offset = column - start;
    return location;
}

int display_width_index_at(const rune *line, int length, int column, int tab_width)
{
    int index = display_width_locate(line, length, column, tab_width).index;
    if (index > length)
    {
        return length;
    }
    return index;
}

int display_width_cluster_end(const rune *line, int length, int index)
{
    int end = index + 1;
    while (end < length && line[end] != '\t' && display_width_of(line[end]) == 0)
    {
        end++;
    }
    return end;
}
