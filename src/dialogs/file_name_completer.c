#include "file_name_completer.h"

#include <stdlib.h>
#include <string.h>

#include "core/file_names.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "foundation/string_list.h"
#include "platform/file_system.h"

static const char *excluded_extensions[] = { ".exe", ".com", ".obj", ".o", ".a", ".so", ".dll" };

static int fold(int c)
{
    if (c >= 'A' && c <= 'Z')
    {
        return c + 32;
    }
    return c;
}

static int same_character(char a, char b)
{
    if (fs_ignores_case())
    {
        return fold((unsigned char)a) == fold((unsigned char)b);
    }
    return a == b;
}

static int starts_with(const char *name, const char *prefix)
{
    for (size_t i = 0; prefix[i] != '\0'; i++)
    {
        if (name[i] == '\0' || !same_character(name[i], prefix[i]))
        {
            return 0;
        }
    }
    return 1;
}

static int is_excluded(const char *name)
{
    const char *dot = strrchr(name, '.');
    if (dot == NULL)
    {
        return 0;
    }
    for (size_t i = 0; i < sizeof(excluded_extensions) / sizeof(excluded_extensions[0]); i++)
    {
        const char *extension = excluded_extensions[i];
        size_t length = strlen(extension);
        if (strlen(dot) == length)
        {
            int same = 1;
            for (size_t k = 0; k < length; k++)
            {
                if (fold((unsigned char)dot[k]) != extension[k])
                {
                    same = 0;
                }
            }
            if (same)
            {
                return 1;
            }
        }
    }
    return 0;
}

/* Fills `names` with the entries of `folder` starting with `partial`; returns 0 if the folder cannot be read. */
static int candidates(const char *folder, const char *partial, StringList *names)
{
    StringList folders;
    StringList files;
    strlist_init(&folders);
    strlist_init(&files);
    int ok = fs_list_directory(folder, 1, &folders) && fs_list_directory(folder, 0, &files);
    for (int i = 0; ok && i < folders.length; i++)
    {
        const char *name = folders.data[i];
        if (starts_with(name, partial) && !(name[0] == '.' && partial[0] != '.'))
        {
            StringBuilder entry;
            sb_init(&entry);
            sb_append(&entry, name);
            sb_append_char(&entry, fs_separator());
            strlist_add_owned(names, sb_take(&entry));
        }
    }
    for (int i = 0; ok && i < files.length; i++)
    {
        const char *name = files.data[i];
        if (starts_with(name, partial) && !(name[0] == '.' && partial[0] != '.') && !is_excluded(name))
        {
            strlist_add(names, name);
        }
    }
    strlist_free(&folders);
    strlist_free(&files);
    return ok;
}

static size_t common_prefix_length(const StringList *names)
{
    size_t common = strlen(names->data[0]);
    for (int n = 1; n < names->length; n++)
    {
        const char *name = names->data[n];
        size_t length = 0;
        while (length < common && name[length] != '\0' && same_character(names->data[0][length], name[length]))
        {
            length++;
        }
        common = length;
    }
    /* Do not cut a UTF-8 character in half. */
    while (common > 0 && (names->data[0][common] & 0xC0) == 0x80)
    {
        common--;
    }
    return common;
}

static CompletionResult result_of(const char *text, const char *note)
{
    CompletionResult result;
    result.text = mem_strdup(text);
    result.note = mem_strdup(note);
    return result;
}

CompletionResult file_name_complete(const char *typed)
{
    char *expanded = file_names_expand_home(typed);
    const char *cut = strrchr(expanded, '/');
#ifdef _WIN32
    const char *backslash = strrchr(expanded, '\\');
    if (backslash != NULL && (cut == NULL || backslash > cut))
    {
        cut = backslash;
    }
#endif
    char *folder = cut != NULL ? mem_strndup(expanded, (size_t)(cut - expanded + 1)) : mem_strdup("");
    const char *partial = cut != NULL ? cut + 1 : expanded;
    StringList names;
    strlist_init(&names);
    int ok = candidates(folder[0] == '\0' ? "." : folder, partial, &names);
    CompletionResult result;
    if (!ok || names.length == 0)
    {
        result = result_of(typed, "No matches.");
    }
    else
    {
        strlist_sort(&names, strlist_compare_ordinal);
        size_t common = common_prefix_length(&names);
        StringBuilder text;
        sb_init(&text);
        sb_append_n(&text, typed, strlen(typed) - strlen(partial));
        sb_append_n(&text, names.data[0], common);
        StringBuilder list;
        sb_init(&list);
        if (names.length > 1)
        {
            for (int i = 0; i < names.length; i++)
            {
                if (i > 0)
                {
                    sb_append(&list, "  ");
                }
                sb_append(&list, names.data[i]);
            }
            if (list.length > 200)
            {
                sb_clear(&list);
                sb_append_format(&list, "%d matches", names.length);
            }
        }
        result = result_of(sb_text(&text), sb_text(&list));
        sb_free(&text);
        sb_free(&list);
    }
    strlist_free(&names);
    free(folder);
    free(expanded);
    return result;
}

void completion_result_free(CompletionResult *result)
{
    free(result->text);
    free(result->note);
}
