#include "scrap.h"

#include <stdlib.h>

#include "foundation/memory.h"

static Scrap *new_scrap(MarkKind kind)
{
    Scrap *scrap = mem_zalloc(sizeof(Scrap));
    scrap->kind = kind;
    intlist_init(&scrap->text);
    linelist_init(&scrap->lines);
    return scrap;
}

Scrap *scrap_of_characters(MarkKind kind, const int *text, int length)
{
    Scrap *scrap = new_scrap(kind);
    intlist_add_range(&scrap->text, text, length);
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

void scrap_free(Scrap *scrap)
{
    if (scrap == NULL)
    {
        return;
    }
    intlist_free(&scrap->text);
    linelist_free(&scrap->lines);
    free(scrap);
}

int scrap_is_character_scrap(const Scrap *scrap)
{
    return scrap->kind == MARK_INCLUSIVE || scrap->kind == MARK_NON_INCLUSIVE;
}

void scrap_first_line(const Scrap *scrap, const int **text, int *length)
{
    static const int empty[1] = { 0 };
    if (scrap_is_character_scrap(scrap))
    {
        int end = 0;
        while (end < scrap->text.length && scrap->text.data[end] != '\n')
        {
            end++;
        }
        *text = scrap->text.data != NULL ? scrap->text.data : empty;
        *length = end;
        return;
    }
    if (scrap->lines.length > 0)
    {
        *text = scrap->lines.data[0].data != NULL ? scrap->lines.data[0].data : empty;
        *length = scrap->lines.data[0].length;
        return;
    }
    *text = empty;
    *length = 0;
}
