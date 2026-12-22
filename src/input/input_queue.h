#ifndef BLITE_INPUT_QUEUE_H
#define BLITE_INPUT_QUEUE_H

#include <stdbool.h>

#include "keystroke_recorder.h"
#include "terminals/terminal.h"

/* What the queue asks of the editor while it waits for input (the editor's autosave and emergency stop). */
typedef struct InputQueueHost
{
    void *context;
    /* How long to wait for input before on_idle, in milliseconds; -1 for as long as it takes. */
    int (*idle_timeout)(void *context);
    /* Nothing came for idle_timeout milliseconds. */
    void (*on_idle)(void *context);
    /* Blite must stop now (INPUT_STOP): the terminal is gone, or the system is shutting down. Does not return. */
    void (*on_stop)(void *context);
} InputQueueHost;

/*
 * Where the editor gets its input: keystrokes being played back first, then
 * the terminal. If the terminal read fails, a redraw event is returned, and
 * also when the window gets the focus or files have changed, so only the main
 * loop has to know of those. A stop and waiting too long go to the host, from
 * wherever input is read (the main loop, a prompt or a list), and a redraw
 * event is returned after on_idle.
 */
typedef struct InputQueue
{
    Terminal *terminal;
    EventList playback;
    int playback_position;
    KeystrokeRecorder recorder;
    /* News that only concern the main loop, which clears them when it has looked for changed files. */
    bool focus_gained; /* The user came back to the window. */
    bool files_changed; /* Another program may have changed an open file. */
    InputQueueHost host; /* all NULL until input_queue_set_host */
} InputQueue;

void input_queue_init(InputQueue *self, Terminal *terminal);
void input_queue_free(InputQueue *self);
/* Copies `host`. */
void input_queue_set_host(InputQueue *self, const InputQueueHost *host);
/* Plays these keystrokes before reading more input (copies them). */
void input_queue_play_back(InputQueue *self, const EventList *keystrokes);
/* The next event; the caller owns it (input_event_dispose). */
InputEvent input_queue_next(InputQueue *self);

#endif
