#ifndef BLITE_INPUT_EVENT_H
#define BLITE_INPUT_EVENT_H

#include <stdbool.h>

#include "foundation/rune.h"
#include "key_code.h"

typedef enum InputEventKind
{
    INPUT_KEY,
    INPUT_PASTE,   /* bracketed paste: pasted_text */
    INPUT_REDRAW,  /* Window resized, or the screen must be drawn again. */
    INPUT_FILES_CHANGED, /* The terminal's FileWatcher has seen changes (see InputQueue.files_changed). */
    INPUT_FOCUS,   /* The user came back to the terminal's window (see InputQueue.focus_gained). */
    INPUT_STOP,    /* Blite must stop now: the terminal was closed, or the system is shutting down (see InputQueue). */
} InputEventKind;

/*
 * A key press, a paste, a request to redraw, or news about the window or files. A value type: copies share
 * nothing except pasted_text, which belongs to one copy (see input_event_clone).
 */
typedef struct InputEvent
{
    InputEventKind kind;
    KeyCode key;
    rune character;
    int modifiers;
    char *pasted_text; /* UTF-8, paste events only */
} InputEvent;

InputEvent input_event_key(KeyCode key, int modifiers);
InputEvent input_event_character(rune character, int modifiers);
/* Takes ownership of `text` (malloc'd). */
InputEvent input_event_paste(char *text);
InputEvent input_event_redraw(void);
InputEvent input_event_focus(void);
InputEvent input_event_files_changed(void);
InputEvent input_event_stop(void);
InputEvent input_event_clone(const InputEvent *self);
void input_event_dispose(InputEvent *self);

bool input_event_is_key(const InputEvent *self);
bool input_event_has_ctrl(const InputEvent *self);
bool input_event_has_alt(const InputEvent *self);
bool input_event_has_shift(const InputEvent *self);
bool input_event_is_arrow(const InputEvent *self);
bool input_event_is_plain_character(const InputEvent *self);
/* The key name used by the keymap ("C-x", "M-S-Left", "F5"...); writes into `buffer`. */
const char *input_event_name(const InputEvent *self, char *buffer, int size);

#endif
