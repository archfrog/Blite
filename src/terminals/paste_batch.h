#ifndef BLITE_PASTE_BATCH_H
#define BLITE_PASTE_BATCH_H

#include "input_event.h"

/*
 * Tells pasted text from typed keys where the terminal gives no sign of a paste (the Windows console, which delivers pasted text
 * as key presses): keys read in one go are taken as pasted if there are at least three, all of them plain characters, Enters and
 * Tabs, with at least one character among them. They may start with Enter or Tab: indented code, or a later part of a long paste.
 * A key held down that repeats Enter or Tab alone stays keys, so that each still does what the key does.
 */

/* The text that `keys` paste, with Enter as "\n" and Tab as "\t" (malloc'd, caller frees), or NULL if they are typed keys. */
char *paste_batch_text(const InputEvent *keys, int count);

#endif
