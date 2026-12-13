#include "input_queue.h"

void input_queue_init(InputQueue *queue, Terminal *terminal)
{
    queue->terminal = terminal;
    event_list_init(&queue->playback);
    queue->playback_position = 0;
    keystroke_recorder_init(&queue->recorder);
}

void input_queue_free(InputQueue *queue)
{
    event_list_free(&queue->playback);
    keystroke_recorder_free(&queue->recorder);
}

void input_queue_play_back(InputQueue *queue, const EventList *keystrokes)
{
    EventList combined;
    event_list_init(&combined);
    for (int i = 0; i < keystrokes->length; i++)
    {
        event_list_add(&combined, &keystrokes->data[i]);
    }
    for (int i = queue->playback_position; i < queue->playback.length; i++)
    {
        event_list_add(&combined, &queue->playback.data[i]);
    }
    event_list_free(&queue->playback);
    queue->playback = combined;
    queue->playback_position = 0;
}

InputEvent input_queue_next(InputQueue *queue)
{
    if (queue->playback_position < queue->playback.length)
    {
        InputEvent played = input_event_clone(&queue->playback.data[queue->playback_position++]);
        if (queue->playback_position >= queue->playback.length)
        {
            event_list_free(&queue->playback);
            queue->playback_position = 0;
        }
        return played;
    }
    InputEvent received;
    if (terminal_read_event(queue->terminal, -1, &received))
    {
        keystroke_recorder_record(&queue->recorder, &received);
        return received;
    }
    return input_event_redraw();
}
