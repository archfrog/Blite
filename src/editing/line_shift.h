#ifndef BLITE_LINE_SHIFT_H
#define BLITE_LINE_SHIFT_H

/*
 * Moves a remembered line number when lines are inserted (delta > 0) or
 * removed (delta < 0) after `changed_line`. Lines inside a removed range
 * move to `changed_line`.
 */
int line_shift_apply(int value, int changed_line, int delta);

#endif
