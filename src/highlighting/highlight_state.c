#include "highlight_state.h"

#include <limits.h>
#include <stdlib.h>

#include "foundation/memory.h"

#define CLEAN INT_MAX

void highlight_state_init(HighlightState *state)
{
    state->syntax = NULL;
    state->line_states = NULL;
    state->count = 0;
    state->capacity = 0;
    state->first_changed_line = CLEAN;
}

void highlight_state_free(HighlightState *state)
{
    free(state->line_states);
    highlight_state_init(state);
}

void highlight_state_attach(HighlightState *state, struct SyntaxDefinition *syntax)
{
    state->syntax = syntax;
    state->count = 0;
    state->first_changed_line = CLEAN;
}

void highlight_state_invalidate_from(HighlightState *state, int line)
{
    if (line < state->first_changed_line)
    {
        state->first_changed_line = line;
    }
}

void highlight_state_validate(HighlightState *state)
{
    if (state->first_changed_line < state->count)
    {
        state->count = state->first_changed_line + 1;
    }
    state->first_changed_line = CLEAN;
}

void highlight_state_add(HighlightState *state, uint64_t value)
{
    if (state->count >= state->capacity)
    {
        state->capacity = mem_grow(state->capacity, state->count + 1);
        state->line_states = mem_realloc(state->line_states, sizeof(uint64_t) * (size_t)state->capacity);
    }
    state->line_states[state->count++] = value;
}
