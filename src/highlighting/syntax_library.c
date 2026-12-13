#include "syntax_library.h"

#include <stdlib.h>
#include <string.h>

#include "builtin_syntaxes.h"
#include "foundation/memory.h"
#include "foundation/pointer_list.h"
#include "foundation/string_builder.h"
#include "foundation/string_map.h"
#include "foundation/utf8.h"
#include "nanorc_line.h"
#include "platform/file_system.h"
#include "posix_regex.h"

struct SyntaxLibrary
{
    PointerList definitions;     /* SyntaxDefinition*, owned */
    StringMap *by_name;
    PointerList pending_extensions; /* StringList* (words of extendsyntax lines), owned */
};

static const char *nano_folders[] =
{
    "/usr/share/nano",
    "/usr/share/nano/extra",
    "/usr/local/share/nano",
    "/usr/local/share/nano/extra",
};

static void add_patterns(PointerList *patterns, const StringList *words, int first)
{
    for (int i = first; i < words->length; i++)
    {
        Regex *pattern = posix_regex_compile(words->data[i], 0);
        if (pattern != NULL)
        {
            ptrlist_add(patterns, pattern);
        }
    }
}

static void add_rule(SyntaxDefinition *definition, const StringList *words, int first)
{
    if (words->length - first < 3)
    {
        return;
    }
    const char *keyword = words->data[first];
    if (strcmp(keyword, "color") != 0 && strcmp(keyword, "icolor") != 0)
    {
        return;
    }
    SyntaxColor color = syntax_color_parse(words->data[first + 1]);
    int ignore_case = strcmp(keyword, "icolor") == 0;
    int pattern_start = first + 2;
    int is_multi_line = words->length - pattern_start >= 2 &&
                        strncmp(words->data[pattern_start], "start=", 6) == 0 &&
                        strncmp(words->data[pattern_start + 1], "end=", 4) == 0;
    if (is_multi_line)
    {
        syntax_definition_add_rule(definition, syntax_rule_definition_multi(color, ignore_case,
                                   words->data[pattern_start] + 6, words->data[pattern_start + 1] + 4));
        return;
    }
    for (int i = pattern_start; i < words->length; i++)
    {
        syntax_definition_add_rule(definition, syntax_rule_definition_single(color, ignore_case, words->data[i]));
    }
}

static SyntaxDefinition *start_definition(SyntaxLibrary *library, const StringList *words, const char *source)
{
    if (words->length < 2 || strcmp(words->data[1], "none") == 0 || strmap_contains(library->by_name, words->data[1]))
    {
        return NULL; /* an earlier definition of the same name wins */
    }
    SyntaxDefinition *definition = syntax_definition_new(words->data[1], source);
    add_patterns(&definition->file_patterns, words, 2);
    strmap_set(library->by_name, definition->name, definition);
    ptrlist_add(&library->definitions, definition);
    return definition;
}

/* Reads one line of a nanorc file; `current` is the definition being read. */
static void read_line(SyntaxLibrary *library, const char *line, const char *source, SyntaxDefinition **current)
{
    while (*line == ' ' || *line == '\t' || *line == '\r' || *line == '\f' || *line == '\v')
    {
        line++;
    }
    size_t length = strlen(line);
    while (length > 0 && (line[length - 1] == ' ' || line[length - 1] == '\t' || line[length - 1] == '\r'))
    {
        length--;
    }
    if (length == 0 || line[0] == '#')
    {
        return;
    }
    char *trimmed = mem_strndup(line, length);
    StringList words;
    strlist_init(&words);
    nanorc_line_split(trimmed, &words);
    free(trimmed);
    if (words.length == 0)
    {
        strlist_free(&words);
        return;
    }
    const char *keyword = words.data[0];
    if (strcmp(keyword, "syntax") == 0)
    {
        *current = start_definition(library, &words, source);
    }
    else if (strcmp(keyword, "extendsyntax") == 0)
    {
        *current = NULL;
        StringList *extension = mem_alloc(sizeof(StringList));
        *extension = words;
        ptrlist_add(&library->pending_extensions, extension);
        return;
    }
    else if (strcmp(keyword, "header") == 0 && *current != NULL)
    {
        add_patterns(&(*current)->header_patterns, &words, 1);
    }
    else if ((strcmp(keyword, "color") == 0 || strcmp(keyword, "icolor") == 0) && *current != NULL)
    {
        add_rule(*current, &words, 0);
    }
    else if (strcmp(keyword, "routine") == 0 && *current != NULL)
    {
        add_patterns(&(*current)->routine_patterns, &words, 1);
    }
    strlist_free(&words);
}

/* Reads a whole nanorc text (lines separated by \n, \r\n or \r). */
static void read_text(SyntaxLibrary *library, const char *text, size_t length, const char *source)
{
    SyntaxDefinition *current = NULL;
    size_t start = 0;
    for (size_t i = 0; i <= length; i++)
    {
        if (i == length || text[i] == '\n' || text[i] == '\r')
        {
            if (i == length && start == length)
            {
                break;
            }
            char *line = mem_strndup(text + start, i - start);
            read_line(library, line, source, &current);
            free(line);
            if (i < length && text[i] == '\r' && i + 1 < length && text[i + 1] == '\n')
            {
                i++;
            }
            start = i + 1;
        }
    }
}

static int ends_with(const char *text, const char *suffix)
{
    size_t text_length = strlen(text);
    size_t suffix_length = strlen(suffix);
    return text_length >= suffix_length && strcmp(text + text_length - suffix_length, suffix) == 0;
}

static void read_folder(SyntaxLibrary *library, const char *folder)
{
    if (!fs_directory_exists(folder))
    {
        return;
    }
    StringList names;
    strlist_init(&names);
    fs_list_directory(folder, 0, &names);
    strlist_sort(&names, strlist_compare_ordinal);
    for (int i = 0; i < names.length; i++)
    {
        if (!ends_with(names.data[i], ".nanorc"))
        {
            continue;
        }
        char *path = fs_join(folder, names.data[i]);
        size_t length;
        char *text = fs_read_all(path, &length);
        if (text != NULL)
        {
            read_text(library, text, length, path); /* unreadable files are skipped */
            free(text);
        }
        free(path);
    }
    strlist_free(&names);
}

static void extend_definition(SyntaxLibrary *library, const StringList *words)
{
    if (words->length < 3)
    {
        return;
    }
    SyntaxDefinition *definition = syntax_library_find(library, words->data[1]);
    if (definition == NULL)
    {
        return;
    }
    if (strcmp(words->data[2], "routine") == 0)
    {
        add_patterns(&definition->extra_routine_patterns, words, 3);
    }
    else
    {
        add_rule(definition, words, 2);
    }
}

static void user_folders(StringList *folders)
{
#ifdef _WIN32
    char *executable_folder = fs_executable_directory();
    strlist_add_owned(folders, fs_join(executable_folder, "syntax"));
    free(executable_folder);
    const char *app_data = getenv("APPDATA");
    if (app_data != NULL && app_data[0] != '\0')
    {
        char *blite = fs_join(app_data, "blite");
        strlist_add_owned(folders, fs_join(blite, "syntax"));
        free(blite);
    }
#else
    const char *config = getenv("XDG_CONFIG_HOME");
    char *config_folder;
    if (config == NULL || config[0] == '\0')
    {
        const char *home = getenv("HOME");
        config_folder = fs_join(home != NULL ? home : ".", ".config");
    }
    else
    {
        config_folder = mem_strdup(config);
    }
    char *blite = fs_join(config_folder, "blite");
    strlist_add_owned(folders, fs_join(blite, "syntax"));
    free(blite);
    free(config_folder);
#endif
}

/* Where the nano syntax files shipped with blite may be: "nano-syntax" next to the executable, or ../share/blite. */
static void bundled_folders(StringList *folders)
{
    char *base = fs_executable_directory();
    strlist_add_owned(folders, fs_join(base, "nano-syntax"));
    char *parent = fs_join(base, "..");
    char *share = fs_join(parent, "share");
    char *blite = fs_join(share, "blite");
    char *bundled = fs_join(blite, "nano-syntax");
    strlist_add_owned(folders, fs_full_path(bundled));
    free(bundled);
    free(blite);
    free(share);
    free(parent);
    free(base);
}

SyntaxLibrary *syntax_library_load(void)
{
    SyntaxLibrary *library = mem_zalloc(sizeof(SyntaxLibrary));
    ptrlist_init(&library->definitions);
    ptrlist_init(&library->pending_extensions);
    library->by_name = strmap_new();
    StringList folders;
    strlist_init(&folders);
    user_folders(&folders);
    for (int i = 0; i < folders.length; i++)
    {
        read_folder(library, folders.data[i]);
    }
    strlist_clear(&folders);
    SyntaxDefinition *current = NULL;
    for (int i = 0; i < builtin_syntax_line_count; i++)
    {
        read_line(library, builtin_syntax_lines[i], "built-in", &current);
    }
#ifndef _WIN32
    for (size_t i = 0; i < sizeof(nano_folders) / sizeof(nano_folders[0]); i++)
    {
        read_folder(library, nano_folders[i]);
    }
#else
    (void)nano_folders;
#endif
    bundled_folders(&folders);
    for (int i = 0; i < folders.length; i++)
    {
        read_folder(library, folders.data[i]);
        char *extra = fs_join(folders.data[i], "extra");
        read_folder(library, extra);
        free(extra);
    }
    strlist_free(&folders);
    for (int i = 0; i < library->pending_extensions.length; i++)
    {
        extend_definition(library, library->pending_extensions.data[i]);
    }
    return library;
}

static void free_definition(void *definition)
{
    syntax_definition_free(definition);
}

static void free_words(void *words)
{
    strlist_free(words);
    free(words);
}

void syntax_library_free(SyntaxLibrary *library)
{
    if (library == NULL)
    {
        return;
    }
    ptrlist_clear_with(&library->definitions, free_definition);
    ptrlist_free(&library->definitions);
    ptrlist_clear_with(&library->pending_extensions, free_words);
    ptrlist_free(&library->pending_extensions);
    strmap_free(library->by_name);
    free(library);
}

void syntax_library_forget_compiled_rules(SyntaxLibrary *library)
{
    for (int i = 0; i < library->definitions.length; i++)
    {
        syntax_definition_forget_compiled_rules(library->definitions.data[i]);
    }
}

SyntaxDefinition *syntax_library_find(const SyntaxLibrary *library, const char *name)
{
    return strmap_get(library->by_name, name);
}

void syntax_library_names(const SyntaxLibrary *library, StringList *names)
{
    for (int i = 0; i < library->definitions.length; i++)
    {
        SyntaxDefinition *definition = library->definitions.data[i];
        strlist_add(names, definition->name);
    }
}

static int matches(const Regex *pattern, const char *text)
{
    int length;
    int *code_points = utf8_code_points(text, &length);
    RegexMatch match;
    regex_match_init(&match, pattern);
    int found = regex_match(pattern, code_points, length, 0, &match);
    regex_match_free(&match);
    free(code_points);
    return found;
}

SyntaxDefinition *syntax_library_detect(const SyntaxLibrary *library, const char *file_name, const int *first_line, int length)
{
    char *full_path = fs_full_path(file_name);
    for (char *p = full_path; *p != '\0'; p++)
    {
        if (*p == '\\')
        {
            *p = '/';
        }
    }
    char *full_for_name = fs_full_path(file_name);
    const char *base_name = fs_file_name(full_for_name);
    SyntaxDefinition *found = NULL;
    for (int i = 0; i < library->definitions.length && found == NULL; i++)
    {
        SyntaxDefinition *definition = library->definitions.data[i];
        if (strcmp(definition->name, "default") == 0)
        {
            continue;
        }
        for (int j = 0; j < definition->file_patterns.length; j++)
        {
            if (matches(definition->file_patterns.data[j], full_path) || matches(definition->file_patterns.data[j], base_name))
            {
                found = definition;
                break;
            }
        }
    }
    free(full_path);
    free(full_for_name);
    if (found != NULL)
    {
        return found;
    }
    if (length > 0)
    {
        char *header = utf8_from_code_points(first_line, length);
        for (int i = 0; i < library->definitions.length && found == NULL; i++)
        {
            SyntaxDefinition *definition = library->definitions.data[i];
            for (int j = 0; j < definition->header_patterns.length; j++)
            {
                if (matches(definition->header_patterns.data[j], header))
                {
                    found = definition;
                    break;
                }
            }
        }
        free(header);
        if (found != NULL)
        {
            return found;
        }
    }
    return syntax_library_find(library, "default");
}

static int check_pattern(const SyntaxDefinition *definition, const char *pattern, int ignore_case, FILE *output)
{
    Regex *regex = posix_regex_compile(pattern, ignore_case);
    if (regex == NULL)
    {
        fprintf(output, "%s: syntax %s: cannot use \"%s\"\n", definition->source, definition->name, pattern);
        return 1;
    }
    regex_free(regex);
    return 0;
}

int syntax_library_check(const SyntaxLibrary *library, FILE *output)
{
    int total = 0;
    int unusable = 0;
    for (int i = 0; i < library->definitions.length; i++)
    {
        SyntaxDefinition *definition = library->definitions.data[i];
        for (int j = 0; j < definition->rule_definitions.length; j++)
        {
            SyntaxRuleDefinition *rule = definition->rule_definitions.data[j];
            if (syntax_rule_definition_is_multi_line(rule))
            {
                total += 2;
                unusable += check_pattern(definition, rule->start_pattern, rule->ignore_case, output);
                unusable += check_pattern(definition, rule->end_pattern, rule->ignore_case, output);
            }
            else
            {
                total++;
                unusable += check_pattern(definition, rule->pattern, rule->ignore_case, output);
            }
        }
    }
    fprintf(output, "%d syntaxes, %d patterns, %d unusable\n", library->definitions.length, total, unusable);
    return unusable == 0 ? 0 : 1;
}
