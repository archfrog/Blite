#include "routine_finder.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "characters/display_width.h"
#include "characters/unicode.h"
#include "foundation/int_list.h"
#include "foundation/memory.h"
#include "foundation/rune_list.h"
#include "foundation/utf8.h"
#include "highlighting/posix_regex.h"
#include "routine_signature.h"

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

static void add_general_pattern(RoutineFinder *self, const char *pattern)
{
    Regex *regex = posix_regex_compile(pattern, false);
    if (regex != NULL)
    {
        ptrlist_add(&self->general_patterns, regex);
    }
}

RoutineFinder *routine_finder_new(SyntaxHighlighter *highlighter)
{
    RoutineFinder *self = mem_zalloc(sizeof(RoutineFinder));
    self->highlighter = highlighter;
    ptrlist_init(&self->general_patterns);
    add_general_pattern(self, routine_keyword_pattern);
    add_general_pattern(self, routine_c_style_pattern);
    add_general_pattern(self, routine_qualified_pattern);
    return self;
}

static void free_regex(void *regex)
{
    regex_free(regex);
}

void routine_finder_free(RoutineFinder *self)
{
    if (self == NULL)
    {
        return;
    }
    ptrlist_clear_with(&self->general_patterns, free_regex);
    ptrlist_free(&self->general_patterns);
    free(self);
}

static bool starts_with_comment(const RuneList *text)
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
        bool same = true;
        for (int k = 0; k < length; k++)
        {
            if (text->data[start + k] != prefix[k])
            {
                same = false;
            }
        }
        if (same)
        {
            return true;
        }
    }
    return false;
}

static bool is_blank(rune character)
{
    return character == ' ' || character == '\t' || character == 0xA0 || character == 0x3000;
}

/* Where a character of the line is in its declaration, whose tabs are expanded: [index] for the character at index. */
static int position_in(const IntList *positions, int index, int length)
{
    return index < positions->length ? positions->data[index] : length;
}

/*
 * The declaration: the line without indentation, tabs expanded, a trailing "{" removed, and laid out with the name first where it
 * can be (routine_signature.h); with its colors, and where the name is in it. The name is [name_start, name_end) in the line.
 */
static void declaration(RoutineFinder *self, Document *document, int line, int name_start, int name_end,
                        RoutineSignatureStyle style, Routine *routine)
{
    const RuneList *text = document_line(document, line);
    unsigned char *line_colors = syntax_highlighter_colors_of_line(self->highlighter, document, line);
    RuneList characters;
    IntList colors;
    IntList positions;
    runelist_init(&characters);
    intlist_init(&colors);
    intlist_init(&positions);
    int column = 0;
    for (int i = 0; i < text->length; i++)
    {
        intlist_add(&positions, characters.length);
        int color = line_colors != NULL ? line_colors[i] : 0;
        if (text->data[i] == '\t')
        {
            int width = display_width_at('\t', column, document_tab_width(document));
            runelist_add_repeat(&characters, ' ', width);
            intlist_add_repeat(&colors, color, width);
            column += width;
        }
        else
        {
            runelist_add(&characters, text->data[i]);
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
    int length = end - start;
    unsigned char *line_part_colors = mem_alloc((size_t)(length > 0 ? length : 1));
    for (int i = start; i < end; i++)
    {
        line_part_colors[i - start] = (unsigned char)colors.data[i];
    }
    RoutineDeclaration found;
    found.text = characters.data + start;
    found.colors = line_part_colors;
    found.length = length;
    found.name_start = position_in(&positions, name_start, characters.length) - start;
    found.name_end = position_in(&positions, name_end, characters.length) - start;
    found.name_start = found.name_start < 0 ? 0 : (found.name_start > length ? length : found.name_start);
    found.name_end = found.name_end < found.name_start ? found.name_start : (found.name_end > length ? length : found.name_end);
    RoutineSignature signature;
    routine_signature_init(&signature);
    free(routine->name);
    if (routine_signature_arrange(&signature, &found, style))
    {
        routine->declaration = utf8_from_code_points(signature.text.data, signature.text.length);
        routine->color_count = signature.colors.length;
        routine->declaration_colors = mem_alloc((size_t)(routine->color_count > 0 ? routine->color_count : 1));
        for (int i = 0; i < signature.colors.length; i++)
        {
            routine->declaration_colors[i] = (unsigned char)signature.colors.data[i];
        }
        routine->name_start = signature.name_start;
        routine->name_length = signature.name_length;
        routine->name = utf8_from_code_points(signature.text.data + signature.name_start, signature.name_length);
        routine->tags_start = signature.tags_start;
        free(line_part_colors);
    }
    else
    {
        routine->declaration = utf8_from_code_points(found.text, length);
        routine->color_count = length;
        routine->declaration_colors = line_part_colors;
        routine->name_start = found.name_start;
        routine->name_length = found.name_end - found.name_start;
        routine->name = utf8_from_code_points(found.text + found.name_start, routine->name_length);
        routine->tags_start = -1;
    }
    routine_signature_free(&signature);
    runelist_free(&characters);
    intlist_free(&colors);
    intlist_free(&positions);
}

static Routine *match_line(RoutineFinder *self, Document *document, int line, const PointerList *patterns,
                           RoutineSignatureStyle style)
{
    const RuneList *text = document_line(document, line);
    for (int i = 0; i < patterns->length; i++)
    {
        Regex *pattern = patterns->data[i];
        int name_group = regex_group_number(pattern, "name");
        RegexMatch match;
        regex_match_init(&match, pattern);
        bool found = regex_match(pattern, text->data, text->length, 0, &match);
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
        declaration(self, document, line, name_start, name_end, style, routine);
        return routine;
    }
    return NULL;
}

void routine_finder_find(RoutineFinder *self, Document *document, PointerList *routines)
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
    const PointerList *main = syntax != NULL && syntax->routine_patterns.length > 0 ? &syntax->routine_patterns : &self->general_patterns;
    for (int i = 0; i < main->length; i++)
    {
        ptrlist_add(&patterns, main->data[i]);
    }
    bool is_go = syntax != NULL && strcmp(syntax->name, "go") == 0;
    RoutineSignatureStyle style = is_go ? ROUTINE_SIGNATURE_GO : ROUTINE_SIGNATURE_C_LIKE;
    for (int line = 0; line < document_line_count(document); line++)
    {
        if (starts_with_comment(document_line(document, line)) ||
            syntax_highlighter_starts_inside_construct(self->highlighter, document, line))
        {
            continue;
        }
        Routine *routine = match_line(self, document, line, &patterns, style);
        if (routine != NULL)
        {
            ptrlist_add(routines, routine);
        }
    }
    ptrlist_free(&patterns);
}
