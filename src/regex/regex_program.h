#ifndef BLITE_REGEX_PROGRAM_H
#define BLITE_REGEX_PROGRAM_H

#include <stdbool.h>

#include "char_set.h"
#include "regex_node.h"

/* The compiled form of a regex: instructions for the backtracking matcher. */

typedef enum Opcode
{
    OP_CHAR,     /* a: character, flag: ignore case */
    OP_ANY,      /* any character but \n */
    OP_SET,      /* set, flag: ignore case */
    OP_ASSERT,   /* a: RegexAssertion */
    OP_SPLIT,    /* try a, on failure b */
    OP_JUMP,     /* a */
    OP_SAVE,     /* a: slot <- position */
    OP_MARK,     /* a: register slot <- position (loop entry) */
    OP_CHECK,    /* a: register slot; fail if no progress since MARK */
    OP_BACKREF,  /* a: group, flag: ignore case */
    OP_LOOK,     /* a: sub-program start, b: continue here, flag: 1 behind, 2 negate */
    OP_MATCH,
} Opcode;

typedef struct Instruction
{
    Opcode op;
    int a;
    int b;
    int flag;
    const CharSet *set;
} Instruction;

typedef struct RegexProgram
{
    Instruction *code;
    int length;
    int capacity;
    int slot_count; /* 2 per group (including group 0), then loop registers */
    char error[64];
} RegexProgram;

/* Compiles a parsed regex with `group_count` capturing groups. Returns false on error. */
bool regex_program_compile(RegexProgram *self, const RegexNode *root, int group_count);
void regex_program_free(RegexProgram *self);

#endif
