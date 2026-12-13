#include "text_range.h"

int text_range_contains(TextPosition start, TextPosition end, int line, int index)
{
    if (line < start.line || line > end.line)
    {
        return 0;
    }
    if (line == start.line && index < start.index)
    {
        return 0;
    }
    if (line == end.line && index >= end.index)
    {
        return 0;
    }
    return 1;
}
