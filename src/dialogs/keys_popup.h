#ifndef BLITE_KEYS_POPUP_H
#define BLITE_KEYS_POPUP_H

#include <stdbool.h>

#include "core/editor.h"
#include "terminals/input_event.h"

/*
 * Alt+H in a popup (Mikael's choice: in every popup, the help's own too): a small popup titled "Keys" over it, listing the keys
 * of its hint one a line, the key and what it does in two columns. The hint is the text the popup shows on the status line or on
 * its frame, as "key=action" pairs two spaces apart ("↑↓=select  Enter=edit  Esc=exit"), so that the two can't disagree. Enter
 * and Esc close it; the caller then draws its own popup again.
 */
void keys_popup_show(Editor *editor, const char *hint);
/* Whether `input` is the key that shows the Keys popup: Alt+H, as for the help everywhere else. */
bool keys_popup_is_key(const InputEvent *input);

#endif
