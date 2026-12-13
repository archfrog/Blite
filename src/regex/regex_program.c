#include "regex_program.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"

/* Repeats are compiled by copying their body; this limits the size of the result. */
#define MAX_INSTRUCTIONS 200000

static int emit(RegexProgram *program, Opcode op, int a, int b)
{
    if (program->length >= program->capacity)
    {
        program->capacity = mem_grow(program->capacity, program->length + 1);
        program->code = mem_realloc(program->code, sizeof(Instruction) * (size_t)program->capacity);
    }
    Instruction *instruction = &program->code[program->length];
    instruction->op = op;
    instruction->a = a;
    instruction->b = b;
    instruction->flag = 0;
    instruction->set = NULL;
    return program->length++;
}

static int compile_node(RegexProgram *program, const RegexNode *node);

static int compile_repeat(RegexProgram *program, const RegexNode *node)
{
    const RegexNode *body = node->children[0];
    for (int i = 0; i < node->min; i++)
    {
        if (!compile_node(program, body))
        {
            return 0;
        }
    }
    if (node->max == REPEAT_UNLIMITED)
    {
        int reg = program->slot_count++;
        int loop = emit(program, OP_SPLIT, 0, 0);
        int body_start = emit(program, OP_MARK, reg, 0);
        if (!compile_node(program, body))
        {
            return 0;
        }
        emit(program, OP_CHECK, reg, 0);
        emit(program, OP_JUMP, loop, 0);
        int after = program->length;
        program->code[loop].a = node->lazy ? after : body_start;
        program->code[loop].b = node->lazy ? body_start : after;
        return 1;
    }
    int optional = node->max - node->min;
    int *splits = mem_alloc(sizeof(int) * (size_t)(optional > 0 ? optional : 1));
    for (int i = 0; i < optional; i++)
    {
        splits[i] = emit(program, OP_SPLIT, 0, 0);
        if (!compile_node(program, body))
        {
            free(splits);
            return 0;
        }
    }
    int after = program->length;
    for (int i = 0; i < optional; i++)
    {
        int body_start = splits[i] + 1;
        program->code[splits[i]].a = node->lazy ? after : body_start;
        program->code[splits[i]].b = node->lazy ? body_start : after;
    }
    free(splits);
    return 1;
}

static int compile_alternation(RegexProgram *program, const RegexNode *node)
{
    int *jumps = mem_alloc(sizeof(int) * (size_t)node->child_count);
    for (int i = 0; i < node->child_count; i++)
    {
        int split = -1;
        if (i < node->child_count - 1)
        {
            split = emit(program, OP_SPLIT, 0, 0);
            program->code[split].a = program->length;
        }
        if (!compile_node(program, node->children[i]))
        {
            free(jumps);
            return 0;
        }
        jumps[i] = -1;
        if (split >= 0)
        {
            jumps[i] = emit(program, OP_JUMP, 0, 0);
            program->code[split].b = program->length;
        }
    }
    for (int i = 0; i < node->child_count; i++)
    {
        if (jumps[i] >= 0)
        {
            program->code[jumps[i]].a = program->length;
        }
    }
    free(jumps);
    return 1;
}

static int compile_node(RegexProgram *program, const RegexNode *node)
{
    if (program->length > MAX_INSTRUCTIONS)
    {
        snprintf(program->error, sizeof(program->error), "pattern too large");
        return 0;
    }
    switch (node->kind)
    {
        case NODE_EMPTY:
            return 1;
        case NODE_CHAR:
        {
            int at = emit(program, OP_CHAR, node->value, 0);
            program->code[at].flag = node->ignore_case;
            return 1;
        }
        case NODE_ANY:
            emit(program, OP_ANY, 0, 0);
            return 1;
        case NODE_SET:
        {
            int at = emit(program, OP_SET, 0, 0);
            program->code[at].set = node->set;
            program->code[at].flag = node->ignore_case;
            return 1;
        }
        case NODE_CONCAT:
            for (int i = 0; i < node->child_count; i++)
            {
                if (!compile_node(program, node->children[i]))
                {
                    return 0;
                }
            }
            return 1;
        case NODE_ALTERNATION:
            return compile_alternation(program, node);
        case NODE_GROUP:
            if (node->value >= 0)
            {
                emit(program, OP_SAVE, 2 * node->value, 0);
            }
            if (!compile_node(program, node->children[0]))
            {
                return 0;
            }
            if (node->value >= 0)
            {
                emit(program, OP_SAVE, 2 * node->value + 1, 0);
            }
            return 1;
        case NODE_REPEAT:
            return compile_repeat(program, node);
        case NODE_ASSERT:
            emit(program, OP_ASSERT, node->value, 0);
            return 1;
        case NODE_LOOK:
        {
            int at = emit(program, OP_LOOK, 0, 0);
            program->code[at].a = at + 1;
            program->code[at].flag = (node->behind ? 1 : 0) | (node->negate ? 2 : 0);
            if (!compile_node(program, node->children[0]))
            {
                return 0;
            }
            emit(program, OP_MATCH, 0, 0);
            program->code[at].b = program->length;
            return 1;
        }
        case NODE_BACKREF:
        {
            int at = emit(program, OP_BACKREF, node->value, 0);
            program->code[at].flag = node->ignore_case;
            return 1;
        }
    }
    return 1;
}

int regex_program_compile(RegexProgram *program, const RegexNode *root, int group_count)
{
    memset(program, 0, sizeof(*program));
    program->slot_count = 2 * (group_count + 1);
    emit(program, OP_SAVE, 0, 0);
    if (!compile_node(program, root))
    {
        return 0;
    }
    emit(program, OP_SAVE, 1, 0);
    emit(program, OP_MATCH, 0, 0);
    return 1;
}

void regex_program_free(RegexProgram *program)
{
    free(program->code);
    program->code = NULL;
    program->length = 0;
    program->capacity = 0;
}
