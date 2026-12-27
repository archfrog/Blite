/*
 * Writes the screen of a console window to a file as UTF-8 text, so that a test on the Linux side can check what Blite shows in a
 * real Windows console (CONTRIBUTING.md, "Testing on Windows in a virtual machine"). It attaches to the console of Blite (the one
 * process running blite-win-x64.exe, or the one --name or --pid gives) and reads the visible part of its active screen buffer.
 *
 *     console-dump-win-x64.exe [--pid N | --name PROGRAM.exe] [--colors] OUTPUT
 *
 * The output, line by line: "console-dump 1"; "size COLUMNS ROWS"; "cursor ROW COLUMN shown" (or "hidden"; counted from 0, in the
 * window); "screen", followed by the window's rows with their trailing spaces removed; with --colors also "colors", followed by a
 * line per row with two hex digits per column, the foreground and background as the console's 16 colors (all the console keeps of
 * 256 colors for its old API is the nearest of the 16). A double-width character's second column has no text of its own. A
 * character beyond U+FFFF (an emoji) comes as U+FFFD, as the console's API for reading gives no more on Windows 11, though the
 * window draws it; the two halves of a pair are joined, should a console give them.
 *
 * The file is written whole under another name and then renamed, so that a reader never sees half of it. Errors go to the file
 * too, as "error: ...": the program has no console of its own, as it is built for the GUI subsystem, so that starting it (from a
 * scheduled task on the desktop) opens no window that would take the keyboard's focus from Blite. Exits with 0 if the screen was
 * written, 1 if an error was, and 2 if the command line is wrong (it gives no file to write the error to) or the file can't be
 * written.
 */
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>

#include "foundation/string_builder.h"

#define DEFAULT_PROGRAM L"blite-win-x64.exe"
#define FORMAT_VERSION 1

/* What the command line asks for. */
typedef struct DumpRequest
{
    DWORD pid;               /* 0: find the process by name */
    const wchar_t *program;  /* the program's file name, without a folder */
    bool colors;
    const wchar_t *output;   /* NULL if the command line has none */
} DumpRequest;

/* Appends "error: what (Windows error N: message)" and a line end. */
static void append_error(StringBuilder *text, const char *what, DWORD error)
{
    sb_append_format(text, "error: %s", what);
    if (error != 0)
    {
        char message[512];
        DWORD length = FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, error,
                                      MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US), message, sizeof(message), NULL);
        while (length > 0 && (message[length - 1] == '\r' || message[length - 1] == '\n' || message[length - 1] == '.'))
            length--;
        message[length] = '\0';
        if (length > 0)
            sb_append_format(text, " (Windows error %lu: %s)", (unsigned long)error, message);
        else
            sb_append_format(text, " (Windows error %lu)", (unsigned long)error);
    }
    sb_append_char(text, '\n');
}

/* Reads the command line into request; false (with the reason in errors) if it can't be used. */
static bool read_command_line(int count, wchar_t **arguments, DumpRequest *request, StringBuilder *errors)
{
    request->pid = 0;
    request->program = DEFAULT_PROGRAM;
    request->colors = false;
    request->output = NULL;
    bool named = false;
    for (int i = 1; i < count; i++)
    {
        if (wcscmp(arguments[i], L"--colors") == 0)
        {
            request->colors = true;
        }
        else if (wcscmp(arguments[i], L"--pid") == 0 && i + 1 < count)
        {
            wchar_t *end = NULL;
            unsigned long value = wcstoul(arguments[++i], &end, 10);
            if (end == arguments[i] || *end != L'\0' || value == 0 || value > 0xFFFFFFFFUL)
            {
                append_error(errors, "--pid needs a process id", 0);
                return false;
            }
            request->pid = (DWORD)value;
        }
        else if (wcscmp(arguments[i], L"--name") == 0 && i + 1 < count)
        {
            request->program = arguments[++i];
            named = true;
        }
        else if (arguments[i][0] == L'-' || request->output != NULL)
        {
            append_error(errors, "usage: console-dump [--pid N | --name PROGRAM.exe] [--colors] OUTPUT", 0);
            return false;
        }
        else
        {
            request->output = arguments[i];
        }
    }
    if (request->output == NULL)
    {
        append_error(errors, "usage: console-dump [--pid N | --name PROGRAM.exe] [--colors] OUTPUT", 0);
        return false;
    }
    if (named && request->pid != 0)
    {
        append_error(errors, "--pid and --name exclude each other", 0);
        return false;
    }
    return true;
}

/* The id of the one process running program, or 0 (with the reason in errors) if there is none or more than one. */
static DWORD find_process(const wchar_t *program, StringBuilder *errors)
{
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
    {
        append_error(errors, "CreateToolhelp32Snapshot failed", GetLastError());
        return 0;
    }
    PROCESSENTRY32W entry;
    entry.dwSize = sizeof(entry);
    DWORD found = 0;
    int matches = 0;
    for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry))
    {
        if (_wcsicmp(entry.szExeFile, program) == 0)
        {
            found = entry.th32ProcessID;
            matches++;
        }
    }
    if (!CloseHandle(snapshot))
    {
        append_error(errors, "CloseHandle of the process snapshot failed", GetLastError());
        return 0;
    }
    if (matches != 1)
    {
        char *name = NULL;
        int size = WideCharToMultiByte(CP_UTF8, 0, program, -1, NULL, 0, NULL, NULL);
        if (size > 0)
        {
            name = malloc((size_t)size);
            if (name != NULL && WideCharToMultiByte(CP_UTF8, 0, program, -1, name, size, NULL, NULL) == 0)
                name[0] = '\0';
        }
        sb_append_format(errors, "error: %d processes run %s, not 1\n", matches, name != NULL ? name : "the program");
        free(name);
        return 0;
    }
    return found;
}

/* Appends one row of cells: its text (without trailing spaces) to screen, and with colors its colors. */
static void append_row(const CHAR_INFO *cells, int columns, StringBuilder *screen, StringBuilder *colors)
{
    size_t row_start = screen->length;
    bool second_half_used = false;  /* the cell's character was the low surrogate of the cell before */
    for (int column = 0; column < columns; column++)
    {
        wchar_t unit = cells[column].Char.UnicodeChar;
        WORD attributes = cells[column].Attributes;
        if (colors != NULL)
            sb_append_format(colors, "%x%x", attributes & 0x0F, (attributes >> 4) & 0x0F);
        if (second_half_used)
        {
            second_half_used = false;
            continue;
        }
        if (unit >= 0xD800 && unit <= 0xDBFF && column + 1 < columns)
        {
            wchar_t low = cells[column + 1].Char.UnicodeChar;
            if (low >= 0xDC00 && low <= 0xDFFF)
            {
                sb_append_code_point(screen, 0x10000 + (((rune)unit - 0xD800) << 10) + ((rune)low - 0xDC00));
                second_half_used = true;
                continue;
            }
        }
        if ((attributes & COMMON_LVB_TRAILING_BYTE) != 0)
            continue;
        if (unit >= 0xD800 && unit <= 0xDFFF)
            sb_append_code_point(screen, 0xFFFD);  /* half a pair, which the console can hold */
        else
            sb_append_code_point(screen, unit == 0 ? ' ' : (rune)unit);
    }
    size_t length = screen->length;
    while (length > row_start && screen->data[length - 1] == ' ')
        length--;
    sb_truncate(screen, length);
    sb_append_char(screen, '\n');
    if (colors != NULL)
        sb_append_char(colors, '\n');
}

/* Appends the screen of the console that process pid has to text; false (with the reason in text) if it can't be read. */
static bool read_screen(DWORD pid, bool with_colors, StringBuilder *text)
{
    if (!AttachConsole(pid))
    {
        append_error(text, "AttachConsole failed", GetLastError());
        return false;
    }
    bool ok = false;
    CHAR_INFO *cells = NULL;
    StringBuilder colors;
    sb_init(&colors);
    HANDLE output = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                                0, NULL);
    if (output == INVALID_HANDLE_VALUE)
    {
        append_error(text, "opening CONOUT$ failed", GetLastError());
        goto done;
    }
    CONSOLE_SCREEN_BUFFER_INFO buffer;
    CONSOLE_CURSOR_INFO cursor;
    if (!GetConsoleScreenBufferInfo(output, &buffer))
    {
        append_error(text, "GetConsoleScreenBufferInfo failed", GetLastError());
        goto done;
    }
    if (!GetConsoleCursorInfo(output, &cursor))
    {
        append_error(text, "GetConsoleCursorInfo failed", GetLastError());
        goto done;
    }
    int columns = buffer.srWindow.Right - buffer.srWindow.Left + 1;
    int rows = buffer.srWindow.Bottom - buffer.srWindow.Top + 1;
    if (columns <= 0 || rows <= 0)
    {
        append_error(text, "the console's window has no size", 0);
        goto done;
    }
    sb_append_format(text, "console-dump %d\nsize %d %d\ncursor %d %d %s\nscreen\n", FORMAT_VERSION, columns, rows,
                     buffer.dwCursorPosition.Y - buffer.srWindow.Top, buffer.dwCursorPosition.X - buffer.srWindow.Left,
                     cursor.bVisible ? "shown" : "hidden");
    cells = malloc(sizeof(CHAR_INFO) * (size_t)columns);
    if (cells == NULL)
    {
        append_error(text, "out of memory", 0);
        goto done;
    }
    /* A row at a time, as the console refuses to read much more than 64 KB at once. */
    for (int row = 0; row < rows; row++)
    {
        SMALL_RECT region = { buffer.srWindow.Left, (SHORT)(buffer.srWindow.Top + row), buffer.srWindow.Right,
                              (SHORT)(buffer.srWindow.Top + row)
                            };
        COORD size = { (SHORT)columns, 1 };
        COORD start = { 0, 0 };
        if (!ReadConsoleOutputW(output, cells, size, start, &region))
        {
            append_error(text, "ReadConsoleOutputW failed", GetLastError());
            goto done;
        }
        append_row(cells, columns, text, with_colors ? &colors : NULL);
    }
    if (with_colors)
    {
        sb_append(text, "colors\n");
        sb_append(text, sb_text(&colors));
    }
    ok = true;
done:
    free(cells);
    sb_free(&colors);
    if (output != INVALID_HANDLE_VALUE && !CloseHandle(output))
    {
        append_error(text, "CloseHandle of CONOUT$ failed", GetLastError());
        ok = false;
    }
    if (!FreeConsole())
    {
        append_error(text, "FreeConsole failed", GetLastError());
        ok = false;
    }
    return ok;
}

/* Writes text to path under a temporary name, then renames it; false if that fails. */
static bool write_file(const wchar_t *path, const char *text)
{
    size_t path_length = wcslen(path);
    wchar_t *temporary = malloc((path_length + 5) * sizeof(wchar_t));
    if (temporary == NULL)
        return false;
    memcpy(temporary, path, path_length * sizeof(wchar_t));
    memcpy(temporary + path_length, L".tmp", 5 * sizeof(wchar_t));
    bool ok = false;
    HANDLE file = CreateFileW(temporary, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE)
    {
        size_t length = strlen(text);
        DWORD written = 0;
        bool whole = length <= 0xFFFFFFFFu && WriteFile(file, text, (DWORD)length, &written, NULL) && written == length;
        bool closed = CloseHandle(file) != 0;
        ok = whole && closed && MoveFileExW(temporary, path, MOVEFILE_REPLACE_EXISTING) != 0;
        if (!ok && !DeleteFileW(temporary))
            ok = false;
    }
    free(temporary);
    return ok;
}

int main(void)
{
    int count = 0;
    wchar_t **arguments = CommandLineToArgvW(GetCommandLineW(), &count);
    if (arguments == NULL)
        return 2;
    StringBuilder text;
    sb_init(&text);
    DumpRequest request;
    bool ok = read_command_line(count, arguments, &request, &text);
    if (ok && request.pid == 0)
    {
        request.pid = find_process(request.program, &text);
        ok = request.pid != 0;
    }
    if (ok)
        ok = read_screen(request.pid, request.colors, &text);
    int status = ok ? 0 : 1;
    if (request.output == NULL || !write_file(request.output, sb_text(&text)))
        status = 2;
    sb_free(&text);
    LocalFree(arguments);
    return status;
}
