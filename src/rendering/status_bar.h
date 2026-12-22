#ifndef BLITE_STATUS_BAR_H
#define BLITE_STATUS_BAR_H

#include <stdbool.h>

#include "input/keystroke_recorder.h"
#include "screen.h"
#include "tiling/editor_window.h"

/*
 * The bottom line: a message on the left and fields on the right, each followed by two spaces and none padded to a fixed width:
 * the mode flags while they are on (Ovr; Rec or Paused), the syntax if there is one, the encoding, the line endings, RO or RW
 * (read-only or not), the size of the marked block if there is one, and the cursor position (Line and Char). A screen too narrow
 * for them all leaves out the syntax.
 */
typedef struct StatusBar
{
    char *message;
    bool is_error;
} StatusBar;

void status_bar_init(StatusBar *self);
void status_bar_free(StatusBar *self);
void status_bar_show(StatusBar *self, const char *message);
void status_bar_show_error(StatusBar *self, const char *message);
void status_bar_clear(StatusBar *self);
bool status_bar_has_message(const StatusBar *self);
/* `syntax_name` is the name syntax_highlighter_name_for gives for the window's document. */
void status_bar_draw(const StatusBar *self, Screen *screen, const EditorWindow *window, const char *syntax_name,
                     bool insert_mode, const KeystrokeRecorder *recorder);

#endif
