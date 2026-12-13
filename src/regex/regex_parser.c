#include "regex_parser.h"

#include <stdio.h>
#include <string.h>

#include "characters/unicode.h"

typedef struct RegexParser
{
    const int *pattern;
    int length;
    int position;
    int ignore_case;
    RegexParseResult *result;
    int failed;
} RegexParser;

static RegexNode *parse_alternation(RegexParser *parser);

static void fail(RegexParser *parser, const char *message)
{
    if (!parser->failed)
    {
        parser->failed = 1;
        snprintf(parser->result->error, sizeof(parser->result->error), "%s", message);
    }
}

static int at_end(const RegexParser *parser)
{
    return parser->position >= parser->length;
}

static int peek(const RegexParser *parser, int offset)
{
    int index = parser->position + offset;
    if (index < parser->length)
    {
        return parser->pattern[index];
    }
    return -1;
}

static int is_hex(int c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static int hex_value(int c)
{
    if (c >= '0' && c <= '9')
    {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f')
    {
        return c - 'a' + 10;
    }
    return c - 'A' + 10;
}

/* Reads exactly `count` hex digits (or 1..count when `flexible`); -1 if none. */
static int read_hex(RegexParser *parser, int count, int flexible)
{
    int value = 0;
    int digits = 0;
    while (digits < count && is_hex(peek(parser, 0)))
    {
        value = value * 16 + hex_value(peek(parser, 0));
        parser->position++;
        digits++;
    }
    if (digits == 0 || (!flexible && digits < count))
    {
        return -1;
    }
    return value;
}

static RegexNode *char_node(RegexParser *parser, int c)
{
    RegexNode *node = regex_node_new(NODE_CHAR);
    node->value = c;
    node->ignore_case = parser->ignore_case;
    return node;
}

static RegexNode *assert_node(RegexAssertion assertion)
{
    RegexNode *node = regex_node_new(NODE_ASSERT);
    node->value = (int)assertion;
    return node;
}

/* Reads "{Name}" after \p or \P; returns 0 on error. */
static int read_category(RegexParser *parser, char *name, size_t size)
{
    if (peek(parser, 0) != '{')
    {
        return 0;
    }
    parser->position++;
    size_t used = 0;
    while (!at_end(parser) && peek(parser, 0) != '}')
    {
        if (used + 1 < size)
        {
            name[used++] = (char)peek(parser, 0);
        }
        parser->position++;
    }
    name[used] = '\0';
    if (at_end(parser))
    {
        return 0;
    }
    parser->position++;
    return unicode_in_category('a', name) >= 0;
}

/*
 * A simple escape (shared by sets and the main pattern): returns the character,
 * or -1 if the escape is a class (added to `classes` when not NULL) or invalid.
 */
static int parse_simple_escape(RegexParser *parser, int c, CharSet *classes, int in_set)
{
    switch (c)
    {
        case 't':
            return '\t';
        case 'n':
            return '\n';
        case 'r':
            return '\r';
        case 'f':
            return '\f';
        case 'v':
            return '\v';
        case 'e':
            return 0x1B;
        case 'a':
            return 0x07;
        case 'b':
            if (in_set)
            {
                return 0x08;
            }
            break;
        case '0':
            return 0;
        case 'x':
        {
            int value;
            if (peek(parser, 0) == '{')
            {
                parser->position++;
                value = read_hex(parser, 6, 1);
                if (peek(parser, 0) != '}')
                {
                    value = -1;
                }
                else
                {
                    parser->position++;
                }
            }
            else
            {
                value = read_hex(parser, 2, 0);
            }
            if (value < 0)
            {
                fail(parser, "bad \\x escape");
                return 0;
            }
            return value;
        }
        case 'u':
        {
            int value = read_hex(parser, 4, 0);
            if (value < 0)
            {
                fail(parser, "bad \\u escape");
                return 0;
            }
            return value;
        }
        case 'd':
        case 'D':
        case 'w':
        case 'W':
        case 's':
        case 'S':
        {
            if (classes != NULL)
            {
                CharClassKind kind = CHAR_CLASS_DIGIT;
                if (c == 'w' || c == 'W')
                {
                    kind = CHAR_CLASS_WORD;
                }
                else if (c == 's' || c == 'S')
                {
                    kind = CHAR_CLASS_SPACE;
                }
                char_set_add_class(classes, kind, NULL, c == 'D' || c == 'W' || c == 'S');
            }
            return -1;
        }
        case 'p':
        case 'P':
        {
            char name[8];
            if (!read_category(parser, name, sizeof(name)))
            {
                fail(parser, "unknown \\p category");
                return 0;
            }
            if (classes != NULL)
            {
                char_set_add_class(classes, CHAR_CLASS_CATEGORY, name, c == 'P');
            }
            return -1;
        }
        default:
            break;
    }
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))
    {
        fail(parser, "unrecognized escape");
        return 0;
    }
    return c;
}

static RegexNode *parse_set(RegexParser *parser)
{
    RegexNode *node = regex_node_new(NODE_SET);
    node->ignore_case = parser->ignore_case;
    node->set = char_set_new();
    int negate = 0;
    if (peek(parser, 0) == '^')
    {
        negate = 1;
        parser->position++;
    }
    int first = 1;
    while (!parser->failed)
    {
        if (at_end(parser))
        {
            fail(parser, "missing ]");
            break;
        }
        int c = peek(parser, 0);
        parser->position++;
        if (c == ']' && !first)
        {
            break;
        }
        first = 0;
        int low;
        if (c == '\\')
        {
            if (at_end(parser))
            {
                fail(parser, "trailing \\");
                break;
            }
            int escaped = peek(parser, 0);
            parser->position++;
            low = parse_simple_escape(parser, escaped, node->set, 1);
            if (low < 0)
            {
                continue;
            }
        }
        else
        {
            low = c;
        }
        if (peek(parser, 0) == '-' && peek(parser, 1) != ']' && peek(parser, 1) != -1)
        {
            parser->position++;
            int high = peek(parser, 0);
            parser->position++;
            if (high == '\\')
            {
                int escaped = peek(parser, 0);
                parser->position++;
                high = parse_simple_escape(parser, escaped, NULL, 1);
                if (high < 0)
                {
                    fail(parser, "bad range");
                    break;
                }
            }
            if (high < low)
            {
                fail(parser, "range in reverse order");
                break;
            }
            char_set_add_range(node->set, low, high);
        }
        else
        {
            char_set_add_range(node->set, low, low);
        }
    }
    if (negate)
    {
        char_set_negate(node->set);
    }
    return node;
}

static int find_group_by_name(RegexParser *parser, const char *name)
{
    for (int i = 0; i < parser->result->names.length; i++)
    {
        if (strcmp(parser->result->names.data[i], name) == 0)
        {
            return i + 1;
        }
    }
    return -1;
}

/* Reads a group name up to `terminator`. */
static int read_name(RegexParser *parser, int terminator, char *name, size_t size)
{
    size_t used = 0;
    while (!at_end(parser) && peek(parser, 0) != terminator)
    {
        int c = peek(parser, 0);
        if (!(c == '_' || (c >= '0' && c <= '9') || unicode_is_letter(c)))
        {
            return 0;
        }
        if (used + 4 < size)
        {
            if (c < 0x80)
            {
                name[used++] = (char)c;
            }
        }
        parser->position++;
    }
    name[used] = '\0';
    if (at_end(parser) || used == 0)
    {
        return 0;
    }
    parser->position++;
    return 1;
}

static RegexNode *parse_escape(RegexParser *parser)
{
    int c = peek(parser, 0);
    parser->position++;
    switch (c)
    {
        case 'b':
            return assert_node(ASSERT_WORD_BOUNDARY);
        case 'B':
            return assert_node(ASSERT_NOT_WORD_BOUNDARY);
        case 'A':
            return assert_node(ASSERT_TEXT_START);
        case 'z':
            return assert_node(ASSERT_TEXT_END);
        case 'Z':
            return assert_node(ASSERT_TEXT_END_NEWLINE);
        case 'G':
            return assert_node(ASSERT_SEARCH_START);
        case 'k':
        {
            char name[64];
            if (peek(parser, 0) != '<')
            {
                fail(parser, "bad \\k");
                return regex_node_new(NODE_EMPTY);
            }
            parser->position++;
            int group = read_name(parser, '>', name, sizeof(name)) ? find_group_by_name(parser, name) : -1;
            if (group < 0)
            {
                fail(parser, "unknown group name");
                return regex_node_new(NODE_EMPTY);
            }
            RegexNode *node = regex_node_new(NODE_BACKREF);
            node->value = group;
            node->ignore_case = parser->ignore_case;
            return node;
        }
        default:
            break;
    }
    if (c >= '1' && c <= '9')
    {
        int group = c - '0';
        while (peek(parser, 0) >= '0' && peek(parser, 0) <= '9' && group * 10 + (peek(parser, 0) - '0') <= parser->result->group_count)
        {
            group = group * 10 + (peek(parser, 0) - '0');
            parser->position++;
        }
        RegexNode *node = regex_node_new(NODE_BACKREF);
        node->value = group;
        node->ignore_case = parser->ignore_case;
        return node;
    }
    CharSet *classes = char_set_new();
    int value = parse_simple_escape(parser, c, classes, 0);
    if (value >= 0)
    {
        char_set_free(classes);
        return char_node(parser, value);
    }
    RegexNode *node = regex_node_new(NODE_SET);
    node->set = classes;
    node->ignore_case = parser->ignore_case;
    return node;
}

/* Parses "i", "-i", "i:" option letters after "(?"; returns 1 if it was an option group. */
static int parse_options(RegexParser *parser, int *scoped, int *new_ignore_case)
{
    int position = parser->position;
    int on = 1;
    int value = parser->ignore_case;
    int any = 0;
    while (position < parser->length)
    {
        int c = parser->pattern[position];
        if (c == '-')
        {
            on = 0;
        }
        else if (c == 'i')
        {
            value = on;
            any = 1;
        }
        else if (c == 'm' || c == 's' || c == 'x' || c == 'n')
        {
            any = 1; /* accepted, not supported */
        }
        else if (c == ')' || c == ':')
        {
            break;
        }
        else
        {
            return 0;
        }
        position++;
    }
    if (!any || position >= parser->length)
    {
        return 0;
    }
    *scoped = parser->pattern[position] == ':';
    *new_ignore_case = value;
    parser->position = position + 1;
    return 1;
}

static RegexNode *parse_group(RegexParser *parser)
{
    RegexNode *node = regex_node_new(NODE_GROUP);
    int saved_ignore_case = parser->ignore_case;
    if (peek(parser, 0) == '?')
    {
        parser->position++;
        int c = peek(parser, 0);
        if (c == ':' || c == '>')
        {
            parser->position++;
        }
        else if (c == '#')
        {
            while (!at_end(parser) && peek(parser, 0) != ')')
            {
                parser->position++;
            }
            parser->position++;
            node->kind = NODE_EMPTY;
            return node;
        }
        else if (c == '=' || c == '!')
        {
            parser->position++;
            node->kind = NODE_LOOK;
            node->negate = c == '!';
        }
        else if (c == '<' && (peek(parser, 1) == '=' || peek(parser, 1) == '!'))
        {
            node->kind = NODE_LOOK;
            node->behind = 1;
            node->negate = peek(parser, 1) == '!';
            parser->position += 2;
        }
        else if (c == '<' || c == '\'' || (c == 'P' && peek(parser, 1) == '<'))
        {
            if (c == 'P')
            {
                parser->position++;
            }
            int terminator = peek(parser, 0) == '\'' ? '\'' : '>';
            parser->position++;
            char name[64];
            if (!read_name(parser, terminator, name, sizeof(name)))
            {
                fail(parser, "bad group name");
                return node;
            }
            node->value = ++parser->result->group_count;
            strlist_add(&parser->result->names, name);
        }
        else
        {
            int scoped;
            int new_ignore_case;
            if (!parse_options(parser, &scoped, &new_ignore_case))
            {
                fail(parser, "unrecognized group");
                return node;
            }
            if (!scoped)
            {
                parser->ignore_case = new_ignore_case;
                node->kind = NODE_EMPTY;
                return node;
            }
            parser->ignore_case = new_ignore_case;
        }
    }
    else
    {
        node->value = ++parser->result->group_count;
        strlist_add(&parser->result->names, "");
    }
    regex_node_add_child(node, parse_alternation(parser));
    if (peek(parser, 0) != ')')
    {
        fail(parser, "missing )");
    }
    else
    {
        parser->position++;
    }
    parser->ignore_case = saved_ignore_case;
    return node;
}

static RegexNode *parse_atom(RegexParser *parser)
{
    int c = peek(parser, 0);
    parser->position++;
    switch (c)
    {
        case '.':
            return regex_node_new(NODE_ANY);
        case '^':
            return assert_node(ASSERT_LINE_START);
        case '$':
            return assert_node(ASSERT_LINE_END);
        case '[':
            return parse_set(parser);
        case '(':
            return parse_group(parser);
        case '\\':
            if (at_end(parser))
            {
                fail(parser, "trailing \\");
                return regex_node_new(NODE_EMPTY);
            }
            return parse_escape(parser);
        case '*':
        case '+':
        case '?':
            fail(parser, "nothing to repeat");
            return regex_node_new(NODE_EMPTY);
        default:
            return char_node(parser, c);
    }
}

/* Reads a {n}, {n,} or {n,m} quantifier; returns 0 (and leaves the position) if it is not one. */
static int parse_braces(RegexParser *parser, int *min, int *max)
{
    int position = parser->position + 1;
    int low = 0;
    int digits = 0;
    while (position < parser->length && parser->pattern[position] >= '0' && parser->pattern[position] <= '9')
    {
        low = low * 10 + parser->pattern[position] - '0';
        position++;
        digits++;
    }
    if (digits == 0 || position >= parser->length)
    {
        return 0;
    }
    int high = low;
    if (parser->pattern[position] == ',')
    {
        position++;
        high = REPEAT_UNLIMITED;
        if (position < parser->length && parser->pattern[position] >= '0' && parser->pattern[position] <= '9')
        {
            high = 0;
            while (position < parser->length && parser->pattern[position] >= '0' && parser->pattern[position] <= '9')
            {
                high = high * 10 + parser->pattern[position] - '0';
                position++;
            }
        }
    }
    if (position >= parser->length || parser->pattern[position] != '}')
    {
        return 0;
    }
    parser->position = position + 1;
    *min = low;
    *max = high;
    return 1;
}

static RegexNode *parse_quantified(RegexParser *parser)
{
    RegexNode *atom = parse_atom(parser);
    while (!parser->failed && !at_end(parser))
    {
        int c = peek(parser, 0);
        int min;
        int max;
        if (c == '*')
        {
            min = 0;
            max = REPEAT_UNLIMITED;
            parser->position++;
        }
        else if (c == '+')
        {
            min = 1;
            max = REPEAT_UNLIMITED;
            parser->position++;
        }
        else if (c == '?')
        {
            min = 0;
            max = 1;
            parser->position++;
        }
        else if (c == '{' && parse_braces(parser, &min, &max))
        {
            if (max != REPEAT_UNLIMITED && max < min)
            {
                fail(parser, "bad {n,m}");
            }
        }
        else
        {
            break;
        }
        if (atom->kind == NODE_ASSERT || atom->kind == NODE_LOOK || atom->kind == NODE_EMPTY)
        {
            if (atom->kind == NODE_EMPTY)
            {
                fail(parser, "nothing to repeat");
            }
        }
        RegexNode *repeat = regex_node_new(NODE_REPEAT);
        repeat->min = min;
        repeat->max = max;
        if (peek(parser, 0) == '?')
        {
            repeat->lazy = 1;
            parser->position++;
        }
        else if (peek(parser, 0) == '+')
        {
            parser->position++; /* possessive: treated as greedy */
        }
        regex_node_add_child(repeat, atom);
        atom = repeat;
    }
    return atom;
}

static RegexNode *parse_concatenation(RegexParser *parser)
{
    RegexNode *node = regex_node_new(NODE_CONCAT);
    while (!parser->failed && !at_end(parser) && peek(parser, 0) != '|' && peek(parser, 0) != ')')
    {
        regex_node_add_child(node, parse_quantified(parser));
    }
    return node;
}

static RegexNode *parse_alternation(RegexParser *parser)
{
    RegexNode *first = parse_concatenation(parser);
    if (peek(parser, 0) != '|')
    {
        return first;
    }
    RegexNode *node = regex_node_new(NODE_ALTERNATION);
    regex_node_add_child(node, first);
    while (!parser->failed && peek(parser, 0) == '|')
    {
        parser->position++;
        regex_node_add_child(node, parse_concatenation(parser));
    }
    return node;
}

void regex_parse(const int *pattern, int length, int ignore_case, RegexParseResult *result)
{
    RegexParser parser;
    parser.pattern = pattern;
    parser.length = length;
    parser.position = 0;
    parser.ignore_case = ignore_case;
    parser.result = result;
    parser.failed = 0;
    result->group_count = 0;
    result->error[0] = '\0';
    strlist_init(&result->names);
    RegexNode *root = parse_alternation(&parser);
    if (!parser.failed && !at_end(&parser))
    {
        fail(&parser, "unmatched )");
    }
    if (parser.failed)
    {
        regex_node_free(root);
        root = NULL;
    }
    result->root = root;
}
