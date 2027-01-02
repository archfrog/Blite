#include "unix_terminal.h"

#ifndef _WIN32

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include "escape_sequence_parser.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "platform/clock.h"
#include "platform/leak_check.h"
#include "platform/system_errors.h"

/*
 * Entering: the alternate screen, keypad application mode, bracketed paste, focus reports, xterm modifyOtherKeys, the kitty
 * keyboard protocol's "disambiguate" level (pushed after switching to the alternate screen, which keeps its own stack of
 * flags), no autowrap. Without the kitty protocol, terminals such as Alacritty send the keypad's *, - and + as plain
 * characters, so they can't be told from the main keyboard's. Terminals that don't know a sequence ignore it. Leaving undoes it
 * all, in reverse order.
 */
static const char *enter_sequence = "\x1b[?1049h\x1b=\x1b[?2004h\x1b[?1004h\x1b[>4;1m\x1b[>1u\x1b[?7l\x1b[0m\x1b[H\x1b[2J";
/* The modes Blite sets, back as they were; then leaving the alternate screen, and clearing it to stay on it. */
static const char *leave_modes_sequence = "\x1b[0m\x1b[?7h\x1b[<u\x1b[>4m\x1b[?1004l\x1b[?2004l\x1b>\x1b[?25h";
static const char *leave_screen_sequence = "\x1b[?1049l";
static const char *clear_screen_sequence = "\x1b[H\x1b[2J";

typedef struct UnixTerminal
{
    Terminal base;
    struct termios original;
    bool is_linux_console;
    char cursor_color[16];
    char *shell;
    EscapeSequenceParser parser;
    unsigned char buffer[4096];
    int buffer_start;
    int buffer_end;
    InputEvent *events;
    int event_count;
    int event_capacity;
    bool write_failed; /* A write to the terminal failed and was reported: once, as every later one would fail alike. */
    bool must_stop; /* SIGHUP or SIGTERM came, or the terminal is gone: every read reports INPUT_STOP from then on. */
} UnixTerminal;

/*
 * The self-pipe of the signal handlers: 'r' for SIGWINCH (a resize), 's' for SIGHUP and SIGTERM (stop), and 'l' for SIGUSR1 in
 * a build with AddressSanitizer (the tests' leak check, platform/leak_check.h). Global, as a signal handler can reach nothing
 * else.
 */
static int signal_pipe[2] = { -1, -1 };

static void on_signal(int signal_number)
{
    int saved = errno;
    char byte = signal_number == SIGWINCH ? 'r' : signal_number == SIGUSR1 ? 'l' : 's';
    if (write(signal_pipe[1], &byte, 1) < 0)
    {
        /* Nothing to do: the pipe is full, so the same news is already waiting. */
    }
    errno = saved;
}

static void write_all(UnixTerminal *self, const char *text, size_t length)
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
            if (!self->write_failed)
                SYSTEM_ERROR("write", written == 0 ? EIO : errno, "the terminal");
            self->write_failed = true;
            return;
        }
    }
}

static void write_cursor_color(UnixTerminal *self)
{
    if (self->is_linux_console)
        return;
    StringBuilder sequence;
    sb_init(&sequence);
    sb_append(&sequence, "\x1b]12;");
    sb_append(&sequence, self->cursor_color);
    sb_append(&sequence, "\x1b\\");
    write_all(self, sequence.data, sequence.length);
    sb_free(&sequence);
}

/* Puts the terminal in the mode Blite needs: every key at once, without echo or signals. False (with errno) if it can't. */
static bool apply_raw_mode(const struct termios *original)
{
    struct termios raw = *original;
    raw.c_iflag &= ~(tcflag_t)(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
    raw.c_oflag &= ~(tcflag_t)OPOST;
    raw.c_lflag &= ~(tcflag_t)(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
    raw.c_cflag &= ~(tcflag_t)(CSIZE | PARENB);
    raw.c_cflag |= CS8;
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    return tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0;
}

/* Gives the terminal back its modes, and its normal screen unless `suspension` keeps Blite's, cleared. */
static void give_up_terminal(UnixTerminal *self, TerminalSuspension suspension)
{
    const char *reset = self->is_linux_console ? "\x1b[?0c" : "\x1b[0 q\x1b]112\x1b\\";
    write_all(self, reset, strlen(reset));
    write_all(self, leave_modes_sequence, strlen(leave_modes_sequence));
    const char *screen = suspension == SUSPEND_ON_EDITOR_SCREEN ? clear_screen_sequence : leave_screen_sequence;
    write_all(self, screen, strlen(screen));
    if (tcsetattr(STDIN_FILENO, TCSANOW, &self->original) != 0)
        SYSTEM_ERROR("tcsetattr", errno, "restoring the terminal"); /* main prints it once Blite has ended */
}

static void unix_close(Terminal *base)
{
    give_up_terminal((UnixTerminal *)base, SUSPEND_TO_NORMAL_SCREEN);
}

static void unix_suspend(Terminal *base, TerminalSuspension suspension)
{
    give_up_terminal((UnixTerminal *)base, suspension);
}

static void unix_resume(Terminal *base)
{
    UnixTerminal *self = (UnixTerminal *)base;
    if (!apply_raw_mode(&self->original))
        SYSTEM_ERROR("tcsetattr", errno, "the terminal's raw mode");
    write_all(self, enter_sequence, strlen(enter_sequence));
    write_cursor_color(self);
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
    write_all((UnixTerminal *)base, text, length);
}

static void unix_set_cursor_color(Terminal *base, const char *color)
{
    UnixTerminal *self = (UnixTerminal *)base;
    strncpy(self->cursor_color, color, sizeof(self->cursor_color) - 1);
    self->cursor_color[sizeof(self->cursor_color) - 1] = '\0';
    write_cursor_color(self);
}

static void unix_set_cursor_shape(Terminal *base, CursorShape shape)
{
    UnixTerminal *self = (UnixTerminal *)base;
    const char *sequence;
    if (self->is_linux_console)
    {
        /*
         * Full block (6) / lower third (3): the console's own DOS-style sizes. Its cursor always blinks, so in virtual space the
         * console's steady software cursor (+16) is added: a light gray cell around it. No attribute bits flipped (0), the
         * background bits set (112: light gray), a background that always changes (+32), and black text if it would match it
         * (+64).
         */
        if (shape.in_virtual_space)
            sequence = shape.overstrike ? "\x1b[?118;0;112c" : "\x1b[?115;0;112c";
        else
            sequence = shape.overstrike ? "\x1b[?6c" : "\x1b[?3c";
    }
    else
    {
        /* Block / underline, blinking or steady (in virtual space); the terminal decides the underline's thickness. */
        if (shape.overstrike)
            sequence = shape.in_virtual_space ? "\x1b[2 q" : "\x1b[1 q";
        else
            sequence = shape.in_virtual_space ? "\x1b[4 q" : "\x1b[3 q";
    }
    write_all(self, sequence, strlen(sequence));
}

static void queue_event(void *context, InputEvent event)
{
    UnixTerminal *self = context;
    if (self->event_count >= self->event_capacity)
    {
        self->event_capacity = mem_grow(self->event_capacity, self->event_count + 1);
        self->events = mem_realloc(self->events, sizeof(InputEvent) * (size_t)self->event_capacity);
    }
    self->events[self->event_count++] = event;
}

/*
 * Empties the signal pipe; returns true if a stop signal was in it. A leak check asked for (SIGUSR1) is done here, outside the
 * signal handler, and ends Blite.
 */
static bool drain_signal_pipe(void)
{
    char drain[64];
    ssize_t count;
    bool stop = false;
    bool check_leaks = false;
    while ((count = read(signal_pipe[0], drain, sizeof(drain))) > 0)
    {
        if (memchr(drain, 's', (size_t)count) != NULL)
            stop = true;
        if (memchr(drain, 'l', (size_t)count) != NULL)
            check_leaks = true;
    }
    if (check_leaks)
        leak_check_and_exit();
    return stop;
}

typedef enum FillResult
{
    FILL_TIMEOUT,
    FILL_BYTES, /* There are bytes in the buffer. */
    FILL_RESIZED,
    FILL_FILES_CHANGED,
    FILL_STOP, /* see UnixTerminal.must_stop */
} FillResult;

/*
 * Waits for input bytes up to timeout_ms, and for changed files if `watcher` is not NULL.
 */
static FillResult fill_buffer(UnixTerminal *self, int timeout_ms, FileWatcher *watcher)
{
    if (self->buffer_start < self->buffer_end)
        return FILL_BYTES;
    if (self->must_stop)
        return FILL_STOP;
    long long deadline = clock_milliseconds() + timeout_ms;
    for (;;)
    {
        struct pollfd descriptors[3];
        descriptors[0].fd = STDIN_FILENO;
        descriptors[0].events = POLLIN;
        descriptors[0].revents = 0;
        descriptors[1].fd = signal_pipe[0];
        descriptors[1].events = POLLIN;
        descriptors[1].revents = 0;
        descriptors[2].fd = watcher != NULL ? file_watcher_descriptor(watcher) : -1; /* -1 is ignored */
        descriptors[2].events = POLLIN;
        descriptors[2].revents = 0;
        int wait = timeout_ms;
        if (timeout_ms >= 0)
        {
            long long left = deadline - clock_milliseconds();
            wait = left > 0 ? (int)left : 0;
        }
        int due = watcher != NULL ? file_watcher_due_in(watcher) : -1;
        bool waits_for_files = due >= 0 && (wait < 0 || due <= wait);
        int ready = poll(descriptors, 3, waits_for_files ? due : wait);
        if (ready < 0)
        {
            if (errno == EINTR)
                continue;
            clock_sleep(100); /* The terminal has probably gone away. */
            return FILL_TIMEOUT;
        }
        if (ready == 0)
        {
            if (waits_for_files)
            {
                file_watcher_clear(watcher);
                return FILL_FILES_CHANGED;
            }
            return FILL_TIMEOUT;
        }
        if ((descriptors[2].revents & POLLIN) != 0)
            file_watcher_read(watcher);
        if ((descriptors[1].revents & POLLIN) != 0)
        {
            if (drain_signal_pipe())
            {
                self->must_stop = true;
                return FILL_STOP;
            }
            return FILL_RESIZED;
        }
        if ((descriptors[0].revents & (POLLIN | POLLHUP | POLLERR)) != 0)
        {
            ssize_t count = read(STDIN_FILENO, self->buffer, sizeof(self->buffer));
            if (count > 0)
            {
                self->buffer_start = 0;
                self->buffer_end = (int)count;
                return FILL_BYTES;
            }
            if (count < 0 && (errno == EINTR || errno == EAGAIN))
                continue;
            self->must_stop = true; /* The end of the input, or an error: the terminal is gone. */
            return FILL_STOP;
        }
    }
}

/* The parser's byte source; a resize while waiting counts as a timeout and is reported later. */
static bool next_byte(void *context, int timeout_ms, unsigned char *byte)
{
    UnixTerminal *self = context;
    FillResult result = fill_buffer(self, timeout_ms, NULL); /* Files can wait until the key is complete. */
    if (result == FILL_RESIZED)
    {
        queue_event(self, input_event_redraw());
        return false;
    }
    if (result != FILL_BYTES)
        return false;
    *byte = self->buffer[self->buffer_start++];
    return true;
}

static bool take_event(UnixTerminal *self, InputEvent *event)
{
    if (self->event_count == 0)
        return false;
    *event = self->events[0];
    memmove(self->events, self->events + 1, sizeof(InputEvent) * (size_t)(self->event_count - 1));
    self->event_count--;
    return true;
}

static bool unix_read_event(Terminal *base, int timeout_ms, InputEvent *event)
{
    UnixTerminal *self = (UnixTerminal *)base;
    long long deadline = clock_milliseconds() + timeout_ms;
    for (;;)
    {
        if (take_event(self, event))
            return true;
        int wait = timeout_ms;
        if (timeout_ms >= 0)
        {
            long long left = deadline - clock_milliseconds();
            wait = left > 0 ? (int)left : 0;
        }
        FillResult result = fill_buffer(self, wait, base->watcher);
        if (result == FILL_TIMEOUT)
            return false;
        if (result == FILL_RESIZED)
        {
            *event = input_event_redraw();
            return true;
        }
        if (result == FILL_FILES_CHANGED)
        {
            *event = input_event_files_changed();
            return true;
        }
        if (result == FILL_STOP)
        {
            *event = input_event_stop();
            return true;
        }
        unsigned char byte = self->buffer[self->buffer_start++];
        escape_parser_handle(&self->parser, byte, MODIFIER_NONE);
    }
}

static void unix_destroy(Terminal *base)
{
    UnixTerminal *self = (UnixTerminal *)base;
    for (int i = 0; i < self->event_count; i++)
        input_event_dispose(&self->events[i]);
    free(self->events);
    free(self->shell);
    free(self);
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
    UnixTerminal *self = mem_zalloc(sizeof(UnixTerminal));
    self->base.operations = &unix_operations;
    self->original = original;
    const char *term = getenv("TERM");
    self->is_linux_console = term != NULL && strcmp(term, "linux") == 0;
    self->base.needs_bright_cursor_cell = self->is_linux_console;
    const char *shell = getenv("SHELL");
    self->shell = mem_strdup(shell != NULL && shell[0] != '\0' ? shell : "/bin/sh");
    self->base.shell_path = self->shell;
    strcpy(self->cursor_color, "#ffffff");
    escape_parser_init(&self->parser, next_byte, self, queue_event, self, original.c_cc[VERASE], function_key_layout_for(term));

    if (signal_pipe[0] < 0)
    {
        if (pipe(signal_pipe) != 0)
        {
            SYSTEM_ERROR("pipe", errno, "the signals' pipe"); /* Blite works on, but can't notice a resized window or SIGHUP */
        }
        else
        {
            if (fcntl(signal_pipe[0], F_SETFL, O_NONBLOCK) != 0 || fcntl(signal_pipe[1], F_SETFL, O_NONBLOCK) != 0)
                SYSTEM_ERROR("fcntl", errno, "the signals' pipe");
            struct sigaction action;
            memset(&action, 0, sizeof(action));
            action.sa_handler = on_signal;
            sigemptyset(&action.sa_mask);
            action.sa_flags = SA_RESTART;
            /* Blite works on without them, but doesn't notice a resized window, or writes no recovery files when stopped. */
            if (sigaction(SIGWINCH, &action, NULL) != 0)
                SYSTEM_ERROR("sigaction", errno, "SIGWINCH");
            if (sigaction(SIGHUP, &action, NULL) != 0)
                SYSTEM_ERROR("sigaction", errno, "SIGHUP");
            if (sigaction(SIGTERM, &action, NULL) != 0)
                SYSTEM_ERROR("sigaction", errno, "SIGTERM");
            if (leak_check_available() && sigaction(SIGUSR1, &action, NULL) != 0)
                SYSTEM_ERROR("sigaction", errno, "SIGUSR1");
        }
    }
    if (!apply_raw_mode(&original))
    {
        /* Without raw mode, keys would echo and wait for Enter: Blite can't run in such a terminal. */
        *error = "the terminal can't be put in raw mode";
        unix_destroy(&self->base);
        return NULL;
    }
    write_all(self, enter_sequence, strlen(enter_sequence));
    write_cursor_color(self);
    return &self->base;
}

#else

/* Unix only. */
typedef int blite_unix_only;

#endif
