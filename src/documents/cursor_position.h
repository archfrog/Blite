#ifndef BLITE_CURSOR_POSITION_H
#define BLITE_CURSOR_POSITION_H

/* A cursor place: line and display column (which may be in virtual space). */
typedef struct CursorPosition
{
    int line;
    int column;
} CursorPosition;

CursorPosition cursor_position(int line, int column);

#endif
