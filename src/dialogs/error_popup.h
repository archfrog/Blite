#ifndef BLITE_ERROR_POPUP_H
#define BLITE_ERROR_POPUP_H

#include "core/editor.h"
#include "foundation/rune.h"

/* How the user closed an error popup. */
typedef enum ErrorPopupAnswer
{
    ERROR_POPUP_ENTER,
    ERROR_POPUP_ESCAPE,
} ErrorPopupAnswer;

/*
 * Shows an error where text is at risk (a save that failed, an autosave that couldn't write a recovery file), or a file that can't
 * be opened, in a popup in the middle of the screen, as the status line alone is easily missed; other errors stay on the status
 * line (Mikael's choice). Only Enter and Esc close it, so that typing can't by accident. The message is wrapped to fit; the status
 * line is cleared, so that it doesn't say the same, also after the popup. `keys` says what the two keys do, on the bottom of the
 * frame: "Enter=another name  Esc=close".
 */
ErrorPopupAnswer error_popup_show(Editor *editor, const char *message, const char *keys);
/*
 * Asks a question where text is at risk (whether to restore a recovery file) in the same popup, under `title`, with `keys` on the
 * bottom of the frame ("y=restore  n=not now  d=delete"). Only the lowercase ASCII `letters` (either case) and Esc answer it, so
 * that typing or an Enter out of habit can't; returns the letter, in lowercase, or 0 for Esc.
 */
rune error_popup_ask(Editor *editor, const char *title, const char *message, const char *keys, const char *letters);

#endif
