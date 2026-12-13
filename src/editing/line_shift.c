#include "line_shift.h"

int line_shift_apply(int value, int changed_line, int delta)
{
    if (value <= changed_line)
    {
        return value;
    }
    int shifted = value + delta;
    if (shifted < changed_line)
    {
        return changed_line;
    }
    return shifted;
}
