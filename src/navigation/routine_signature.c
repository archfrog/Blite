#include "routine_signature.h"

#include <string.h>

#define MAX_PREFIX_WORDS 16

/* Words before a name that say how a routine is declared: shown in brackets at the end ("[static, inline]"), in their order. */
static const char *const modifier_words[] = {
    "abstract", "async", "consteval", "constexpr", "constinit", "declare", "default", "explicit", "export", "extern", "final",
    "friend", "get", "inline", "internal", "local", "native", "new", "override", "partial", "private", "protected", "pub",
    "public", "readonly", "sealed", "set", "static", "synchronized", "unsafe", "virtual", "_Noreturn", "__forceinline",
    "__inline",
};

/* Words that only say that a routine is declared, which the list says itself: left out (Mikael's choice). */
static const char *const routine_keywords[] = {
    "def", "fn", "fun", "func", "function", "macro", "method", "proc", "procedure", "sub",
};

/* Words that declare a type when they come just before the name: such a line is shown as it is. */
static const char *const type_declaring_words[] = {
    "class", "enum", "impl", "interface", "module", "namespace", "object", "record", "struct", "trait", "type", "union",
};

/* Words that are part of a type in C and C++ without being its name. */
static const char *const qualifier_words[] = {
    "_Atomic", "const", "enum", "ref", "register", "restrict", "struct", "typename", "union", "volatile",
};

/* Type names of C and C++ themselves, which may stand together ("unsigned long long") but not with a name of another type. */
static const char *const builtin_type_words[] = {
    "_Bool", "auto", "bool", "char", "double", "float", "int", "long", "short", "signed", "unsigned", "void", "wchar_t",
};

#define COUNT_OF(array) ((int)(sizeof(array) / sizeof((array)[0])))

/* A part [start, end) of the declaration. */
typedef struct TextRange
{
    int start;
    int end;
} TextRange;

/* What the words before the name are: modifiers, the type returned, or something not understood. */
typedef struct PrefixType
{
    bool is_understood;
    TextRange words[MAX_PREFIX_WORDS]; /* of the type, in order */
    int word_count;
    TextRange modifiers[MAX_PREFIX_WORDS]; /* such as "static", in order */
    int modifier_count;
    bool is_auto;                      /* the type is C++'s "auto" alone, whose real type is behind "->" */
} PrefixType;

static bool is_blank(rune character)
{
    return character == ' ' || character == '\t' || character == 0xA0 || character == 0x3000;
}

static TextRange trimmed(const RoutineDeclaration *declaration, int start, int end)
{
    while (start < end && is_blank(declaration->text[start]))
    {
        start++;
    }
    while (end > start && is_blank(declaration->text[end - 1]))
    {
        end--;
    }
    TextRange range = { start, end };
    return range;
}

/* True if the range holds exactly the ASCII `word`. */
static bool range_is(const RoutineDeclaration *declaration, TextRange range, const char *word)
{
    int length = (int)strlen(word);
    if (range.end - range.start != length)
    {
        return false;
    }
    for (int i = 0; i < length; i++)
    {
        if (declaration->text[range.start + i] != (unsigned char)word[i])
        {
            return false;
        }
    }
    return true;
}

static bool range_is_one_of(const RoutineDeclaration *declaration, TextRange range, const char *const *words, int count)
{
    for (int i = 0; i < count; i++)
    {
        if (range_is(declaration, range, words[i]))
        {
            return true;
        }
    }
    return false;
}

static bool range_contains(const RoutineDeclaration *declaration, TextRange range, rune character)
{
    for (int i = range.start; i < range.end; i++)
    {
        if (declaration->text[i] == character)
        {
            return true;
        }
    }
    return false;
}

static bool range_starts_with(const RoutineDeclaration *declaration, TextRange range, const char *text)
{
    int length = (int)strlen(text);
    if (range.end - range.start < length)
    {
        return false;
    }
    for (int i = 0; i < length; i++)
    {
        if (declaration->text[range.start + i] != (unsigned char)text[i])
        {
            return false;
        }
    }
    return true;
}

/* Where a comment starts in the range ("//", a block comment, "#"), or the range's end: it isn't part of the declaration. */
static int comment_start(const RoutineDeclaration *declaration, TextRange range)
{
    for (int i = range.start; i < range.end; i++)
    {
        rune character = declaration->text[i];
        rune next = i + 1 < range.end ? declaration->text[i + 1] : 0;
        if (character == '#' || (character == '/' && (next == '/' || next == '*')))
        {
            return i;
        }
    }
    return range.end;
}

/* Where a body on the same line starts after the parameters ("{ return 1; }", "=> x * 2"), or the range's end. */
static int body_start(const RoutineDeclaration *declaration, TextRange range)
{
    int depth = 0;
    for (int i = range.start; i < range.end; i++)
    {
        rune character = declaration->text[i];
        if (character == '<' || character == '(' || character == '[')
        {
            depth++;
        }
        else if ((character == '>' || character == ')' || character == ']') && depth > 0)
        {
            depth--;
        }
        else if (depth == 0 && (character == '{' || (character == '=' && i + 1 < range.end && declaration->text[i + 1] == '>')))
        {
            return i;
        }
    }
    return range.end;
}

/* A word without the "*" and "&" that end it ("char*" is "char"). */
static TextRange without_pointer_signs(const RoutineDeclaration *declaration, TextRange word)
{
    while (word.end > word.start && (declaration->text[word.end - 1] == '*' || declaration->text[word.end - 1] == '&'))
    {
        word.end--;
    }
    return word;
}

/*
 * Splits the words before the name at blanks ("<...>" and "[...]" kept whole) into modifiers, which are dropped, and the type.
 * Not understood: parentheses (function pointers, Go's receivers, macros with arguments), generic parameters before the name
 * (Java's "<T>"), a type being declared, and a type that isn't one name or C's own words (`BLITE_API int`: a macro).
 */
static PrefixType prefix_type_of(const RoutineDeclaration *declaration)
{
    PrefixType type;
    memset(&type, 0, sizeof(type));
    TextRange last_word = { 0, 0 };
    int other_names = 0;
    int builtin_names = 0;
    int position = 0;
    while (position < declaration->name_start)
    {
        if (is_blank(declaration->text[position]))
        {
            position++;
            continue;
        }
        int start = position;
        int depth = 0;
        while (position < declaration->name_start && (depth > 0 || !is_blank(declaration->text[position])))
        {
            rune character = declaration->text[position];
            if (character == '(' || character == ')')
            {
                return type;
            }
            if (character == '<' || character == '[')
            {
                depth++;
            }
            else if ((character == '>' || character == ']') && depth > 0)
            {
                depth--;
            }
            position++;
        }
        TextRange word = { start, position };
        last_word = word;
        rune first = declaration->text[start];
        TextRange bare = without_pointer_signs(declaration, word);
        if (first == '<')
        {
            return type;
        }
        if (first == '[' || first == '@' || first == '"' ||
            range_is_one_of(declaration, bare, routine_keywords, COUNT_OF(routine_keywords)))
        {
            continue; /* attributes, extern's "C" and the keywords */
        }
        if (range_is_one_of(declaration, bare, modifier_words, COUNT_OF(modifier_words)))
        {
            if (type.modifier_count == MAX_PREFIX_WORDS)
            {
                return type;
            }
            type.modifiers[type.modifier_count++] = bare;
            continue;
        }
        if (type.word_count == MAX_PREFIX_WORDS)
        {
            return type;
        }
        type.words[type.word_count++] = word;
        if (bare.end == bare.start || range_is_one_of(declaration, bare, qualifier_words, COUNT_OF(qualifier_words)))
        {
            continue;
        }
        if (range_is_one_of(declaration, bare, builtin_type_words, COUNT_OF(builtin_type_words)))
        {
            builtin_names++;
        }
        else
        {
            other_names++;
        }
    }
    if (last_word.end > last_word.start &&
        range_is_one_of(declaration, last_word, type_declaring_words, COUNT_OF(type_declaring_words)))
    {
        return type;
    }
    if (other_names > 1 || (other_names == 1 && builtin_names > 0))
    {
        return type;
    }
    if (other_names == 0 && builtin_names == 0)
    {
        type.word_count = 0; /* only "*": a JavaScript generator's, not a type */
    }
    type.is_auto = type.word_count == 1 && range_is(declaration, type.words[0], "auto");
    type.is_understood = true;
    return type;
}

/*
 * Where the parameter list after the name ends (after its ")"); the declaration's end if it goes on in the next line, which
 * `*is_unfinished` then says. -1: there is none.
 */
static int parameters_end(const RoutineDeclaration *declaration, bool *is_unfinished)
{
    int position = declaration->name_end;
    while (position < declaration->length && is_blank(declaration->text[position]))
    {
        position++;
    }
    if (position < declaration->length && declaration->text[position] == '<')
    {
        int depth = 0;
        do
        {
            if (declaration->text[position] == '<')
            {
                depth++;
            }
            else if (declaration->text[position] == '>')
            {
                depth--;
            }
            position++;
        }
        while (depth > 0 && position < declaration->length);
        while (position < declaration->length && is_blank(declaration->text[position]))
        {
            position++;
        }
    }
    if (position >= declaration->length || declaration->text[position] != '(')
    {
        return -1;
    }
    int depth = 0;
    bool in_string = false;
    *is_unfinished = false;
    for (; position < declaration->length; position++)
    {
        rune character = declaration->text[position];
        if (in_string)
        {
            if (character == '\\')
            {
                position++;
            }
            else if (character == '"')
            {
                in_string = false;
            }
        }
        else if (character == '"')
        {
            in_string = true;
        }
        else if (character == '(')
        {
            depth++;
        }
        else if (character == ')' && --depth == 0)
        {
            return position + 1;
        }
    }
    *is_unfinished = true;
    return declaration->length;
}

static void append(RoutineSignature *self, const RoutineDeclaration *declaration, TextRange range)
{
    for (int i = range.start; i < range.end; i++)
    {
        runelist_add(&self->text, declaration->text[i]);
        intlist_add(&self->colors, declaration->colors[i]);
    }
}

/* Adds " → " before the type returned: an arrow of Blite's own, not the "->" of C++, Rust or Python (Mikael's choice). */
static void append_arrow(RoutineSignature *self)
{
    runelist_add(&self->text, ' ');
    runelist_add(&self->text, 0x2192);
    runelist_add(&self->text, ' ');
    intlist_add_repeat(&self->colors, 0, 3);
}

/* Adds ASCII `text`, in the list's own color. */
static void append_plain(RoutineSignature *self, const char *text)
{
    for (const char *c = text; *c != '\0'; c++)
    {
        runelist_add(&self->text, (unsigned char)*c);
        intlist_add(&self->colors, 0);
    }
}

void routine_signature_init(RoutineSignature *self)
{
    runelist_init(&self->text);
    intlist_init(&self->colors);
    self->name_start = 0;
    self->name_length = 0;
    self->tags_start = -1;
}

void routine_signature_free(RoutineSignature *self)
{
    runelist_free(&self->text);
    intlist_free(&self->colors);
}

bool routine_signature_arrange(RoutineSignature *self, const RoutineDeclaration *declaration, RoutineSignatureStyle style)
{
    runelist_clear(&self->text);
    intlist_clear(&self->colors);
    self->name_start = 0;
    self->name_length = 0;
    self->tags_start = -1;
    if (declaration->name_start < 0 || declaration->name_end <= declaration->name_start ||
        declaration->name_end > declaration->length)
    {
        return false;
    }
    TextRange name = { declaration->name_start, declaration->name_end };
    if (range_is_one_of(declaration, name, builtin_type_words, COUNT_OF(builtin_type_words)) ||
        range_is_one_of(declaration, name, qualifier_words, COUNT_OF(qualifier_words)))
    {
        return false; /* "void (*handler(int))(int)": the name is further on */
    }
    bool is_unfinished = false;
    int end_of_parameters = parameters_end(declaration, &is_unfinished);
    if (end_of_parameters < 0)
    {
        return false;
    }
    PrefixType prefix = prefix_type_of(declaration);
    if (!prefix.is_understood)
    {
        return false;
    }
    TextRange after = trimmed(declaration, end_of_parameters, declaration->length);
    after = trimmed(declaration, after.start, comment_start(declaration, after));
    after = trimmed(declaration, after.start, body_start(declaration, after));
    bool is_prototype = after.end > after.start && declaration->text[after.end - 1] == ';';
    if (is_prototype)
    {
        after = trimmed(declaration, after.start, after.end - 1); /* "proto" says it, at the end */
    }
    /* What follows the parameters: a type behind ":" or "->", and anything else, which stays after the parameters. */
    TextRange result = { 0, 0 };
    TextRange rest = after;
    if (style == ROUTINE_SIGNATURE_GO)
    {
        result = after;
        rest.end = rest.start;
    }
    else if (range_starts_with(declaration, after, "->"))
    {
        result = trimmed(declaration, after.start + 2, after.end);
        if (result.end > result.start && declaration->text[result.end - 1] == ':')
        {
            result = trimmed(declaration, result.start, result.end - 1); /* Python's "-> int:" */
        }
        rest.end = rest.start;
    }
    else if (range_starts_with(declaration, after, ":") && !range_starts_with(declaration, after, "::"))
    {
        TextRange type = trimmed(declaration, after.start + 1, after.end);
        if (!range_contains(declaration, type, '('))
        {
            result = type; /* PHP's and TypeScript's "): int"; nothing at all for Python's "):" */
            rest.end = rest.start;
        }
        /* else a constructor's initializers (C++'s ": x(1)", C#'s ": base(x)") stay as they are */
    }
    bool has_result_after = result.end > result.start;
    if (has_result_after && prefix.word_count > 0 && !prefix.is_auto)
    {
        return false;
    }
    append(self, declaration, name);
    TextRange parameters = trimmed(declaration, declaration->name_end, end_of_parameters);
    parameters.start = declaration->name_end;
    append(self, declaration, parameters);
    if (is_unfinished)
    {
        if (self->text.data[self->text.length - 1] != '(')
        {
            append_plain(self, " ");
        }
        runelist_add(&self->text, 0x2026); /* "…)": the parameters go on in the next lines */
        intlist_add(&self->colors, 0);
        append_plain(self, ")");
    }
    if (rest.end > rest.start)
    {
        append_plain(self, " ");
        append(self, declaration, rest);
    }
    if (has_result_after)
    {
        append_arrow(self);
        append(self, declaration, result);
    }
    else if (prefix.word_count > 0)
    {
        append_arrow(self);
        for (int i = 0; i < prefix.word_count; i++)
        {
            if (i > 0)
            {
                append_plain(self, " ");
            }
            append(self, declaration, prefix.words[i]);
        }
    }
    if (prefix.modifier_count > 0 || is_prototype)
    {
        self->tags_start = self->text.length + 1;
        append_plain(self, " [");
        for (int i = 0; i < prefix.modifier_count; i++)
        {
            if (i > 0)
            {
                append_plain(self, ", ");
            }
            append(self, declaration, prefix.modifiers[i]);
        }
        append_plain(self, is_prototype ? (prefix.modifier_count > 0 ? ", proto]" : "proto]") : "]");
    }
    self->name_length = declaration->name_end - declaration->name_start;
    return true;
}
