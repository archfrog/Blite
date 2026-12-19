#ifndef BLITE_INPUT_QUEUE_H
#define BLITE_INPUT_QUEUE_H

#include "keystroke_recorder.h"
#include "terminals/terminal.h"

/*
 * Where the editor gets its input: keystrokes being played back first, then
 * the terminal. If the terminal read fails, a redraw event is returned, and
 * also when the window gets the focus, so only the main loop has to know of it.
 */
typedef struct InputQueue
{
    Terminal *terminal;
    EventList playback;
    int playback_position;
    KeystrokeRecorder recorder;
    int focus_gained; /* the user came back to the window; the main loop clears it when it has looked for changed files */
} InputQueue;

void input_queue_init(InputQueue *self, Terminal *terminal);
void input_queue_free(InputQueue *self);
/* Plays these keystrokes before reading more input (copies them). */
void input_queue_play_back(InputQueue *self, const EventList *keystrokes);
/* The next event; the caller owns it (input_event_dispose). */
InputEvent input_queue_next(InputQueue *self);

#endif
