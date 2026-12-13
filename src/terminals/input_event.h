#ifndef BLITE_INPUT_EVENT_H
#define BLITE_INPUT_EVENT_H

#include "key_code.h"

typedef enum InputEventKind
{
    INPUT_KEY,
    INPUT_PASTE,   /* bracketed paste: pasted_text */
    INPUT_REDRAW,  /* window resized, or the screen must be drawn again */
} InputEventKind;

/*
 * A key press, a paste or a request to redraw. A value type: copies share
 * nothing except pasted_text, which belongs to one copy (see input_event_clone).
 */
typedef struct InputEvent
{
    InputEventKind kind;
    KeyCode key;
    int character;
    int modifiers;
    char *pasted_text; /* UTF-8, paste events only */
} InputEvent;

InputEvent input_event_key(KeyCode key, int modifiers);
InputEvent input_event_character(int character, int modifiers);
/* Takes ownership of `text` (malloc'd). */
InputEvent input_event_paste(char *text);
InputEvent input_event_redraw(void);
InputEvent input_event_clone(const InputEvent *event);
void input_event_dispose(InputEvent *event);

int input_event_is_key(const InputEvent *event);
int input_event_has_ctrl(const InputEvent *event);
int input_event_has_alt(const InputEvent *event);
int input_event_has_shift(const InputEvent *event);
int input_event_is_arrow(const InputEvent *event);
int input_event_is_plain_character(const InputEvent *event);
/* The key name used by the keymap ("C-x", "M-S-Left", "F5"...); writes into `buffer`. */
const char *input_event_name(const InputEvent *event, char *buffer, int size);

#endif
