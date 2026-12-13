#include "windows_console.h"

#ifdef _WIN32

#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "console_key_decoder.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "platform/clock.h"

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

#define INSERT_CURSOR_PERCENT 25 /* a DOS-style thick underline */
#define OVERSTRIKE_CURSOR_PERCENT 50
#define RECORDS_PER_READ 64

static const char *enter_sequence = "\x1b[?1049h\x1b[?7l\x1b[0m\x1b[H\x1b[2J";
static const char *leave_sequence = "\x1b[0m\x1b]112\x1b\\\x1b[?7h\x1b[?25h\x1b[?1049l";

typedef struct WindowsConsole
{
    Terminal base;
    HANDLE input;
    HANDLE output;
    DWORD original_input_mode;
    DWORD original_output_mode;
    UINT original_code_page;
    CONSOLE_CURSOR_INFO original_cursor;
    char cursor_color[16];
    char *shell;
    ConsoleKeyDecoder decoder;
    InputEvent *events;
    int event_count;
    int event_capacity;
} WindowsConsole;

static void write_utf8(WindowsConsole *console, const char *text, size_t length)
{
    int wide_length = MultiByteToWideChar(CP_UTF8, 0, text, (int)length, NULL, 0);
    if (wide_length <= 0)
    {
        return;
    }
    WCHAR *wide = mem_alloc(sizeof(WCHAR) * (size_t)wide_length);
    MultiByteToWideChar(CP_UTF8, 0, text, (int)length, wide, wide_length);
    int offset = 0;
    while (offset < wide_length)
    {
        DWORD written = 0;
        int count = wide_length - offset;
        if (count > 8192)
        {
            count = 8192;
            if (wide[offset + count - 1] >= 0xD800 && wide[offset + count - 1] <= 0xDBFF)
            {
                count--; /* don't split a surrogate pair */
            }
        }
        if (!WriteConsoleW(console->output, wide + offset, (DWORD)count, &written, NULL) || written == 0)
        {
            break;
        }
        offset += (int)written;
    }
    free(wide);
}

static void write_cursor_color(WindowsConsole *console)
{
    StringBuilder sequence;
    sb_init(&sequence);
    sb_append(&sequence, "\x1b]12;");
    sb_append(&sequence, console->cursor_color);
    sb_append(&sequence, "\x1b\\");
    write_utf8(console, sequence.data, sequence.length);
    sb_free(&sequence);
}

static int apply_editor_modes(WindowsConsole *console)
{
    DWORD input_mode = ENABLE_WINDOW_INPUT | ENABLE_EXTENDED_FLAGS | (console->original_input_mode & ENABLE_QUICK_EDIT_MODE);
    SetConsoleMode(console->input, input_mode);
    DWORD output_mode = ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING;
    if (SetConsoleMode(console->output, output_mode | DISABLE_NEWLINE_AUTO_RETURN))
    {
        return 1;
    }
    return SetConsoleMode(console->output, output_mode) != 0;
}

static void restore_original_modes(WindowsConsole *console)
{
    SetConsoleMode(console->input, console->original_input_mode);
    SetConsoleMode(console->output, console->original_output_mode);
}

static void restore_original_cursor(WindowsConsole *console)
{
    if (console->original_cursor.dwSize != 0)
    {
        CONSOLE_CURSOR_INFO info;
        info.dwSize = console->original_cursor.dwSize;
        info.bVisible = TRUE;
        SetConsoleCursorInfo(console->output, &info);
    }
}

static void console_close(Terminal *base)
{
    WindowsConsole *console = (WindowsConsole *)base;
    write_utf8(console, leave_sequence, strlen(leave_sequence));
    restore_original_cursor(console);
    restore_original_modes(console);
    SetConsoleOutputCP(console->original_code_page);
}

static void console_suspend(Terminal *base)
{
    WindowsConsole *console = (WindowsConsole *)base;
    write_utf8(console, leave_sequence, strlen(leave_sequence));
    restore_original_cursor(console);
    restore_original_modes(console);
}

static void console_resume(Terminal *base)
{
    WindowsConsole *console = (WindowsConsole *)base;
    apply_editor_modes(console);
    write_utf8(console, enter_sequence, strlen(enter_sequence));
    write_cursor_color(console);
}

static TerminalSize console_get_size(Terminal *base)
{
    WindowsConsole *console = (WindowsConsole *)base;
    TerminalSize size;
    size.width = 80;
    size.height = 25;
    CONSOLE_SCREEN_BUFFER_INFO info;
    if (!GetConsoleScreenBufferInfo(console->output, &info))
    {
        return size;
    }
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
    WindowsConsole *console = (WindowsConsole *)base;
    strncpy(console->cursor_color, color, sizeof(console->cursor_color) - 1);
    console->cursor_color[sizeof(console->cursor_color) - 1] = '\0';
    write_cursor_color(console);
}

static void console_set_cursor_shape(Terminal *base, int overstrike)
{
    WindowsConsole *console = (WindowsConsole *)base;
    CONSOLE_CURSOR_INFO info;
    info.dwSize = overstrike ? OVERSTRIKE_CURSOR_PERCENT : INSERT_CURSOR_PERCENT;
    info.bVisible = TRUE;
    SetConsoleCursorInfo(console->output, &info);
}

static void queue_event(WindowsConsole *console, InputEvent event)
{
    if (console->event_count >= console->event_capacity)
    {
        console->event_capacity = mem_grow(console->event_capacity, console->event_count + 1);
        console->events = mem_realloc(console->events, sizeof(InputEvent) * (size_t)console->event_capacity);
    }
    console->events[console->event_count++] = event;
}

/* Queues a batch of decoded keys, or one paste event if they look like pasted text. */
static void emit_batch(WindowsConsole *console, InputEvent *batch, int count)
{
    int looks_like_paste = count >= 3 && batch[0].key == KEY_CHARACTER;
    StringBuilder text;
    sb_init(&text);
    for (int i = 0; i < count && looks_like_paste; i++)
    {
        InputEvent *event = &batch[i];
        if (event->modifiers != MODIFIER_NONE)
        {
            looks_like_paste = 0;
        }
        else if (event->key == KEY_CHARACTER)
        {
            sb_append_code_point(&text, event->character);
        }
        else if (event->key == KEY_ENTER)
        {
            sb_append_char(&text, '\n');
        }
        else if (event->key == KEY_TAB)
        {
            sb_append_char(&text, '\t');
        }
        else
        {
            looks_like_paste = 0;
        }
    }
    if (looks_like_paste)
    {
        queue_event(console, input_event_paste(sb_take(&text)));
        return;
    }
    sb_free(&text);
    for (int i = 0; i < count; i++)
    {
        queue_event(console, batch[i]);
    }
}

static void read_records(WindowsConsole *console)
{
    INPUT_RECORD records[RECORDS_PER_READ];
    DWORD count = 0;
    if (!ReadConsoleInputW(console->input, records, RECORDS_PER_READ, &count))
    {
        return;
    }
    InputEvent *batch = NULL;
    int batch_count = 0;
    int batch_capacity = 0;
    for (DWORD i = 0; i < count; i++)
    {
        if (records[i].EventType == WINDOW_BUFFER_SIZE_EVENT)
        {
            queue_event(console, input_event_redraw());
            continue;
        }
        if (records[i].EventType != KEY_EVENT)
        {
            continue;
        }
        const KEY_EVENT_RECORD *record = &records[i].Event.KeyEvent;
        InputEvent decoded;
        int repeat = 1;
        if (!record->bKeyDown)
        {
            /* Alt+numpad composition delivers its character when Alt is released. */
            if (record->wVirtualKeyCode == 0x12 && record->uChar.UnicodeChar != 0)
            {
                decoded = input_event_character(record->uChar.UnicodeChar, MODIFIER_NONE);
            }
            else
            {
                continue;
            }
        }
        else
        {
            if (!console_key_decoder_decode(&console->decoder, record, &decoded))
            {
                continue;
            }
            repeat = record->wRepeatCount > 1 ? record->wRepeatCount : 1;
        }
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
    emit_batch(console, batch, batch_count);
    free(batch);
}

static int take_event(WindowsConsole *console, InputEvent *event)
{
    if (console->event_count == 0)
    {
        return 0;
    }
    *event = console->events[0];
    memmove(console->events, console->events + 1, sizeof(InputEvent) * (size_t)(console->event_count - 1));
    console->event_count--;
    return 1;
}

static int console_read_event(Terminal *base, int timeout_ms, InputEvent *event)
{
    WindowsConsole *console = (WindowsConsole *)base;
    long long deadline = clock_milliseconds() + timeout_ms;
    for (;;)
    {
        if (take_event(console, event))
        {
            return 1;
        }
        DWORD wait = INFINITE;
        if (timeout_ms >= 0)
        {
            long long left = deadline - clock_milliseconds();
            if (left <= 0)
            {
                return 0;
            }
            wait = (DWORD)left;
        }
        if (WaitForSingleObject(console->input, wait) != WAIT_OBJECT_0)
        {
            if (timeout_ms >= 0)
            {
                return 0;
            }
            continue;
        }
        read_records(console);
    }
}

static void console_destroy(Terminal *base)
{
    WindowsConsole *console = (WindowsConsole *)base;
    for (int i = 0; i < console->event_count; i++)
    {
        input_event_dispose(&console->events[i]);
    }
    free(console->events);
    free(console->shell);
    free(console);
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
    WindowsConsole *console = mem_zalloc(sizeof(WindowsConsole));
    console->base.operations = &console_operations;
    console->input = GetStdHandle(STD_INPUT_HANDLE);
    console->output = GetStdHandle(STD_OUTPUT_HANDLE);
    if (!GetConsoleMode(console->input, &console->original_input_mode) ||
        !GetConsoleMode(console->output, &console->original_output_mode))
    {
        *error = "not running in a console window";
        free(console);
        return NULL;
    }
    const char *shell = getenv("COMSPEC");
    console->shell = mem_strdup(shell != NULL && shell[0] != '\0' ? shell : "cmd.exe");
    console->base.shell_path = console->shell;
    console->base.needs_bright_cursor_cell = 0;
    strcpy(console->cursor_color, "#ffffff");
    console->original_code_page = GetConsoleOutputCP();
    SetConsoleOutputCP(65001);
    GetConsoleCursorInfo(console->output, &console->original_cursor);
    if (!apply_editor_modes(console))
    {
        restore_original_modes(console);
        SetConsoleOutputCP(console->original_code_page);
        *error = "this console does not support VT sequences (Windows 10 or later required)";
        free(console->shell);
        free(console);
        return NULL;
    }
    write_utf8(console, enter_sequence, strlen(enter_sequence));
    write_cursor_color(console);
    return &console->base;
}

#else

/* Windows only. */
typedef int blite_windows_only;

#endif
