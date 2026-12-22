#include "screen_cell.h"

ScreenCell screen_cell(rune character, unsigned char attribute)
{
    ScreenCell cell;
    cell.character = character;
    for (int i = 0; i < SCREEN_CELL_MAX_COMBINING; i++)
    {
        cell.combining[i] = 0;
    }
    cell.combining_count = 0;
    cell.attribute = attribute;
    return cell;
}

bool screen_cell_equals(const ScreenCell *a, const ScreenCell *b)
{
    if (a->character != b->character || a->attribute != b->attribute || a->combining_count != b->combining_count)
    {
        return false;
    }
    for (int i = 0; i < a->combining_count; i++)
    {
        if (a->combining[i] != b->combining[i])
        {
            return false;
        }
    }
    return true;
}
