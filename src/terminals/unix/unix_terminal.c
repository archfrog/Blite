#include "unix_terminal.h"

#ifndef _WIN32

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include "escape_sequence_parser.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "platform/clock.h"

/*
 * Entering: the alternate screen, keypad application mode, bracketed paste, xterm modifyOtherKeys, the kitty keyboard
 * protocol's "disambiguate" level (pushed after switching to the alternate screen, which keeps its own stack of flags), no
 * autowrap. Without the kitty protocol, terminals such as Alacritty send the keypad's *, - and + as plain characters, so
 * they can't be told from the main keyboard's. Terminals that don't know a sequence ignore it. Leaving undoes it all, in
 * reverse order.
 */
static const char *enter_sequence = "\x1b[?1049h\x1b=\x1b[?2004h\x1b[>4;1m\x1b[>1u\x1b[?7l\x1b[0m\x1b[H\x1b[2J";
static const char *leave_sequence = "\x1b[0m\x1b[?7h\x1b[<u\x1b[>4m\x1b[?2004l\x1b>\x1b[?25h\x1b[?1049l";

typedef struct UnixTerminal
{
    Terminal base;
    struct termios original;
    int is_linux_console;
    char cursor_color[16];
    char *shell;
    EscapeSequenceParser parser;
    unsigned char buffer[4096];
    int buffer_start;
    int buffer_end;
    InputEvent *events;
    int event_count;
    int event_capacity;
} UnixTerminal;

static int resize_pipe[2] = { -1, -1 };

static void on_resize(int signal_number)
{
    (void)signal_number;
    int saved = errno;
    char byte = 'r';
    if (write(resize_pipe[1], &byte, 1) < 0)
    {
        /* nothing to do: a redraw is already pending */
    }
    errno = saved;
}

static void write_all(const char *text, size_t length)
{
    size_t offset = 0;
    while (offset < length)
    {
        ssize_t written = write(STDOUT_FILENO, text + offset, length - offset);
        if (written > 0)
        {
            offset += (size_t)written;
        }
        else if (written < 0 && errno == EINTR)
        {
            continue;
        }
        else
        {
            return;
        }
    }
}

static void write_cursor_color(UnixTerminal *terminal)
{
    if (terminal->is_linux_console)
    {
        return;
    }
    StringBuilder sequence;
    sb_init(&sequence);
    sb_append(&sequence, "\x1b]12;");
    sb_append(&sequence, terminal->cursor_color);
    sb_append(&sequence, "\x1b\\");
    write_all(sequence.data, sequence.length);
    sb_free(&sequence);
}

static void apply_raw_mode(const struct termios *original)
{
    struct termios raw = *original;
    raw.c_iflag &= ~(tcflag_t)(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
    raw.c_oflag &= ~(tcflag_t)OPOST;
    raw.c_lflag &= ~(tcflag_t)(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
    raw.c_cflag &= ~(tcflag_t)(CSIZE | PARENB);
    raw.c_cflag |= CS8;
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);
}

static void unix_close(Terminal *base)
{
    UnixTerminal *terminal = (UnixTerminal *)base;
    const char *reset = terminal->is_linux_console ? "\x1b[?0c" : "\x1b[0 q\x1b]112\x1b\\";
    write_all(reset, strlen(reset));
    write_all(leave_sequence, strlen(leave_sequence));
    tcsetattr(STDIN_FILENO, TCSANOW, &terminal->original);
}

static void unix_suspend(Terminal *base)
{
    unix_close(base);
}

static void unix_resume(Terminal *base)
{
    UnixTerminal *terminal = (UnixTerminal *)base;
    apply_raw_mode(&terminal->original);
    write_all(enter_sequence, strlen(enter_sequence));
    write_cursor_color(terminal);
}

static TerminalSize unix_get_size(Terminal *base)
{
    (void)base;
    TerminalSize size;
    struct winsize window;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &window) != 0 || window.ws_row == 0 || window.ws_col == 0)
    {
        size.width = 80;
        size.height = 24;
        return size;
    }
    size.width = window.ws_col;
    size.height = window.ws_row;
    return size;
}

static void unix_write(Terminal *base, const char *text, size_t length)
{
    (void)base;
    write_all(text, length);
}

static void unix_set_cursor_color(Terminal *base, const char *color)
{
    UnixTerminal *terminal = (UnixTerminal *)base;
    strncpy(terminal->cursor_color, color, sizeof(terminal->cursor_color) - 1);
    terminal->cursor_color[sizeof(terminal->cursor_color) - 1] = '\0';
    write_cursor_color(terminal);
}

static void unix_set_cursor_shape(Terminal *base, int overstrike)
{
    UnixTerminal *terminal = (UnixTerminal *)base;
    if (terminal->is_linux_console)
    {
        /* Lower half / lower third: the console's own DOS-style sizes. */
        write_all(overstrike ? "\x1b[?4c" : "\x1b[?3c", 5);
    }
    else
    {
        /* Blinking block / blinking underline; the terminal decides the thickness. */
        write_all(overstrike ? "\x1b[1 q" : "\x1b[3 q", 5);
    }
}

static void queue_event(void *context, InputEvent event)
{
    UnixTerminal *terminal = context;
    if (terminal->event_count >= terminal->event_capacity)
    {
        terminal->event_capacity = mem_grow(terminal->event_capacity, terminal->event_count + 1);
        terminal->events = mem_realloc(terminal->events, sizeof(InputEvent) * (size_t)terminal->event_capacity);
    }
    terminal->events[terminal->event_count++] = event;
}

static void drain_resize_pipe(void)
{
    char drain[64];
    while (read(resize_pipe[0], drain, sizeof(drain)) > 0)
    {
    }
}

/*
 * Waits for input bytes up to timeout_ms. Returns 1 if bytes are buffered,
 * 0 on timeout, 2 if the window was resized.
 */
static int fill_buffer(UnixTerminal *terminal, int timeout_ms)
{
    if (terminal->buffer_start < terminal->buffer_end)
    {
        return 1;
    }
    long long deadline = clock_milliseconds() + timeout_ms;
    for (;;)
    {
        struct pollfd descriptors[2];
        descriptors[0].fd = STDIN_FILENO;
        descriptors[0].events = POLLIN;
        descriptors[0].revents = 0;
        descriptors[1].fd = resize_pipe[0];
        descriptors[1].events = POLLIN;
        descriptors[1].revents = 0;
        int wait = timeout_ms;
        if (timeout_ms >= 0)
        {
            long long left = deadline - clock_milliseconds();
            wait = left > 0 ? (int)left : 0;
        }
        int ready = poll(descriptors, 2, wait);
        if (ready < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            clock_sleep(100); /* the terminal has probably gone away */
            return 0;
        }
        if (ready == 0)
        {
            return 0;
        }
        if ((descriptors[1].revents & POLLIN) != 0)
        {
            drain_resize_pipe();
            return 2;
        }
        if ((descriptors[0].revents & (POLLIN | POLLHUP | POLLERR)) != 0)
        {
            ssize_t count = read(STDIN_FILENO, terminal->buffer, sizeof(terminal->buffer));
            if (count > 0)
            {
                terminal->buffer_start = 0;
                terminal->buffer_end = (int)count;
                return 1;
            }
            if (count < 0 && (errno == EINTR || errno == EAGAIN))
            {
                continue;
            }
            clock_sleep(100);
            return 0;
        }
    }
}

/* The parser's byte source; a resize while waiting counts as a timeout and is reported later. */
static int next_byte(void *context, int timeout_ms, unsigned char *byte)
{
    UnixTerminal *terminal = context;
    int result = fill_buffer(terminal, timeout_ms);
    if (result == 2)
    {
        queue_event(terminal, input_event_redraw());
        return 0;
    }
    if (result == 0)
    {
        return 0;
    }
    *byte = terminal->buffer[terminal->buffer_start++];
    return 1;
}

static int take_event(UnixTerminal *terminal, InputEvent *event)
{
    if (terminal->event_count == 0)
    {
        return 0;
    }
    *event = terminal->events[0];
    memmove(terminal->events, terminal->events + 1, sizeof(InputEvent) * (size_t)(terminal->event_count - 1));
    terminal->event_count--;
    return 1;
}

static int unix_read_event(Terminal *base, int timeout_ms, InputEvent *event)
{
    UnixTerminal *terminal = (UnixTerminal *)base;
    long long deadline = clock_milliseconds() + timeout_ms;
    for (;;)
    {
        if (take_event(terminal, event))
        {
            return 1;
        }
        int wait = timeout_ms;
        if (timeout_ms >= 0)
        {
            long long left = deadline - clock_milliseconds();
            wait = left > 0 ? (int)left : 0;
        }
        int result = fill_buffer(terminal, wait);
        if (result == 0)
        {
            return 0;
        }
        if (result == 2)
        {
            *event = input_event_redraw();
            return 1;
        }
        unsigned char byte = terminal->buffer[terminal->buffer_start++];
        escape_parser_handle(&terminal->parser, byte, MODIFIER_NONE);
    }
}

static void unix_destroy(Terminal *base)
{
    UnixTerminal *terminal = (UnixTerminal *)base;
    for (int i = 0; i < terminal->event_count; i++)
    {
        input_event_dispose(&terminal->events[i]);
    }
    free(terminal->events);
    free(terminal->shell);
    free(terminal);
}

static const TerminalOperations unix_operations =
{
    unix_close,
    unix_suspend,
    unix_resume,
    unix_get_size,
    unix_write,
    unix_set_cursor_color,
    unix_set_cursor_shape,
    unix_read_event,
    unix_destroy,
};

Terminal *unix_terminal_open(const char **error)
{
    struct termios original;
    if (!isatty(STDIN_FILENO) || tcgetattr(STDIN_FILENO, &original) != 0)
    {
        *error = "standard input is not a terminal";
        return NULL;
    }
    UnixTerminal *terminal = mem_zalloc(sizeof(UnixTerminal));
    terminal->base.operations = &unix_operations;
    terminal->original = original;
    const char *term = getenv("TERM");
    terminal->is_linux_console = term != NULL && strcmp(term, "linux") == 0;
    terminal->base.needs_bright_cursor_cell = terminal->is_linux_console;
    const char *shell = getenv("SHELL");
    terminal->shell = mem_strdup(shell != NULL && shell[0] != '\0' ? shell : "/bin/sh");
    terminal->base.shell_path = terminal->shell;
    strcpy(terminal->cursor_color, "#ffffff");
    escape_parser_init(&terminal->parser, next_byte, terminal, queue_event, terminal, original.c_cc[VERASE]);

    if (resize_pipe[0] < 0 && pipe(resize_pipe) == 0)
    {
        fcntl(resize_pipe[0], F_SETFL, O_NONBLOCK);
        fcntl(resize_pipe[1], F_SETFL, O_NONBLOCK);
        struct sigaction action;
        memset(&action, 0, sizeof(action));
        action.sa_handler = on_resize;
        sigemptyset(&action.sa_mask);
        action.sa_flags = SA_RESTART;
        sigaction(SIGWINCH, &action, NULL);
    }
    apply_raw_mode(&original);
    write_all(enter_sequence, strlen(enter_sequence));
    write_cursor_color(terminal);
    return &terminal->base;
}

#else

/* Unix only. */
typedef int blite_unix_only;

#endif
