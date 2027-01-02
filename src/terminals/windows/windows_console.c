#include "windows_console.h"

#ifdef _WIN32

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "console_key_decoder.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "platform/clock.h"
#include "platform/process.h"
#include "platform/system_errors.h"
#include "terminals/paste_batch.h"

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#ifndef DISABLE_NEWLINE_AUTO_RETURN
#define DISABLE_NEWLINE_AUTO_RETURN 0x0008
#endif
#ifndef ENABLE_QUICK_EDIT_MODE
#define ENABLE_QUICK_EDIT_MODE 0x0040
#endif
#ifndef ENABLE_EXTENDED_FLAGS
#define ENABLE_EXTENDED_FLAGS 0x0080
#endif

#define INSERT_CURSOR_PERCENT 25 /* a DOS-style thick underline, as in BRIEF */
#define RECORDS_PER_READ 64

static const char *enter_sequence = "\x1b[?1049h\x1b[?7l\x1b[0m\x1b[H\x1b[2J";
/* The modes Blite sets, back as they were; then leaving the alternate screen, and clearing it to stay on it. */
static const char *leave_modes_sequence = "\x1b[0m\x1b]112\x1b\\\x1b[?7h\x1b[?25h";
static const char *leave_screen_sequence = "\x1b[?1049l";
static const char *clear_screen_sequence = "\x1b[H\x1b[2J";

typedef struct WindowsConsole
{
    Terminal base;
    HANDLE input;
    HANDLE output;
    DWORD original_input_mode;
    DWORD original_output_mode;
    UINT original_code_page;
    CONSOLE_CURSOR_INFO original_cursor;
    bool in_windows_terminal; /* which draws the cursor its profile says, whatever size the console API sets */
    bool has_cursor_shape;
    CursorShape cursor_shape; /* the last one set, for when the alternate screen is entered again (after Alt+Z) */
    bool write_failed; /* A write to the console failed and was reported: once, as every later one would fail alike. */
    char cursor_color[16];
    char *shell;
    ConsoleKeyDecoder decoder;
    InputEvent *events;
    int event_count;
    int event_capacity;
} WindowsConsole;

/*
 * Set when Windows tells Blite to stop: the console window is closed, the user logs off, or Windows shuts down. The control
 * handler runs on a thread of its own and is given no context, so this is global, like the signal pipe on Linux. Made once, never
 * reset.
 */
static HANDLE stop_event = NULL;

/*
 * Ignores Ctrl+Break, and Ctrl+C, which only another program can send, as Blite reads Ctrl+C as a key (Mikael's choice: they
 * never stop Blite). For the rest, lets the main thread write the recovery files and exit: Windows ends the process when this
 * returns, or after a few seconds (five when the window is closed), so it waits for the main thread's exit instead.
 */
static BOOL WINAPI on_console_control(DWORD type)
{
    if (type == CTRL_BREAK_EVENT || type == CTRL_C_EVENT)
        return TRUE; /* handled: Windows' own handler, which would end Blite, isn't called */
    if (stop_event == NULL || !SetEvent(stop_event))
        return FALSE; /* The main thread can't be told: Windows' own handler ends Blite at once, without recovery files. */
    Sleep(INFINITE);
    return TRUE;
}

/* Once, as every later write would fail alike; GetLastError must still be the failed call's. */
static void report_write_failure(WindowsConsole *self, const char *call)
{
    if (!self->write_failed)
        SYSTEM_ERROR_WINDOWS(call, "the console");
    self->write_failed = true;
}

static void write_utf8(WindowsConsole *self, const char *text, size_t length)
{
    int wide_length = MultiByteToWideChar(CP_UTF8, 0, text, (int)length, NULL, 0);
    if (wide_length <= 0)
    {
        if (length > 0)
            report_write_failure(self, "MultiByteToWideChar");
        return;
    }
    WCHAR *wide = mem_alloc(sizeof(WCHAR) * (size_t)wide_length);
    if (MultiByteToWideChar(CP_UTF8, 0, text, (int)length, wide, wide_length) != wide_length)
    {
        report_write_failure(self, "MultiByteToWideChar");
        free(wide);
        return;
    }
    int offset = 0;
    while (offset < wide_length)
    {
        DWORD written = 0;
        int count = wide_length - offset;
        if (count > 8192)
        {
            count = 8192;
            if (wide[offset + count - 1] >= 0xD800 && wide[offset + count - 1] <= 0xDBFF)
                count--; /* Don't split a surrogate pair. */
        }
        if (!WriteConsoleW(self->output, wide + offset, (DWORD)count, &written, NULL) || written == 0)
        {
            report_write_failure(self, "WriteConsoleW");
            break;
        }
        offset += (int)written;
    }
    free(wide);
}

static void write_cursor_color(WindowsConsole *self)
{
    StringBuilder sequence;
    sb_init(&sequence);
    sb_append(&sequence, "\x1b]12;");
    sb_append(&sequence, self->cursor_color);
    sb_append(&sequence, "\x1b\\");
    write_utf8(self, sequence.data, sequence.length);
    sb_free(&sequence);
}

/*
 * The modes Blite needs; false if the output can't take VT sequences, which Blite can't run without. An input mode that can't be
 * set is reported, as keys may then work differently. Older consoles lack DISABLE_NEWLINE_AUTO_RETURN: then without it.
 */
static bool apply_editor_modes(WindowsConsole *self)
{
    DWORD input_mode = ENABLE_WINDOW_INPUT | ENABLE_EXTENDED_FLAGS | (self->original_input_mode & ENABLE_QUICK_EDIT_MODE);
    if (!SetConsoleMode(self->input, input_mode))
        SYSTEM_ERROR_WINDOWS("SetConsoleMode", "the console's input");
    DWORD output_mode = ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING;
    if (SetConsoleMode(self->output, output_mode | DISABLE_NEWLINE_AUTO_RETURN))
        return true;
    return SetConsoleMode(self->output, output_mode) != 0;
}

/* The console's modes as they were before Blite: failures are reported, and main prints them once Blite has ended. */
static void restore_original_modes(WindowsConsole *self)
{
    if (!SetConsoleMode(self->input, self->original_input_mode))
        SYSTEM_ERROR_WINDOWS("SetConsoleMode", "restoring the console's input");
    if (!SetConsoleMode(self->output, self->original_output_mode))
        SYSTEM_ERROR_WINDOWS("SetConsoleMode", "restoring the console's output");
}

/* The code page the console had before Blite (unless it could not be read). */
static void restore_code_page(WindowsConsole *self)
{
    if (self->original_code_page != 0 && !SetConsoleOutputCP(self->original_code_page))
        SYSTEM_ERROR_WINDOWS("SetConsoleOutputCP", "restoring the console's code page");
}

static void set_cursor_size(WindowsConsole *self, DWORD percent, const char *subject)
{
    CONSOLE_CURSOR_INFO info;
    info.dwSize = percent;
    info.bVisible = TRUE;
    if (!SetConsoleCursorInfo(self->output, &info))
        SYSTEM_ERROR_WINDOWS("SetConsoleCursorInfo", subject);
}

/*
 * Switches to the alternate screen, where Blite draws. The classic console gives it a cursor of its own, which takes the size the
 * cursor has when it is entered and ignores every size set later (SetConsoleCursorInfo, through any handle; measured on Windows 11
 * 25H2 and 26H2): so the insert cursor's size is set here, and overstrike is a block made by DECSCUSR.
 */
static void enter_screen(WindowsConsole *self)
{
    set_cursor_size(self, INSERT_CURSOR_PERCENT, "the insert cursor");
    write_utf8(self, enter_sequence, strlen(enter_sequence));
}

static void restore_original_cursor(WindowsConsole *self)
{
    write_utf8(self, "\x1b[0 q", 5); /* the console's own shape again (in Windows Terminal: the profile's) */
    if (self->original_cursor.dwSize != 0)
        set_cursor_size(self, self->original_cursor.dwSize, "restoring the console's cursor");
    write_utf8(self, "\x1b[?12h", 6); /* blinking again, as a console's cursor is */
}

/* Gives the console back its modes and cursor, and its normal screen unless `suspension` keeps Blite's, cleared. */
static void give_up_console(WindowsConsole *self, TerminalSuspension suspension)
{
    write_utf8(self, leave_modes_sequence, strlen(leave_modes_sequence));
    const char *screen = suspension == SUSPEND_ON_EDITOR_SCREEN ? clear_screen_sequence : leave_screen_sequence;
    write_utf8(self, screen, strlen(screen));
    restore_original_cursor(self);
    restore_original_modes(self);
}

static void console_close(Terminal *base)
{
    WindowsConsole *self = (WindowsConsole *)base;
    give_up_console(self, SUSPEND_TO_NORMAL_SCREEN);
    restore_code_page(self);
}

static void console_suspend(Terminal *base, TerminalSuspension suspension)
{
    give_up_console((WindowsConsole *)base, suspension);
}

static void console_set_cursor_shape(Terminal *base, CursorShape shape);

static void console_resume(Terminal *base)
{
    WindowsConsole *self = (WindowsConsole *)base;
    if (!apply_editor_modes(self))
        SYSTEM_ERROR_WINDOWS("SetConsoleMode", "the console's VT output");
    enter_screen(self);
    write_cursor_color(self);
    if (self->has_cursor_shape)
        console_set_cursor_shape(base, self->cursor_shape); /* The new alternate screen starts with the console's own cursor. */
}

static TerminalSize console_get_size(Terminal *base)
{
    WindowsConsole *self = (WindowsConsole *)base;
    TerminalSize size;
    size.width = 80;
    size.height = 25;
    CONSOLE_SCREEN_BUFFER_INFO info;
    if (!GetConsoleScreenBufferInfo(self->output, &info))
        return size;
    int width = info.srWindow.Right - info.srWindow.Left + 1;
    int height = info.srWindow.Bottom - info.srWindow.Top + 1;
    if (width > 0 && height > 0)
    {
        size.width = width;
        size.height = height;
    }
    return size;
}

static void console_write(Terminal *base, const char *text, size_t length)
{
    write_utf8((WindowsConsole *)base, text, length);
}

static void console_set_cursor_color(Terminal *base, const char *color)
{
    WindowsConsole *self = (WindowsConsole *)base;
    strncpy(self->cursor_color, color, sizeof(self->cursor_color) - 1);
    self->cursor_color[sizeof(self->cursor_color) - 1] = '\0';
    write_cursor_color(self);
}

/*
 * The shapes come from DECSCUSR, as no size set while Blite draws takes effect (see enter_screen): overstrike is a block,
 * blinking or steady (in virtual space). For insert, the classic console gets its own cursor back (ESC[0 q), the 25% underline
 * set before entering the alternate screen, as its DECSCUSR underline is a thin line. Windows Terminal draws its profile's shape
 * for that, a bar by default, so it gets the DECSCUSR underline, thin there too: only the profile can make it thicker. The
 * blinking sequence (ATT610) comes after the shape, which can set the blinking too.
 */
static void console_set_cursor_shape(Terminal *base, CursorShape shape)
{
    WindowsConsole *self = (WindowsConsole *)base;
    self->cursor_shape = shape;
    self->has_cursor_shape = true;
    const char *sequence;
    if (shape.overstrike)
        sequence = shape.in_virtual_space ? "\x1b[2 q" : "\x1b[1 q";
    else if (self->in_windows_terminal)
        sequence = shape.in_virtual_space ? "\x1b[4 q" : "\x1b[3 q";
    else
        sequence = "\x1b[0 q";
    write_utf8(self, sequence, strlen(sequence));
    const char *blinking = shape.in_virtual_space ? "\x1b[?12l" : "\x1b[?12h";
    write_utf8(self, blinking, strlen(blinking));
}

static void queue_event(WindowsConsole *self, InputEvent event)
{
    if (self->event_count >= self->event_capacity)
    {
        self->event_capacity = mem_grow(self->event_capacity, self->event_count + 1);
        self->events = mem_realloc(self->events, sizeof(InputEvent) * (size_t)self->event_capacity);
    }
    self->events[self->event_count++] = event;
}

/* Queues a batch of decoded keys, or one paste event if they look like pasted text (see paste_batch.h). */
static void emit_batch(WindowsConsole *self, InputEvent *batch, int count)
{
    char *pasted = paste_batch_text(batch, count);
    if (pasted != NULL)
    {
        queue_event(self, input_event_paste(pasted));
        return;
    }
    for (int i = 0; i < count; i++)
        queue_event(self, batch[i]);
}

static void read_records(WindowsConsole *self)
{
    INPUT_RECORD records[RECORDS_PER_READ];
    DWORD count = 0;
    if (!ReadConsoleInputW(self->input, records, RECORDS_PER_READ, &count))
        return;
    InputEvent *batch = NULL;
    int batch_count = 0;
    int batch_capacity = 0;
    for (DWORD i = 0; i < count; i++)
    {
        if (records[i].EventType == WINDOW_BUFFER_SIZE_EVENT)
        {
            queue_event(self, input_event_redraw());
            continue;
        }
        if (records[i].EventType == FOCUS_EVENT)
        {
            if (records[i].Event.FocusEvent.bSetFocus)
                queue_event(self, input_event_focus());
            continue;
        }
        if (records[i].EventType != KEY_EVENT)
            continue;
        const KEY_EVENT_RECORD *record = &records[i].Event.KeyEvent;
        InputEvent decoded;
        if (!console_key_decoder_decode(&self->decoder, record, &decoded))
            continue;
        int repeat = record->bKeyDown && record->wRepeatCount > 1 ? record->wRepeatCount : 1;
        for (int k = 0; k < repeat; k++)
        {
            if (batch_count >= batch_capacity)
            {
                batch_capacity = mem_grow(batch_capacity, batch_count + 1);
                batch = mem_realloc(batch, sizeof(InputEvent) * (size_t)batch_capacity);
            }
            batch[batch_count++] = decoded;
        }
    }
    emit_batch(self, batch, batch_count);
    free(batch);
}

static bool take_event(WindowsConsole *self, InputEvent *event)
{
    if (self->event_count == 0)
        return false;
    *event = self->events[0];
    memmove(self->events, self->events + 1, sizeof(InputEvent) * (size_t)(self->event_count - 1));
    self->event_count--;
    return true;
}

static bool console_read_event(Terminal *base, int timeout_ms, InputEvent *event)
{
    WindowsConsole *self = (WindowsConsole *)base;
    long long deadline = clock_milliseconds() + timeout_ms;
    for (;;)
    {
        if (take_event(self, event))
            return true;
        DWORD wait = INFINITE;
        if (timeout_ms >= 0)
        {
            long long left = deadline - clock_milliseconds();
            if (left <= 0)
                return false;
            wait = (DWORD)left;
        }
        void *handles[2 + FILE_WATCHER_MAX_HANDLES];
        handles[0] = self->input;
        handles[1] = stop_event;
        int handle_count = stop_event != NULL ? 2 : 1; /* The watcher's handles come after these. */
        int first_watched = handle_count;
        int due = -1;
        if (base->watcher != NULL)
        {
            handle_count += file_watcher_handles(base->watcher, handles + first_watched);
            due = file_watcher_due_in(base->watcher);
        }
        bool waits_for_files = due >= 0 && (wait == INFINITE || (DWORD)due <= wait);
        DWORD result = WaitForMultipleObjects((DWORD)handle_count, handles, FALSE, waits_for_files ? (DWORD)due : wait);
        if (result == WAIT_OBJECT_0)
        {
            read_records(self);
        }
        else if (stop_event != NULL && result == WAIT_OBJECT_0 + 1)
        {
            *event = input_event_stop();
            return true;
        }
        else if (result >= WAIT_OBJECT_0 + (DWORD)first_watched && result < WAIT_OBJECT_0 + (DWORD)handle_count)
        {
            file_watcher_signaled(base->watcher, (int)(result - WAIT_OBJECT_0) - first_watched);
        }
        else if (result == WAIT_TIMEOUT && waits_for_files)
        {
            file_watcher_clear(base->watcher);
            *event = input_event_files_changed();
            return true;
        }
        else if (timeout_ms >= 0)
        {
            return false;
        }
        else if (result == WAIT_FAILED)
        {
            clock_sleep(100);
        }
    }
}

static void console_destroy(Terminal *base)
{
    WindowsConsole *self = (WindowsConsole *)base;
    for (int i = 0; i < self->event_count; i++)
        input_event_dispose(&self->events[i]);
    free(self->events);
    free(self->shell);
    free(self);
}

static const TerminalOperations console_operations =
{
    console_close,
    console_suspend,
    console_resume,
    console_get_size,
    console_write,
    console_set_cursor_color,
    console_set_cursor_shape,
    console_read_event,
    console_destroy,
};

Terminal *windows_console_open(const char **error)
{
    WindowsConsole *self = mem_zalloc(sizeof(WindowsConsole));
    self->base.operations = &console_operations;
    self->input = GetStdHandle(STD_INPUT_HANDLE);
    self->output = GetStdHandle(STD_OUTPUT_HANDLE);
    if (!GetConsoleMode(self->input, &self->original_input_mode) ||
        !GetConsoleMode(self->output, &self->original_output_mode))
    {
        *error = "not running in a console window";
        free(self);
        return NULL;
    }
    self->shell = process_user_shell();
    self->base.shell_path = self->shell;
    self->base.needs_bright_cursor_cell = false;
    strcpy(self->cursor_color, "#ffffff");
    self->original_code_page = GetConsoleOutputCP();
    if (self->original_code_page == 0)
        SYSTEM_ERROR_WINDOWS("GetConsoleOutputCP", "the console");
    if (!SetConsoleOutputCP(65001))
        SYSTEM_ERROR_WINDOWS("SetConsoleOutputCP", "UTF-8 output"); /* Blite works on, but characters may look wrong */
    if (!GetConsoleCursorInfo(self->output, &self->original_cursor))
    {
        SYSTEM_ERROR_WINDOWS("GetConsoleCursorInfo", "the console's cursor");
        self->original_cursor.dwSize = 0; /* not restored at the end */
    }
    const char *session = getenv("WT_SESSION"); /* set by Windows Terminal for the programs in its tabs */
    self->in_windows_terminal = session != NULL && session[0] != '\0';
    if (!apply_editor_modes(self))
    {
        restore_original_modes(self);
        restore_code_page(self);
        *error = "this console does not support VT sequences (Windows 10 or later required)";
        free(self->shell);
        free(self);
        return NULL;
    }
    if (stop_event == NULL)
    {
        /*
         * Without them, closing the window ends Blite at once, without recovery files, and without the handler Ctrl+Break does
         * too: reported, as Blite works on. The handler is installed without the event too, to ignore Ctrl+Break.
         */
        stop_event = CreateEventW(NULL, TRUE, FALSE, NULL); /* Manual reset: every later wait sees it too. */
        if (stop_event == NULL)
            SYSTEM_ERROR_WINDOWS("CreateEventW", "the console's stop event");
        if (!SetConsoleCtrlHandler(on_console_control, TRUE))
            SYSTEM_ERROR_WINDOWS("SetConsoleCtrlHandler", "Ctrl+Break and closing the console");
    }
    enter_screen(self);
    write_cursor_color(self);
    return &self->base;
}

#else

/* Windows only. */
typedef int blite_windows_only;

#endif
