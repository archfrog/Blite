#include "key_names.h"

#include <stdio.h>
#include <string.h>

#include "characters/unicode.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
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

typedef struct KeyWord
{
    const char *name;
    const char *display;
} KeyWord;

static const KeyWord key_words[] =
{
    { "Bksp", "Backspace" },
    { "Pad+", "Keypad +" },
    { "Pad-", "Keypad \xE2\x88\x92" }, /* the minus sign that the keypad shows */
    { "Pad*", "Keypad *" },
    { "-", "Minus" },
};

char *key_names_display_name(const char *name)
{
    static const KeyWord prefixes[] = { { "C-", "Ctrl+" }, { "M-", "Alt+" }, { "S-", "Shift+" } };
    StringBuilder display;
    sb_init(&display);
    bool is_prefix = true;
    while (is_prefix)
    {
        is_prefix = false;
        for (size_t i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); i++)
        {
            if (strncmp(name, prefixes[i].name, 2) == 0 && name[2] != '\0')
            {
                sb_append(&display, prefixes[i].display);
                name += 2;
                is_prefix = true;
            }
        }
    }
    const char *word = NULL;
    for (size_t i = 0; i < sizeof(key_words) / sizeof(key_words[0]) && word == NULL; i++)
    {
        if (strcmp(name, key_words[i].name) == 0)
        {
            word = key_words[i].display;
        }
    }
    if (word != NULL)
    {
        sb_append(&display, word);
    }
    else if (name[0] >= 'a' && name[0] <= 'z' && name[1] == '\0')
    {
        sb_append_char(&display, (char)(name[0] - 'a' + 'A'));
    }
    else
    {
        sb_append(&display, name);
    }
    return sb_take(&display);
}
