#ifndef BLITE_ESCAPE_SEQUENCE_PARSER_H
#define BLITE_ESCAPE_SEQUENCE_PARSER_H

#include <stdbool.h>

#include "terminals/input_event.h"

/* Supplies the next input byte, waiting up to timeout_ms; returns false on timeout. */
typedef bool (*ByteReader)(void *context, int timeout_ms, unsigned char *byte);
/* Receives a decoded event (ownership of pasted text passes on). */
typedef void (*EventSink)(void *context, InputEvent event);

/*
 * Turns terminal input bytes into key events: control characters, UTF-8,
 * ESC-prefixed Alt keys, CSI and SS3 sequences (xterm, Linux console),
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
    int escape_timeout_ms;
    long long lone_escape_time;
} EscapeSequenceParser;

void escape_parser_init(EscapeSequenceParser *self, ByteReader read, void *read_context, EventSink emit,
                        void *emit_context, unsigned char erase_character);
/* Handles one byte (and whatever belongs to it). */
void escape_parser_handle(EscapeSequenceParser *self, unsigned char byte, int modifiers);

#endif
