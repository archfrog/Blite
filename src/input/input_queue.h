#ifndef BLITE_INPUT_QUEUE_H
#define BLITE_INPUT_QUEUE_H

#include "keystroke_recorder.h"
#include "terminals/terminal.h"

/*
 * Where the editor gets its input: keystrokes being played back first, then
 * the terminal. If the terminal read fails, a redraw event is returned.
 */
typedef struct InputQueue
{
    Terminal *terminal;
    EventList playback;
    int playback_position;
    KeystrokeRecorder recorder;
} InputQueue;

void input_queue_init(InputQueue *queue, Terminal *terminal);
void input_queue_free(InputQueue *queue);
/* Plays these keystrokes before reading more input (copies them). */
void input_queue_play_back(InputQueue *queue, const EventList *keystrokes);
/* The next event; the caller owns it (input_event_dispose). */
InputEvent input_queue_next(InputQueue *queue);

#endif
