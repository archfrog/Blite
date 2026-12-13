#ifndef BLITE_KEYSTROKE_RECORDER_H
#define BLITE_KEYSTROKE_RECORDER_H

#include "terminals/input_event.h"

/* A list of input events (owning their pasted text). */
typedef struct EventList
{
    InputEvent *data;
    int length;
    int capacity;
} EventList;

void event_list_init(EventList *list);
void event_list_free(EventList *list);
/* Adds a copy of the event. */
void event_list_add(EventList *list, const InputEvent *event);

/* Records keystrokes for F7 (remember) and F8 (playback). */
typedef struct KeystrokeRecorder
{
    EventList recording;
    EventList macro;
    int is_recording;
    int is_paused;
} KeystrokeRecorder;

void keystroke_recorder_init(KeystrokeRecorder *recorder);
void keystroke_recorder_free(KeystrokeRecorder *recorder);
void keystroke_recorder_start(KeystrokeRecorder *recorder);
void keystroke_recorder_stop(KeystrokeRecorder *recorder);
void keystroke_recorder_toggle_pause(KeystrokeRecorder *recorder);
void keystroke_recorder_record(KeystrokeRecorder *recorder, const InputEvent *event);
void keystroke_recorder_drop_last(KeystrokeRecorder *recorder);
int keystroke_recorder_has_macro(const KeystrokeRecorder *recorder);

#endif
