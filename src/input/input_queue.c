#include "input_queue.h"

void input_queue_init(InputQueue *self, Terminal *terminal)
{
    self->terminal = terminal;
    event_list_init(&self->playback);
    self->playback_position = 0;
    keystroke_recorder_init(&self->recorder);
    self->focus_gained = false;
    self->files_changed = false;
    self->host.context = NULL;
    self->host.idle_timeout = NULL;
    self->host.on_idle = NULL;
    self->host.on_stop = NULL;
}

void input_queue_set_host(InputQueue *self, const InputQueueHost *host)
{
    self->host = *host;
}

void input_queue_free(InputQueue *self)
{
    event_list_free(&self->playback);
    keystroke_recorder_free(&self->recorder);
}

void input_queue_play_back(InputQueue *self, const EventList *keystrokes)
{
    EventList combined;
    event_list_init(&combined);
    for (int i = 0; i < keystrokes->length; i++)
    {
        event_list_add(&combined, &keystrokes->data[i]);
    }
    for (int i = self->playback_position; i < self->playback.length; i++)
    {
        event_list_add(&combined, &self->playback.data[i]);
    }
    event_list_free(&self->playback);
    self->playback = combined;
    self->playback_position = 0;
}

InputEvent input_queue_next(InputQueue *self)
{
    if (self->playback_position < self->playback.length)
    {
        InputEvent played = input_event_clone(&self->playback.data[self->playback_position++]);
        if (self->playback_position >= self->playback.length)
        {
            event_list_free(&self->playback);
            self->playback_position = 0;
        }
        return played;
    }
    InputEvent received;
    int timeout = self->host.idle_timeout != NULL ? self->host.idle_timeout(self->host.context) : -1;
    if (terminal_read_event(self->terminal, timeout, &received))
    {
        if (received.kind == INPUT_STOP)
        {
            if (self->host.on_stop != NULL)
            {
                self->host.on_stop(self->host.context);
            }
            return input_event_redraw();
        }
        if (received.kind == INPUT_FOCUS)
        {
            self->focus_gained = true;
            return input_event_redraw();
        }
        if (received.kind == INPUT_FILES_CHANGED)
        {
            self->files_changed = true;
            return input_event_redraw();
        }
        keystroke_recorder_record(&self->recorder, &received);
        return received;
    }
    if (timeout >= 0 && self->host.on_idle != NULL)
    {
        self->host.on_idle(self->host.context);
    }
    return input_event_redraw();
}
