#include "syntax_highlighter.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"
#include "foundation/rune.h"
#include "posix_regex.h"
#include "rendering/color_attributes.h"
#include "syntax_rule.h"

#define MAX_MULTI_LINE_RULES 64

struct SyntaxHighlighter
{
    SyntaxLibrary *library;
    Screen *screen;
    SyntaxColorMapper mapper;
    bool enabled;
    bool has_trailing_whitespace_attribute;
    unsigned char trailing_whitespace_attribute; /* valid if has_trailing_whitespace_attribute */
    bool has_background[UCHAR_MAX + 1]; /* for each screen color: true if a syntax color with its own background */
};

/* Where a match (or its "paint" group) is; start < 0 if the paint group did not take part. */
typedef struct PaintSpan
{
    int start;
    int end;
} PaintSpan;

SyntaxHighlighter *syntax_highlighter_new(SyntaxLibrary *library, Screen *screen, SyntaxColorMapper mapper, bool enabled)
{
    SyntaxHighlighter *self = mem_zalloc(sizeof(SyntaxHighlighter));
    self->library = library;
    self->screen = screen;
    self->mapper = mapper;
    self->enabled = enabled;
    return self;
}

void syntax_highlighter_free(SyntaxHighlighter *self)
{
    free(self);
}

SyntaxLibrary *syntax_highlighter_library(SyntaxHighlighter *self)
{
    return self->library;
}

bool syntax_highlighter_enabled(const SyntaxHighlighter *self)
{
    return self->enabled;
}

void syntax_highlighter_set_enabled(SyntaxHighlighter *self, bool enabled)
{
    self->enabled = enabled;
}

void syntax_highlighter_recolor(SyntaxHighlighter *self, SyntaxColorMapper mapper)
{
    self->mapper = mapper;
    self->has_trailing_whitespace_attribute = false;
    memset(self->has_background, 0, sizeof self->has_background);
    syntax_library_forget_compiled_rules(self->library);
}

void syntax_highlighter_attach(SyntaxHighlighter *self, Document *document)
{
    const char *name = document_file_name(document)[0] == '\0' ? "noname" : document_file_name(document);
    const RuneList *first_line = document_line(document, 0);
    SyntaxDefinition *syntax = syntax_library_detect(self->library, name, first_line->data, first_line->length);
    highlight_state_attach(document_highlight(document), syntax);
}

const char *syntax_highlighter_name_for(const SyntaxHighlighter *self, Document *document)
{
    SyntaxDefinition *syntax = document_highlight(document)->syntax;
    if (syntax == NULL || !self->enabled)
    {
        return "none";
    }
    return syntax->name;
}

bool syntax_highlighter_has_background(const SyntaxHighlighter *self, unsigned char attribute)
{
    return self->has_background[attribute];
}

/* Registers a syntax color with the screen. */
static unsigned char add_color(SyntaxHighlighter *self, const SyntaxColor *color)
{
    char *sequence = syntax_color_mapper_sequence(&self->mapper, color);
    unsigned char attribute = screen_add_attribute(self->screen, sequence);
    free(sequence);
    if (attribute != COLOR_TEXT && syntax_color_has_background(color))
    {
        self->has_background[attribute] = true;
    }
    return attribute;
}

static PointerList *compile_rules(SyntaxHighlighter *self, SyntaxDefinition *syntax)
{
    PointerList *rules = mem_alloc(sizeof(PointerList));
    ptrlist_init(rules);
    int next_state_bit = 0;
    for (int i = 0; i < syntax->rule_definitions.length; i++)
    {
        SyntaxRuleDefinition *definition = syntax->rule_definitions.data[i];
        unsigned char attribute = add_color(self, &definition->color);
        if (syntax_rule_definition_is_multi_line(definition))
        {
            Regex *start = posix_regex_compile(definition->start_pattern, definition->ignore_case);
            Regex *end = posix_regex_compile(definition->end_pattern, definition->ignore_case);
            if (start == NULL || end == NULL || next_state_bit >= MAX_MULTI_LINE_RULES)
            {
                regex_free(start);
                regex_free(end);
                continue;
            }
            ptrlist_add(rules, syntax_rule_multi(attribute, start, end, next_state_bit));
            next_state_bit++;
        }
        else
        {
            Regex *pattern = posix_regex_compile(definition->pattern, definition->ignore_case);
            if (pattern != NULL)
            {
                ptrlist_add(rules, syntax_rule_single(attribute, pattern));
            }
        }
    }
    return rules;
}

static PointerList *rules_of(SyntaxHighlighter *self, SyntaxDefinition *syntax)
{
    if (syntax->compiled_rules == NULL)
    {
        syntax->compiled_rules = compile_rules(self, syntax);
    }
    return syntax->compiled_rules;
}

static void paint(unsigned char *colors, int length, int start, int end, unsigned char attribute)
{
    if (colors == NULL)
    {
        return;
    }
    for (int i = start; i < end && i < length; i++)
    {
        colors[i] = attribute;
    }
}

static PaintSpan span_of(const RegexMatch *match, int paint_group)
{
    PaintSpan span;
    int group = paint_group < 0 ? 0 : paint_group;
    if (!regex_match_found(match, group))
    {
        span.start = -1;
        span.end = -1;
        return span;
    }
    span.start = regex_match_start(match, group);
    span.end = regex_match_end(match, group);
    return span;
}

/* The end of a multi-line construct from `from`; -1 if it does not end on this line, -2 on timeout. */
static int find_end(const SyntaxRule *rule, const rune *text, int length, int from)
{
    RegexMatch match;
    regex_match_init(&match, rule->end);
    int result;
    if (!regex_match(rule->end, text, length, from, &match))
    {
        result = match.timed_out ? -2 : -1;
    }
    else
    {
        PaintSpan span = span_of(&match, rule->end_paint_group);
        result = span.start < 0 ? regex_match_end(&match, 0) : span.end;
    }
    regex_match_free(&match);
    return result;
}

/*
 * Applies a multi-line rule to a line (painting when `colors` is not NULL);
 * returns whether the construct is still open at the end of the line.
 * *timed_out is set if a pattern gave up.
 */
static bool apply_multi_line_rule(const SyntaxRule *rule, const rune *text, int length, int inside,
                                 unsigned char *colors, bool *timed_out)
{
    int position = 0;
    if (inside)
    {
        int end = find_end(rule, text, length, 0);
        if (end == -2)
        {
            *timed_out = true;
            return false;
        }
        if (end < 0)
        {
            paint(colors, length, 0, length, rule->attribute);
            return true;
        }
        paint(colors, length, 0, end, rule->attribute);
        position = end;
    }
    RegexMatch match;
    regex_match_init(&match, rule->start);
    bool result = false;
    while (position <= length)
    {
        if (!regex_match(rule->start, text, length, position, &match))
        {
            *timed_out = match.timed_out;
            break;
        }
        PaintSpan start = span_of(&match, rule->start_paint_group);
        if (start.start < 0)
        {
            break;
        }
        int end = find_end(rule, text, length, start.end);
        if (end == -2)
        {
            *timed_out = true;
            break;
        }
        if (end < 0)
        {
            paint(colors, length, start.start, length, rule->attribute);
            result = true;
            break;
        }
        paint(colors, length, start.start, end, rule->attribute);
        position = end > position + 1 ? end : position + 1;
    }
    regex_match_free(&match);
    return result;
}

static void apply_single_line_rule(const SyntaxRule *rule, const rune *text, int length, unsigned char *colors)
{
    RegexMatch match;
    regex_match_init(&match, rule->pattern);
    int position = 0;
    while (position <= length && regex_match(rule->pattern, text, length, position, &match))
    {
        PaintSpan span = span_of(&match, rule->paint_group);
        if (span.start >= 0)
        {
            paint(colors, length, span.start, span.end, rule->attribute);
        }
        int start = regex_match_start(&match, 0);
        int end = regex_match_end(&match, 0);
        position = end > start ? end : start + 1;
    }
    regex_match_free(&match);
}

static uint64_t state_after_line(const PointerList *rules, const rune *text, int length, uint64_t state)
{
    for (int i = 0; i < rules->length; i++)
    {
        const SyntaxRule *rule = rules->data[i];
        if (!syntax_rule_is_multi_line(rule))
        {
            continue;
        }
        bool timed_out = false;
        bool inside = apply_multi_line_rule(rule, text, length, (state & syntax_rule_state_mask(rule)) != 0, NULL, &timed_out);
        if (inside && !timed_out)
        {
            state |= syntax_rule_state_mask(rule);
        }
        else
        {
            state &= ~syntax_rule_state_mask(rule);
        }
    }
    return state;
}

static uint64_t state_at_line(Document *document, const PointerList *rules, int line)
{
    HighlightState *states = document_highlight(document);
    highlight_state_validate(states);
    if (states->count == 0)
    {
        highlight_state_add(states, 0);
    }
    while (states->count <= line)
    {
        int previous = states->count - 1;
        const RuneList *text = document_line(document, previous);
        highlight_state_add(states, state_after_line(rules, text->data, text->length, states->line_states[previous]));
    }
    return states->line_states[line];
}

/* The color of trailing whitespace: nano's ",green" (a green background), registered with the screen on first use. */
static unsigned char trailing_whitespace_attribute(SyntaxHighlighter *self)
{
    if (!self->has_trailing_whitespace_attribute)
    {
        SyntaxColor color = syntax_color_parse(",green");
        self->trailing_whitespace_attribute = add_color(self, &color);
        self->has_trailing_whitespace_attribute = true;
    }
    return self->trailing_whitespace_attribute;
}

/* Where the spaces and tabs at the end of a line start; the line's length if there are none. */
static int trailing_whitespace_start(const RuneList *text)
{
    int start = text->length;
    while (start > 0 && (text->data[start - 1] == ' ' || text->data[start - 1] == '\t'))
    {
        start--;
    }
    return start;
}

/* Paints the spaces and tabs at the end of a line, over whatever the syntax's rules painted there. */
static void paint_trailing_whitespace(SyntaxHighlighter *self, const RuneList *text, unsigned char *colors)
{
    int start = trailing_whitespace_start(text);
    if (start < text->length)
    {
        paint(colors, text->length, start, text->length, trailing_whitespace_attribute(self));
    }
}

unsigned char *syntax_highlighter_colors_of_line(SyntaxHighlighter *self, Document *document, int line)
{
    SyntaxDefinition *syntax = document_highlight(document)->syntax;
    const RuneList *text = document_line(document, line);
    if (syntax == NULL || !self->enabled)
    {
        /* Trailing whitespace is shown also without syntax coloring. */
        if (trailing_whitespace_start(text) == text->length)
        {
            return NULL;
        }
        unsigned char *colors = mem_zalloc((size_t)text->length);
        paint_trailing_whitespace(self, text, colors);
        return colors;
    }
    PointerList *rules = rules_of(self, syntax);
    unsigned char *colors = mem_zalloc((size_t)(text->length > 0 ? text->length : 1));
    if (rules->length == 0)
    {
        paint_trailing_whitespace(self, text, colors);
        return colors;
    }
    uint64_t state = state_at_line(document, rules, line);
    for (int i = 0; i < rules->length; i++)
    {
        const SyntaxRule *rule = rules->data[i];
        if (syntax_rule_is_multi_line(rule))
        {
            bool timed_out = false;
            apply_multi_line_rule(rule, text->data, text->length, (state & syntax_rule_state_mask(rule)) != 0, colors, &timed_out);
        }
        else
        {
            apply_single_line_rule(rule, text->data, text->length, colors);
        }
    }
    paint_trailing_whitespace(self, text, colors);
    return colors;
}

bool syntax_highlighter_starts_inside_construct(SyntaxHighlighter *self, Document *document, int line)
{
    SyntaxDefinition *syntax = document_highlight(document)->syntax;
    if (syntax == NULL || !self->enabled)
    {
        return false;
    }
    PointerList *rules = rules_of(self, syntax);
    return state_at_line(document, rules, line) != 0;
}
