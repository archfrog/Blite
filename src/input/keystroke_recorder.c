#include "keystroke_recorder.h"

#include <stdlib.h>

#include "foundation/memory.h"

void event_list_init(EventList *list)
{
    list->data = NULL;
    list->length = 0;
    list->capacity = 0;
}

void event_list_free(EventList *list)
{
    for (int i = 0; i < list->length; i++)
    {
        input_event_dispose(&list->data[i]);
    }
    free(list->data);
    event_list_init(list);
}

void event_list_add(EventList *list, const InputEvent *event)
{
    if (list->length >= list->capacity)
    {
        list->capacity = mem_grow(list->capacity, list->length + 1);
        list->data = mem_realloc(list->data, sizeof(InputEvent) * (size_t)list->capacity);
    }
    list->data[list->length++] = input_event_clone(event);
}

void keystroke_recorder_init(KeystrokeRecorder *recorder)
{
    event_list_init(&recorder->recording);
    event_list_init(&recorder->macro);
    recorder->is_recording = 0;
    recorder->is_paused = 0;
}

void keystroke_recorder_free(KeystrokeRecorder *recorder)
{
    event_list_free(&recorder->recording);
    event_list_free(&recorder->macro);
}

void keystroke_recorder_start(KeystrokeRecorder *recorder)
{
    recorder->is_recording = 1;
    recorder->is_paused = 0;
    event_list_free(&recorder->recording);
}

void keystroke_recorder_stop(KeystrokeRecorder *recorder)
{
    recorder->is_recording = 0;
    recorder->is_paused = 0;
    event_list_free(&recorder->macro);
    recorder->macro = recorder->recording;
    event_list_init(&recorder->recording);
}

void keystroke_recorder_toggle_pause(KeystrokeRecorder *recorder)
{
    recorder->is_paused = !recorder->is_paused;
}

void keystroke_recorder_record(KeystrokeRecorder *recorder, const InputEvent *event)
{
    if (recorder->is_recording && !recorder->is_paused && event->kind != INPUT_REDRAW)
    {
        event_list_add(&recorder->recording, event);
    }
}

void keystroke_recorder_drop_last(KeystrokeRecorder *recorder)
{
    if (recorder->recording.length > 0)
    {
        recorder->recording.length--;
        input_event_dispose(&recorder->recording.data[recorder->recording.length]);
    }
}

int keystroke_recorder_has_macro(const KeystrokeRecorder *recorder)
{
    return recorder->macro.length > 0;
}
