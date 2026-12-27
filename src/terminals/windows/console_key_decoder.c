#include "console_key_decoder.h"

#ifdef _WIN32

#include "characters/unicode.h"
#include "foundation/rune.h"

#define VK_F1_KEY 0x70
#define VK_F12_KEY 0x7B
#define VK_OEM_MINUS_KEY 0xBD
#define VK_SPACE_KEY 0x20
#define VK_MENU_KEY 0x12

static bool special_key(WORD virtual_key, KeyCode *key)
{
    static const WORD codes[] =
    {
        0x0D, 0x09, 0x08, 0x1B, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x2D, 0x2E, 0x6B, 0x6D, 0x6A
    };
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
            return true;
        }
    }
    return false;
}

static bool is_modifier_key(WORD virtual_key)
{
    static const WORD codes[] = { 0x10, 0x11, 0x12, 0x14, 0x90, 0x91, 0x5B, 0x5C, 0x5D };
    for (size_t i = 0; i < sizeof(codes) / sizeof(codes[0]); i++)
    {
        if (codes[i] == virtual_key)
            return true;
    }
    return false;
}

static bool decode_modified_key(const KEY_EVENT_RECORD *record, int modifiers, InputEvent *event)
{
    WORD virtual_key = record->wVirtualKeyCode;
    if (virtual_key >= 'A' && virtual_key <= 'Z')
    {
        *event = input_event_character(virtual_key - 'A' + 'a', modifiers);
        return true;
    }
    if (virtual_key >= '0' && virtual_key <= '9')
    {
        *event = input_event_character(virtual_key, modifiers);
        return true;
    }
    if (virtual_key == VK_OEM_MINUS_KEY)
    {
        *event = input_event_character('-', modifiers);
        return true;
    }
    if (virtual_key == VK_SPACE_KEY)
    {
        *event = input_event_character(' ', modifiers);
        return true;
    }
    if (record->uChar.UnicodeChar >= 32)
    {
        *event = input_event_character(unicode_to_lower(record->uChar.UnicodeChar), modifiers);
        return true;
    }
    return false;
}

/*
 * Joins a UTF-16 unit to the high surrogate before it: false for a high surrogate, which waits for the low one, else true with
 * the character in *character (a unit that isn't half of a pair stands for itself).
 */
static bool join_surrogates(ConsoleKeyDecoder *self, WCHAR unit, rune *character)
{
    if (unit >= 0xD800 && unit <= 0xDBFF)
    {
        self->pending_high_surrogate = unit;
        return false;
    }
    *character = unit;
    if (unit >= 0xDC00 && unit <= 0xDFFF && self->pending_high_surrogate != 0)
        *character = 0x10000 + ((self->pending_high_surrogate - 0xD800) << 10) + (unit - 0xDC00);
    self->pending_high_surrogate = 0;
    return true;
}

static bool decode_character(ConsoleKeyDecoder *self, WCHAR unit, InputEvent *event)
{
    rune character;
    if (unit == 0 || !join_surrogates(self, unit, &character) || character < 32)
        return false;
    *event = input_event_character(character, MODIFIER_NONE);
    return true;
}

/*
 * A key released: only Alt's release gives a character, the one an Alt+keypad entry composed. Windows' pseudo-console (ConPTY:
 * SSH, Windows Terminal) also types a character no key has that way, one UTF-16 unit at a time, so an emoji comes as two such
 * entries whose halves must be joined.
 */
static bool decode_release(ConsoleKeyDecoder *self, const KEY_EVENT_RECORD *record, InputEvent *event)
{
    rune character;
    if (record->wVirtualKeyCode != VK_MENU_KEY || record->uChar.UnicodeChar == 0
        || !join_surrogates(self, record->uChar.UnicodeChar, &character))
        return false;
    *event = input_event_character(character, MODIFIER_NONE);
    return true;
}

bool console_key_decoder_decode(ConsoleKeyDecoder *self, const KEY_EVENT_RECORD *record, InputEvent *event)
{
    if (!record->bKeyDown)
        return decode_release(self, record, event);
    DWORD state = record->dwControlKeyState;
    bool alt = (state & (RIGHT_ALT_PRESSED | LEFT_ALT_PRESSED)) != 0;
    bool ctrl = (state & (RIGHT_CTRL_PRESSED | LEFT_CTRL_PRESSED)) != 0;
    /*
     * AltGr arrives as Right Alt with Left Ctrl, and Windows types the same characters for Ctrl with either Alt (keyboards
     * without AltGr): a character with both is the layout's, never a command (Blite has no Ctrl+Alt keys). Without one,
     * as Ctrl+Alt+letter on a US layout, it stays a key with modifiers.
     */
    bool alt_gr = alt && ctrl && record->uChar.UnicodeChar >= 32;
    if (alt_gr)
    {
        alt = false;
        ctrl = false;
    }
    int modifiers = MODIFIER_NONE;
    if ((state & SHIFT_PRESSED) != 0)
        modifiers |= MODIFIER_SHIFT;
    if (ctrl)
        modifiers |= MODIFIER_CTRL;
    if (alt)
        modifiers |= MODIFIER_ALT;
    WORD virtual_key = record->wVirtualKeyCode;
    if (is_modifier_key(virtual_key))
        return false;
    KeyCode special;
    if (special_key(virtual_key, &special))
    {
        *event = input_event_key(special, modifiers);
        return true;
    }
    if (virtual_key >= VK_F1_KEY && virtual_key <= VK_F12_KEY)
    {
        *event = input_event_key((KeyCode)(KEY_F1 + (virtual_key - VK_F1_KEY)), modifiers);
        return true;
    }
    if (alt || ctrl)
        return decode_modified_key(record, modifiers & ~MODIFIER_SHIFT, event);
    return decode_character(self, record->uChar.UnicodeChar, event);
}

#else

/* Windows only. */
typedef int blite_windows_only;

#endif
