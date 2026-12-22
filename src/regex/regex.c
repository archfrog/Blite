#include "regex.h"

#include <stdlib.h>
#include <string.h>

#include "characters/unicode.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "foundation/utf8.h"
#include "regex_parser.h"
#include "regex_program.h"

/* Roughly what .NET's 250 ms match timeout allows, but deterministic. */
#define STEP_LIMIT 4000000L

struct Regex
{
    RegexNode *root;
    RegexProgram program;
    int group_count;
    StringList names;
    int options;
    int anchored_at_start;  /* begins with \G */
    rune first_character;   /* a literal every match starts with, or -1 */
};

typedef struct BacktrackEntry
{
    bool is_restore;
    int a; /* branch: pc; restore: slot */
    int b; /* branch: position; restore: old value */
} BacktrackEntry;

typedef struct Machine
{
    const Regex *regex;
    const rune *text;
    int begin;
    int end;
    int search_start;
    int *slots;
    BacktrackEntry *stack;
    int stack_length;
    int stack_capacity;
    long steps;
    bool timed_out;
} Machine;

static rune analyze_first(const Regex *self, int *anchored)
{
    const RegexProgram *program = &self->program;
    *anchored = 0;
    int pc = 1; /* after SAVE 0 */
    while (pc < program->length && program->code[pc].op == OP_SAVE)
    {
        pc++;
    }
    if (pc >= program->length)
    {
        return -1;
    }
    const Instruction *instruction = &program->code[pc];
    if (instruction->op == OP_ASSERT && instruction->a == ASSERT_SEARCH_START)
    {
        *anchored = 1;
    }
    if (instruction->op == OP_CHAR && !instruction->flag)
    {
        return instruction->a;
    }
    return -1;
}

Regex *regex_compile(const char *pattern, int options, const char **error)
{
    int length;
    rune *code_points = utf8_code_points(pattern, &length);
    RegexParseResult parsed;
    regex_parse(code_points, length, (options & REGEX_IGNORE_CASE) != 0, &parsed);
    free(code_points);
    if (parsed.root == NULL)
    {
        if (error != NULL)
        {
            *error = "invalid pattern";
        }
        strlist_free(&parsed.names);
        return NULL;
    }
    Regex *self = mem_zalloc(sizeof(Regex));
    self->root = parsed.root;
    self->group_count = parsed.group_count;
    self->names = parsed.names;
    self->options = options;
    if (!regex_program_compile(&self->program, self->root, self->group_count))
    {
        if (error != NULL)
        {
            *error = "pattern too large";
        }
        regex_free(self);
        return NULL;
    }
    self->first_character = analyze_first(self, &self->anchored_at_start);
    return self;
}

void regex_free(Regex *self)
{
    if (self == NULL)
    {
        return;
    }
    regex_program_free(&self->program);
    regex_node_free(self->root);
    strlist_free(&self->names);
    free(self);
}

int regex_group_count(const Regex *self)
{
    return self->group_count;
}

int regex_group_number(const Regex *self, const char *name)
{
    for (int i = 0; i < self->names.length; i++)
    {
        if (strcmp(self->names.data[i], name) == 0)
        {
            return i + 1;
        }
    }
    return -1;
}

void regex_match_init(RegexMatch *self, const Regex *regex)
{
    self->success = false;
    self->timed_out = false;
    self->group_count = regex->group_count + 1;
    self->spans = mem_alloc(sizeof(int) * 2 * (size_t)self->group_count);
    for (int i = 0; i < 2 * self->group_count; i++)
    {
        self->spans[i] = -1;
    }
}

void regex_match_free(RegexMatch *self)
{
    free(self->spans);
    self->spans = NULL;
}

int regex_match_start(const RegexMatch *self, int group)
{
    if (group < 0 || group >= self->group_count)
    {
        return -1;
    }
    return self->spans[2 * group];
}

int regex_match_end(const RegexMatch *self, int group)
{
    if (group < 0 || group >= self->group_count)
    {
        return -1;
    }
    return self->spans[2 * group + 1];
}

bool regex_match_found(const RegexMatch *self, int group)
{
    return self->success && regex_match_start(self, group) >= 0 && regex_match_end(self, group) >= 0;
}

/* ---- matching ---- */

static void push(Machine *machine, bool is_restore, int a, int b)
{
    if (machine->stack_length >= machine->stack_capacity)
    {
        machine->stack_capacity = mem_grow(machine->stack_capacity, machine->stack_length + 1);
        machine->stack = mem_realloc(machine->stack, sizeof(BacktrackEntry) * (size_t)machine->stack_capacity);
    }
    BacktrackEntry *entry = &machine->stack[machine->stack_length++];
    entry->is_restore = is_restore;
    entry->a = a;
    entry->b = b;
}

static bool same_character(rune a, rune b, bool ignore_case)
{
    if (a == b)
    {
        return true;
    }
    return ignore_case && unicode_to_lower(a) == unicode_to_lower(b);
}

static bool is_word_at(const Machine *machine, int position)
{
    return position >= machine->begin && position < machine->end && char_set_is_word(machine->text[position]);
}

static bool check_assertion(const Machine *machine, int assertion, int position)
{
    bool multiline = (machine->regex->options & REGEX_MULTILINE) != 0;
    switch (assertion)
    {
        case ASSERT_LINE_START:
            return position == machine->begin || (multiline && machine->text[position - 1] == '\n');
        case ASSERT_LINE_END:
            if (position == machine->end)
            {
                return true;
            }
            if (multiline)
            {
                return machine->text[position] == '\n';
            }
            return position == machine->end - 1 && machine->text[position] == '\n';
        case ASSERT_TEXT_START:
            return position == machine->begin;
        case ASSERT_TEXT_END:
            return position == machine->end;
        case ASSERT_TEXT_END_NEWLINE:
            return position == machine->end || (position == machine->end - 1 && machine->text[position] == '\n');
        case ASSERT_SEARCH_START:
            return position == machine->search_start;
        case ASSERT_WORD_BOUNDARY:
            return is_word_at(machine, position - 1) != is_word_at(machine, position);
        case ASSERT_NOT_WORD_BOUNDARY:
            return is_word_at(machine, position - 1) == is_word_at(machine, position);
        default:
            return false;
    }
}

static bool execute(Machine *machine, int pc, int position, int required_end);

/* Runs a look-around sub-program; keeps the captures of a successful positive one. */
static bool look_around(Machine *machine, const Instruction *instruction, int position)
{
    bool behind = (instruction->flag & 1) != 0;
    bool negate = (instruction->flag & 2) != 0;
    int slot_count = machine->regex->program.slot_count;
    int *saved = mem_intdup(machine->slots, slot_count);
    bool found = false;
    if (behind)
    {
        for (int start = position; start >= machine->begin && !found && !machine->timed_out; start--)
        {
            found = execute(machine, instruction->a, start, position);
        }
    }
    else
    {
        found = execute(machine, instruction->a, position, -1);
    }
    if (found && !negate)
    {
        for (int i = 0; i < slot_count; i++)
        {
            if (machine->slots[i] != saved[i])
            {
                push(machine, true, i, saved[i]);
            }
        }
    }
    else
    {
        memcpy(machine->slots, saved, sizeof(int) * (size_t)slot_count);
    }
    free(saved);
    if (machine->timed_out)
    {
        return false;
    }
    return negate ? !found : found;
}

static bool backreference(Machine *machine, const Instruction *instruction, int *position)
{
    int start = machine->slots[2 * instruction->a];
    int end = machine->slots[2 * instruction->a + 1];
    if (instruction->a >= machine->regex->group_count + 1 || start < 0 || end < 0)
    {
        return false;
    }
    int length = end - start;
    if (*position + length > machine->end)
    {
        return false;
    }
    for (int i = 0; i < length; i++)
    {
        if (!same_character(machine->text[start + i], machine->text[*position + i], instruction->flag))
        {
            return false;
        }
    }
    *position += length;
    return true;
}

/*
 * Runs the program from `pc` at `position` until a MATCH (which must be at
 * `required_end` unless that is -1). Backtracking state above the current
 * stack length belongs to this call and is removed when it returns.
 */
static bool execute(Machine *machine, int pc, int position, int required_end)
{
    const Instruction *code = machine->regex->program.code;
    int base = machine->stack_length;
    for (;;)
    {
        const Instruction *instruction = &code[pc];
        bool ok = true;
        if (++machine->steps > STEP_LIMIT)
        {
            machine->timed_out = true;
            machine->stack_length = base;
            return false;
        }
        switch (instruction->op)
        {
            case OP_CHAR:
                ok = position < machine->end && same_character(machine->text[position], instruction->a, instruction->flag);
                if (ok)
                {
                    position++;
                    pc++;
                }
                break;
            case OP_ANY:
                ok = position < machine->end && machine->text[position] != '\n';
                if (ok)
                {
                    position++;
                    pc++;
                }
                break;
            case OP_SET:
                ok = position < machine->end && char_set_contains(instruction->set, machine->text[position], instruction->flag);
                if (ok)
                {
                    position++;
                    pc++;
                }
                break;
            case OP_ASSERT:
                ok = check_assertion(machine, instruction->a, position);
                pc++;
                break;
            case OP_SPLIT:
                push(machine, false, instruction->b, position);
                pc = instruction->a;
                break;
            case OP_JUMP:
                pc = instruction->a;
                break;
            case OP_SAVE:
            case OP_MARK:
                push(machine, true, instruction->a, machine->slots[instruction->a]);
                machine->slots[instruction->a] = position;
                pc++;
                break;
            case OP_CHECK:
                ok = machine->slots[instruction->a] != position;
                pc++;
                break;
            case OP_BACKREF:
                ok = backreference(machine, instruction, &position);
                pc++;
                break;
            case OP_LOOK:
                ok = look_around(machine, instruction, position);
                pc = instruction->b;
                break;
            case OP_MATCH:
                if (required_end < 0 || position == required_end)
                {
                    machine->stack_length = base;
                    return true;
                }
                ok = false;
                break;
        }
        if (ok)
        {
            continue;
        }
        if (machine->timed_out)
        {
            machine->stack_length = base;
            return false;
        }
        for (;;)
        {
            if (machine->stack_length <= base)
            {
                return false;
            }
            BacktrackEntry entry = machine->stack[--machine->stack_length];
            if (entry.is_restore)
            {
                machine->slots[entry.a] = entry.b;
            }
            else
            {
                pc = entry.a;
                position = entry.b;
                break;
            }
        }
    }
}

bool regex_search(const Regex *self, const rune *text, int begin, int end, int start, RegexMatch *match)
{
    Machine machine;
    memset(&machine, 0, sizeof(machine));
    machine.regex = self;
    machine.text = text;
    machine.begin = begin;
    machine.end = end;
    machine.search_start = start;
    int slot_count = self->program.slot_count;
    machine.slots = mem_alloc(sizeof(int) * (size_t)slot_count);
    match->success = false;
    match->timed_out = false;
    int last = self->anchored_at_start ? start : end;
    for (int position = start; position <= last && position >= begin; position++)
    {
        if (self->first_character >= 0 && (position >= end || text[position] != self->first_character))
        {
            continue;
        }
        for (int i = 0; i < slot_count; i++)
        {
            machine.slots[i] = -1;
        }
        if (execute(&machine, 0, position, -1))
        {
            match->success = true;
            memcpy(match->spans, machine.slots, sizeof(int) * 2 * (size_t)match->group_count);
            break;
        }
        if (machine.timed_out)
        {
            match->timed_out = true;
            break;
        }
    }
    free(machine.slots);
    free(machine.stack);
    return match->success;
}

bool regex_match(const Regex *self, const rune *text, int length, int start, RegexMatch *match)
{
    return regex_search(self, text, 0, length, start, match);
}

void regex_escape(const char *text, StringBuilder *output)
{
    for (const char *p = text; *p != '\0'; p++)
    {
        switch (*p)
        {
            case '\t':
                sb_append(output, "\\t");
                break;
            case '\n':
                sb_append(output, "\\n");
                break;
            case '\r':
                sb_append(output, "\\r");
                break;
            case '\f':
                sb_append(output, "\\f");
                break;
            case '\\':
            case '*':
            case '+':
            case '?':
            case '|':
            case '{':
            case '[':
            case '(':
            case ')':
            case '^':
            case '$':
            case '.':
            case '#':
            case ' ':
                sb_append_char(output, '\\');
                sb_append_char(output, *p);
                break;
            default:
                sb_append_char(output, *p);
                break;
        }
    }
}
