#include "window_commands.h"

#include <stdlib.h>

#include "command_group.h"
#include "foundation/memory.h"
#include "rendering/editor_renderer.h"

WindowCommands *window_commands_new(Editor *editor)
{
    WindowCommands *commands = mem_zalloc(sizeof(WindowCommands));
    commands->editor = editor;
    return commands;
}

void window_commands_free(WindowCommands *commands)
{
    free(commands);
}

static void switch_up(void *context)
{
    windows_switch_to(context, DIRECTION_UP);
}

static void switch_down(void *context)
{
    windows_switch_to(context, DIRECTION_DOWN);
}

static void switch_left(void *context)
{
    windows_switch_to(context, DIRECTION_LEFT);
}

static void switch_right(void *context)
{
    windows_switch_to(context, DIRECTION_RIGHT);
}

void window_commands_register(WindowCommands *commands, Keymap *keymap)
{
    keymap_bind(keymap, "F1", windows_change_window, commands);
    keymap_bind(keymap, "F2", windows_resize_window, commands);
    keymap_bind(keymap, "F3", windows_create_window, commands);
    keymap_bind(keymap, "F4", windows_delete_window, commands);
    keymap_bind(keymap, "M-F1", windows_toggle_borders, commands);
    keymap_bind(keymap, "M-F2", windows_toggle_zoom, commands);
    keymap_bind(keymap, "C-z", windows_toggle_zoom, commands);
    keymap_bind(keymap, "S-Up", switch_up, commands);
    keymap_bind(keymap, "M-Up", switch_up, commands);
    keymap_bind(keymap, "S-Down", switch_down, commands);
    keymap_bind(keymap, "M-Down", switch_down, commands);
    keymap_bind(keymap, "S-Left", switch_left, commands);
    keymap_bind(keymap, "M-Left", switch_left, commands);
    keymap_bind(keymap, "S-Right", switch_right, commands);
    keymap_bind(keymap, "M-Right", switch_right, commands);
}

static void unzoom(WindowCommands *commands)
{
    commands->editor->windows->is_zoomed = 0;
}

void windows_change_window(void *context)
{
    WindowCommands *commands = context;
    unzoom(commands);
    Direction direction;
    if (prompter_ask_direction(commands->editor->prompter, "Point to destination (use cursor keys).", &direction))
    {
        windows_switch_to(commands, direction);
    }
}

void windows_switch_to(WindowCommands *commands, Direction direction)
{
    Editor *editor = commands->editor;
    unzoom(commands);
    editor_renderer_update_layout(editor->renderer);
    EditorWindow *neighbor = window_manager_neighbor(editor->windows, command_window(editor), direction);
    if (neighbor == NULL)
    {
        status_bar_show_error(&editor->status, "No window there.");
        return;
    }
    editor->windows->current = neighbor;
}

void windows_create_window(void *context)
{
    WindowCommands *commands = context;
    Editor *editor = commands->editor;
    unzoom(commands);
    Direction side;
    if (!prompter_ask_direction(editor->prompter, "Select side for new window (use cursor keys).", &side))
    {
        return;
    }
    if (!window_manager_can_split(editor->windows, side))
    {
        status_bar_show_error(&editor->status, "Window would be too small.");
        return;
    }
    window_manager_split_current(editor->windows, side);
}

void windows_delete_window(void *context)
{
    WindowCommands *commands = context;
    Editor *editor = commands->editor;
    unzoom(commands);
    Direction edge;
    if (!prompter_ask_direction(editor->prompter, "Select window edge to delete (use cursor keys).", &edge))
    {
        return;
    }
    editor_renderer_update_layout(editor->renderer);
    EditorWindow *target = window_manager_neighbor(editor->windows, command_window(editor), edge);
    if (target == NULL)
    {
        status_bar_show_error(&editor->status, "No window there.");
        return;
    }
    window_manager_remove(editor->windows, target);
}

static void move_border(TileNode *split, KeyCode key)
{
    if (split->side_by_side && key == KEY_LEFT)
    {
        tile_node_move_border(split, -1);
    }
    else if (split->side_by_side && key == KEY_RIGHT)
    {
        tile_node_move_border(split, 1);
    }
    else if (!split->side_by_side && key == KEY_UP)
    {
        tile_node_move_border(split, -1);
    }
    else if (!split->side_by_side && key == KEY_DOWN)
    {
        tile_node_move_border(split, 1);
    }
}

void windows_resize_window(void *context)
{
    WindowCommands *commands = context;
    Editor *editor = commands->editor;
    unzoom(commands);
    Direction edge;
    if (!prompter_ask_direction(editor->prompter, "Select an edge to move (use cursor keys).", &edge))
    {
        return;
    }
    editor_renderer_update_layout(editor->renderer);
    TileNode *split = window_manager_split_at_edge(editor->windows, command_window(editor), edge);
    if (split == NULL)
    {
        status_bar_show_error(&editor->status, "No window edge there.");
        return;
    }
    for (;;)
    {
        status_bar_show(&editor->status, "Move to new position and press Enter.");
        editor_renderer_render(editor->renderer);
        InputEvent input = input_queue_next(&editor->input);
        if (!input_event_is_key(&input))
        {
            input_event_dispose(&input);
            continue;
        }
        if (input.key == KEY_ENTER || input.key == KEY_ESCAPE)
        {
            status_bar_clear(&editor->status);
            return;
        }
        move_border(split, input.key);
    }
}

void windows_toggle_zoom(void *context)
{
    WindowCommands *commands = context;
    WindowManager *windows = commands->editor->windows;
    if (windows->is_zoomed)
    {
        windows->is_zoomed = 0;
        return;
    }
    if (window_manager_has_single_window(windows))
    {
        status_bar_show(&commands->editor->status, "Only one window.");
        return;
    }
    windows->is_zoomed = 1;
}

void windows_toggle_borders(void *context)
{
    Editor *editor = ((WindowCommands *)context)->editor;
    editor->settings->show_borders = !editor->settings->show_borders;
    status_bar_show(&editor->status, editor->settings->show_borders ? "Borders on." : "Borders off.");
}
