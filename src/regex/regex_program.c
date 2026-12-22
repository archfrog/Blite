#include "regex_program.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"

/* Repeats are compiled by copying their body; this limits the size of the result. */
#define MAX_INSTRUCTIONS 200000

static int emit(RegexProgram *self, Opcode op, int a, int b)
{
    if (self->length >= self->capacity)
    {
        self->capacity = mem_grow(self->capacity, self->length + 1);
        self->code = mem_realloc(self->code, sizeof(Instruction) * (size_t)self->capacity);
    }
    Instruction *instruction = &self->code[self->length];
    instruction->op = op;
    instruction->a = a;
    instruction->b = b;
    instruction->flag = 0;
    instruction->set = NULL;
    return self->length++;
}

static bool compile_node(RegexProgram *self, const RegexNode *node);

static bool compile_repeat(RegexProgram *self, const RegexNode *node)
{
    const RegexNode *body = node->children[0];
    for (int i = 0; i < node->min; i++)
    {
        if (!compile_node(self, body))
        {
            return false;
        }
    }
    if (node->max == REPEAT_UNLIMITED)
    {
        int reg = self->slot_count++;
        int loop = emit(self, OP_SPLIT, 0, 0);
        int body_start = emit(self, OP_MARK, reg, 0);
        if (!compile_node(self, body))
        {
            return false;
        }
        emit(self, OP_CHECK, reg, 0);
        emit(self, OP_JUMP, loop, 0);
        int after = self->length;
        self->code[loop].a = node->lazy ? after : body_start;
        self->code[loop].b = node->lazy ? body_start : after;
        return true;
    }
    int optional = node->max - node->min;
    int *splits = mem_alloc(sizeof(int) * (size_t)(optional > 0 ? optional : 1));
    for (int i = 0; i < optional; i++)
    {
        splits[i] = emit(self, OP_SPLIT, 0, 0);
        if (!compile_node(self, body))
        {
            free(splits);
            return false;
        }
    }
    int after = self->length;
    for (int i = 0; i < optional; i++)
    {
        int body_start = splits[i] + 1;
        self->code[splits[i]].a = node->lazy ? after : body_start;
        self->code[splits[i]].b = node->lazy ? body_start : after;
    }
    free(splits);
    return true;
}

static bool compile_alternation(RegexProgram *self, const RegexNode *node)
{
    int *jumps = mem_alloc(sizeof(int) * (size_t)node->child_count);
    for (int i = 0; i < node->child_count; i++)
    {
        int split = -1;
        if (i < node->child_count - 1)
        {
            split = emit(self, OP_SPLIT, 0, 0);
            self->code[split].a = self->length;
        }
        if (!compile_node(self, node->children[i]))
        {
            free(jumps);
            return false;
        }
        jumps[i] = -1;
        if (split >= 0)
        {
            jumps[i] = emit(self, OP_JUMP, 0, 0);
            self->code[split].b = self->length;
        }
    }
    for (int i = 0; i < node->child_count; i++)
    {
        if (jumps[i] >= 0)
        {
            self->code[jumps[i]].a = self->length;
        }
    }
    free(jumps);
    return true;
}

static bool compile_node(RegexProgram *self, const RegexNode *node)
{
    if (self->length > MAX_INSTRUCTIONS)
    {
        snprintf(self->error, sizeof(self->error), "pattern too large");
        return false;
    }
    switch (node->kind)
    {
        case NODE_EMPTY:
            return true;
        case NODE_CHAR:
        {
            int at = emit(self, OP_CHAR, node->value, 0);
            self->code[at].flag = node->ignore_case;
            return true;
        }
        case NODE_ANY:
            emit(self, OP_ANY, 0, 0);
            return true;
        case NODE_SET:
        {
            int at = emit(self, OP_SET, 0, 0);
            self->code[at].set = node->set;
            self->code[at].flag = node->ignore_case;
            return true;
        }
        case NODE_CONCAT:
            for (int i = 0; i < node->child_count; i++)
            {
                if (!compile_node(self, node->children[i]))
                {
                    return false;
                }
            }
            return true;
        case NODE_ALTERNATION:
            return compile_alternation(self, node);
        case NODE_GROUP:
            if (node->value >= 0)
            {
                emit(self, OP_SAVE, 2 * node->value, 0);
            }
            if (!compile_node(self, node->children[0]))
            {
                return false;
            }
            if (node->value >= 0)
            {
                emit(self, OP_SAVE, 2 * node->value + 1, 0);
            }
            return true;
        case NODE_REPEAT:
            return compile_repeat(self, node);
        case NODE_ASSERT:
            emit(self, OP_ASSERT, node->value, 0);
            return true;
        case NODE_LOOK:
        {
            int at = emit(self, OP_LOOK, 0, 0);
            self->code[at].a = at + 1;
            self->code[at].flag = (node->behind ? 1 : 0) | (node->negate ? 2 : 0);
            if (!compile_node(self, node->children[0]))
            {
                return false;
            }
            emit(self, OP_MATCH, 0, 0);
            self->code[at].b = self->length;
            return true;
        }
        case NODE_BACKREF:
        {
            int at = emit(self, OP_BACKREF, node->value, 0);
            self->code[at].flag = node->ignore_case;
            return true;
        }
    }
    return true;
}

bool regex_program_compile(RegexProgram *self, const RegexNode *root, int group_count)
{
    memset(self, 0, sizeof(*self));
    self->slot_count = 2 * (group_count + 1);
    emit(self, OP_SAVE, 0, 0);
    if (!compile_node(self, root))
    {
        return false;
    }
    emit(self, OP_SAVE, 1, 0);
    emit(self, OP_MATCH, 0, 0);
    return true;
}

void regex_program_free(RegexProgram *self)
{
    free(self->code);
    self->code = NULL;
    self->length = 0;
    self->capacity = 0;
}
