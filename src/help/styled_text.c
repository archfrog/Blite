#include "styled_text.h"

#include <stdlib.h>

#include "foundation/memory.h"
#include "foundation/utf8.h"

void styled_text_init(StyledText *self)
{
    runelist_init(&self->text);
    intlist_init(&self->styles);
    self->links = NULL;
    self->link_count = 0;
    self->link_capacity = 0;
}

void styled_text_free(StyledText *self)
{
    for (int i = 0; i < self->link_count; i++)
    {
        free(self->links[i].target);
    }
    free(self->links);
    runelist_free(&self->text);
    intlist_free(&self->styles);
    styled_text_init(self);
}

void styled_text_add(StyledText *self, rune c, TextStyle style)
{
    runelist_add(&self->text, c);
    intlist_add(&self->styles, (int)style);
}

void styled_text_add_link(StyledText *self, int start, const char *target)
{
    if (self->link_count == self->link_capacity)
    {
        self->link_capacity = self->link_capacity == 0 ? 4 : self->link_capacity * 2;
        self->links = mem_realloc(self->links, sizeof(StyledLink) * (size_t)self->link_capacity);
    }
    StyledLink *link = &self->links[self->link_count++];
    link->start = start;
    link->length = self->text.length - start;
    link->target = mem_strdup(target);
}

char *styled_text_utf8(const StyledText *self)
{
    return utf8_from_code_points(self->text.data, self->text.length);
}
