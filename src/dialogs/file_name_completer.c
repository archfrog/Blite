#include "file_name_completer.h"

#include <ctype.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "core/file_names.h"
#include "core/wildcards.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "foundation/string_list.h"
#include "platform/file_system.h"

static const char *excluded_extensions[] = { ".exe", ".com", ".obj", ".o", ".a", ".so", ".dll" };

static bool is_excluded(const char *name)
{
    const char *dot = strrchr(name, '.');
    if (dot == NULL)
        return false;
    for (size_t i = 0; i < sizeof(excluded_extensions) / sizeof(excluded_extensions[0]); i++)
    {
        const char *extension = excluded_extensions[i];
        size_t length = strlen(extension);
        if (strlen(dot) == length)
        {
            bool same = true;
            for (size_t k = 0; k < length; k++)
            {
                if (tolower((unsigned char)dot[k]) != extension[k])
                    same = false;
            }
            if (same)
                return true;
        }
    }
    return false;
}

/*
 * Adds the entries of `folder` that start with `partial`, folders followed by `separator`; hidden ones only if `partial` starts
 * with a dot too.
 */
static void add_entries(const char *folder, const char *partial, bool are_folders, char separator, StringList *names)
{
    StringList entries;
    strlist_init(&entries);
    bool ok = fs_list_directory(folder, are_folders, &entries);
    for (int i = 0; ok && i < entries.length; i++)
    {
        const char *name = entries.data[i];
        if (!completion_list_matches(name, partial, fs_ignores_case()) || (name[0] == '.' && partial[0] != '.') ||
            (!are_folders && is_excluded(name)))
            continue;
        StringBuilder entry;
        sb_init(&entry);
        sb_append(&entry, name);
        if (are_folders)
            sb_append_char(&entry, separator);
        strlist_add_owned(names, sb_take(&entry));
    }
    strlist_free(&entries);
}

static size_t length_of_folder(const char *path)
{
    size_t length = 0;
    for (size_t i = 0; path[i] != '\0'; i++)
    {
        if (fs_is_separator(path[i]))
            length = i + 1;
    }
    return length;
}

/* Adds the files in `folder` that the pattern `partial` matches, as Enter would open them; names of folders are not patterns. */
static void add_matches(const char *folder, const char *partial, CompletionList *list)
{
    char *pattern = fs_join(folder, partial);
    StringList files;
    strlist_init(&files);
    wildcards_expand(pattern, &files);
    for (int i = 0; i < files.length; i++)
        completion_list_add_match(list, fs_file_name(files.data[i]));
    strlist_free(&files);
    free(pattern);
}

/* `base`: the folder a relative answer starts from, or NULL for the current folder. */
static void complete(const char *answer, const char *base, int only_folders, CompletionList *list)
{
    list->ignores_case = fs_ignores_case();
    char separator = file_names_typed_separator(answer);
    if (strcmp(answer, "~") == 0)
    {
        char home[] = { '~', separator, '\0' };
        completion_list_add(list, answer, home, "");
        return;
    }
    list->start = length_of_folder(answer);
    const char *partial = answer + list->start;
    if (strcmp(partial, "..") == 0)
    {
        /* The folder above, which no folder lists: Tab adds the separator, as it does after other folders. */
        char parent[] = { '.', '.', separator, '\0' };
        completion_list_add(list, partial, parent, "");
        return;
    }
    char *typed_folder = mem_strndup(answer, list->start);
    char *folder = file_names_from_answer(list->start == 0 ? "." : typed_folder, base);
    if (!only_folders && wildcards_has_wildcards(partial) && !wildcards_has_wildcards(typed_folder))
    {
        list->is_pattern = true;
        add_matches(folder, partial, list);
        free(folder);
        free(typed_folder);
        return;
    }
    StringList names;
    strlist_init(&names);
    add_entries(folder, partial, true, separator, &names);
    if (!only_folders)
        add_entries(folder, partial, false, separator, &names);
    strlist_sort(&names, strlist_compare_ordinal);
    for (int i = 0; i < names.length; i++)
        completion_list_add(list, partial, names.data[i], "");
    strlist_free(&names);
    free(folder);
    free(typed_folder);
}

void file_name_complete(void *context, const char *answer, CompletionList *list)
{
    complete(answer, context, 0, list);
}

void folder_name_complete(void *context, const char *answer, CompletionList *list)
{
    complete(answer, context, 1, list);
}
