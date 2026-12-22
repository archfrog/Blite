#include "scrap.h"

#include <stdlib.h>

#include "foundation/memory.h"

static Scrap *new_scrap(MarkKind kind)
{
    Scrap *self = mem_zalloc(sizeof(Scrap));
    self->kind = kind;
    runelist_init(&self->text);
    linelist_init(&self->lines);
    return self;
}

Scrap *scrap_of_characters(MarkKind kind, const rune *text, int length)
{
    Scrap *scrap = new_scrap(kind);
    runelist_add_range(&scrap->text, text, length);
    return scrap;
}

Scrap *scrap_of_lines(LineList *lines)
{
    Scrap *scrap = new_scrap(MARK_LINE);
    scrap->lines = *lines;
    linelist_init(lines);
    return scrap;
}

Scrap *scrap_of_columns(LineList *lines, int width)
{
    Scrap *scrap = new_scrap(MARK_COLUMN);
    scrap->lines = *lines;
    linelist_init(lines);
    scrap->width = width;
    return scrap;
}

void scrap_free(Scrap *self)
{
    if (self == NULL)
    {
        return;
    }
    runelist_free(&self->text);
    linelist_free(&self->lines);
    free(self);
}

bool scrap_is_character_scrap(const Scrap *self)
{
    return self->kind == MARK_INCLUSIVE || self->kind == MARK_NON_INCLUSIVE;
}

void scrap_append_text(const Scrap *self, StringBuilder *output)
{
    if (scrap_is_character_scrap(self))
    {
        sb_append_code_points(output, self->text.data, self->text.length);
        return;
    }
    for (int i = 0; i < self->lines.length; i++)
    {
        sb_append_code_points(output, self->lines.data[i].data, self->lines.data[i].length);
        if (self->kind == MARK_LINE || i < self->lines.length - 1)
        {
            sb_append_char(output, '\n');
        }
    }
}

void scrap_first_line(const Scrap *self, const rune **text, int *length)
{
    static const int empty[1] = { 0 };
    if (scrap_is_character_scrap(self))
    {
        int end = 0;
        while (end < self->text.length && self->text.data[end] != '\n')
        {
            end++;
        }
        *text = self->text.data != NULL ? self->text.data : empty;
        *length = end;
        return;
    }
    if (self->lines.length > 0)
    {
        *text = self->lines.data[0].data != NULL ? self->lines.data[0].data : empty;
        *length = self->lines.data[0].length;
        return;
    }
    *text = empty;
    *length = 0;
}
