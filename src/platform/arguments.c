#include "arguments.h"

#ifdef _WIN32
#include <stdlib.h>
#include <windows.h>

#include <shellapi.h>
#endif

void platform_arguments(int argc, char **argv, StringList *arguments)
{
#ifdef _WIN32
    (void)argc;
    (void)argv;
    int count = 0;
    LPWSTR *wide = CommandLineToArgvW(GetCommandLineW(), &count);
    if (wide == NULL)
    {
        return;
    }
    for (int i = 1; i < count; i++)
    {
        int length = WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, NULL, 0, NULL, NULL);
        char *text = malloc((size_t)(length > 0 ? length : 1));
        if (text == NULL)
        {
            break;
        }
        text[0] = '\0';
        WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, text, length, NULL, NULL);
        strlist_add_owned(arguments, text);
    }
    LocalFree(wide);
#else
    for (int i = 1; i < argc; i++)
    {
        strlist_add(arguments, argv[i]);
    }
#endif
}
