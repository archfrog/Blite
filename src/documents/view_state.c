#include "view_state.h"

#include <string.h>

ViewState view_state(CursorPosition cursor, const Mark *mark)
{
    ViewState self;
    memset(&self, 0, sizeof(self));
    self.cursor = cursor;
    if (mark != NULL)
    {
        self.has_mark = true;
        self.mark = *mark;
    }
    return self;
}

bool view_state_has_same_mark(const ViewState *self, const ViewState *other)
{
    return self->has_mark == other->has_mark && (!self->has_mark || mark_equals(&self->mark, &other->mark));
}

bool view_state_equals(const ViewState *self, const ViewState *other)
{
    return self->cursor.line == other->cursor.line && self->cursor.column == other->cursor.column &&
           view_state_has_same_mark(self, other);
}
