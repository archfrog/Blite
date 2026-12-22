#include "syntax_library.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "builtin_syntaxes.h"
#include "configuration/user_folder.h"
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
    char *folder;                /* the folder given to syntax_library_load; owned, NULL for none */
    int folder_file_count;
    int folder_start;            /* the definitions from the folder: from this index... */
    int folder_end;              /* ...up to, but not including, this one */
    StringList replaced;         /* the embedded syntaxes that the folder's replace */
};

/* nano's own files use one level of folders. */
#define MAX_FOLDER_DEPTH 3

static void add_patterns(PointerList *patterns, const StringList *words, int first)
{
    for (int i = first; i < words->length; i++)
    {
        Regex *pattern = posix_regex_compile(words->data[i], false);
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
    bool ignore_case = strcmp(keyword, "icolor") == 0;
    int pattern_start = first + 2;
    bool is_multi_line = words->length - pattern_start >= 2 &&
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

static bool is_from_folder(const SyntaxLibrary *self, const char *name)
{
    for (int i = self->folder_start; i < self->folder_end; i++)
    {
        if (strcmp(((const SyntaxDefinition *)self->definitions.data[i])->name, name) == 0)
        {
            return true;
        }
    }
    return false;
}

static SyntaxDefinition *start_definition(SyntaxLibrary *self, const StringList *words, const char *source)
{
    if (words->length < 2 || strcmp(words->data[1], "none") == 0)
    {
        return NULL;
    }
    if (strmap_contains(self->by_name, words->data[1]))
    {
        /*
         * An earlier definition of the same name wins. The folder's range is empty until it has been read, so this is an embedded
         * one; two of those can have the same name, as Blite's own come before nano's.
         */
        if (is_from_folder(self, words->data[1]) && strlist_index_of(&self->replaced, words->data[1]) < 0)
        {
            strlist_add(&self->replaced, words->data[1]);
        }
        return NULL;
    }
    SyntaxDefinition *definition = syntax_definition_new(words->data[1], source);
    add_patterns(&definition->file_patterns, words, 2);
    strmap_set(self->by_name, definition->name, definition);
    ptrlist_add(&self->definitions, definition);
    return definition;
}

/* Reads one line of a nanorc file; `current` is the definition being read. */
static void read_line(SyntaxLibrary *self, const char *line, const char *source, SyntaxDefinition **current)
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
        *current = start_definition(self, &words, source);
    }
    else if (strcmp(keyword, "extendsyntax") == 0)
    {
        *current = NULL;
        StringList *extension = mem_alloc(sizeof(StringList));
        *extension = words;
        ptrlist_add(&self->pending_extensions, extension);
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
static void read_text(SyntaxLibrary *self, const char *text, size_t length, const char *source)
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
            read_line(self, line, source, &current);
            free(line);
            if (i < length && text[i] == '\r' && i + 1 < length && text[i + 1] == '\n')
            {
                i++;
            }
            start = i + 1;
        }
    }
}

static bool ends_with(const char *text, const char *suffix)
{
    size_t text_length = strlen(text);
    size_t suffix_length = strlen(suffix);
    return text_length >= suffix_length && strcmp(text + text_length - suffix_length, suffix) == 0;
}

/* The order in which the files of a folder are read. It matters, as the first syntax that fits a file is used. */
typedef enum ReadingOrder
{
    BY_NAME,
    BY_NAME_REVERSED, /* for folders meant for nano, where the last syntax that fits is used */
} ReadingOrder;

/* The names in a folder: its files, or the folders in it. */
static void list_names(const char *folder, bool folders, ReadingOrder order, StringList *names)
{
    StringList sorted;
    strlist_init(&sorted);
    fs_list_directory(folder, folders, &sorted); /* An unreadable folder contributes nothing. */
    strlist_sort(&sorted, strlist_compare_ordinal);
    for (int i = 0; i < sorted.length; i++)
    {
        strlist_add(names, sorted.data[order == BY_NAME ? i : sorted.length - 1 - i]);
    }
    strlist_free(&sorted);
}

/* Reads the syntax files of a folder (not those below it); returns their number. */
static int read_folder(SyntaxLibrary *self, const char *folder, ReadingOrder order)
{
    int count = 0;
    StringList names;
    strlist_init(&names);
    list_names(folder, false, order, &names);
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
            read_text(self, text, length, path); /* Unreadable files are skipped. */
            free(text);
            count++;
        }
        free(path);
    }
    strlist_free(&names);
    return count;
}

/*
 * Reads a folder and then those below it, down to `depth` levels, so that a link to a folder above or a wrong folder (such as "/")
 * cannot keep Blite busy; returns the number of files.
 */
static int read_tree(SyntaxLibrary *self, const char *folder, int depth)
{
    int count = read_folder(self, folder, BY_NAME_REVERSED);
    if (depth <= 0)
    {
        return count;
    }
    StringList names;
    strlist_init(&names);
    list_names(folder, true, BY_NAME_REVERSED, &names);
    for (int i = 0; i < names.length; i++)
    {
        if (names.data[i][0] != '.')
        {
            char *path = fs_join(folder, names.data[i]);
            count += read_tree(self, path, depth - 1);
            free(path);
        }
    }
    strlist_free(&names);
    return count;
}

static void extend_definition(SyntaxLibrary *self, const StringList *words)
{
    if (words->length < 3)
    {
        return;
    }
    SyntaxDefinition *definition = syntax_library_find(self, words->data[1]);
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

/*
 * The user's own syntax folders, the first one winning: "syntax" in the user's Blite folder (see user_folder.h), and on
 * Windows also a "syntax" folder next to blite.exe and %APPDATA%\\blite\\syntax, where Blite 1.6 looked.
 */
static void user_folders(StringList *folders)
{
    char *user_folder = user_folder_path();
    if (user_folder != NULL)
    {
        strlist_add_owned(folders, fs_join(user_folder, "syntax"));
        free(user_folder);
    }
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
#endif
}

static void read_builtin_file(SyntaxLibrary *self, const BuiltinSyntaxFile *file)
{
    char *text = mem_alloc(file->size);
    size_t length = 0;
    for (size_t i = 0; i < file->size; i++)
    {
        if (file->text[i] != '\0')
        {
            text[length++] = file->text[i];
        }
    }
    read_text(self, text, length, file->source);
    free(text);
}

SyntaxLibrary *syntax_library_load(const char *folder)
{
    SyntaxLibrary *self = mem_zalloc(sizeof(SyntaxLibrary));
    ptrlist_init(&self->definitions);
    ptrlist_init(&self->pending_extensions);
    self->by_name = strmap_new();
    strlist_init(&self->replaced);
    StringList folders;
    strlist_init(&folders);
    user_folders(&folders);
    for (int i = 0; i < folders.length; i++)
    {
        read_folder(self, folders.data[i], BY_NAME);
    }
    if (folder != NULL)
    {
        self->folder = mem_strdup(folder);
        int start = self->definitions.length;
        self->folder_file_count = read_tree(self, folder, MAX_FOLDER_DEPTH);
        self->folder_start = start;
        self->folder_end = self->definitions.length;
    }
    for (int i = 0; i < builtin_syntax_file_count; i++)
    {
        read_builtin_file(self, &builtin_syntax_files[i]);
    }
    strlist_free(&folders);
    for (int i = 0; i < self->pending_extensions.length; i++)
    {
        extend_definition(self, self->pending_extensions.data[i]);
    }
    return self;
}

int syntax_library_folder_file_count(const SyntaxLibrary *self)
{
    return self->folder_file_count;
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

void syntax_library_free(SyntaxLibrary *self)
{
    if (self == NULL)
    {
        return;
    }
    ptrlist_clear_with(&self->definitions, free_definition);
    ptrlist_free(&self->definitions);
    ptrlist_clear_with(&self->pending_extensions, free_words);
    ptrlist_free(&self->pending_extensions);
    strmap_free(self->by_name);
    strlist_free(&self->replaced);
    free(self->folder);
    free(self);
}

void syntax_library_forget_compiled_rules(SyntaxLibrary *self)
{
    for (int i = 0; i < self->definitions.length; i++)
    {
        syntax_definition_forget_compiled_rules(self->definitions.data[i]);
    }
}

SyntaxDefinition *syntax_library_find(const SyntaxLibrary *self, const char *name)
{
    return strmap_get(self->by_name, name);
}

void syntax_library_names(const SyntaxLibrary *self, StringList *names)
{
    for (int i = 0; i < self->definitions.length; i++)
    {
        SyntaxDefinition *definition = self->definitions.data[i];
        strlist_add(names, definition->name);
    }
}

static bool matches(const Regex *pattern, const char *text)
{
    int length;
    rune *code_points = utf8_code_points(text, &length);
    RegexMatch match;
    regex_match_init(&match, pattern);
    bool found = regex_match(pattern, code_points, length, 0, &match);
    regex_match_free(&match);
    free(code_points);
    return found;
}

SyntaxDefinition *syntax_library_detect(const SyntaxLibrary *self, const char *file_name, const rune *first_line, int length)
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
    for (int i = 0; i < self->definitions.length && found == NULL; i++)
    {
        SyntaxDefinition *definition = self->definitions.data[i];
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
        for (int i = 0; i < self->definitions.length && found == NULL; i++)
        {
            SyntaxDefinition *definition = self->definitions.data[i];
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
    return syntax_library_find(self, "default");
}

static bool check_pattern(const SyntaxDefinition *definition, const char *pattern, bool ignore_case, FILE *output)
{
    Regex *regex = posix_regex_compile(pattern, ignore_case);
    if (regex == NULL)
    {
        fprintf(output, "%s: syntax %s: cannot use \"%s\"\n", definition->source, definition->name, pattern);
        return true;
    }
    regex_free(regex);
    return false;
}

/* One line about the folder, as its syntaxes often replace embedded ones, which leaves the number of syntaxes as it was. */
static void report_folder(const SyntaxLibrary *self, FILE *output)
{
    enum { MAX_NAMES = 8 };
    if (self->folder_file_count == 0)
    {
        fprintf(output, "%s: no .nanorc files\n", self->folder);
        return;
    }
    int count = self->folder_end - self->folder_start;
    fprintf(output, "%s: %d file%s, %d syntax%s", self->folder, self->folder_file_count, self->folder_file_count == 1 ? "" : "s",
            count, count == 1 ? "" : "es");
    if (self->replaced.length > MAX_NAMES)
    {
        fprintf(output, " (replaces %d built-in ones)", self->replaced.length);
    }
    else if (self->replaced.length > 0)
    {
        fprintf(output, " (replaces: ");
        for (int i = 0; i < self->replaced.length; i++)
        {
            fprintf(output, "%s%s", i > 0 ? ", " : "", self->replaced.data[i]);
        }
        fprintf(output, ")");
    }
    fprintf(output, "\n");
}

int syntax_library_check(const SyntaxLibrary *self, FILE *output)
{
    int total = 0;
    int unusable = 0;
    for (int i = 0; i < self->definitions.length; i++)
    {
        SyntaxDefinition *definition = self->definitions.data[i];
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
    if (self->folder != NULL)
    {
        report_folder(self, output);
    }
    fprintf(output, "%d syntaxes, %d patterns, %d unusable\n", self->definitions.length, total, unusable);
    return unusable == 0 ? 0 : 1;
}
