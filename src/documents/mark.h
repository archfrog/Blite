#ifndef BLITE_MARK_H
#define BLITE_MARK_H

/* The kinds of BRIEF marks: Alt+M, Alt+C, Alt+L and Alt+A. */
typedef enum MarkKind
{
    MARK_INCLUSIVE,
    MARK_COLUMN,
    MARK_LINE,
    MARK_NON_INCLUSIVE,
} MarkKind;

/* Where a block was started (the other end is the cursor). */
typedef struct Mark
{
    MarkKind kind;
    int line;
    int column;
} Mark;

#endif
