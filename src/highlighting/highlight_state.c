#include "highlight_state.h"

#include <limits.h>
#include <stdlib.h>

#include "foundation/memory.h"

#define CLEAN INT_MAX

void highlight_state_init(HighlightState *self)
{
    self->syntax = NULL;
    self->line_states = NULL;
    self->count = 0;
    self->capacity = 0;
    self->first_changed_line = CLEAN;
}

void highlight_state_free(HighlightState *self)
{
    free(self->line_states);
    highlight_state_init(self);
}

void highlight_state_attach(HighlightState *self, struct SyntaxDefinition *syntax)
{
    self->syntax = syntax;
    self->count = 0;
    self->first_changed_line = CLEAN;
}

void highlight_state_invalidate_from(HighlightState *self, int line)
{
    if (line < self->first_changed_line)
    {
        self->first_changed_line = line;
    }
}

void highlight_state_validate(HighlightState *self)
{
    if (self->first_changed_line < self->count)
    {
        self->count = self->first_changed_line + 1;
    }
    self->first_changed_line = CLEAN;
}

void highlight_state_add(HighlightState *self, uint64_t value)
{
    if (self->count >= self->capacity)
    {
        self->capacity = mem_grow(self->capacity, self->count + 1);
        self->line_states = mem_realloc(self->line_states, sizeof(uint64_t) * (size_t)self->capacity);
    }
    self->line_states[self->count++] = value;
}
