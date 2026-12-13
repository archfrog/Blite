#include "cursor_position.h"

CursorPosition cursor_position(int line, int column)
{
    CursorPosition position;
    position.line = line;
    position.column = column;
    return position;
}
