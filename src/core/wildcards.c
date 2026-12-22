#include "wildcards.h"

#include <stdlib.h>
#include <string.h>

#include "file_names.h"
#include "foundation/memory.h"
#include "foundation/rune.h"
#include "foundation/string_builder.h"
#include "foundation/utf8.h"
#include "platform/file_system.h"
#include "regex/regex.h"

bool wildcards_has_wildcards(const char *pattern)
{
    return strpbrk(pattern, "*?[") != NULL;
}

static bool is_separator(char c)
{
    return fs_is_separator(c);
}

/* The root of an absolute pattern ("/", "C:\", "\"); its length in *length. */
static size_t root_length(const char *pattern)
{
#ifdef _WIN32
    if (pattern[0] != '\0' && pattern[1] == ':')
    {
        return is_separator(pattern[2]) ? 3 : 2;
    }
    if (is_separator(pattern[0]) && is_separator(pattern[1]))
    {
        /* \\server\share\ */
        size_t i = 2;
        int parts = 0;
        while (pattern[i] != '\0' && parts < 2)
        {
            if (is_separator(pattern[i]))
            {
                parts++;
            }
            i++;
        }
        return i;
    }
#endif
    if (is_separator(pattern[0]))
    {
        return 1;
    }
    return 0;
}

static char *join(const char *folder, const char *name)
{
    if (folder[0] == '\0')
    {
        return mem_strdup(name);
    }
    char last = folder[strlen(folder) - 1];
    StringBuilder result;
    sb_init(&result);
    sb_append(&result, folder);
    if (last != '/' && last != fs_separator())
    {
        sb_append_char(&result, fs_separator());
    }
    sb_append(&result, name);
    return sb_take(&result);
}

static const char *listing_path(const char *folder)
{
    return folder[0] == '\0' ? "." : folder;
}

static int compare_names(const void *a, const void *b)
{
    return file_names_compare(*(const char *const *)a, *(const char *const *)b);
}

static void sort_names(StringList *names)
{
    if (names->length > 1)
    {
        qsort(names->data, (size_t)names->length, sizeof(char *), compare_names);
    }
}

static void names_in(const char *folder, bool folders_wanted, StringList *names)
{
    fs_list_directory(listing_path(folder), folders_wanted, names); /* Unreadable folders contribute nothing. */
    sort_names(names);
}

static size_t append_character_set(const char *segment, size_t start, StringBuilder *regex)
{
    const char *close = strchr(segment + start + (segment[start + 1] != '\0' ? 2 : 1), ']');
    if (segment[start + 1] == '\0' || close == NULL)
    {
        sb_append(regex, "\\[");
        return start + 1;
    }
    size_t body_start = start + 1;
    size_t body_end = (size_t)(close - segment);
    sb_append_char(regex, '[');
    size_t i = body_start;
    if (segment[i] == '!' || segment[i] == '^')
    {
        sb_append_char(regex, '^');
        i++;
    }
    for (; i < body_end; i++)
    {
        char c = segment[i];
        if (c == '\\' || c == '[' || c == ']' || c == '^')
        {
            sb_append_char(regex, '\\');
        }
        sb_append_char(regex, c);
    }
    sb_append_char(regex, ']');
    return body_end + 1;
}

static Regex *segment_regex(const char *segment)
{
    StringBuilder regex;
    sb_init(&regex);
    sb_append_char(&regex, '^');
    if (segment[0] != '.')
    {
        sb_append(&regex, "(?!\\.)"); /* Hidden names only match patterns that start with ".". */
    }
    size_t i = 0;
    size_t length = strlen(segment);
    while (i < length)
    {
        char c = segment[i];
        if (c == '*')
        {
            sb_append(&regex, ".*");
            i++;
        }
        else if (c == '?')
        {
            sb_append_char(&regex, '.');
            i++;
        }
        else if (c == '[')
        {
            i = append_character_set(segment, i, &regex);
        }
        else
        {
            char single[2] = { c, '\0' };
            regex_escape(single, &regex);
            i++;
        }
    }
    sb_append_char(&regex, '$');
    Regex *compiled = regex_compile(sb_text(&regex), fs_ignores_case() ? REGEX_IGNORE_CASE : 0, NULL);
    sb_free(&regex);
    return compiled;
}

static bool name_matches(const Regex *matcher, const char *name)
{
    if (matcher == NULL)
    {
        return false;
    }
    int length;
    rune *code_points = utf8_code_points(name, &length);
    RegexMatch match;
    regex_match_init(&match, matcher);
    bool found = regex_match(matcher, code_points, length, 0, &match);
    regex_match_free(&match);
    free(code_points);
    return found;
}

static void entries_in(const StringList *folders, const char *segment, bool want_folders, StringList *result)
{
    for (int f = 0; f < folders->length; f++)
    {
        const char *folder = folders->data[f];
        if (!wildcards_has_wildcards(segment))
        {
            char *candidate = join(folder, segment);
            bool exists = want_folders ? fs_directory_exists(listing_path(candidate)) : fs_file_exists(candidate);
            if (exists)
            {
                strlist_add_owned(result, candidate);
            }
            else
            {
                free(candidate);
            }
            continue;
        }
        Regex *matcher = segment_regex(segment);
        StringList names;
        strlist_init(&names);
        names_in(folder, want_folders, &names);
        for (int i = 0; i < names.length; i++)
        {
            if (name_matches(matcher, names.data[i]))
            {
                strlist_add_owned(result, join(folder, names.data[i]));
            }
        }
        strlist_free(&names);
        regex_free(matcher);
    }
}

static void with_all_subfolders(const StringList *folders, StringList *result)
{
    StringList pending;
    strlist_init(&pending);
    for (int i = 0; i < folders->length; i++)
    {
        strlist_add(&pending, folders->data[i]);
    }
    int next = 0;
    while (next < pending.length)
    {
        const char *folder = pending.data[next++];
        strlist_add(result, folder);
        StringList names;
        strlist_init(&names);
        names_in(folder, true, &names);
        for (int i = 0; i < names.length; i++)
        {
            if (names.data[i][0] != '.')
            {
                strlist_add_owned(&pending, join(folder, names.data[i]));
            }
        }
        strlist_free(&names);
    }
    strlist_free(&pending);
}

void wildcards_expand(const char *pattern, StringList *files)
{
    size_t root = root_length(pattern);
    StringList folders;
    strlist_init(&folders);
    strlist_add_owned(&folders, mem_strndup(pattern, root));
    StringList segments;
    strlist_init(&segments);
    const char *p = pattern + root;
    while (*p != '\0')
    {
        while (*p != '\0' && is_separator(*p))
        {
            p++;
        }
        const char *end = p;
        while (*end != '\0' && !is_separator(*end))
        {
            end++;
        }
        if (end > p)
        {
            strlist_add_owned(&segments, mem_strndup(p, (size_t)(end - p)));
        }
        p = end;
    }
    StringList found;
    strlist_init(&found);
    for (int i = 0; i < segments.length; i++)
    {
        bool is_last = i == segments.length - 1;
        const char *segment = segments.data[i];
        StringList next;
        strlist_init(&next);
        if (strcmp(segment, "**") == 0)
        {
            with_all_subfolders(&folders, &next);
            strlist_free(&folders);
            folders = next;
            if (is_last)
            {
                /* "**" as the last segment means every file below the folder. */
                strlist_clear(&found);
                entries_in(&folders, "*", false, &found);
            }
            continue;
        }
        if (is_last)
        {
            strlist_clear(&found);
            entries_in(&folders, segment, false, &found);
            strlist_free(&next);
        }
        else
        {
            entries_in(&folders, segment, true, &next);
            strlist_free(&folders);
            folders = next;
        }
    }
    sort_names(&found);
    for (int i = 0; i < found.length; i++)
    {
        strlist_add(files, found.data[i]);
    }
    strlist_free(&found);
    strlist_free(&segments);
    strlist_free(&folders);
}
