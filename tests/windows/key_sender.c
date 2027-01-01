/*
 * Presses keys on the desktop it runs on, as a keyboard would, so that a test on the Linux side can type into Blite in a real
 * Windows console from inside the VM (CONTRIBUTING.md, "Testing on Windows in a virtual machine"), without reaching the host's
 * virtual keyboard. It is started by a scheduled task on the test account's desktop, as a program started over SSH runs in
 * another session and can't reach the desktop's windows; the keys go to the window with the focus.
 *
 *     key-sender-win-x64.exe KEYS-FILE
 *
 * KEYS-FILE holds chords separated by white space; a chord is keys joined by "+", pressed in that order and released in the
 * opposite one. A key is its scan code (set 1) in two hex digits, with "e0" before them for one of the extended keys, as a
 * keyboard sends it (e048: Up, e038: the right Alt, AltGr), or "v" and a virtual-key code in two hex digits for a key that has no
 * plain scan code (v13: Pause). As a scan code is given, not a character, Windows' keyboard layout decides what a key types, as it
 * does for a real keyboard: on a Danish layout, 27 types æ. "1d+26 e048" is Ctrl+L, then Up.
 *
 * When the keys are pressed, or it failed, it writes KEYS-FILE.done: "ok", or "error: ..."; written whole under another name and
 * then renamed, so that a reader never sees half of it. Built for the GUI subsystem, so that it opens no window that would take
 * the focus. Exits with 0 if the keys were pressed, 1 if an error was written, and 2 if the command line is wrong or the answer
 * can't be written.
 */
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>
#include <shellapi.h>

#define MAX_KEYS_FILE 65536
#define MAX_CHORD_KEYS 8
#define PAUSE_BETWEEN_CHORDS_MS 30

/* One key of a chord: a scan code (extended or not), or a virtual-key code. */
typedef struct ChordKey
{
    bool is_virtual;
    bool is_extended;
    WORD code;
} ChordKey;

/* The outcome of reading or pressing keys: ok, or the reason it failed (a static or formatted text). */
typedef struct SendResult
{
    bool ok;
    char message[256];
} SendResult;

static SendResult result_ok(void)
{
    SendResult result = { true, "ok" };
    return result;
}

/* A failure; its message is "error: " and the formatted text. */
static SendResult result_error(const char *format, ...)
{
    SendResult result;
    result.ok = false;
    int length = snprintf(result.message, sizeof(result.message), "error: ");
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(result.message + length, sizeof(result.message) - (size_t)length, format, arguments);
    va_end(arguments);
    return result;
}

/* Reads one key ("1d", "e048", "v13") of length `length` at `text`; false if it is none. */
static bool parse_key(const char *text, size_t length, ChordKey *key)
{
    key->is_virtual = length == 3 && text[0] == 'v';
    key->is_extended = length == 4 && text[0] == 'e' && text[1] == '0';
    if (key->is_virtual)
    {
        text += 1;
        length -= 1;
    }
    else if (key->is_extended)
    {
        text += 2;
        length -= 2;
    }
    if (length != 2)
        return false;
    unsigned value = 0;
    for (size_t i = 0; i < length; i++)
    {
        char c = text[i];
        unsigned digit;
        if (c >= '0' && c <= '9')
            digit = (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f')
            digit = (unsigned)(c - 'a' + 10);
        else
            return false;
        value = value * 16 + digit;
    }
    if (value == 0)
        return false;
    key->code = (WORD)value;
    return true;
}

static INPUT key_input(const ChordKey *key, bool release)
{
    INPUT input;
    memset(&input, 0, sizeof(input));
    input.type = INPUT_KEYBOARD;
    if (key->is_virtual)
    {
        input.ki.wVk = key->code;
        input.ki.wScan = (WORD)MapVirtualKeyW(key->code, MAPVK_VK_TO_VSC);
    }
    else
    {
        input.ki.wScan = key->code;
        input.ki.dwFlags = KEYEVENTF_SCANCODE;
    }
    if (key->is_extended)
        input.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
    if (release)
        input.ki.dwFlags |= KEYEVENTF_KEYUP;
    return input;
}

/* Presses the keys of one chord in order and releases them in the opposite one. */
static SendResult press_chord(const ChordKey *keys, int count)
{
    INPUT inputs[2 * MAX_CHORD_KEYS];
    for (int i = 0; i < count; i++)
    {
        inputs[i] = key_input(&keys[i], false);
        inputs[2 * count - 1 - i] = key_input(&keys[i], true);
    }
    UINT sent = SendInput((UINT)(2 * count), inputs, sizeof(INPUT));
    if (sent != (UINT)(2 * count))
        return result_error("SendInput pressed %u of the chord's %d events (Windows error %lu)", sent, 2 * count, GetLastError());
    return result_ok();
}

/* Presses every chord of `text` (NUL-terminated), one after another. */
static SendResult press_chords(const char *text)
{
    const char *p = text;
    while (true)
    {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
            p++;
        if (*p == '\0')
            return result_ok();
        const char *end = p + strcspn(p, " \t\r\n");
        ChordKey keys[MAX_CHORD_KEYS];
        int count = 0;
        const char *start = p;
        while (start < end)
        {
            const char *plus = memchr(start, '+', (size_t)(end - start));
            const char *key_end = plus != NULL ? plus : end;
            if (count == MAX_CHORD_KEYS)
                return result_error("a chord has more than %d keys", MAX_CHORD_KEYS);
            if (!parse_key(start, (size_t)(key_end - start), &keys[count]))
                return result_error("not a key: %.*s", (int)(key_end - start > 20 ? 20 : key_end - start), start);
            count++;
            start = plus != NULL ? plus + 1 : end;
        }
        SendResult result = press_chord(keys, count);
        if (!result.ok)
            return result;
        Sleep(PAUSE_BETWEEN_CHORDS_MS);
        p = end;
    }
}

/* Reads the keys file, NUL-terminated, into `buffer`. */
static SendResult read_keys_file(const wchar_t *path, char *buffer, size_t size)
{
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return result_error("the keys file can't be opened (Windows error %lu)", GetLastError());
    DWORD length = 0;
    BOOL read_ok = ReadFile(file, buffer, (DWORD)(size - 1), &length, NULL);
    DWORD read_error = GetLastError();
    BOOL close_ok = CloseHandle(file);
    if (!read_ok)
        return result_error("the keys file can't be read (Windows error %lu)", read_error);
    if (!close_ok)
        return result_error("the keys file can't be closed (Windows error %lu)", GetLastError());
    if (length == size - 1)
        return result_error("the keys file has more than %lu bytes", (unsigned long)(size - 2));
    buffer[length] = '\0';
    return result_ok();
}

/* Writes `text` to `path` + ".done", by way of a file of another name; false if it can't. */
static bool write_answer(const wchar_t *path, const char *text)
{
    size_t length = wcslen(path);
    wchar_t *done = malloc((length + 16) * sizeof(wchar_t));
    wchar_t *temporary = malloc((length + 16) * sizeof(wchar_t));
    bool ok = false;
    if (done == NULL || temporary == NULL)
        goto cleanup;
    swprintf(done, length + 16, L"%ls.done", path);
    swprintf(temporary, length + 16, L"%ls.done.tmp", path);
    HANDLE file = CreateFileW(temporary, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        goto cleanup;
    DWORD written = 0;
    BOOL write_ok = WriteFile(file, text, (DWORD)strlen(text), &written, NULL);
    BOOL close_ok = CloseHandle(file);
    if (!write_ok || !close_ok || written != strlen(text))
        goto cleanup;
    ok = MoveFileExW(temporary, done, MOVEFILE_REPLACE_EXISTING) != 0;
cleanup:
    free(done);
    free(temporary);
    return ok;
}

int main(void)
{
    int count = 0;
    wchar_t **arguments = CommandLineToArgvW(GetCommandLineW(), &count);
    if (arguments == NULL || count != 2)
    {
        if (arguments != NULL)
            LocalFree(arguments);
        return 2;
    }
    static char keys[MAX_KEYS_FILE];
    SendResult result = read_keys_file(arguments[1], keys, sizeof(keys));
    if (result.ok)
        result = press_chords(keys);
    int status = result.ok ? 0 : 1;
    if (!write_answer(arguments[1], result.message))
        status = 2;
    LocalFree(arguments);
    return status;
}
