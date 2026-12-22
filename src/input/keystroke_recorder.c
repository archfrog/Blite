#include "keystroke_recorder.h"

#include <stdlib.h>

#include "foundation/memory.h"

void event_list_init(EventList *self)
{
    self->data = NULL;
    self->length = 0;
    self->capacity = 0;
}

void event_list_free(EventList *self)
{
    for (int i = 0; i < self->length; i++)
    {
        input_event_dispose(&self->data[i]);
    }
    free(self->data);
    event_list_init(self);
}

void event_list_add(EventList *self, const InputEvent *event)
{
    if (self->length >= self->capacity)
    {
        self->capacity = mem_grow(self->capacity, self->length + 1);
        self->data = mem_realloc(self->data, sizeof(InputEvent) * (size_t)self->capacity);
    }
    self->data[self->length++] = input_event_clone(event);
}

void keystroke_recorder_init(KeystrokeRecorder *self)
{
    event_list_init(&self->recording);
    event_list_init(&self->macro);
    self->is_recording = false;
    self->is_paused = false;
}

void keystroke_recorder_free(KeystrokeRecorder *self)
{
    event_list_free(&self->recording);
    event_list_free(&self->macro);
}

void keystroke_recorder_start(KeystrokeRecorder *self)
{
    self->is_recording = true;
    self->is_paused = false;
    event_list_free(&self->recording);
}

void keystroke_recorder_stop(KeystrokeRecorder *self)
{
    self->is_recording = false;
    self->is_paused = false;
    event_list_free(&self->macro);
    self->macro = self->recording;
    event_list_init(&self->recording);
}

void keystroke_recorder_toggle_pause(KeystrokeRecorder *self)
{
    self->is_paused = !self->is_paused;
}

void keystroke_recorder_record(KeystrokeRecorder *self, const InputEvent *event)
{
    if (self->is_recording && !self->is_paused && event->kind != INPUT_REDRAW)
    {
        event_list_add(&self->recording, event);
    }
}

void keystroke_recorder_drop_last(KeystrokeRecorder *self)
{
    if (self->recording.length > 0)
    {
        self->recording.length--;
        input_event_dispose(&self->recording.data[self->recording.length]);
    }
}

bool keystroke_recorder_has_macro(const KeystrokeRecorder *self)
{
    return self->macro.length > 0;
}
