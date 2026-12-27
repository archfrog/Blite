#ifndef BLITE_CONSOLE_KEY_DECODER_H
#define BLITE_CONSOLE_KEY_DECODER_H

#ifdef _WIN32

#include <stdbool.h>
#include <windows.h>

#include "terminals/input_event.h"

/*
 * Turns Windows console key records into key events: special keys by virtual
 * key code, Ctrl/Alt combinations by key (so Alt+X works on any layout),
 * AltGr characters (also Ctrl with either Alt) as plain characters, and surrogate pairs joined.
 */
typedef struct ConsoleKeyDecoder
{
    WCHAR pending_high_surrogate;
} ConsoleKeyDecoder;

/*
 * Decodes a key record, pressed or released (a released Alt gives the character an Alt+keypad entry composed); returns false if
 * it produces no event (modifier keys, other keys released, the first half of a surrogate pair...).
 */
bool console_key_decoder_decode(ConsoleKeyDecoder *self, const KEY_EVENT_RECORD *record, InputEvent *event);

#endif

#endif
