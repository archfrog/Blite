#ifndef BLITE_KEYSTROKE_RECORDER_H
#define BLITE_KEYSTROKE_RECORDER_H

#include <stdbool.h>

#include "terminals/input_event.h"

/* A list of input events (owning their pasted text). */
typedef struct EventList
{
    InputEvent *data;
    int length;
    int capacity;
} EventList;

void event_list_init(EventList *self);
void event_list_free(EventList *self);
/* Adds a copy of the event. */
void event_list_add(EventList *self, const InputEvent *event);

/* Records keystrokes for F7 (remember) and F8 (playback). */
typedef struct KeystrokeRecorder
{
    EventList recording;
    EventList macro;
    bool is_recording;
    bool is_paused;
} KeystrokeRecorder;

void keystroke_recorder_init(KeystrokeRecorder *self);
void keystroke_recorder_free(KeystrokeRecorder *self);
void keystroke_recorder_start(KeystrokeRecorder *self);
void keystroke_recorder_stop(KeystrokeRecorder *self);
void keystroke_recorder_toggle_pause(KeystrokeRecorder *self);
void keystroke_recorder_record(KeystrokeRecorder *self, const InputEvent *event);
void keystroke_recorder_drop_last(KeystrokeRecorder *self);
bool keystroke_recorder_has_macro(const KeystrokeRecorder *self);

#endif
