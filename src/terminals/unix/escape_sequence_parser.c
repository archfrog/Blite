#include "escape_sequence_parser.h"

#include <stdlib.h>
#include <string.h>

#include "csi_sequence.h"
#include "foundation/memory.h"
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
    {
        return atoi(configured);
    }
    const char *connection = getenv("SSH_CONNECTION");
    const char *tty = getenv("SSH_TTY");
    if ((connection != NULL && connection[0] != '\0') || (tty != NULL && tty[0] != '\0'))
    {
        return 250;
    }
    return 60;
}

void escape_parser_init(EscapeSequenceParser *parser, ByteReader read, void *read_context, EventSink emit,
                        void *emit_context, unsigned char erase_character)
{
    parser->read = read;
    parser->read_context = read_context;
    parser->emit = emit;
    parser->emit_context = emit_context;
    parser->erase_character = erase_character;
    parser->escape_timeout_ms = choose_escape_timeout();
    parser->lone_escape_time = NEVER;
}

static int try_next(EscapeSequenceParser *parser, int timeout_ms, unsigned char *byte)
{
    return parser->read(parser->read_context, timeout_ms, byte);
}

static void emit_key(EscapeSequenceParser *parser, KeyCode key, int modifiers)
{
    parser->emit(parser->emit_context, input_event_key(key, modifiers));
}

static void emit_character(EscapeSequenceParser *parser, int character, int modifiers)
{
    parser->emit(parser->emit_context, input_event_character(character, modifiers));
}

static void handle_escape(EscapeSequenceParser *parser, int modifiers);
static void handle_csi(EscapeSequenceParser *parser);
static void handle_late_csi(EscapeSequenceParser *parser);
static void handle_ss3(EscapeSequenceParser *parser);
static void handle_late_ss3(EscapeSequenceParser *parser);
static void dispatch_ss3(EscapeSequenceParser *parser, unsigned char byte, int modifiers);

static int read_utf8_character(EscapeSequenceParser *parser, unsigned char lead)
{
    int continuation = 0;
    if ((lead & 0xE0) == 0xC0)
    {
        continuation = 1;
    }
    else if ((lead & 0xF0) == 0xE0)
    {
        continuation = 2;
    }
    else if ((lead & 0xF8) == 0xF0)
    {
        continuation = 3;
    }
    char buffer[4];
    int length = 0;
    buffer[length++] = (char)lead;
    for (int i = 0; i < continuation; i++)
    {
        unsigned char next;
        if (!try_next(parser, SEQUENCE_TIMEOUT_MS, &next))
        {
            break;
        }
        buffer[length++] = (char)next;
    }
    int code_point;
    int used = utf8_decode(buffer, (size_t)length, &code_point, NULL);
    if (used == length && code_point != UTF8_REPLACEMENT)
    {
        return code_point;
    }
    return lead;
}

void escape_parser_handle(EscapeSequenceParser *parser, unsigned char b, int modifiers)
{
    if (b == 0x1B)
    {
        handle_escape(parser, modifiers);
        return;
    }
    int soon_after_lone_escape = clock_milliseconds() - parser->lone_escape_time < LATE_TAIL_WINDOW_MS;
    if ((b == '[' || b == 'O') && modifiers == MODIFIER_NONE && soon_after_lone_escape)
    {
        /* Possibly the delayed tail of an escape sequence whose ESC arrived alone. */
        parser->lone_escape_time = NEVER;
        if (b == '[')
        {
            handle_late_csi(parser);
        }
        else
        {
            handle_late_ss3(parser);
        }
        return;
    }
    switch (b)
    {
        case '\r':
            emit_key(parser, KEY_ENTER, modifiers);
            return;
        case '\n':
            emit_key(parser, KEY_ENTER, modifiers | MODIFIER_CTRL); /* Ctrl+Enter or Ctrl+J */
            return;
        case '\t':
            emit_key(parser, KEY_TAB, modifiers);
            return;
        case 0x7F:
            emit_key(parser, KEY_BACKSPACE, modifiers);
            return;
        case 0x08:
            if (parser->erase_character == 0x7F)
            {
                emit_key(parser, KEY_BACKSPACE, modifiers | MODIFIER_CTRL);
            }
            else
            {
                emit_key(parser, KEY_BACKSPACE, modifiers);
            }
            return;
        case 0x00:
            emit_character(parser, ' ', modifiers | MODIFIER_CTRL);
            return;
        case 0x1C:
            emit_character(parser, '\\', modifiers | MODIFIER_CTRL);
            return;
        case 0x1D:
            emit_character(parser, ']', modifiers | MODIFIER_CTRL);
            return;
        case 0x1E:
            emit_character(parser, '^', modifiers | MODIFIER_CTRL);
            return;
        case 0x1F:
            emit_character(parser, '-', modifiers | MODIFIER_CTRL);
            return;
        default:
            break;
    }
    if (b < 27)
    {
        emit_character(parser, 'a' + b - 1, modifiers | MODIFIER_CTRL);
        return;
    }
    if (b < 0x80)
    {
        emit_character(parser, b, modifiers);
        return;
    }
    emit_character(parser, read_utf8_character(parser, b), modifiers);
}

static void handle_escape(EscapeSequenceParser *parser, int modifiers)
{
    if ((modifiers & MODIFIER_ALT) != 0)
    {
        emit_key(parser, KEY_ESCAPE, modifiers); /* ESC ESC */
        return;
    }
    unsigned char next;
    if (!try_next(parser, parser->escape_timeout_ms, &next))
    {
        emit_key(parser, KEY_ESCAPE, MODIFIER_NONE);
        parser->lone_escape_time = clock_milliseconds();
        return;
    }
    if (next == '[')
    {
        handle_csi(parser);
    }
    else if (next == 'O')
    {
        handle_ss3(parser);
    }
    else
    {
        escape_parser_handle(parser, next, MODIFIER_ALT);
    }
}

static int modifiers_from_parameter(int parameter)
{
    if (parameter <= 1)
    {
        return MODIFIER_NONE;
    }
    int bits = parameter - 1;
    int modifiers = MODIFIER_NONE;
    if ((bits & 1) != 0)
    {
        modifiers |= MODIFIER_SHIFT;
    }
    if ((bits & 2) != 0 || (bits & 8) != 0)
    {
        modifiers |= MODIFIER_ALT;
    }
    if ((bits & 4) != 0)
    {
        modifiers |= MODIFIER_CTRL;
    }
    return modifiers;
}

static void read_csi(EscapeSequenceParser *parser, CsiSequence *sequence)
{
    sequence->parameter_count = 0;
    sequence->final_byte = 0;
    sequence->is_complete = 0;
    for (;;)
    {
        unsigned char b;
        if (!try_next(parser, SEQUENCE_TIMEOUT_MS, &b))
        {
            return;
        }
        if (b >= 0x40 && b <= 0x7E)
        {
            sequence->final_byte = b;
            sequence->is_complete = 1;
            return;
        }
        sequence->parameters[sequence->parameter_count++] = b;
        if (b < 0x20 || b > 0x3F || sequence->parameter_count > 32)
        {
            return;
        }
    }
}

static void replay_as_text(EscapeSequenceParser *parser, const CsiSequence *sequence)
{
    for (int i = 0; i < sequence->parameter_count; i++)
    {
        escape_parser_handle(parser, sequence->parameters[i], MODIFIER_NONE);
    }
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
static void emit_from_kitty_functional_code(EscapeSequenceParser *parser, int code, int modifiers)
{
    if (code >= KITTY_KEYPAD_0 && code <= KITTY_KEYPAD_9)
    {
        emit_character(parser, '0' + (code - KITTY_KEYPAD_0), modifiers);
        return;
    }
    switch (code)
    {
        case KITTY_KEYPAD_DECIMAL:
            emit_character(parser, '.', modifiers);
            return;
        case KITTY_KEYPAD_DIVIDE:
            emit_character(parser, '/', modifiers);
            return;
        case KITTY_KEYPAD_MULTIPLY:
            emit_key(parser, KEY_KEYPAD_STAR, modifiers);
            return;
        case KITTY_KEYPAD_SUBTRACT:
            emit_key(parser, KEY_KEYPAD_MINUS, modifiers);
            return;
        case KITTY_KEYPAD_ADD:
            emit_key(parser, KEY_KEYPAD_PLUS, modifiers);
            return;
        case KITTY_KEYPAD_ENTER:
            emit_key(parser, KEY_ENTER, modifiers);
            return;
        case KITTY_KEYPAD_EQUAL:
            emit_character(parser, '=', modifiers);
            return;
        case KITTY_KEYPAD_SEPARATOR:
            emit_character(parser, ',', modifiers);
            return;
        case KITTY_KEYPAD_LEFT:
            emit_key(parser, KEY_LEFT, modifiers);
            return;
        case KITTY_KEYPAD_RIGHT:
            emit_key(parser, KEY_RIGHT, modifiers);
            return;
        case KITTY_KEYPAD_UP:
            emit_key(parser, KEY_UP, modifiers);
            return;
        case KITTY_KEYPAD_DOWN:
            emit_key(parser, KEY_DOWN, modifiers);
            return;
        case KITTY_KEYPAD_PAGE_UP:
            emit_key(parser, KEY_PAGE_UP, modifiers);
            return;
        case KITTY_KEYPAD_PAGE_DOWN:
            emit_key(parser, KEY_PAGE_DOWN, modifiers);
            return;
        case KITTY_KEYPAD_HOME:
            emit_key(parser, KEY_HOME, modifiers);
            return;
        case KITTY_KEYPAD_END:
            emit_key(parser, KEY_END, modifiers);
            return;
        case KITTY_KEYPAD_INSERT:
            emit_key(parser, KEY_INSERT, modifiers);
            return;
        case KITTY_KEYPAD_DELETE:
            emit_key(parser, KEY_DELETE, modifiers);
            return;
        default:
            return; /* keypad 5 (Begin) and the protocol's other functional keys have no use here */
    }
}

static void emit_from_key_code(EscapeSequenceParser *parser, int code, int modifiers)
{
    if (code >= KITTY_FUNCTIONAL_FIRST && code <= KITTY_FUNCTIONAL_LAST)
    {
        emit_from_kitty_functional_code(parser, code, modifiers);
        return;
    }
    switch (code)
    {
        case 0:
            return;
        case 13:
            emit_key(parser, KEY_ENTER, modifiers);
            return;
        case 9:
            emit_key(parser, KEY_TAB, modifiers);
            return;
        case 27:
            emit_key(parser, KEY_ESCAPE, modifiers);
            return;
        case 127:
        case 8:
            emit_key(parser, KEY_BACKSPACE, modifiers);
            return;
        default:
            break;
    }
    if ((modifiers & MODIFIER_SHIFT) != 0 && (modifiers & (MODIFIER_CTRL | MODIFIER_ALT)) == 0)
    {
        modifiers &= ~MODIFIER_SHIFT;
    }
    emit_character(parser, code, modifiers);
}

static int ends_with(const StringBuilder *buffer, const char *suffix)
{
    size_t length = strlen(suffix);
    return buffer->length >= length && memcmp(buffer->data + buffer->length - length, suffix, length) == 0;
}

static void read_paste(EscapeSequenceParser *parser)
{
    const char *terminator = "\x1b[201~";
    StringBuilder buffer;
    sb_init(&buffer);
    unsigned char b;
    while (try_next(parser, 2000, &b))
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
    int valid = utf8_is_valid(data, buffer.length);
    for (size_t i = 0; i < buffer.length; i++)
    {
        unsigned char c = (unsigned char)data[i];
        if (c == '\r')
        {
            sb_append_char(&text, '\n');
            if (i + 1 < buffer.length && data[i + 1] == '\n')
            {
                i++;
            }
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
    parser->emit(parser->emit_context, input_event_paste(sb_take(&text)));
}

static void dispatch_tilde_sequence(EscapeSequenceParser *parser, const CsiSequence *sequence, unsigned char final_byte, int modifiers)
{
    if (final_byte == '^')
    {
        modifiers |= MODIFIER_CTRL;
    }
    else if (final_byte == '$')
    {
        modifiers |= MODIFIER_SHIFT;
    }
    else if (final_byte == '@')
    {
        modifiers |= MODIFIER_CTRL | MODIFIER_SHIFT;
    }
    int number = csi_sequence_number(sequence, 0, 0);
    switch (number)
    {
        case 1:
        case 7:
            emit_key(parser, KEY_HOME, modifiers);
            break;
        case 2:
            emit_key(parser, KEY_INSERT, modifiers);
            break;
        case 3:
            emit_key(parser, KEY_DELETE, modifiers);
            break;
        case 4:
        case 8:
            emit_key(parser, KEY_END, modifiers);
            break;
        case 5:
            emit_key(parser, KEY_PAGE_UP, modifiers);
            break;
        case 6:
            emit_key(parser, KEY_PAGE_DOWN, modifiers);
            break;
        case 11:
        case 12:
        case 13:
        case 14:
        case 15:
            emit_key(parser, (KeyCode)(KEY_F1 + (number - 11)), modifiers);
            break;
        case 17:
        case 18:
        case 19:
        case 20:
        case 21:
            emit_key(parser, (KeyCode)(KEY_F6 + (number - 17)), modifiers);
            break;
        case 23:
        case 24:
            emit_key(parser, (KeyCode)(KEY_F11 + (number - 23)), modifiers);
            break;
        case 27:
            /* xterm modifyOtherKeys: ESC [ 27 ; modifiers ; code ~ */
            emit_from_key_code(parser, csi_sequence_number(sequence, 2, 0), modifiers);
            break;
        case 200:
            read_paste(parser);
            break;
        default:
            break;
    }
}

static void dispatch_csi(EscapeSequenceParser *parser, const CsiSequence *sequence)
{
    unsigned char final_byte = sequence->final_byte;
    if (final_byte == '[' && sequence->parameter_count == 0)
    {
        /* Linux console F1-F5: ESC [ [ A..E */
        unsigned char letter;
        if (try_next(parser, SEQUENCE_TIMEOUT_MS, &letter) && letter >= 'A' && letter <= 'E')
        {
            emit_key(parser, (KeyCode)(KEY_F1 + (letter - 'A')), MODIFIER_NONE);
        }
        return;
    }
    int modifiers = modifiers_from_parameter(csi_sequence_number(sequence, 1, 1));
    switch (final_byte)
    {
        case 'A':
            emit_key(parser, KEY_UP, modifiers);
            return;
        case 'B':
            emit_key(parser, KEY_DOWN, modifiers);
            return;
        case 'C':
            emit_key(parser, KEY_RIGHT, modifiers);
            return;
        case 'D':
            emit_key(parser, KEY_LEFT, modifiers);
            return;
        case 'H':
            emit_key(parser, KEY_HOME, modifiers);
            return;
        case 'F':
            emit_key(parser, KEY_END, modifiers);
            return;
        case 'P':
        case 'Q':
        case 'R':
        case 'S':
            emit_key(parser, (KeyCode)(KEY_F1 + (final_byte - 'P')), modifiers);
            return;
        case 'Z':
            emit_key(parser, KEY_TAB, MODIFIER_SHIFT);
            return;
        case 'u':
            emit_from_key_code(parser, csi_sequence_number(sequence, 0, 0), modifiers);
            return;
        case '~':
        case '^':
        case '$':
        case '@':
            dispatch_tilde_sequence(parser, sequence, final_byte, modifiers);
            return;
        default:
            return;
    }
}

static void handle_csi(EscapeSequenceParser *parser)
{
    CsiSequence sequence;
    read_csi(parser, &sequence);
    if (!sequence.is_complete)
    {
        emit_character(parser, '[', MODIFIER_ALT);
        replay_as_text(parser, &sequence);
        return;
    }
    dispatch_csi(parser, &sequence);
}

static void handle_late_csi(EscapeSequenceParser *parser)
{
    CsiSequence sequence;
    read_csi(parser, &sequence);
    int is_key = sequence.is_complete && sequence.final_byte != 0 && strchr("ABCDHFPQRSZ~u^$@", sequence.final_byte) != NULL;
    if (!is_key)
    {
        emit_character(parser, '[', MODIFIER_NONE);
        replay_as_text(parser, &sequence);
        if (sequence.is_complete)
        {
            escape_parser_handle(parser, sequence.final_byte, MODIFIER_NONE);
        }
        return;
    }
    dispatch_csi(parser, &sequence);
}

static void handle_late_ss3(EscapeSequenceParser *parser)
{
    unsigned char b;
    if (!try_next(parser, SEQUENCE_TIMEOUT_MS, &b))
    {
        emit_character(parser, 'O', MODIFIER_NONE);
        return;
    }
    if (b == 0 || strchr("ABCDHFPQRSkmjM", b) == NULL)
    {
        emit_character(parser, 'O', MODIFIER_NONE);
        escape_parser_handle(parser, b, MODIFIER_NONE);
        return;
    }
    dispatch_ss3(parser, b, MODIFIER_NONE);
}

static void handle_ss3(EscapeSequenceParser *parser)
{
    unsigned char b;
    if (!try_next(parser, parser->escape_timeout_ms, &b))
    {
        emit_character(parser, 'O', MODIFIER_ALT);
        return;
    }
    int modifiers = MODIFIER_NONE;
    if (b >= '0' && b <= '9')
    {
        int number = 0;
        while ((b >= '0' && b <= '9') || b == ';')
        {
            if (b != ';')
            {
                number = number * 10 + (b - '0');
            }
            if (!try_next(parser, SEQUENCE_TIMEOUT_MS, &b))
            {
                return;
            }
        }
        modifiers = modifiers_from_parameter(number);
    }
    dispatch_ss3(parser, b, modifiers);
}

static void dispatch_ss3(EscapeSequenceParser *parser, unsigned char b, int modifiers)
{
    switch (b)
    {
        case 'A':
            emit_key(parser, KEY_UP, modifiers);
            return;
        case 'B':
            emit_key(parser, KEY_DOWN, modifiers);
            return;
        case 'C':
            emit_key(parser, KEY_RIGHT, modifiers);
            return;
        case 'D':
            emit_key(parser, KEY_LEFT, modifiers);
            return;
        case 'H':
            emit_key(parser, KEY_HOME, modifiers);
            return;
        case 'F':
            emit_key(parser, KEY_END, modifiers);
            return;
        case 'P':
        case 'Q':
        case 'R':
        case 'S':
            emit_key(parser, (KeyCode)(KEY_F1 + (b - 'P')), modifiers);
            return;
        case 'k':
            emit_key(parser, KEY_KEYPAD_PLUS, modifiers);
            return;
        case 'm':
            emit_key(parser, KEY_KEYPAD_MINUS, modifiers);
            return;
        case 'j':
            emit_key(parser, KEY_KEYPAD_STAR, modifiers);
            return;
        case 'M':
            emit_key(parser, KEY_ENTER, modifiers);
            return;
        case 'o':
            emit_character(parser, '/', MODIFIER_NONE);
            return;
        case 'n':
            emit_character(parser, '.', MODIFIER_NONE);
            return;
        case 'l':
            emit_character(parser, ',', MODIFIER_NONE);
            return;
        case 'X':
            emit_character(parser, '=', MODIFIER_NONE);
            return;
        default:
            break;
    }
    if (b >= 'p' && b <= 'y')
    {
        emit_character(parser, '0' + (b - 'p'), MODIFIER_NONE);
    }
}
