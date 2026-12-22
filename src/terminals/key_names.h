#ifndef BLITE_KEY_NAMES_H
#define BLITE_KEY_NAMES_H

#include "input_event.h"

/*
 * Key names as used in the keymap: "C-" for Ctrl, "M-" for Alt, then for
 * characters the (lowercased, with Ctrl/Alt) character, otherwise "S-" for
 * Shift and the key's name ("Enter", "PgUp", "F5"...).
 */
const char *key_names_name_of(const InputEvent *event, char *buffer, int size);
/* The name of a key code ("Enter", "Bksp", "F1"...). */
const char *key_names_of_code(KeyCode key);
/* A keymap name as the help writes it: "Alt+Left" for "M-Left", "Ctrl+Minus" for "C--", "Keypad +" for "Pad+"; malloc'd. */
char *key_names_display_name(const char *name);

#endif
