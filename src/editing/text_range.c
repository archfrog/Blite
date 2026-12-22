#include "text_range.h"

bool text_range_contains(TextPosition start, TextPosition end, int line, int index)
{
    if (line < start.line || line > end.line)
    {
        return false;
    }
    if (line == start.line && index < start.index)
    {
        return false;
    }
    if (line == end.line && index >= end.index)
    {
        return false;
    }
    return true;
}
