#ifndef BLITE_ESCAPE_SEQUENCE_PARSER_H
#define BLITE_ESCAPE_SEQUENCE_PARSER_H

#include <stdbool.h>

#include "terminals/input_event.h"

/* Supplies the next input byte, waiting up to timeout_ms; returns false on timeout. */
typedef bool (*ByteReader)(void *context, int timeout_ms, unsigned char *byte);
/* Receives a decoded event (ownership of pasted text passes on). */
typedef void (*EventSink)(void *context, InputEvent event);

/*
 * Which keys the sequences ESC [ 25 ~ to ESC [ 34 ~ (VT220's F13 to F20) are: terminals send them for Shift with the function
 * keys, but count differently. Chosen by TERM.
 */
typedef enum FunctionKeyLayout
{
    FUNCTION_KEYS_XTERM,         /* F13 to F20, which Blite doesn't use: shifted keys come with a modifier parameter */
    FUNCTION_KEYS_RXVT,          /* rxvt and urxvt: Shift+F3 to Shift+F10 (Shift+F1 and F2 are F11 and F12) */
    FUNCTION_KEYS_LINUX_CONSOLE, /* the Linux console's default keymap: Shift+F1 to Shift+F8 */
} FunctionKeyLayout;

/* The layout for a terminal type (the TERM variable; NULL if unset). */
FunctionKeyLayout function_key_layout_for(const char *term);

/*
 * Turns terminal input bytes into key events: control characters, UTF-8,
 * ESC-prefixed Alt keys, also before a whole sequence (rxvt's Alt+F2 is
 * ESC ESC [ 12 ~), CSI and SS3 sequences (xterm, Linux console),
 * modifyOtherKeys, bracketed paste. An ESC alone is the Escape key after a
 * short wait (longer over SSH, or BLITE_ESCDELAY ms); if the rest of a
 * sequence arrives late (slow links), it is still recognized.
 */
typedef struct EscapeSequenceParser
{
    ByteReader read;
    void *read_context;
    EventSink emit;
    void *emit_context;
    unsigned char erase_character;
    FunctionKeyLayout function_keys;
    int escape_timeout_ms;
    long long lone_escape_time;
    int prefix_modifiers; /* MODIFIER_ALT while decoding a sequence that an ESC of its own came before, else none */
} EscapeSequenceParser;

void escape_parser_init(EscapeSequenceParser *self, ByteReader read, void *read_context, EventSink emit,
                        void *emit_context, unsigned char erase_character, FunctionKeyLayout function_keys);
/* Handles one byte (and whatever belongs to it). */
void escape_parser_handle(EscapeSequenceParser *self, unsigned char byte, int modifiers);

#endif
