#include "brief_pattern_translator.h"

#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "foundation/string_list.h"
#include "foundation/utf8.h"
#include "regex/regex.h"

/* An item of a translated sequence and whether a repeat may follow it. */
typedef struct PatternItem
{
    char *regex;
    int is_repeatable;
} PatternItem;

typedef struct BriefPatternTranslator
{
    int *pattern;
    int length;
    int position;
    int group_count;
    TranslatedPattern *result;
} BriefPatternTranslator;

static char *parse_sequence(BriefPatternTranslator *translator, int inside_group);

static int at_end(const BriefPatternTranslator *translator)
{
    return translator->position >= translator->length;
}

static int fail(BriefPatternTranslator *translator, const char *message)
{
    if (translator->result->error == NULL)
    {
        translator->result->error = message;
    }
    return 0;
}

static PatternItem item(char *regex, int is_repeatable)
{
    PatternItem result;
    result.regex = regex;
    result.is_repeatable = is_repeatable;
    return result;
}

static char *escaped_character(int c)
{
    char encoded[5];
    int length = utf8_encode(c, encoded);
    encoded[length] = '\0';
    StringBuilder output;
    sb_init(&output);
    regex_escape(encoded, &output);
    return sb_take(&output);
}

static PatternItem parse_group(BriefPatternTranslator *translator)
{
    translator->group_count++;
    intlist_add(&translator->result->groups, translator->group_count);
    char *inner = parse_sequence(translator, 1);
    if (inner == NULL)
    {
        return item(NULL, 0);
    }
    if (at_end(translator) || translator->pattern[translator->position] != '}')
    {
        free(inner);
        fail(translator, "missing }");
        return item(NULL, 0);
    }
    translator->position++;
    StringBuilder output;
    sb_init(&output);
    sb_append_char(&output, '(');
    sb_append(&output, inner);
    sb_append_char(&output, ')');
    free(inner);
    return item(sb_take(&output), 1);
}

static PatternItem parse_set(BriefPatternTranslator *translator)
{
    StringBuilder set;
    sb_init(&set);
    sb_append_char(&set, '[');
    if (!at_end(translator) && (translator->pattern[translator->position] == '~' || translator->pattern[translator->position] == '^'))
    {
        sb_append_char(&set, '^');
        translator->position++;
    }
    int first = 1;
    for (;;)
    {
        if (at_end(translator))
        {
            sb_free(&set);
            fail(translator, "missing ]");
            return item(NULL, 0);
        }
        int c = translator->pattern[translator->position++];
        if (c == ']' && !first)
        {
            break;
        }
        first = 0;
        if (c == '\\' && !at_end(translator))
        {
            int escaped = translator->pattern[translator->position++];
            if (escaped == 't')
            {
                sb_append(&set, "\\t");
            }
            else if (escaped == 'n')
            {
                sb_append(&set, "\\n");
                translator->result->can_match_newline = 1;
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
    return item(sb_take(&set), 1);
}

static int is_hex(int c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static PatternItem parse_hex_character(BriefPatternTranslator *translator)
{
    int value = 0;
    int digits = 0;
    while (digits < 2 && !at_end(translator) && is_hex(translator->pattern[translator->position]))
    {
        int c = translator->pattern[translator->position++];
        value = value * 16 + (c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10);
        digits++;
    }
    if (digits == 0)
    {
        fail(translator, "bad \\x escape");
        return item(NULL, 0);
    }
    return item(escaped_character(value), 1);
}

static PatternItem parse_escape(BriefPatternTranslator *translator)
{
    if (at_end(translator))
    {
        return item(mem_strdup("\\\\"), 1);
    }
    int c = translator->pattern[translator->position++];
    switch (c)
    {
        case 'c':
            translator->group_count++;
            translator->result->cursor_group = translator->group_count;
            return item(mem_strdup("()"), 0);
        case 't':
            return item(mem_strdup("\\t"), 1);
        case 'n':
            translator->result->can_match_newline = 1;
            return item(mem_strdup("\\n"), 1);
        case 'x':
            return parse_hex_character(translator);
        default:
            return item(escaped_character(c), 1);
    }
}

static PatternItem parse_item(BriefPatternTranslator *translator)
{
    int c = translator->pattern[translator->position++];
    switch (c)
    {
        case '?':
            return item(mem_strdup("."), 1);
        case '*':
            return item(mem_strdup(".*?"), 1);
        case '<':
        case '%':
            return item(mem_strdup("^"), 1);
        case '>':
        case '$':
            return item(mem_strdup("$"), 1);
        case '{':
            return parse_group(translator);
        case '[':
            return parse_set(translator);
        case '\\':
            return parse_escape(translator);
        default:
            return item(escaped_character(c), 1);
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

static char *parse_sequence(BriefPatternTranslator *translator, int inside_group)
{
    StringList items;
    IntList repeatable;
    strlist_init(&items);
    intlist_init(&repeatable);
    int ok = 1;
    while (ok && !at_end(translator))
    {
        int c = translator->pattern[translator->position];
        if (c == '}' && inside_group)
        {
            break;
        }
        if (c == '@' || c == '+')
        {
            translator->position++;
            if (items.length == 0 || !repeatable.data[repeatable.length - 1])
            {
                ok = fail(translator, "nothing to repeat");
                break;
            }
            char *repeated = wrap("(?:", items.data[items.length - 1], c == '+' ? ")+?" : ")*?");
            free(items.data[items.length - 1]);
            items.data[items.length - 1] = repeated;
            continue;
        }
        if (c == '|')
        {
            translator->position++;
            if (items.length == 0 || at_end(translator))
            {
                ok = fail(translator, "misplaced |");
                break;
            }
            PatternItem alternative = parse_item(translator);
            if (alternative.regex == NULL)
            {
                ok = 0;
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
        PatternItem next = parse_item(translator);
        if (next.regex == NULL)
        {
            ok = 0;
            break;
        }
        strlist_add_owned(&items, next.regex);
        intlist_add(&repeatable, next.is_repeatable);
    }
    char *result = NULL;
    if (ok && translator->result->error == NULL)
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
    result->can_match_newline = 0;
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

void translated_pattern_free(TranslatedPattern *result)
{
    free(result->pattern);
    result->pattern = NULL;
    intlist_free(&result->groups);
}
