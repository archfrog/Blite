#include "mark.h"

static bool has_whole_lines(const Mark *self)
{
    return self->kind == MARK_LINE || self->kind == MARK_COLUMN;
}

/* Where `position`, which is not before `start`, is after text was inserted from `start` to `end`. */
static TextPosition after_insertion(TextPosition position, TextPosition start, TextPosition end)
{
    if (position.line == start.line)
    {
        return text_position(end.line, end.index + position.index - start.index);
    }
    return text_position(position.line + end.line - start.line, position.index);
}

static TextPosition after_deletion(TextPosition position, TextPosition start, TextPosition end)
{
    if (text_position_compare(position, start) <= 0)
    {
        return position;
    }
    if (text_position_compare(position, end) <= 0)
    {
        return start;
    }
    if (position.line == end.line)
    {
        return text_position(start.line, start.index + position.index - end.index);
    }
    return text_position(position.line - (end.line - start.line), position.index);
}

bool mark_equals(const Mark *self, const Mark *other)
{
    if (self->kind != other->kind || self->line != other->line || self->column != other->column ||
        self->is_locked != other->is_locked)
    {
        return false;
    }
    return !self->is_locked || (text_position_compare(self->locked_start, other->locked_start) == 0 &&
                                text_position_compare(self->locked_end, other->locked_end) == 0 &&
                                self->locked_first_column == other->locked_first_column &&
                                self->locked_last_column == other->locked_last_column);
}

void mark_move_columns(Mark *self, int columns)
{
    self->column += columns;
    self->locked_first_column += columns;
    self->locked_last_column += columns;
}

void mark_adjust_for_insertion(Mark *self, TextPosition start, TextPosition end)
{
    if (!self->is_locked)
    {
        return;
    }
    if (has_whole_lines(self))
    {
        int added = end.line - start.line;
        self->locked_start.line += self->locked_start.line > start.line ? added : 0;
        self->locked_end.line += self->locked_end.line >= start.line ? added : 0;
        return;
    }
    /* Text inserted at either end of the block is part of it, so that a replacement there is. */
    if (text_position_compare(self->locked_start, start) > 0)
    {
        self->locked_start = after_insertion(self->locked_start, start, end);
    }
    if (text_position_compare(self->locked_end, start) >= 0)
    {
        self->locked_end = after_insertion(self->locked_end, start, end);
    }
}

bool mark_adjust_for_deletion(Mark *self, TextPosition start, TextPosition end)
{
    if (!self->is_locked)
    {
        return true;
    }
    if (!has_whole_lines(self))
    {
        self->locked_start = after_deletion(self->locked_start, start, end);
        self->locked_end = after_deletion(self->locked_end, start, end);
        return true;
    }
    int removed = end.line - start.line;
    bool only_whole_lines = start.index == 0 && end.index == 0;
    if (self->locked_start.line >= end.line)
    {
        self->locked_start.line -= removed;
    }
    else if (self->locked_start.line > start.line)
    {
        self->locked_start.line = start.line;
    }
    if (self->locked_end.line >= end.line)
    {
        self->locked_end.line -= removed;
    }
    else if (self->locked_end.line >= start.line)
    {
        self->locked_end.line = only_whole_lines ? start.line - 1 : start.line;
    }
    return self->locked_end.line >= self->locked_start.line;
}
