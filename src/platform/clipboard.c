#include "clipboard.h"

#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "platform/system_errors.h"
#ifndef _WIN32
#include "helper_program.h"
#endif

#ifdef _WIN32

#define OPEN_ATTEMPTS 10
#define OPEN_INTERVAL_MS 10

/* Another program can have the clipboard open for a moment. */
static bool open_clipboard(void)
{
    for (int i = 0; i < OPEN_ATTEMPTS; i++)
    {
        if (OpenClipboard(NULL))
            return true;
        Sleep(OPEN_INTERVAL_MS);
    }
    return false;
}

/* GlobalUnlock gives 0 both when the memory is no longer locked and when it fails: GetLastError tells which. */
static void unlock(HGLOBAL memory)
{
    SetLastError(NO_ERROR);
    if (!GlobalUnlock(memory) && GetLastError() != NO_ERROR)
        SYSTEM_ERROR_WINDOWS("GlobalUnlock", "the clipboard's text");
}

static void free_memory(HGLOBAL memory)
{
    if (GlobalFree(memory) != NULL)
        SYSTEM_ERROR_WINDOWS("GlobalFree", "the clipboard's text");
}

static void close_clipboard(void)
{
    if (!CloseClipboard())
        SYSTEM_ERROR_WINDOWS("CloseClipboard", NULL);
}

/* The text as UTF-16 with Windows line ends, in memory for the clipboard; NULL if there is not enough. */
static HGLOBAL to_clipboard_memory(const char *text, size_t length)
{
    StringBuilder windows_text;
    sb_init(&windows_text);
    for (size_t i = 0; i < length; i++)
    {
        if (text[i] == '\n' && (i == 0 || text[i - 1] != '\r'))
            sb_append_char(&windows_text, '\r');
        sb_append_char(&windows_text, text[i]);
    }
    const char *source = sb_text(&windows_text);
    int size = MultiByteToWideChar(CP_UTF8, 0, source, -1, NULL, 0);
    HGLOBAL memory = size > 0 ? GlobalAlloc(GMEM_MOVEABLE, sizeof(wchar_t) * (size_t)size) : NULL;
    wchar_t *target = memory != NULL ? GlobalLock(memory) : NULL;
    bool is_converted = false;
    if (target != NULL)
    {
        is_converted = MultiByteToWideChar(CP_UTF8, 0, source, -1, target, size) == size;
        if (!is_converted)
            SYSTEM_ERROR_WINDOWS("MultiByteToWideChar", "the text for the clipboard");
        unlock(memory);
    }
    if (memory != NULL && !is_converted)
    {
        free_memory(memory);
        memory = NULL;
    }
    sb_free(&windows_text);
    return memory;
}

bool clipboard_write(const char *text, size_t length)
{
    HGLOBAL memory = to_clipboard_memory(text, length);
    if (memory == NULL)
        return false;
    bool is_written = false;
    if (open_clipboard())
    {
        is_written = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, memory) != NULL;
        close_clipboard();
    }
    if (!is_written)
        free_memory(memory); /* Otherwise it belongs to the clipboard now. */
    return is_written;
}

char *clipboard_read(void)
{
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT) || !open_clipboard())
        return NULL;
    char *result = NULL;
    HGLOBAL memory = GetClipboardData(CF_UNICODETEXT);
    const wchar_t *text = memory != NULL ? GlobalLock(memory) : NULL;
    if (text != NULL)
    {
        int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL);
        if (size > 0)
        {
            result = mem_alloc((size_t)size);
            if (WideCharToMultiByte(CP_UTF8, 0, text, -1, result, size, NULL, NULL) != size)
            {
                SYSTEM_ERROR_WINDOWS("WideCharToMultiByte", "the clipboard's text");
                free(result);
                result = NULL;
            }
        }
        unlock(memory);
    }
    close_clipboard();
    return result;
}

#else

#define WRITE_TIMEOUT_MS 2000
#define READ_TIMEOUT_MS 1000

/* Programs that reach the clipboard of a kind of desktop, which sets an environment variable. */
typedef struct ClipboardProgram
{
    const char *environment_variable;
    const char *copy[6];
    const char *paste[7];
} ClipboardProgram;

static const ClipboardProgram programs[] =
{
    { "WAYLAND_DISPLAY", { "wl-copy", "--type", "text/plain", NULL }, { "wl-paste", "--no-newline", "--type", "text", NULL } },
    {   "DISPLAY", { "xclip", "-selection", "clipboard", NULL },
        { "xclip", "-selection", "clipboard", "-o", "-t", "UTF8_STRING", NULL }
    },
};

static bool is_usable(const ClipboardProgram *program)
{
    const char *value = getenv(program->environment_variable);
    return value != NULL && value[0] != '\0';
}

bool clipboard_write(const char *text, size_t length)
{
    for (size_t i = 0; i < sizeof programs / sizeof programs[0]; i++)
    {
        if (is_usable(&programs[i]) && helper_program_run(programs[i].copy, text, length, NULL, WRITE_TIMEOUT_MS))
            return true;
    }
    return false;
}

char *clipboard_read(void)
{
    for (size_t i = 0; i < sizeof programs / sizeof programs[0]; i++)
    {
        StringBuilder text;
        sb_init(&text);
        if (is_usable(&programs[i]) && helper_program_run(programs[i].paste, "", 0, &text, READ_TIMEOUT_MS))
            return sb_take(&text);
        sb_free(&text);
    }
    return NULL;
}

#endif
