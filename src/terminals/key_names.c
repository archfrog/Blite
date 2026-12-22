#include "key_names.h"

#include <stdio.h>
#include <string.h>

#include "characters/unicode.h"
#include "foundation/rune.h"
#include "foundation/utf8.h"

const char *key_names_of_code(KeyCode key)
{
    static const char *names[] =
    {
        "Character", "Enter", "Tab", "Bksp", "Esc", "Up", "Down", "Left", "Right", "Home", "End", "PgUp", "PgDn",
        "Ins", "Del", "Pad+", "Pad-", "Pad*", "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12",
    };
    if ((int)key < 0 || (int)key >= (int)(sizeof(names) / sizeof(names[0])))
    {
        return "?";
    }
    return names[key];
}

const char *key_names_name_of(const InputEvent *event, char *buffer, int size)
{
    char name[48];
    int length = 0;
    name[0] = '\0';
    if (input_event_has_ctrl(event))
    {
        length += snprintf(name + length, sizeof(name) - (size_t)length, "C-");
    }
    if (input_event_has_alt(event))
    {
        length += snprintf(name + length, sizeof(name) - (size_t)length, "M-");
    }
    if (event->key == KEY_CHARACTER)
    {
        rune character = event->character;
        if ((input_event_has_ctrl(event) || input_event_has_alt(event)) && character < 0x10000)
        {
            character = unicode_to_lower(character);
        }
        char encoded[5];
        int bytes = utf8_encode(character, encoded);
        encoded[bytes] = '\0';
        snprintf(name + length, sizeof(name) - (size_t)length, "%s", encoded);
    }
    else
    {
        if (input_event_has_shift(event))
        {
            length += snprintf(name + length, sizeof(name) - (size_t)length, "S-");
        }
        snprintf(name + length, sizeof(name) - (size_t)length, "%s", key_names_of_code(event->key));
    }
    snprintf(buffer, (size_t)size, "%s", name);
    return buffer;
}
