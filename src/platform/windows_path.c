#include "windows_path.h"

#ifdef _WIN32

#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "foundation/memory.h"
#include "platform/wide_text.h"

static bool has_prefix(const wchar_t *path)
{
    return wcsncmp(path, L"\\\\?\\", 4) == 0 || wcsncmp(path, L"\\\\.\\", 4) == 0;
}

/* The full path of `path` (malloc'd), or NULL if Windows can't make one. GetFullPathNameW takes long paths without the prefix. */
static wchar_t *full_path_of(const wchar_t *path)
{
    DWORD size = GetFullPathNameW(path, 0, NULL, NULL);
    if (size == 0)
        return NULL;
    wchar_t *full = mem_alloc(sizeof(wchar_t) * size);
    DWORD length = GetFullPathNameW(path, size, full, NULL);
    if (length == 0 || length >= size)
    {
        free(full);
        return NULL;
    }
    return full;
}

wchar_t *windows_path_for_api(const char *path)
{
    wchar_t *wide = wide_text_from_utf8(path);
    if (has_prefix(wide))
        return wide;
    wchar_t *full = full_path_of(wide);
    if (full == NULL || wcslen(full) <= WINDOWS_PATH_SHORT_MAX || has_prefix(full))
    {
        free(full);
        return wide; /* short enough as it is; and if Windows can't make a full path of it, the call it is for says why */
    }
    free(wide);
    bool is_share = full[0] == L'\\' && full[1] == L'\\';
    const wchar_t *prefix = is_share ? L"\\\\?\\UNC\\" : L"\\\\?\\";
    const wchar_t *rest = is_share ? full + 2 : full;
    size_t length = wcslen(prefix) + wcslen(rest);
    wchar_t *result = mem_alloc(sizeof(wchar_t) * (length + 1));
    wcscpy(result, prefix);
    wcscat(result, rest);
    free(full);
    return result;
}

bool windows_path_is_too_long_for_current_folder(const char *folder)
{
    wchar_t *wide = wide_text_from_utf8(folder);
    wchar_t *full = full_path_of(wide);
    size_t length = full != NULL ? wcslen(full) : wcslen(wide);
    bool ends_with_separator = length > 0 && (full != NULL ? full : wide)[length - 1] == L'\\';
    free(full);
    free(wide);
    return length + (ends_with_separator ? 0 : 1) >= MAX_PATH;
}

#else

typedef int windows_path_is_for_windows; /* ISO C does not allow an empty file. */

#endif
