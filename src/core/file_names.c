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

char *file_names_from_portable(const char *path)
{
    StringBuilder native;
    sb_init(&native);
    const char *rest = path;
    if (path[0] == '~' && (path[1] == '\0' || path[1] == '/' || path[1] == '\\') && home_folder()[0] != '\0')
    {
        sb_append(&native, home_folder());
        rest = path + 1;
    }
    for (const char *p = rest; *p != '\0'; p++)
    {
        sb_append_char(&native, *p == '/' ? fs_separator() : *p);
    }
    return sb_take(&native);
}

char *file_names_to_portable(const char *full_path)
{
    StringBuilder portable;
    sb_init(&portable);
    const char *home = home_folder();
    char *home_path = home[0] != '\0' ? fs_full_path(home) : NULL;
    if (home_path != NULL && file_names_same_path(home_path, full_path))
    {
        sb_append_char(&portable, '~');
    }
    else if (home_path != NULL && fs_is_inside(home_path, full_path))
    {
        char *relative = fs_relative_path(home_path, full_path);
        sb_append(&portable, "~/");
        sb_append(&portable, relative);
        free(relative);
    }
    else
    {
        sb_append(&portable, full_path);
    }
    free(home_path);
    for (size_t i = 0; i < portable.length; i++)
    {
        if (portable.data[i] == '\\' && fs_separator() == '\\')
        {
            portable.data[i] = '/';
        }
    }
    return sb_take(&portable);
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
