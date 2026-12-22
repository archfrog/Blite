#include "input_event.h"

#include <stdlib.h>

#include "foundation/memory.h"
#include "key_names.h"

static InputEvent make(InputEventKind kind, KeyCode key, rune character, int modifiers)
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

InputEvent input_event_character(rune character, int modifiers)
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

InputEvent input_event_focus(void)
{
    return make(INPUT_FOCUS, KEY_CHARACTER, 0, MODIFIER_NONE);
}

InputEvent input_event_files_changed(void)
{
    return make(INPUT_FILES_CHANGED, KEY_CHARACTER, 0, MODIFIER_NONE);
}

InputEvent input_event_stop(void)
{
    return make(INPUT_STOP, KEY_CHARACTER, 0, MODIFIER_NONE);
}

InputEvent input_event_clone(const InputEvent *self)
{
    InputEvent copy = *self;
    if (self->pasted_text != NULL)
    {
        copy.pasted_text = mem_strdup(self->pasted_text);
    }
    return copy;
}

void input_event_dispose(InputEvent *self)
{
    free(self->pasted_text);
    self->pasted_text = NULL;
}

bool input_event_is_key(const InputEvent *self)
{
    return self->kind == INPUT_KEY;
}

bool input_event_has_ctrl(const InputEvent *self)
{
    return (self->modifiers & MODIFIER_CTRL) != 0;
}

bool input_event_has_alt(const InputEvent *self)
{
    return (self->modifiers & MODIFIER_ALT) != 0;
}

bool input_event_has_shift(const InputEvent *self)
{
    return (self->modifiers & MODIFIER_SHIFT) != 0;
}

bool input_event_is_arrow(const InputEvent *self)
{
    return self->key == KEY_UP || self->key == KEY_DOWN || self->key == KEY_LEFT || self->key == KEY_RIGHT;
}

bool input_event_is_plain_character(const InputEvent *self)
{
    return input_event_is_key(self) && self->key == KEY_CHARACTER && !input_event_has_ctrl(self) && !input_event_has_alt(self);
}

const char *input_event_name(const InputEvent *self, char *buffer, int size)
{
    return key_names_name_of(self, buffer, size);
}
