#include "input_event.h"

#include <stdlib.h>

#include "foundation/memory.h"
#include "key_names.h"

static InputEvent make(InputEventKind kind, KeyCode key, int character, int modifiers)
{
    InputEvent event;
    event.kind = kind;
    event.key = key;
    event.character = character;
    event.modifiers = modifiers;
    event.pasted_text = NULL;
    return event;
}

InputEvent input_event_key(KeyCode key, int modifiers)
{
    return make(INPUT_KEY, key, 0, modifiers);
}

InputEvent input_event_character(int character, int modifiers)
{
    return make(INPUT_KEY, KEY_CHARACTER, character, modifiers);
}

InputEvent input_event_paste(char *text)
{
    InputEvent event = make(INPUT_PASTE, KEY_CHARACTER, 0, MODIFIER_NONE);
    event.pasted_text = text;
    return event;
}

InputEvent input_event_redraw(void)
{
    return make(INPUT_REDRAW, KEY_CHARACTER, 0, MODIFIER_NONE);
}

InputEvent input_event_clone(const InputEvent *event)
{
    InputEvent copy = *event;
    if (event->pasted_text != NULL)
    {
        copy.pasted_text = mem_strdup(event->pasted_text);
    }
    return copy;
}

void input_event_dispose(InputEvent *event)
{
    free(event->pasted_text);
    event->pasted_text = NULL;
}

int input_event_is_key(const InputEvent *event)
{
    return event->kind == INPUT_KEY;
}

int input_event_has_ctrl(const InputEvent *event)
{
    return (event->modifiers & MODIFIER_CTRL) != 0;
}

int input_event_has_alt(const InputEvent *event)
{
    return (event->modifiers & MODIFIER_ALT) != 0;
}

int input_event_has_shift(const InputEvent *event)
{
    return (event->modifiers & MODIFIER_SHIFT) != 0;
}

int input_event_is_arrow(const InputEvent *event)
{
    return event->key == KEY_UP || event->key == KEY_DOWN || event->key == KEY_LEFT || event->key == KEY_RIGHT;
}

int input_event_is_plain_character(const InputEvent *event)
{
    return input_event_is_key(event) && event->key == KEY_CHARACTER && !input_event_has_ctrl(event) && !input_event_has_alt(event);
}

const char *input_event_name(const InputEvent *event, char *buffer, int size)
{
    return key_names_name_of(event, buffer, size);
}
