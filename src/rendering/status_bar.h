#ifndef BLITE_STATUS_BAR_H
#define BLITE_STATUS_BAR_H

#include "input/keystroke_recorder.h"
#include "screen.h"
#include "tiling/editor_window.h"

/*
 * The bottom line: a message on the left and fields on the right, each followed by two spaces and none padded to a fixed width:
 * the mode flags while they are on (Ovr; Rec or Paused), the encoding, the line endings, RO or RW (read-only or not), the size
 * of the marked block if there is one, and the cursor position (Line and Char).
 */
typedef struct StatusBar
{
    char *message;
    int is_error;
} StatusBar;

void status_bar_init(StatusBar *status);
void status_bar_free(StatusBar *status);
void status_bar_show(StatusBar *status, const char *message);
void status_bar_show_error(StatusBar *status, const char *message);
void status_bar_clear(StatusBar *status);
int status_bar_has_message(const StatusBar *status);
void status_bar_draw(const StatusBar *status, Screen *screen, const EditorWindow *window, int insert_mode,
                     const KeystrokeRecorder *recorder);

#endif
