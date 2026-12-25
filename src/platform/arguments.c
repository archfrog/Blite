#include "arguments.h"

#ifdef _WIN32
#include <windows.h>

#include <shellapi.h>

#include "platform/system_errors.h"
#include "platform/wide_text.h"
#endif

void platform_arguments(int argc, char **argv, StringList *arguments)
{
#ifdef _WIN32
    (void)argc;
    (void)argv;
    int count = 0;
    LPWSTR *wide = CommandLineToArgvW(GetCommandLineW(), &count);
    if (wide == NULL)
        return;
    for (int i = 1; i < count; i++)
        strlist_add_owned(arguments, wide_text_to_utf8(wide[i]));
    if (LocalFree(wide) != NULL)
        SYSTEM_ERROR_WINDOWS("LocalFree", "the command line's arguments");
#else
    for (int i = 1; i < argc; i++)
        strlist_add(arguments, argv[i]);
#endif
}
