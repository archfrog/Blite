#ifndef BLITE_CONSOLE_KEY_DECODER_H
#define BLITE_CONSOLE_KEY_DECODER_H

#ifdef _WIN32

#include <windows.h>

#include "terminals/input_event.h"

/*
 * Turns Windows console key records into key events: special keys by virtual
 * key code, Ctrl/Alt combinations by key (so Alt+X works on any layout),
 * AltGr characters as plain characters, and surrogate pairs joined.
 */
typedef struct ConsoleKeyDecoder
{
    WCHAR pending_high_surrogate;
} ConsoleKeyDecoder;

/* Decodes a key-down record; returns 0 if it produces no event (modifier keys...). */
int console_key_decoder_decode(ConsoleKeyDecoder *decoder, const KEY_EVENT_RECORD *record, InputEvent *event);

#endif

#endif
