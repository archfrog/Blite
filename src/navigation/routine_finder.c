#include "routine_finder.h"

#include <stdlib.h>
#include <string.h>

#include "characters/display_width.h"
#include "characters/unicode.h"
#include "foundation/int_list.h"
#include "foundation/memory.h"
#include "foundation/utf8.h"
#include "highlighting/posix_regex.h"

#define MAX_DECLARATION_LENGTH 200

const char *const routine_keyword_pattern =
    "(?i)^[[:blank:]]*\\(?(?:(?:export|public|private|protected|static|async|pub|local|override|final|abstract|inline|default)[[:blank:]]+)*"
    "(?:def|function|func|fn|sub|proc|procedure|method|macro|defun|defmacro|class|struct|trait|impl|interface|module|enum)"
    "[[:blank:]]+(?P<name>[[:word:]$.:!?-]+)";

const char *const routine_c_style_pattern =
    "^[[:blank:]]*(?!(?:return|else|new|throw|await|yield|case|goto|delete|using|typedef|if|while|for|foreach|switch|catch|lock|do|sizeof|typeof|nameof|var|let|const|static_assert|co_return|co_await)\\b)"
    "(?:[[:word:]$.:<>,*&?~]+(?:\\[\\])?[[:blank:]]+)+[*&]*"
    "(?!(?:if|while|for|foreach|switch|catch|return|sizeof|typeof|nameof|new|lock|using|fixed|checked|unchecked|default|when|defined)\\b)"
    "(?P<name>(?:[[:word:]]+::)*~?[[:word:]$]+)[[:blank:]]*(?:<[^>()]*>)?[[:blank:]]*\\((?!.*;[[:blank:]]*$)";

const char *const routine_qualified_pattern =
    "^(?P<name>[[:word:]]+::~?[[:word:]]+)[[:blank:]]*\\((?!.*;[[:blank:]]*$)";

static const char *comment_starts[] = { "//", "/*", "*", "--", ";;" };

struct RoutineFinder
{
    SyntaxHighlighter *highlighter;
    PointerList general_patterns; /* Regex*, owned */
};

static void add_general_pattern(RoutineFinder *finder, const char *pattern)
{
    Regex *regex = posix_regex_compile(pattern, 0);
    if (regex != NULL)
    {
        ptrlist_add(&finder->general_patterns, regex);
    }
}

RoutineFinder *routine_finder_new(SyntaxHighlighter *highlighter)
{
    RoutineFinder *finder = mem_zalloc(sizeof(RoutineFinder));
    finder->highlighter = highlighter;
    ptrlist_init(&finder->general_patterns);
    add_general_pattern(finder, routine_keyword_pattern);
    add_general_pattern(finder, routine_c_style_pattern);
    add_general_pattern(finder, routine_qualified_pattern);
    return finder;
}

static void free_regex(void *regex)
{
    regex_free(regex);
}

void routine_finder_free(RoutineFinder *finder)
{
    if (finder == NULL)
    {
        return;
    }
    ptrlist_clear_with(&finder->general_patterns, free_regex);
    ptrlist_free(&finder->general_patterns);
    free(finder);
}

static int starts_with_comment(const IntList *text)
{
    int start = 0;
    while (start < text->length && unicode_is_white_space(text->data[start]))
    {
        start++;
    }
    for (size_t i = 0; i < sizeof(comment_starts) / sizeof(comment_starts[0]); i++)
    {
        const char *prefix = comment_starts[i];
        int length = (int)strlen(prefix);
        if (text->length - start < length)
        {
            continue;
        }
        int same = 1;
        for (int k = 0; k < length; k++)
        {
            if (text->data[start + k] != prefix[k])
            {
                same = 0;
            }
        }
        if (same)
        {
            return 1;
        }
    }
    return 0;
}

static int is_blank(int character)
{
    return character == ' ' || character == '\t' || character == 0xA0 || character == 0x3000;
}

/* The declaration: the line without indentation, tabs expanded, a trailing "{" removed; with its colors. */
static void declaration(RoutineFinder *finder, Document *document, int line, Routine *routine)
{
    const IntList *text = document_line(document, line);
    unsigned char *line_colors = syntax_highlighter_colors_of_line(finder->highlighter, document, line);
    IntList characters;
    IntList colors;
    intlist_init(&characters);
    intlist_init(&colors);
    int column = 0;
    for (int i = 0; i < text->length; i++)
    {
        int color = line_colors != NULL ? line_colors[i] : 0;
        if (text->data[i] == '\t')
        {
            int width = display_width_at('\t', column, document_tab_width(document));
            intlist_add_repeat(&characters, ' ', width);
            intlist_add_repeat(&colors, color, width);
            column += width;
        }
        else
        {
            intlist_add(&characters, text->data[i]);
            intlist_add(&colors, color);
            column += display_width_of(text->data[i]);
        }
    }
    free(line_colors);
    int start = 0;
    int end = characters.length;
    while (start < end && is_blank(characters.data[start]))
    {
        start++;
    }
    while (end > start && is_blank(characters.data[end - 1]))
    {
        end--;
    }
    if (end > start && characters.data[end - 1] == '{')
    {
        end--;
        while (end > start && is_blank(characters.data[end - 1]))
        {
            end--;
        }
    }
    if (end - start > MAX_DECLARATION_LENGTH)
    {
        end = start + MAX_DECLARATION_LENGTH;
    }
    routine->declaration = utf8_from_code_points(characters.data + start, end - start);
    routine->color_count = end - start;
    routine->declaration_colors = mem_alloc((size_t)(routine->color_count > 0 ? routine->color_count : 1));
    for (int i = start; i < end; i++)
    {
        routine->declaration_colors[i - start] = (unsigned char)colors.data[i];
    }
    intlist_free(&characters);
    intlist_free(&colors);
}

static Routine *match_line(RoutineFinder *finder, Document *document, int line, const PointerList *patterns)
{
    const IntList *text = document_line(document, line);
    for (int i = 0; i < patterns->length; i++)
    {
        Regex *pattern = patterns->data[i];
        int name_group = regex_group_number(pattern, "name");
        RegexMatch match;
        regex_match_init(&match, pattern);
        int found = regex_match(pattern, text->data, text->length, 0, &match);
        if (!found || name_group < 0 || !regex_match_found(&match, name_group) ||
            regex_match_end(&match, name_group) == regex_match_start(&match, name_group))
        {
            regex_match_free(&match);
            continue;
        }
        int name_start = regex_match_start(&match, name_group);
        int name_end = regex_match_end(&match, name_group);
        int index = name_start;
        regex_match_free(&match);
        while (name_start < name_end && unicode_is_white_space(text->data[name_start]))
        {
            name_start++;
        }
        while (name_end > name_start && unicode_is_white_space(text->data[name_end - 1]))
        {
            name_end--;
        }
        Routine *routine = mem_zalloc(sizeof(Routine));
        routine->line = line;
        routine->index = index;
        routine->name = utf8_from_code_points(text->data + name_start, name_end - name_start);
        declaration(finder, document, line, routine);
        return routine;
    }
    return NULL;
}

void routine_finder_find(RoutineFinder *finder, Document *document, PointerList *routines)
{
    PointerList patterns;
    ptrlist_init(&patterns);
    SyntaxDefinition *syntax = document_highlight(document)->syntax;
    if (syntax != NULL)
    {
        for (int i = 0; i < syntax->extra_routine_patterns.length; i++)
        {
            ptrlist_add(&patterns, syntax->extra_routine_patterns.data[i]);
        }
    }
    const PointerList *main = syntax != NULL && syntax->routine_patterns.length > 0 ? &syntax->routine_patterns : &finder->general_patterns;
    for (int i = 0; i < main->length; i++)
    {
        ptrlist_add(&patterns, main->data[i]);
    }
    for (int line = 0; line < document_line_count(document); line++)
    {
        if (starts_with_comment(document_line(document, line)) ||
            syntax_highlighter_starts_inside_construct(finder->highlighter, document, line))
        {
            continue;
        }
        Routine *routine = match_line(finder, document, line, &patterns);
        if (routine != NULL)
        {
            ptrlist_add(routines, routine);
        }
    }
    ptrlist_free(&patterns);
}
