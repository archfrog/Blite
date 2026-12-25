#include "wide_text.h"

#ifdef _WIN32

#include <windows.h>

#include "foundation/memory.h"
#include "platform/system_errors.h"

wchar_t *wide_text_from_utf8(const char *text)
{
    int length = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
    wchar_t *result = mem_alloc(sizeof(wchar_t) * (size_t)(length > 0 ? length : 1));
    if (length <= 0 || MultiByteToWideChar(CP_UTF8, 0, text, -1, result, length) != length)
    {
        SYSTEM_ERROR_WINDOWS("MultiByteToWideChar", text);
        result[0] = L'\0';
    }
    return result;
}

char *wide_text_to_utf8(const wchar_t *text)
{
    int length = WideCharToMultiByte(CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL);
    char *result = mem_alloc((size_t)(length > 0 ? length : 1));
    if (length <= 0 || WideCharToMultiByte(CP_UTF8, 0, text, -1, result, length, NULL, NULL) != length)
    {
        SYSTEM_ERROR_WINDOWS("WideCharToMultiByte", NULL);
        result[0] = '\0';
    }
    return result;
}

#else

typedef int wide_text_is_for_windows; /* ISO C does not allow an empty file. */

#endif
