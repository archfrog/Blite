#ifndef BLITE_HIGHLIGHT_STATE_H
#define BLITE_HIGHLIGHT_STATE_H

#include <stdint.h>

struct SyntaxDefinition;

/*
 * Per-document coloring state: the language, and for each line the set of
 * multi-line constructs (block comments, strings) open at its start, as a bit
 * mask. Lines after a change are recomputed when next needed.
 */
typedef struct HighlightState
{
    struct SyntaxDefinition *syntax;
    uint64_t *line_states;
    int count;
    int capacity;
    int first_changed_line;
} HighlightState;

void highlight_state_init(HighlightState *state);
void highlight_state_free(HighlightState *state);
void highlight_state_attach(HighlightState *state, struct SyntaxDefinition *syntax);
void highlight_state_invalidate_from(HighlightState *state, int line);
/* Drops states after the first changed line; the remaining ones are valid. */
void highlight_state_validate(HighlightState *state);
void highlight_state_add(HighlightState *state, uint64_t value);

#endif
