#include "text_position.h"

TextPosition text_position(int line, int index)
{
    TextPosition position;
    position.line = line;
    position.index = index;
    return position;
}

TextPosition text_position_after_insertion(TextPosition start, const rune *text, int length)
{
    int newlines = 0;
    int last_newline = -1;
    for (int i = 0; i < length; i++)
    {
        if (text[i] == '\n')
        {
            newlines++;
            last_newline = i;
        }
    }
    if (newlines == 0)
    {
        return text_position(start.line, start.index + length);
    }
    return text_position(start.line + newlines, length - last_newline - 1);
}

int text_position_compare(TextPosition a, TextPosition b)
{
    if (a.line != b.line)
    {
        return a.line < b.line ? -1 : 1;
    }
    if (a.index != b.index)
    {
        return a.index < b.index ? -1 : 1;
    }
    return 0;
}
