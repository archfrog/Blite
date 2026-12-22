#include "regex_parser.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "characters/unicode.h"

typedef struct RegexParser
{
    const rune *pattern;
    int length;
    int position;
    bool ignore_case;
    RegexParseResult *result;
    bool failed;
} RegexParser;

static RegexNode *parse_alternation(RegexParser *self);

static void fail(RegexParser *self, const char *message)
{
    if (!self->failed)
    {
        self->failed = true;
        snprintf(self->result->error, sizeof(self->result->error), "%s", message);
    }
}

static bool at_end(const RegexParser *self)
{
    return self->position >= self->length;
}

static rune peek(const RegexParser *self, int offset)
{
    int index = self->position + offset;
    if (index < self->length)
    {
        return self->pattern[index];
    }
    return -1;
}

static bool is_hex(rune c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static int hex_value(rune c)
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
static rune read_hex(RegexParser *self, int count, int flexible)
{
    rune value = 0;
    int digits = 0;
    while (digits < count && is_hex(peek(self, 0)))
    {
        value = value * 16 + hex_value(peek(self, 0));
        self->position++;
        digits++;
    }
    if (digits == 0 || (!flexible && digits < count))
    {
        return -1;
    }
    return value;
}

static RegexNode *char_node(RegexParser *self, rune c)
{
    RegexNode *node = regex_node_new(NODE_CHAR);
    node->value = c;
    node->ignore_case = self->ignore_case;
    return node;
}

static RegexNode *assert_node(RegexAssertion assertion)
{
    RegexNode *node = regex_node_new(NODE_ASSERT);
    node->value = (int)assertion;
    return node;
}

/* Reads "{Name}" after \p or \P; returns false on error. */
static bool read_category(RegexParser *self, char *name, size_t size)
{
    if (peek(self, 0) != '{')
    {
        return false;
    }
    self->position++;
    size_t used = 0;
    while (!at_end(self) && peek(self, 0) != '}')
    {
        if (used + 1 < size)
        {
            name[used++] = (char)peek(self, 0);
        }
        self->position++;
    }
    name[used] = '\0';
    if (at_end(self))
    {
        return false;
    }
    self->position++;
    return unicode_in_category('a', name) >= 0;
}

/*
 * A simple escape (shared by sets and the main pattern): returns the character,
 * or -1 if the escape is a class (added to `classes` when not NULL) or invalid.
 */
static rune parse_simple_escape(RegexParser *self, rune c, CharSet *classes, int in_set)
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
            rune value;
            if (peek(self, 0) == '{')
            {
                self->position++;
                value = read_hex(self, 6, 1);
                if (peek(self, 0) != '}')
                {
                    value = -1;
                }
                else
                {
                    self->position++;
                }
            }
            else
            {
                value = read_hex(self, 2, 0);
            }
            if (value < 0)
            {
                fail(self, "bad \\x escape");
                return 0;
            }
            return value;
        }
        case 'u':
        {
            rune value = read_hex(self, 4, 0);
            if (value < 0)
            {
                fail(self, "bad \\u escape");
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
            if (!read_category(self, name, sizeof(name)))
            {
                fail(self, "unknown \\p category");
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
        fail(self, "unrecognized escape");
        return 0;
    }
    return c;
}

static RegexNode *parse_set(RegexParser *self)
{
    RegexNode *node = regex_node_new(NODE_SET);
    node->ignore_case = self->ignore_case;
    node->set = char_set_new();
    bool negate = false;
    if (peek(self, 0) == '^')
    {
        negate = true;
        self->position++;
    }
    bool first = true;
    while (!self->failed)
    {
        if (at_end(self))
        {
            fail(self, "missing ]");
            break;
        }
        rune c = peek(self, 0);
        self->position++;
        if (c == ']' && !first)
        {
            break;
        }
        first = false;
        rune low;
        if (c == '\\')
        {
            if (at_end(self))
            {
                fail(self, "trailing \\");
                break;
            }
            rune escaped = peek(self, 0);
            self->position++;
            low = parse_simple_escape(self, escaped, node->set, 1);
            if (low < 0)
            {
                continue;
            }
        }
        else
        {
            low = c;
        }
        if (peek(self, 0) == '-' && peek(self, 1) != ']' && peek(self, 1) != -1)
        {
            self->position++;
            rune high = peek(self, 0);
            self->position++;
            if (high == '\\')
            {
                rune escaped = peek(self, 0);
                self->position++;
                high = parse_simple_escape(self, escaped, NULL, 1);
                if (high < 0)
                {
                    fail(self, "bad range");
                    break;
                }
            }
            if (high < low)
            {
                fail(self, "range in reverse order");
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

static int find_group_by_name(RegexParser *self, const char *name)
{
    for (int i = 0; i < self->result->names.length; i++)
    {
        if (strcmp(self->result->names.data[i], name) == 0)
        {
            return i + 1;
        }
    }
    return -1;
}

/* Reads a group name up to `terminator`. */
static bool read_name(RegexParser *self, int terminator, char *name, size_t size)
{
    size_t used = 0;
    while (!at_end(self) && peek(self, 0) != terminator)
    {
        rune c = peek(self, 0);
        if (!(c == '_' || (c >= '0' && c <= '9') || unicode_is_letter(c)))
        {
            return false;
        }
        if (used + 4 < size)
        {
            if (c < 0x80)
            {
                name[used++] = (char)c;
            }
        }
        self->position++;
    }
    name[used] = '\0';
    if (at_end(self) || used == 0)
    {
        return false;
    }
    self->position++;
    return true;
}

static RegexNode *parse_escape(RegexParser *self)
{
    rune c = peek(self, 0);
    self->position++;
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
            if (peek(self, 0) != '<')
            {
                fail(self, "bad \\k");
                return regex_node_new(NODE_EMPTY);
            }
            self->position++;
            int group = read_name(self, '>', name, sizeof(name)) ? find_group_by_name(self, name) : -1;
            if (group < 0)
            {
                fail(self, "unknown group name");
                return regex_node_new(NODE_EMPTY);
            }
            RegexNode *node = regex_node_new(NODE_BACKREF);
            node->value = group;
            node->ignore_case = self->ignore_case;
            return node;
        }
        default:
            break;
    }
    if (c >= '1' && c <= '9')
    {
        int group = c - '0';
        while (peek(self, 0) >= '0' && peek(self, 0) <= '9' && group * 10 + (peek(self, 0) - '0') <= self->result->group_count)
        {
            group = group * 10 + (peek(self, 0) - '0');
            self->position++;
        }
        RegexNode *node = regex_node_new(NODE_BACKREF);
        node->value = group;
        node->ignore_case = self->ignore_case;
        return node;
    }
    CharSet *classes = char_set_new();
    rune value = parse_simple_escape(self, c, classes, 0);
    if (value >= 0)
    {
        char_set_free(classes);
        return char_node(self, value);
    }
    RegexNode *node = regex_node_new(NODE_SET);
    node->set = classes;
    node->ignore_case = self->ignore_case;
    return node;
}

/* Parses "i", "-i", "i:" option letters after "(?"; returns true if it was an option group. */
static bool parse_options(RegexParser *self, bool *scoped, bool *new_ignore_case)
{
    int position = self->position;
    bool on = true;
    bool value = self->ignore_case;
    bool any = false;
    while (position < self->length)
    {
        rune c = self->pattern[position];
        if (c == '-')
        {
            on = false;
        }
        else if (c == 'i')
        {
            value = on;
            any = true;
        }
        else if (c == 'm' || c == 's' || c == 'x' || c == 'n')
        {
            any = true; /* accepted, not supported */
        }
        else if (c == ')' || c == ':')
        {
            break;
        }
        else
        {
            return false;
        }
        position++;
    }
    if (!any || position >= self->length)
    {
        return false;
    }
    *scoped = self->pattern[position] == ':';
    *new_ignore_case = value;
    self->position = position + 1;
    return true;
}

static RegexNode *parse_group(RegexParser *self)
{
    RegexNode *node = regex_node_new(NODE_GROUP);
    bool saved_ignore_case = self->ignore_case;
    if (peek(self, 0) == '?')
    {
        self->position++;
        rune c = peek(self, 0);
        if (c == ':' || c == '>')
        {
            self->position++;
        }
        else if (c == '#')
        {
            while (!at_end(self) && peek(self, 0) != ')')
            {
                self->position++;
            }
            self->position++;
            node->kind = NODE_EMPTY;
            return node;
        }
        else if (c == '=' || c == '!')
        {
            self->position++;
            node->kind = NODE_LOOK;
            node->negate = c == '!';
        }
        else if (c == '<' && (peek(self, 1) == '=' || peek(self, 1) == '!'))
        {
            node->kind = NODE_LOOK;
            node->behind = true;
            node->negate = peek(self, 1) == '!';
            self->position += 2;
        }
        else if (c == '<' || c == '\'' || (c == 'P' && peek(self, 1) == '<'))
        {
            if (c == 'P')
            {
                self->position++;
            }
            int terminator = peek(self, 0) == '\'' ? '\'' : '>';
            self->position++;
            char name[64];
            if (!read_name(self, terminator, name, sizeof(name)))
            {
                fail(self, "bad group name");
                return node;
            }
            node->value = ++self->result->group_count;
            strlist_add(&self->result->names, name);
        }
        else
        {
            bool scoped;
            bool new_ignore_case;
            if (!parse_options(self, &scoped, &new_ignore_case))
            {
                fail(self, "unrecognized group");
                return node;
            }
            if (!scoped)
            {
                self->ignore_case = new_ignore_case;
                node->kind = NODE_EMPTY;
                return node;
            }
            self->ignore_case = new_ignore_case;
        }
    }
    else
    {
        node->value = ++self->result->group_count;
        strlist_add(&self->result->names, "");
    }
    regex_node_add_child(node, parse_alternation(self));
    if (peek(self, 0) != ')')
    {
        fail(self, "missing )");
    }
    else
    {
        self->position++;
    }
    self->ignore_case = saved_ignore_case;
    return node;
}

static RegexNode *parse_atom(RegexParser *self)
{
    rune c = peek(self, 0);
    self->position++;
    switch (c)
    {
        case '.':
            return regex_node_new(NODE_ANY);
        case '^':
            return assert_node(ASSERT_LINE_START);
        case '$':
            return assert_node(ASSERT_LINE_END);
        case '[':
            return parse_set(self);
        case '(':
            return parse_group(self);
        case '\\':
            if (at_end(self))
            {
                fail(self, "trailing \\");
                return regex_node_new(NODE_EMPTY);
            }
            return parse_escape(self);
        case '*':
        case '+':
        case '?':
            fail(self, "nothing to repeat");
            return regex_node_new(NODE_EMPTY);
        default:
            return char_node(self, c);
    }
}

/* Reads a {n}, {n,} or {n,m} quantifier; returns false (and leaves the position) if it is not one. */
static bool parse_braces(RegexParser *self, int *min, int *max)
{
    int position = self->position + 1;
    int low = 0;
    int digits = 0;
    while (position < self->length && self->pattern[position] >= '0' && self->pattern[position] <= '9')
    {
        low = low * 10 + self->pattern[position] - '0';
        position++;
        digits++;
    }
    if (digits == 0 || position >= self->length)
    {
        return false;
    }
    int high = low;
    if (self->pattern[position] == ',')
    {
        position++;
        high = REPEAT_UNLIMITED;
        if (position < self->length && self->pattern[position] >= '0' && self->pattern[position] <= '9')
        {
            high = 0;
            while (position < self->length && self->pattern[position] >= '0' && self->pattern[position] <= '9')
            {
                high = high * 10 + self->pattern[position] - '0';
                position++;
            }
        }
    }
    if (position >= self->length || self->pattern[position] != '}')
    {
        return false;
    }
    self->position = position + 1;
    *min = low;
    *max = high;
    return true;
}

static RegexNode *parse_quantified(RegexParser *self)
{
    RegexNode *atom = parse_atom(self);
    while (!self->failed && !at_end(self))
    {
        rune c = peek(self, 0);
        int min;
        int max;
        if (c == '*')
        {
            min = 0;
            max = REPEAT_UNLIMITED;
            self->position++;
        }
        else if (c == '+')
        {
            min = 1;
            max = REPEAT_UNLIMITED;
            self->position++;
        }
        else if (c == '?')
        {
            min = 0;
            max = 1;
            self->position++;
        }
        else if (c == '{' && parse_braces(self, &min, &max))
        {
            if (max != REPEAT_UNLIMITED && max < min)
            {
                fail(self, "bad {n,m}");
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
                fail(self, "nothing to repeat");
            }
        }
        RegexNode *repeat = regex_node_new(NODE_REPEAT);
        repeat->min = min;
        repeat->max = max;
        if (peek(self, 0) == '?')
        {
            repeat->lazy = true;
            self->position++;
        }
        else if (peek(self, 0) == '+')
        {
            self->position++; /* possessive: treated as greedy */
        }
        regex_node_add_child(repeat, atom);
        atom = repeat;
    }
    return atom;
}

static RegexNode *parse_concatenation(RegexParser *self)
{
    RegexNode *node = regex_node_new(NODE_CONCAT);
    while (!self->failed && !at_end(self) && peek(self, 0) != '|' && peek(self, 0) != ')')
    {
        regex_node_add_child(node, parse_quantified(self));
    }
    return node;
}

static RegexNode *parse_alternation(RegexParser *self)
{
    RegexNode *first = parse_concatenation(self);
    if (peek(self, 0) != '|')
    {
        return first;
    }
    RegexNode *node = regex_node_new(NODE_ALTERNATION);
    regex_node_add_child(node, first);
    while (!self->failed && peek(self, 0) == '|')
    {
        self->position++;
        regex_node_add_child(node, parse_concatenation(self));
    }
    return node;
}

void regex_parse(const rune *pattern, int length, bool ignore_case, RegexParseResult *result)
{
    RegexParser parser;
    parser.pattern = pattern;
    parser.length = length;
    parser.position = 0;
    parser.ignore_case = ignore_case;
    parser.result = result;
    parser.failed = false;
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
