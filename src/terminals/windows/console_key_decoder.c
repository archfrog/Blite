#include "console_key_decoder.h"

#ifdef _WIN32

#include "characters/unicode.h"

#define VK_F1_KEY 0x70
#define VK_F12_KEY 0x7B
#define VK_OEM_MINUS_KEY 0xBD
#define VK_SPACE_KEY 0x20

static int special_key(WORD virtual_key, KeyCode *key)
{
    static const WORD codes[] = { 0x0D, 0x09, 0x08, 0x1B, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x2D, 0x2E, 0x6B, 0x6D, 0x6A };
    static const KeyCode keys[] =
    {
        KEY_ENTER, KEY_TAB, KEY_BACKSPACE, KEY_ESCAPE, KEY_PAGE_UP, KEY_PAGE_DOWN, KEY_END, KEY_HOME, KEY_LEFT, KEY_UP,
        KEY_RIGHT, KEY_DOWN, KEY_INSERT, KEY_DELETE, KEY_KEYPAD_PLUS, KEY_KEYPAD_MINUS, KEY_KEYPAD_STAR,
    };
    for (size_t i = 0; i < sizeof(codes) / sizeof(codes[0]); i++)
    {
        if (codes[i] == virtual_key)
        {
            *key = keys[i];
            return 1;
        }
    }
    return 0;
}

static int is_modifier_key(WORD virtual_key)
{
    static const WORD codes[] = { 0x10, 0x11, 0x12, 0x14, 0x90, 0x91, 0x5B, 0x5C, 0x5D };
    for (size_t i = 0; i < sizeof(codes) / sizeof(codes[0]); i++)
    {
        if (codes[i] == virtual_key)
        {
            return 1;
        }
    }
    return 0;
}

static int decode_modified_key(const KEY_EVENT_RECORD *record, int modifiers, InputEvent *event)
{
    WORD virtual_key = record->wVirtualKeyCode;
    if (virtual_key >= 'A' && virtual_key <= 'Z')
    {
        *event = input_event_character(virtual_key - 'A' + 'a', modifiers);
        return 1;
    }
    if (virtual_key >= '0' && virtual_key <= '9')
    {
        *event = input_event_character(virtual_key, modifiers);
        return 1;
    }
    if (virtual_key == VK_OEM_MINUS_KEY)
    {
        *event = input_event_character('-', modifiers);
        return 1;
    }
    if (virtual_key == VK_SPACE_KEY)
    {
        *event = input_event_character(' ', modifiers);
        return 1;
    }
    if (record->uChar.UnicodeChar >= 32)
    {
        *event = input_event_character(unicode_to_lower(record->uChar.UnicodeChar), modifiers);
        return 1;
    }
    return 0;
}

static int decode_character(ConsoleKeyDecoder *decoder, WCHAR unit, InputEvent *event)
{
    if (unit == 0)
    {
        return 0;
    }
    if (unit >= 0xD800 && unit <= 0xDBFF)
    {
        decoder->pending_high_surrogate = unit;
        return 0;
    }
    int character = unit;
    if (unit >= 0xDC00 && unit <= 0xDFFF && decoder->pending_high_surrogate != 0)
    {
        character = 0x10000 + ((decoder->pending_high_surrogate - 0xD800) << 10) + (unit - 0xDC00);
        decoder->pending_high_surrogate = 0;
    }
    if (character < 32)
    {
        return 0;
    }
    *event = input_event_character(character, MODIFIER_NONE);
    return 1;
}

int console_key_decoder_decode(ConsoleKeyDecoder *decoder, const KEY_EVENT_RECORD *record, InputEvent *event)
{
    DWORD state = record->dwControlKeyState;
    int alt = (state & (RIGHT_ALT_PRESSED | LEFT_ALT_PRESSED)) != 0;
    int ctrl = (state & (RIGHT_CTRL_PRESSED | LEFT_CTRL_PRESSED)) != 0;
    int alt_gr = (state & RIGHT_ALT_PRESSED) != 0 && (state & LEFT_CTRL_PRESSED) != 0 && record->uChar.UnicodeChar >= 32;
    if (alt_gr)
    {
        alt = 0;
        ctrl = 0;
    }
    int modifiers = MODIFIER_NONE;
    if ((state & SHIFT_PRESSED) != 0)
    {
        modifiers |= MODIFIER_SHIFT;
    }
    if (ctrl)
    {
        modifiers |= MODIFIER_CTRL;
    }
    if (alt)
    {
        modifiers |= MODIFIER_ALT;
    }
    WORD virtual_key = record->wVirtualKeyCode;
    if (is_modifier_key(virtual_key))
    {
        return 0;
    }
    KeyCode special;
    if (special_key(virtual_key, &special))
    {
        *event = input_event_key(special, modifiers);
        return 1;
    }
    if (virtual_key >= VK_F1_KEY && virtual_key <= VK_F12_KEY)
    {
        *event = input_event_key((KeyCode)(KEY_F1 + (virtual_key - VK_F1_KEY)), modifiers);
        return 1;
    }
    if (alt || ctrl)
    {
        return decode_modified_key(record, modifiers & ~MODIFIER_SHIFT, event);
    }
    return decode_character(decoder, record->uChar.UnicodeChar, event);
}

#else

/* Windows only. */
typedef int blite_windows_only;

#endif
