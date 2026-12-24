#include "paste_batch.h"

#include <stdbool.h>

#include "foundation/string_builder.h"

/* The fewest keys read in one go that can be a paste: one or two are what a person types. */
#define PASTE_BATCH_MIN_KEYS 3

char *paste_batch_text(const InputEvent *keys, int count)
{
    if (keys == NULL || count < PASTE_BATCH_MIN_KEYS)
    {
        return NULL;
    }
    StringBuilder text;
    sb_init(&text);
    bool has_character = false;
    for (int i = 0; i < count; i++)
    {
        const InputEvent *key = &keys[i];
        bool plain = key->kind == INPUT_KEY && key->modifiers == MODIFIER_NONE;
        if (plain && key->key == KEY_CHARACTER)
        {
            sb_append_code_point(&text, key->character);
            has_character = true;
        }
        else if (plain && key->key == KEY_ENTER)
        {
            sb_append_char(&text, '\n');
        }
        else if (plain && key->key == KEY_TAB)
        {
            sb_append_char(&text, '\t');
        }
        else
        {
            sb_free(&text);
            return NULL;
        }
    }
    if (!has_character)
    {
        sb_free(&text);
        return NULL;
    }
    return sb_take(&text);
}
