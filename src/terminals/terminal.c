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

void terminal_close(Terminal *self)
{
    self->operations->close(self);
}

void terminal_suspend(Terminal *self, TerminalSuspension suspension)
{
    self->operations->suspend(self, suspension);
}

void terminal_resume(Terminal *self)
{
    self->operations->resume(self);
}

TerminalSize terminal_get_size(Terminal *self)
{
    return self->operations->get_size(self);
}

void terminal_write(Terminal *self, const char *text, size_t length)
{
    self->operations->write(self, text, length);
}

void terminal_write_text(Terminal *self, const char *text)
{
    self->operations->write(self, text, strlen(text));
}

void terminal_set_cursor_color(Terminal *self, const char *color)
{
    self->operations->set_cursor_color(self, color);
}

void terminal_set_cursor_shape(Terminal *self, CursorShape shape)
{
    self->operations->set_cursor_shape(self, shape);
}

bool terminal_read_event(Terminal *self, int timeout_ms, InputEvent *event)
{
    return self->operations->read_event(self, timeout_ms, event);
}

void terminal_destroy(Terminal *self)
{
    self->operations->destroy(self);
}
