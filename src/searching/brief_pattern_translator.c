#include "brief_pattern_translator.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"
#include "foundation/rune.h"
#include "foundation/string_builder.h"
#include "foundation/string_list.h"
#include "foundation/utf8.h"
#include "regex/regex.h"

/* An item of a translated sequence and whether a repeat may follow it. */
typedef struct PatternItem
{
    char *regex;
    bool is_repeatable;
} PatternItem;

typedef struct BriefPatternTranslator
{
    rune *pattern;
    int length;
    int position;
    int group_count;
    TranslatedPattern *result;
} BriefPatternTranslator;

static char *parse_sequence(BriefPatternTranslator *self, int inside_group);

static bool at_end(const BriefPatternTranslator *self)
{
    return self->position >= self->length;
}

static bool fail(BriefPatternTranslator *self, const char *message)
{
    if (self->result->error == NULL)
    {
        self->result->error = message;
    }
    return false;
}

static PatternItem item(char *regex, bool is_repeatable)
{
    PatternItem result;
    result.regex = regex;
    result.is_repeatable = is_repeatable;
    return result;
}

static char *escaped_character(rune c)
{
    char encoded[5];
    int length = utf8_encode(c, encoded);
    encoded[length] = '\0';
    StringBuilder output;
    sb_init(&output);
    regex_escape(encoded, &output);
    return sb_take(&output);
}

static PatternItem parse_group(BriefPatternTranslator *self)
{
    self->group_count++;
    intlist_add(&self->result->groups, self->group_count);
    char *inner = parse_sequence(self, 1);
    if (inner == NULL)
    {
        return item(NULL, false);
    }
    if (at_end(self) || self->pattern[self->position] != '}')
    {
        free(inner);
        fail(self, "missing }");
        return item(NULL, false);
    }
    self->position++;
    StringBuilder output;
    sb_init(&output);
    sb_append_char(&output, '(');
    sb_append(&output, inner);
    sb_append_char(&output, ')');
    free(inner);
    return item(sb_take(&output), true);
}

static PatternItem parse_set(BriefPatternTranslator *self)
{
    StringBuilder set;
    sb_init(&set);
    sb_append_char(&set, '[');
    if (!at_end(self) && (self->pattern[self->position] == '~' || self->pattern[self->position] == '^'))
    {
        sb_append_char(&set, '^');
        self->position++;
    }
    bool first = true;
    for (;;)
    {
        if (at_end(self))
        {
            sb_free(&set);
            fail(self, "missing ]");
            return item(NULL, false);
        }
        rune c = self->pattern[self->position++];
        if (c == ']' && !first)
        {
            break;
        }
        first = false;
        if (c == '\\' && !at_end(self))
        {
            rune escaped = self->pattern[self->position++];
            if (escaped == 't')
            {
                sb_append(&set, "\\t");
            }
            else if (escaped == 'n')
            {
                sb_append(&set, "\\n");
                self->result->can_match_newline = true;
            }
            else
            {
                sb_append_char(&set, '\\');
                sb_append_code_point(&set, escaped);
            }
        }
        else if (c == '-')
        {
            sb_append_char(&set, '-');
        }
        else if (c == '[' || c == ']' || c == '^' || c == '\\')
        {
            sb_append_char(&set, '\\');
            sb_append_char(&set, (char)c);
        }
        else
        {
            sb_append_code_point(&set, c);
        }
    }
    sb_append_char(&set, ']');
    return item(sb_take(&set), true);
}

static bool is_hex(rune c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static PatternItem parse_hex_character(BriefPatternTranslator *self)
{
    rune value = 0;
    int digits = 0;
    while (digits < 2 && !at_end(self) && is_hex(self->pattern[self->position]))
    {
        rune c = self->pattern[self->position++];
        value = value * 16 + (c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10);
        digits++;
    }
    if (digits == 0)
    {
        fail(self, "bad \\x escape");
        return item(NULL, false);
    }
    return item(escaped_character(value), true);
}

static PatternItem parse_escape(BriefPatternTranslator *self)
{
    if (at_end(self))
    {
        return item(mem_strdup("\\\\"), true);
    }
    rune c = self->pattern[self->position++];
    switch (c)
    {
        case 'c':
            self->group_count++;
            self->result->cursor_group = self->group_count;
            return item(mem_strdup("()"), false);
        case 't':
            return item(mem_strdup("\\t"), true);
        case 'n':
            self->result->can_match_newline = true;
            return item(mem_strdup("\\n"), true);
        case 'x':
            return parse_hex_character(self);
        default:
            return item(escaped_character(c), true);
    }
}

static PatternItem parse_item(BriefPatternTranslator *self)
{
    rune c = self->pattern[self->position++];
    switch (c)
    {
        case '?':
            return item(mem_strdup("."), true);
        case '*':
            return item(mem_strdup(".*?"), true);
        case '<':
        case '%':
            return item(mem_strdup("^"), true);
        case '>':
        case '$':
            return item(mem_strdup("$"), true);
        case '{':
            return parse_group(self);
        case '[':
            return parse_set(self);
        case '\\':
            return parse_escape(self);
        default:
            return item(escaped_character(c), true);
    }
}

static char *wrap(const char *prefix, const char *inner, const char *suffix)
{
    StringBuilder output;
    sb_init(&output);
    sb_append(&output, prefix);
    sb_append(&output, inner);
    sb_append(&output, suffix);
    return sb_take(&output);
}

static char *parse_sequence(BriefPatternTranslator *self, int inside_group)
{
    StringList items;
    IntList repeatable;
    strlist_init(&items);
    intlist_init(&repeatable);
    bool ok = true;
    while (ok && !at_end(self))
    {
        rune c = self->pattern[self->position];
        if (c == '}' && inside_group)
        {
            break;
        }
        if (c == '@' || c == '+')
        {
            self->position++;
            if (items.length == 0 || !repeatable.data[repeatable.length - 1])
            {
                ok = fail(self, "nothing to repeat");
                break;
            }
            char *repeated = wrap("(?:", items.data[items.length - 1], c == '+' ? ")+?" : ")*?");
            free(items.data[items.length - 1]);
            items.data[items.length - 1] = repeated;
            continue;
        }
        if (c == '|')
        {
            self->position++;
            if (items.length == 0 || at_end(self))
            {
                ok = fail(self, "misplaced |");
                break;
            }
            PatternItem alternative = parse_item(self);
            if (alternative.regex == NULL)
            {
                ok = false;
                break;
            }
            StringBuilder combined;
            sb_init(&combined);
            sb_append(&combined, "(?:");
            sb_append(&combined, items.data[items.length - 1]);
            sb_append_char(&combined, '|');
            sb_append(&combined, alternative.regex);
            sb_append_char(&combined, ')');
            free(alternative.regex);
            free(items.data[items.length - 1]);
            items.data[items.length - 1] = sb_take(&combined);
            continue;
        }
        PatternItem next = parse_item(self);
        if (next.regex == NULL)
        {
            ok = false;
            break;
        }
        strlist_add_owned(&items, next.regex);
        intlist_add(&repeatable, next.is_repeatable);
    }
    char *result = NULL;
    if (ok && self->result->error == NULL)
    {
        StringBuilder output;
        sb_init(&output);
        for (int i = 0; i < items.length; i++)
        {
            sb_append(&output, items.data[i]);
        }
        result = sb_take(&output);
    }
    strlist_free(&items);
    intlist_free(&repeatable);
    return result;
}

void brief_pattern_translate(const char *pattern, TranslatedPattern *result)
{
    result->pattern = NULL;
    result->cursor_group = -1;
    intlist_init(&result->groups);
    result->can_match_newline = false;
    result->error = NULL;
    BriefPatternTranslator translator;
    translator.pattern = utf8_code_points(pattern, &translator.length);
    translator.position = 0;
    translator.group_count = 0;
    translator.result = result;
    char *translated = parse_sequence(&translator, 0);
    if (translated != NULL && translator.position < translator.length)
    {
        free(translated);
        translated = NULL;
        fail(&translator, "unmatched }");
    }
    free(translator.pattern);
    result->pattern = translated;
}

void translated_pattern_free(TranslatedPattern *self)
{
    free(self->pattern);
    self->pattern = NULL;
    intlist_free(&self->groups);
}
