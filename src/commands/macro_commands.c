#include "macro_commands.h"

#include <stdlib.h>
#include <string.h>

#include "command_group.h"
#include "foundation/memory.h"
#include "rendering/editor_renderer.h"

#define MAX_REPEAT_DIGITS 6

MacroCommands *macro_commands_new(Editor *editor)
{
    MacroCommands *commands = mem_zalloc(sizeof(MacroCommands));
    commands->editor = editor;
    return commands;
}

void macro_commands_free(MacroCommands *commands)
{
    free(commands);
}

void macro_commands_register(MacroCommands *commands, Keymap *keymap)
{
    keymap_bind(keymap, "C-r", macros_repeat, commands);
    keymap_bind(keymap, "F7", macros_remember, commands);
    keymap_bind(keymap, "S-F7", macros_pause_recording, commands);
    keymap_bind(keymap, "F8", macros_playback, commands);
}

void macros_repeat(void *context)
{
    Editor *editor = ((MacroCommands *)context)->editor;
    int digits[MAX_REPEAT_DIGITS];
    int count = 0;
    for (;;)
    {
        editor_renderer_draw_all(editor->renderer);
        prompter_draw_prompt_line(editor->prompter, "Repeat count: ", digits, count, count);
        screen_flush(editor->screen, editor->terminal);
        InputEvent input = input_queue_next(&editor->input);
        if (!input_event_is_key(&input))
        {
            input_event_dispose(&input);
            continue;
        }
        if (input.key == KEY_ESCAPE)
        {
            return;
        }
        if (input.key == KEY_BACKSPACE)
        {
            if (count > 0)
            {
                count--;
            }
            continue;
        }
        int is_digit = input.key == KEY_CHARACTER && input.modifiers == MODIFIER_NONE && input.character >= '0' && input.character <= '9';
        if (is_digit && count < MAX_REPEAT_DIGITS)
        {
            digits[count++] = input.character;
            continue;
        }
        char name[48];
        input_event_name(&input, name, sizeof(name));
        if (strcmp(name, "C-r") == 0 && count == 0)
        {
            continue;
        }
        int times = 0;
        for (int i = 0; i < count; i++)
        {
            times = times * 10 + (digits[i] - '0');
        }
        if (count == 0)
        {
            times = 1;
        }
        for (int i = 0; i < times && !editor->quit_requested; i++)
        {
            editor_dispatch(editor, &input);
        }
        input_event_dispose(&input);
        return;
    }
}

void macros_remember(void *context)
{
    Editor *editor = ((MacroCommands *)context)->editor;
    KeystrokeRecorder *recorder = &editor->input.recorder;
    if (recorder->is_recording)
    {
        keystroke_recorder_drop_last(recorder); /* the F7 that ended recording */
        keystroke_recorder_stop(recorder);
        status_bar_show(&editor->status, "Keystroke macro defined.");
        return;
    }
    if (keystroke_recorder_has_macro(recorder) &&
        prompter_ask_letter(editor->prompter, "Overwrite existing keystroke macro [yn]? ", "yn") != 'y')
    {
        return;
    }
    keystroke_recorder_start(recorder);
    status_bar_show(&editor->status, "Defining keystroke macro.");
}

void macros_pause_recording(void *context)
{
    Editor *editor = ((MacroCommands *)context)->editor;
    KeystrokeRecorder *recorder = &editor->input.recorder;
    if (!recorder->is_recording)
    {
        status_bar_show_error(&editor->status, "Not remembering.");
        return;
    }
    if (!recorder->is_paused)
    {
        keystroke_recorder_drop_last(recorder); /* the Shift+F7 itself */
    }
    keystroke_recorder_toggle_pause(recorder);
    status_bar_show(&editor->status, recorder->is_paused ? "Recording paused." : "Recording resumed.");
}

void macros_playback(void *context)
{
    Editor *editor = ((MacroCommands *)context)->editor;
    KeystrokeRecorder *recorder = &editor->input.recorder;
    if (recorder->is_recording)
    {
        keystroke_recorder_drop_last(recorder);
        status_bar_show_error(&editor->status, "Can't play back while remembering.");
        return;
    }
    if (!keystroke_recorder_has_macro(recorder))
    {
        status_bar_show_error(&editor->status, "No keystroke macro defined.");
        return;
    }
    input_queue_play_back(&editor->input, &recorder->macro);
}
