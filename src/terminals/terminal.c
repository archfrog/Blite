#include "terminal.h"

#include <string.h>

#ifdef _WIN32
#include "windows/windows_console.h"
#else
#include "unix/unix_terminal.h"
#endif

Terminal *terminal_open(const char **error)
{
#ifdef _WIN32
    return windows_console_open(error);
#else
    return unix_terminal_open(error);
#endif
}

void terminal_close(Terminal *terminal)
{
    terminal->operations->close(terminal);
}

void terminal_suspend(Terminal *terminal)
{
    terminal->operations->suspend(terminal);
}

void terminal_resume(Terminal *terminal)
{
    terminal->operations->resume(terminal);
}

TerminalSize terminal_get_size(Terminal *terminal)
{
    return terminal->operations->get_size(terminal);
}

void terminal_write(Terminal *terminal, const char *text, size_t length)
{
    terminal->operations->write(terminal, text, length);
}

void terminal_write_text(Terminal *terminal, const char *text)
{
    terminal->operations->write(terminal, text, strlen(text));
}

void terminal_set_cursor_color(Terminal *terminal, const char *color)
{
    terminal->operations->set_cursor_color(terminal, color);
}

void terminal_set_cursor_shape(Terminal *terminal, int overstrike)
{
    terminal->operations->set_cursor_shape(terminal, overstrike);
}

int terminal_read_event(Terminal *terminal, int timeout_ms, InputEvent *event)
{
    return terminal->operations->read_event(terminal, timeout_ms, event);
}

void terminal_destroy(Terminal *terminal)
{
    terminal->operations->destroy(terminal);
}
