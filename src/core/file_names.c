#include "file_names.h"

#include <stdlib.h>
#include <string.h>

#include "characters/display_width.h"
#include "foundation/memory.h"
#include "foundation/rune.h"
#include "foundation/string_builder.h"
#include "foundation/utf8.h"
#include "platform/file_system.h"

#define ELLIPSIS "\xE2\x80\xA6" /* … */

#ifdef _WIN32
/* A path's last part: what follows its last \\, / or : (the drive's). */
static const char *last_part(const char *path)
{
    const char *name = path;
    for (const char *p = path; *p != '\0'; p++)
    {
        if (*p == '\\' || *p == '/' || *p == ':')
            name = p + 1;
    }
    return name;
}

/*
 * The length of the device name a path's last part starts with, or 0 if it names no device: what comes before its first dot,
 * without the spaces after it, must be one Windows keeps, in any case. The serial and parallel ports also take the digits ¹ ² ³.
 */
static size_t device_name_length(const char *name)
{
    size_t length = strcspn(name, ".");
    while (length > 0 && name[length - 1] == ' ')
        length--;
    static const char *const devices[] = { "con", "prn", "aux", "nul", "conin$", "conout$" };
    for (size_t i = 0; i < sizeof(devices) / sizeof(devices[0]); i++)
    {
        if (length == strlen(devices[i]) && _strnicmp(name, devices[i], length) == 0)
            return length;
    }
    if (length < 4 || (_strnicmp(name, "com", 3) != 0 && _strnicmp(name, "lpt", 3) != 0))
        return 0;
    const char *number = name + 3;
    size_t number_length = length - 3;
    if (number_length == 1 && number[0] >= '0' && number[0] <= '9')
        return length;
    /* ¹ ² ³ in UTF-8: C2 B9, C2 B2, C2 B3 */
    if (number_length != 2 || (unsigned char)number[0] != 0xC2)
        return 0;
    unsigned char digit = (unsigned char)number[1];
    return digit == 0xB9 || digit == 0xB2 || digit == 0xB3 ? length : 0;
}
#endif

char *file_names_device_message(const char *path)
{
#ifdef _WIN32
    const char *name = last_part(path);
    size_t length = device_name_length(name);
    bool device_namespace = strncmp(path, "\\\\.\\", 4) == 0 || strncmp(path, "//./", 4) == 0;
    if (length == 0 && device_namespace)
    {
        if (name[0] == '\0')
            name = path + 4; /* \\.\C: */
        length = strcspn(name, ".");
    }
    if (length == 0)
        return NULL;
    /* In capitals, as DOS named them: "CON". */
    StringBuilder message;
    sb_init(&message);
    for (size_t i = 0; i < length; i++)
        sb_append_char(&message, name[i] >= 'a' && name[i] <= 'z' ? (char)(name[i] - 'a' + 'A') : name[i]);
    sb_append(&message, " is a device in Windows, not a file.");
    return sb_take(&message);
#else
    (void)path;
    return NULL;
#endif
}

static const char *home_folder(void)
{
#ifdef _WIN32
    const char *home = getenv("USERPROFILE");
#else
    const char *home = getenv("HOME");
#endif
    return home != NULL ? home : "";
}

bool file_names_starts_with_home(const char *path)
{
    return path[0] == '~' && (path[1] == '\0' || fs_is_separator(path[1]));
}

char file_names_typed_separator(const char *typed)
{
    char separator = fs_separator();
    for (const char *c = typed; *c != '\0'; c++)
    {
        if (fs_is_separator(*c))
            separator = *c;
    }
    return separator;
}

char *file_names_expand_home(const char *name)
{
    if (file_names_starts_with_home(name) && home_folder()[0] != '\0')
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
    if (file_names_starts_with_home(path) && home_folder()[0] != '\0')
    {
        sb_append(&native, home_folder());
        rest = path + 1;
    }
    for (const char *p = rest; *p != '\0'; p++)
        sb_append_char(&native, *p == '/' ? fs_separator() : *p);
    return sb_take(&native);
}

char *file_names_for_display(const char *full_path)
{
    StringBuilder shown;
    sb_init(&shown);
    const char *home = home_folder();
    char *home_path = home[0] != '\0' ? fs_full_path(home) : NULL;
    if (home_path != NULL && file_names_same_path(home_path, full_path))
    {
        sb_append_char(&shown, '~');
    }
    else if (home_path != NULL && fs_is_inside(home_path, full_path))
    {
        char *relative = fs_relative_path(home_path, full_path);
        sb_append_char(&shown, '~');
        sb_append_char(&shown, fs_separator());
        sb_append(&shown, relative);
        free(relative);
    }
    else
    {
        sb_append(&shown, full_path);
    }
    free(home_path);
    return sb_take(&shown);
}

char *file_names_to_portable(const char *full_path)
{
    char *portable = file_names_for_display(full_path);
    for (char *c = portable; *c != '\0'; c++)
    {
        if (*c == '\\' && fs_separator() == '\\')
            *c = '/';
    }
    return portable;
}

static int fold(int c)
{
    if (fs_ignores_case() && c >= 'a' && c <= 'z')
        return c - 32;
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

bool file_names_same_path(const char *first, const char *second)
{
    return file_names_compare(first, second) == 0;
}

/* "…" and `head_length` bytes of `path`, then `tail`, if that fits `max_width`; NULL otherwise. */
static char *elided(const char *path, size_t head_length, const char *tail, int max_width)
{
    StringBuilder result;
    sb_init(&result);
    sb_append_n(&result, path, head_length);
    sb_append(&result, ELLIPSIS);
    sb_append(&result, tail);
    if (display_width_of_text(sb_text(&result)) > max_width)
    {
        sb_free(&result);
        return NULL;
    }
    return sb_take(&result);
}

/* "…" and as much of the end of `text` as fits `max_width` (at least 1). */
static char *end_of(const char *text, int max_width)
{
    int count;
    rune *characters = utf8_code_points(text, &count);
    int start = 0;
    int width = display_width_of_text(text) + 1;
    while (start < count && width > max_width)
    {
        width -= display_width_of(characters[start]);
        start++;
    }
    StringBuilder result;
    sb_init(&result);
    sb_append(&result, ELLIPSIS);
    sb_append_code_points(&result, characters + start, count - start);
    free(characters);
    return sb_take(&result);
}

char *file_names_shorten(const char *path, int max_width)
{
    if (max_width < 1)
        return mem_strdup("");
    if (display_width_of_text(path) <= max_width)
        return mem_strdup(path);
    size_t length = strlen(path);
    /* The head that is kept: the root and the first folder with its separator ("/home/", "C:\", "\\server\"). */
    size_t head = 0;
    while (head < length && fs_is_separator(path[head]))
        head++;
    while (head < length && !fs_is_separator(path[head]))
        head++;
    if (head < length)
    {
        head++;
        /* Each separator after the head ends a folder that can be left out; the earliest that fits keeps the most. */
        for (size_t i = head; i < length; i++)
        {
            if (fs_is_separator(path[i]))
            {
                char *result = elided(path, head, path + i, max_width);
                if (result != NULL)
                    return result;
            }
        }
    }
    const char *name = fs_file_name(path);
    if (name > path)
    {
        char *result = elided(path, 0, name - 1, max_width);
        if (result != NULL)
            return result;
    }
    return end_of(name, max_width);
}

char *file_names_for_display_within(const char *full_path, int max_width)
{
    char *shown = file_names_for_display(full_path);
    char *result = file_names_shorten(shown, max_width);
    free(shown);
    return result;
}

char *file_names_missing_message(const char *given, const char *path, const char *verb, int max_width)
{
    if (fs_file_exists(path) || fs_directory_exists(path))
        return NULL;
    char *full_path = fs_full_path(path);
    char *folder = fs_folder_of(full_path);
    StringBuilder message;
    sb_init(&message);
    if (!fs_is_root(full_path) && !fs_directory_exists(folder))
    {
        char *given_folder = fs_folder_of(given);
        /* The two paths share the room the words leave, the file's name and its folder's. */
        StringBuilder words;
        sb_init(&words);
        sb_append_format(&words, " can't be %s: the folder  doesn't exist.", verb);
        int room = (max_width - display_width_of_text(sb_text(&words))) / 2;
        sb_free(&words);
        room = room > 10 ? room : 10;
        char *shown_file = file_names_for_display_within(given, room);
        char *shown_folder = file_names_for_display_within(given_folder[0] != '\0' ? given_folder : folder, room);
        sb_append_format(&message, "%s can't be %s: the folder %s doesn't exist.", shown_file, verb, shown_folder);
        free(shown_folder);
        free(shown_file);
        free(given_folder);
    }
    else
    {
        char *shown_file = file_names_for_display_within(given, max_width - display_width_of_text(" doesn't exist."));
        sb_append_format(&message, "%s doesn't exist.", shown_file);
        free(shown_file);
    }
    free(folder);
    free(full_path);
    return sb_take(&message);
}

char *file_names_from_answer(const char *name, const char *folder)
{
    char *expanded = file_names_expand_home(name);
    if (folder == NULL || folder[0] == '\0' || fs_is_rooted(expanded))
        return expanded;
    char *joined = fs_join(folder, expanded);
    free(expanded);
    return joined;
}

char *file_names_shown_from(const char *path, const char *folder)
{
    size_t length = folder != NULL ? strlen(folder) : 0;
    if (length > 0 && strncmp(path, folder, length) == 0)
    {
        if (fs_is_separator(folder[length - 1]) && path[length] != '\0')
            return mem_strdup(path + length); /* a root folder, "/" or "C:\\" */
        if (fs_is_separator(path[length]) && path[length + 1] != '\0')
            return mem_strdup(path + length + 1);
    }
    return file_names_for_display(path);
}
