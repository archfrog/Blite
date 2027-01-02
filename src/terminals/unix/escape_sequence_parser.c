#include "escape_sequence_parser.h"

#include <stdlib.h>
#include <string.h>

#include "csi_sequence.h"
#include "foundation/memory.h"
#include "foundation/rune.h"
#include "foundation/string_builder.h"
#include "foundation/utf8.h"
#include "platform/clock.h"

#define SEQUENCE_TIMEOUT_MS 150
#define LATE_TAIL_WINDOW_MS 1500
#define NEVER (-1000000000LL)

static int choose_escape_timeout(void)
{
    const char *configured = getenv("BLITE_ESCDELAY");
    if (configured != NULL && atoi(configured) > 0)
        return atoi(configured);
    const char *connection = getenv("SSH_CONNECTION");
    const char *tty = getenv("SSH_TTY");
    if ((connection != NULL && connection[0] != '\0') || (tty != NULL && tty[0] != '\0'))
        return 250;
    return 60;
}

FunctionKeyLayout function_key_layout_for(const char *term)
{
    if (term == NULL)
        return FUNCTION_KEYS_XTERM;
    if (strcmp(term, "linux") == 0)
        return FUNCTION_KEYS_LINUX_CONSOLE;
    if (strncmp(term, "rxvt", 4) == 0)
        return FUNCTION_KEYS_RXVT;
    return FUNCTION_KEYS_XTERM;
}

void escape_parser_init(EscapeSequenceParser *self, ByteReader read, void *read_context, EventSink emit,
                        void *emit_context, unsigned char erase_character, FunctionKeyLayout function_keys)
{
    self->read = read;
    self->read_context = read_context;
    self->emit = emit;
    self->emit_context = emit_context;
    self->erase_character = erase_character;
    self->function_keys = function_keys;
    self->escape_timeout_ms = choose_escape_timeout();
    self->lone_escape_time = NEVER;
    self->prefix_modifiers = MODIFIER_NONE;
}

static bool try_next(EscapeSequenceParser *self, int timeout_ms, unsigned char *byte)
{
    return self->read(self->read_context, timeout_ms, byte);
}

static void emit_key(EscapeSequenceParser *self, KeyCode key, int modifiers)
{
    self->emit(self->emit_context, input_event_key(key, modifiers | self->prefix_modifiers));
}

static void emit_character(EscapeSequenceParser *self, rune character, int modifiers)
{
    self->emit(self->emit_context, input_event_character(character, modifiers | self->prefix_modifiers));
}

static void handle_escape(EscapeSequenceParser *self, int modifiers);
static void handle_csi(EscapeSequenceParser *self);
static void handle_late_csi(EscapeSequenceParser *self);
static void handle_ss3(EscapeSequenceParser *self);
static void handle_late_ss3(EscapeSequenceParser *self);
static void dispatch_ss3(EscapeSequenceParser *self, unsigned char byte, int modifiers);

static rune read_utf8_character(EscapeSequenceParser *self, unsigned char lead)
{
    int continuation = 0;
    if ((lead & 0xE0) == 0xC0)
        continuation = 1;
    else if ((lead & 0xF0) == 0xE0)
        continuation = 2;
    else if ((lead & 0xF8) == 0xF0)
        continuation = 3;
    char buffer[4];
    int length = 0;
    buffer[length++] = (char)lead;
    for (int i = 0; i < continuation; i++)
    {
        unsigned char next;
        if (!try_next(self, SEQUENCE_TIMEOUT_MS, &next))
            break;
        buffer[length++] = (char)next;
    }
    rune code_point;
    int used = utf8_decode(buffer, (size_t)length, &code_point, NULL);
    if (used == length && code_point != UTF8_REPLACEMENT)
        return code_point;
    return lead;
}

void escape_parser_handle(EscapeSequenceParser *self, unsigned char b, int modifiers)
{
    /*
     * Only the very next byte after a lone ESC can be the delayed tail of its sequence: any other key ends the wait for it, so
     * that "OQ" typed after Esc and a letter is text, not F2.
     */
    bool soon_after_lone_escape = clock_milliseconds() - self->lone_escape_time < LATE_TAIL_WINDOW_MS;
    self->lone_escape_time = NEVER;
    if (b == 0x1B)
    {
        handle_escape(self, modifiers);
        return;
    }
    if ((b == '[' || b == 'O') && modifiers == MODIFIER_NONE && soon_after_lone_escape)
    {
        /* Possibly the delayed tail of an escape sequence whose ESC arrived alone. */
        if (b == '[')
            handle_late_csi(self);
        else
            handle_late_ss3(self);
        return;
    }
    switch (b)
    {
        case '\r':
            emit_key(self, KEY_ENTER, modifiers);
            return;
        case '\n':
            emit_key(self, KEY_ENTER, modifiers | MODIFIER_CTRL); /* Ctrl+Enter or Ctrl+J */
            return;
        case '\t':
            emit_key(self, KEY_TAB, modifiers);
            return;
        case 0x7F:
            emit_key(self, KEY_BACKSPACE, modifiers);
            return;
        case 0x08:
            if (self->erase_character == 0x7F)
                emit_key(self, KEY_BACKSPACE, modifiers | MODIFIER_CTRL);
            else
                emit_key(self, KEY_BACKSPACE, modifiers);
            return;
        case 0x00:
            emit_character(self, ' ', modifiers | MODIFIER_CTRL);
            return;
        case 0x1C:
            emit_character(self, '\\', modifiers | MODIFIER_CTRL);
            return;
        case 0x1D:
            emit_character(self, ']', modifiers | MODIFIER_CTRL);
            return;
        case 0x1E:
            emit_character(self, '^', modifiers | MODIFIER_CTRL);
            return;
        case 0x1F:
            emit_character(self, '-', modifiers | MODIFIER_CTRL);
            return;
        default:
            break;
    }
    if (b < 27)
    {
        emit_character(self, 'a' + b - 1, modifiers | MODIFIER_CTRL);
        return;
    }
    if (b < 0x80)
    {
        emit_character(self, b, modifiers);
        return;
    }
    emit_character(self, read_utf8_character(self, b), modifiers);
}

static void handle_escape(EscapeSequenceParser *self, int modifiers)
{
    if ((modifiers & MODIFIER_ALT) != 0)
    {
        /*
         * ESC ESC: Alt+Esc, or Alt with the key whose sequence follows, as rxvt and urxvt send Alt with a function key or an
         * arrow (ESC ESC [ 12 ~ for Alt+F2). Alt+Esc alone waits as long as a lone Esc does.
         */
        unsigned char next;
        if (!try_next(self, self->escape_timeout_ms, &next))
        {
            emit_key(self, KEY_ESCAPE, modifiers);
            return;
        }
        if (next != '[' && next != 'O')
        {
            emit_key(self, KEY_ESCAPE, modifiers);
            escape_parser_handle(self, next, MODIFIER_NONE);
            return;
        }
        self->prefix_modifiers = MODIFIER_ALT;
        if (next == '[')
            handle_csi(self);
        else
            handle_ss3(self);
        self->prefix_modifiers = MODIFIER_NONE;
        return;
    }
    unsigned char next;
    if (!try_next(self, self->escape_timeout_ms, &next))
    {
        emit_key(self, KEY_ESCAPE, MODIFIER_NONE);
        self->lone_escape_time = clock_milliseconds();
        return;
    }
    if (next == '[')
        handle_csi(self);
    else if (next == 'O')
        handle_ss3(self);
    else
        escape_parser_handle(self, next, MODIFIER_ALT);
}

static int modifiers_from_parameter(int parameter)
{
    if (parameter <= 1)
        return MODIFIER_NONE;
    int bits = parameter - 1;
    int modifiers = MODIFIER_NONE;
    if ((bits & 1) != 0)
        modifiers |= MODIFIER_SHIFT;
    if ((bits & 2) != 0 || (bits & 8) != 0)
        modifiers |= MODIFIER_ALT;
    if ((bits & 4) != 0)
        modifiers |= MODIFIER_CTRL;
    return modifiers;
}

/* Whether the parameters read so far are one or more digits and nothing else, as before rxvt's "$" (Shift: ESC [ 3 $). */
static bool has_only_digits(const CsiSequence *sequence)
{
    for (int i = 0; i < sequence->parameter_count; i++)
    {
        if (sequence->parameters[i] < '0' || sequence->parameters[i] > '9')
            return false;
    }
    return sequence->parameter_count > 0;
}

/*
 * Reads a control sequence's parameters and final byte. rxvt ends its shifted keys with "$", which is an intermediate byte in
 * the standard's terms, not a final one: it ends a sequence here when only digits come before it.
 */
static void read_csi(EscapeSequenceParser *self, CsiSequence *sequence)
{
    sequence->parameter_count = 0;
    sequence->final_byte = 0;
    sequence->is_complete = false;
    for (;;)
    {
        unsigned char b;
        if (!try_next(self, SEQUENCE_TIMEOUT_MS, &b))
            return;
        if ((b >= 0x40 && b <= 0x7E) || (b == '$' && has_only_digits(sequence)))
        {
            sequence->final_byte = b;
            sequence->is_complete = true;
            return;
        }
        sequence->parameters[sequence->parameter_count++] = b;
        if (b < 0x20 || b > 0x3F || sequence->parameter_count > 32)
            return;
    }
}

static void replay_as_text(EscapeSequenceParser *self, const CsiSequence *sequence)
{
    for (int i = 0; i < sequence->parameter_count; i++)
        escape_parser_handle(self, sequence->parameters[i], MODIFIER_NONE);
}

/* The kitty keyboard protocol's key codes for the keypad (and the first of its other functional keys). */
enum
{
    KITTY_FUNCTIONAL_FIRST = 57344, /* start of the Private Use Area, where the protocol puts its functional keys */
    KITTY_FUNCTIONAL_LAST = 63743,
    KITTY_KEYPAD_0 = 57399,
    KITTY_KEYPAD_9 = 57408,
    KITTY_KEYPAD_DECIMAL = 57409,
    KITTY_KEYPAD_DIVIDE = 57410,
    KITTY_KEYPAD_MULTIPLY = 57411,
    KITTY_KEYPAD_SUBTRACT = 57412,
    KITTY_KEYPAD_ADD = 57413,
    KITTY_KEYPAD_ENTER = 57414,
    KITTY_KEYPAD_EQUAL = 57415,
    KITTY_KEYPAD_SEPARATOR = 57416,
    KITTY_KEYPAD_LEFT = 57417,
    KITTY_KEYPAD_RIGHT = 57418,
    KITTY_KEYPAD_UP = 57419,
    KITTY_KEYPAD_DOWN = 57420,
    KITTY_KEYPAD_PAGE_UP = 57421,
    KITTY_KEYPAD_PAGE_DOWN = 57422,
    KITTY_KEYPAD_HOME = 57423,
    KITTY_KEYPAD_END = 57424,
    KITTY_KEYPAD_INSERT = 57425,
    KITTY_KEYPAD_DELETE = 57426,
};

/*
 * Emits the key a kitty-protocol functional key code (CSI code u) stands for: the keypad's keys as the same events the
 * keypad application mode sequences give, the other functional keys (F13 and up, media and modifier keys) not at all.
 */
static void emit_from_kitty_functional_code(EscapeSequenceParser *self, int code, int modifiers)
{
    if (code >= KITTY_KEYPAD_0 && code <= KITTY_KEYPAD_9)
    {
        emit_character(self, '0' + (code - KITTY_KEYPAD_0), modifiers);
        return;
    }
    switch (code)
    {
        case KITTY_KEYPAD_DECIMAL:
            emit_character(self, '.', modifiers);
            return;
        case KITTY_KEYPAD_DIVIDE:
            emit_character(self, '/', modifiers);
            return;
        case KITTY_KEYPAD_MULTIPLY:
            emit_key(self, KEY_KEYPAD_STAR, modifiers);
            return;
        case KITTY_KEYPAD_SUBTRACT:
            emit_key(self, KEY_KEYPAD_MINUS, modifiers);
            return;
        case KITTY_KEYPAD_ADD:
            emit_key(self, KEY_KEYPAD_PLUS, modifiers);
            return;
        case KITTY_KEYPAD_ENTER:
            emit_key(self, KEY_ENTER, modifiers);
            return;
        case KITTY_KEYPAD_EQUAL:
            emit_character(self, '=', modifiers);
            return;
        case KITTY_KEYPAD_SEPARATOR:
            emit_character(self, ',', modifiers);
            return;
        case KITTY_KEYPAD_LEFT:
            emit_key(self, KEY_LEFT, modifiers);
            return;
        case KITTY_KEYPAD_RIGHT:
            emit_key(self, KEY_RIGHT, modifiers);
            return;
        case KITTY_KEYPAD_UP:
            emit_key(self, KEY_UP, modifiers);
            return;
        case KITTY_KEYPAD_DOWN:
            emit_key(self, KEY_DOWN, modifiers);
            return;
        case KITTY_KEYPAD_PAGE_UP:
            emit_key(self, KEY_PAGE_UP, modifiers);
            return;
        case KITTY_KEYPAD_PAGE_DOWN:
            emit_key(self, KEY_PAGE_DOWN, modifiers);
            return;
        case KITTY_KEYPAD_HOME:
            emit_key(self, KEY_HOME, modifiers);
            return;
        case KITTY_KEYPAD_END:
            emit_key(self, KEY_END, modifiers);
            return;
        case KITTY_KEYPAD_INSERT:
            emit_key(self, KEY_INSERT, modifiers);
            return;
        case KITTY_KEYPAD_DELETE:
            emit_key(self, KEY_DELETE, modifiers);
            return;
        default:
            return; /* Keypad 5 (Begin) and the protocol's other functional keys have no use here. */
    }
}

static void emit_from_key_code(EscapeSequenceParser *self, int code, int modifiers)
{
    if (code >= KITTY_FUNCTIONAL_FIRST && code <= KITTY_FUNCTIONAL_LAST)
    {
        emit_from_kitty_functional_code(self, code, modifiers);
        return;
    }
    switch (code)
    {
        case 0:
            return;
        case 13:
            emit_key(self, KEY_ENTER, modifiers);
            return;
        case 9:
            emit_key(self, KEY_TAB, modifiers);
            return;
        case 27:
            emit_key(self, KEY_ESCAPE, modifiers);
            return;
        case 127:
        case 8:
            emit_key(self, KEY_BACKSPACE, modifiers);
            return;
        default:
            break;
    }
    if ((modifiers & MODIFIER_SHIFT) != 0 && (modifiers & (MODIFIER_CTRL | MODIFIER_ALT)) == 0)
        modifiers &= ~MODIFIER_SHIFT;
    emit_character(self, code, modifiers);
}

static bool ends_with(const StringBuilder *buffer, const char *suffix)
{
    size_t length = strlen(suffix);
    return buffer->length >= length && memcmp(buffer->data + buffer->length - length, suffix, length) == 0;
}

static void read_paste(EscapeSequenceParser *self)
{
    const char *terminator = "\x1b[201~";
    StringBuilder buffer;
    sb_init(&buffer);
    unsigned char b;
    while (try_next(self, 2000, &b))
    {
        sb_append_char(&buffer, (char)b);
        if (ends_with(&buffer, terminator))
        {
            sb_truncate(&buffer, buffer.length - strlen(terminator));
            break;
        }
    }
    StringBuilder text;
    sb_init(&text);
    const char *data = sb_text(&buffer);
    bool valid = utf8_is_valid(data, buffer.length);
    for (size_t i = 0; i < buffer.length; i++)
    {
        unsigned char c = (unsigned char)data[i];
        if (c == '\r')
        {
            sb_append_char(&text, '\n');
            if (i + 1 < buffer.length && data[i + 1] == '\n')
                i++;
        }
        else if (valid || c < 0x80)
        {
            sb_append_char(&text, (char)c);
        }
        else
        {
            sb_append_code_point(&text, c); /* Latin-1 */
        }
    }
    sb_free(&buffer);
    self->emit(self->emit_context, input_event_paste(sb_take(&text)));
}

/*
 * Emits the key that ESC [ number ~ stands for when number is one of VT220's F13 to F20 (25, 26, 28, 29, 31 to 34), which
 * terminals send for shifted function keys, each counting in its own way (FunctionKeyLayout); nothing where they are F13 to F20.
 */
static void emit_shifted_function_key(EscapeSequenceParser *self, int number, int modifiers)
{
    static const int numbers[] = { 25, 26, 28, 29, 31, 32, 33, 34 };
    int index = -1;
    for (int i = 0; i < (int)(sizeof(numbers) / sizeof(numbers[0])) && index < 0; i++)
    {
        if (numbers[i] == number)
            index = i;
    }
    if (index < 0)
        return;
    if (self->function_keys == FUNCTION_KEYS_RXVT)
        emit_key(self, (KeyCode)(KEY_F3 + index), modifiers | MODIFIER_SHIFT);
    else if (self->function_keys == FUNCTION_KEYS_LINUX_CONSOLE)
        emit_key(self, (KeyCode)(KEY_F1 + index), modifiers | MODIFIER_SHIFT);
}

static void dispatch_tilde_sequence(EscapeSequenceParser *self, const CsiSequence *sequence, unsigned char final_byte,
                                    int modifiers)
{
    if (final_byte == '^')
        modifiers |= MODIFIER_CTRL;
    else if (final_byte == '$')
        modifiers |= MODIFIER_SHIFT;
    else if (final_byte == '@')
        modifiers |= MODIFIER_CTRL | MODIFIER_SHIFT;
    int number = csi_sequence_number(sequence, 0, 0);
    switch (number)
    {
        case 1:
        case 7:
            emit_key(self, KEY_HOME, modifiers);
            break;
        case 2:
            emit_key(self, KEY_INSERT, modifiers);
            break;
        case 3:
            emit_key(self, KEY_DELETE, modifiers);
            break;
        case 4:
        case 8:
            emit_key(self, KEY_END, modifiers);
            break;
        case 5:
            emit_key(self, KEY_PAGE_UP, modifiers);
            break;
        case 6:
            emit_key(self, KEY_PAGE_DOWN, modifiers);
            break;
        case 11:
        case 12:
        case 13:
        case 14:
        case 15:
            emit_key(self, (KeyCode)(KEY_F1 + (number - 11)), modifiers);
            break;
        case 17:
        case 18:
        case 19:
        case 20:
        case 21:
            emit_key(self, (KeyCode)(KEY_F6 + (number - 17)), modifiers);
            break;
        case 23:
        case 24:
            emit_key(self, (KeyCode)(KEY_F11 + (number - 23)), modifiers);
            break;
        case 25:
        case 26:
        case 28:
        case 29:
        case 31:
        case 32:
        case 33:
        case 34:
            emit_shifted_function_key(self, number, modifiers);
            break;
        case 27:
            /* xterm modifyOtherKeys: ESC [ 27 ; modifiers ; code ~ */
            emit_from_key_code(self, csi_sequence_number(sequence, 2, 0), modifiers);
            break;
        case 200:
            read_paste(self);
            break;
        default:
            break;
    }
}

/* The arrow that rxvt's lowercase final byte stands for: 'a' to 'd' are Up, Down, Right and Left, as 'A' to 'D'. */
static KeyCode rxvt_arrow(unsigned char letter)
{
    static const KeyCode arrows[] = { KEY_UP, KEY_DOWN, KEY_RIGHT, KEY_LEFT };
    return arrows[letter - 'a'];
}

static void dispatch_csi(EscapeSequenceParser *self, const CsiSequence *sequence)
{
    unsigned char final_byte = sequence->final_byte;
    if (final_byte == '[' && sequence->parameter_count == 0)
    {
        /* Linux console F1-F5: ESC [ [ A..E */
        unsigned char letter;
        if (try_next(self, SEQUENCE_TIMEOUT_MS, &letter) && letter >= 'A' && letter <= 'E')
            emit_key(self, (KeyCode)(KEY_F1 + (letter - 'A')), MODIFIER_NONE);
        return;
    }
    int modifiers = modifiers_from_parameter(csi_sequence_number(sequence, 1, 1));
    switch (final_byte)
    {
        case 'A':
            emit_key(self, KEY_UP, modifiers);
            return;
        case 'B':
            emit_key(self, KEY_DOWN, modifiers);
            return;
        case 'C':
            emit_key(self, KEY_RIGHT, modifiers);
            return;
        case 'D':
            emit_key(self, KEY_LEFT, modifiers);
            return;
        case 'H':
            emit_key(self, KEY_HOME, modifiers);
            return;
        case 'F':
            emit_key(self, KEY_END, modifiers);
            return;
        case 'P':
        case 'Q':
        case 'R':
        case 'S':
            emit_key(self, (KeyCode)(KEY_F1 + (final_byte - 'P')), modifiers);
            return;
        case 'a':
        case 'b':
        case 'c':
        case 'd':
            /* rxvt's Shift+Up, Down, Right and Left; with parameters these are other sequences (a reply, for 'c'). */
            if (sequence->parameter_count == 0)
                emit_key(self, rxvt_arrow(final_byte), MODIFIER_SHIFT);
            return;
        case 'Z':
            emit_key(self, KEY_TAB, MODIFIER_SHIFT);
            return;
        case 'I':
            self->emit(self->emit_context, input_event_focus());
            return;
        case 'O':
            return; /* The window lost the focus. */
        case 'u':
            emit_from_key_code(self, csi_sequence_number(sequence, 0, 0), modifiers);
            return;
        case '~':
        case '^':
        case '$':
        case '@':
            dispatch_tilde_sequence(self, sequence, final_byte, modifiers);
            return;
        default:
            return;
    }
}

static void handle_csi(EscapeSequenceParser *self)
{
    CsiSequence sequence;
    read_csi(self, &sequence);
    if (!sequence.is_complete)
    {
        emit_character(self, '[', MODIFIER_ALT);
        self->prefix_modifiers = MODIFIER_NONE; /* the rest is text, typed without Alt */
        replay_as_text(self, &sequence);
        return;
    }
    dispatch_csi(self, &sequence);
}

static void handle_late_csi(EscapeSequenceParser *self)
{
    CsiSequence sequence;
    read_csi(self, &sequence);
    bool is_key = sequence.is_complete && sequence.final_byte != 0
                  && strchr("ABCDHFIOPQRSZ~u^$@abcd", sequence.final_byte) != NULL;
    if (!is_key)
    {
        emit_character(self, '[', MODIFIER_NONE);
        replay_as_text(self, &sequence);
        if (sequence.is_complete)
            escape_parser_handle(self, sequence.final_byte, MODIFIER_NONE);
        return;
    }
    dispatch_csi(self, &sequence);
}

static void handle_late_ss3(EscapeSequenceParser *self)
{
    unsigned char b;
    if (!try_next(self, SEQUENCE_TIMEOUT_MS, &b))
    {
        emit_character(self, 'O', MODIFIER_NONE);
        return;
    }
    if (b == 0 || strchr("ABCDHFPQRSkmjMabcd", b) == NULL)
    {
        emit_character(self, 'O', MODIFIER_NONE);
        escape_parser_handle(self, b, MODIFIER_NONE);
        return;
    }
    dispatch_ss3(self, b, MODIFIER_NONE);
}

static void handle_ss3(EscapeSequenceParser *self)
{
    unsigned char b;
    if (!try_next(self, self->escape_timeout_ms, &b))
    {
        emit_character(self, 'O', MODIFIER_ALT);
        return;
    }
    int modifiers = MODIFIER_NONE;
    if (b >= '0' && b <= '9')
    {
        /* ESC O 5 P, or ESC O 1 ; 5 P: the number after the last ';' is the modifiers. */
        int number = 0;
        while ((b >= '0' && b <= '9') || b == ';')
        {
            if (b == ';')
                number = 0;
            else if (number < 1000)
                number = number * 10 + (b - '0');
            if (!try_next(self, SEQUENCE_TIMEOUT_MS, &b))
                return;
        }
        modifiers = modifiers_from_parameter(number);
    }
    dispatch_ss3(self, b, modifiers);
}

static void dispatch_ss3(EscapeSequenceParser *self, unsigned char b, int modifiers)
{
    switch (b)
    {
        case 'A':
            emit_key(self, KEY_UP, modifiers);
            return;
        case 'B':
            emit_key(self, KEY_DOWN, modifiers);
            return;
        case 'C':
            emit_key(self, KEY_RIGHT, modifiers);
            return;
        case 'D':
            emit_key(self, KEY_LEFT, modifiers);
            return;
        case 'H':
            emit_key(self, KEY_HOME, modifiers);
            return;
        case 'F':
            emit_key(self, KEY_END, modifiers);
            return;
        case 'P':
        case 'Q':
        case 'R':
        case 'S':
            emit_key(self, (KeyCode)(KEY_F1 + (b - 'P')), modifiers);
            return;
        case 'a':
        case 'b':
        case 'c':
        case 'd':
            emit_key(self, rxvt_arrow(b), modifiers | MODIFIER_CTRL); /* rxvt's Ctrl+arrows */
            return;
        case 'k':
            emit_key(self, KEY_KEYPAD_PLUS, modifiers);
            return;
        case 'm':
            emit_key(self, KEY_KEYPAD_MINUS, modifiers);
            return;
        case 'j':
            emit_key(self, KEY_KEYPAD_STAR, modifiers);
            return;
        case 'M':
            emit_key(self, KEY_ENTER, modifiers);
            return;
        case 'o':
            emit_character(self, '/', MODIFIER_NONE);
            return;
        case 'n':
            emit_character(self, '.', MODIFIER_NONE);
            return;
        case 'l':
            emit_character(self, ',', MODIFIER_NONE);
            return;
        case 'X':
            emit_character(self, '=', MODIFIER_NONE);
            return;
        default:
            break;
    }
    if (b >= 'p' && b <= 'y')
        emit_character(self, '0' + (b - 'p'), MODIFIER_NONE);
}
