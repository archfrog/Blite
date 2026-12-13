#include "file_names.h"

#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "platform/file_system.h"

static const char *home_folder(void)
{
#ifdef _WIN32
    const char *home = getenv("USERPROFILE");
#else
    const char *home = getenv("HOME");
#endif
    return home != NULL ? home : "";
}

char *file_names_expand_home(const char *name)
{
    if (name[0] == '~' && home_folder()[0] != '\0')
    {
        StringBuilder expanded;
        sb_init(&expanded);
        sb_append(&expanded, home_folder());
        sb_append(&expanded, name + 1);
        return sb_take(&expanded);
    }
    return mem_strdup(name);
}

static int fold(int c)
{
    if (fs_ignores_case() && c >= 'a' && c <= 'z')
    {
        return c - 32;
    }
    return c;
}

int file_names_compare(const char *a, const char *b)
{
    const unsigned char *x = (const unsigned char *)a;
    const unsigned char *y = (const unsigned char *)b;
    while (*x != 0 && fold(*x) == fold(*y))
    {
        x++;
        y++;
    }
    return fold(*x) - fold(*y);
}

int file_names_same_path(const char *first, const char *second)
{
    return file_names_compare(first, second) == 0;
}
