#ifndef BLITE_ROUTINE_SIGNATURE_H
#define BLITE_ROUTINE_SIGNATURE_H

#include <stdbool.h>

#include "foundation/int_list.h"
#include "foundation/rune.h"
#include "foundation/rune_list.h"

/* Where a language writes the type a routine returns. */
typedef enum RoutineSignatureStyle
{
    ROUTINE_SIGNATURE_C_LIKE, /* before the name (C, C++, C#, Java), or after the parameters behind ":" or "->" (PHP, Python) */
    ROUTINE_SIGNATURE_GO,     /* after the parameters, with nothing between: "func Name(x int) error" */
} RoutineSignatureStyle;

/* A routine's declaration line as found: its characters, their syntax colors, and where its name is in it. */
typedef struct RoutineDeclaration
{
    const rune *text;
    const unsigned char *colors; /* one for each character of text */
    int length;
    int name_start;
    int name_end;
} RoutineDeclaration;

/* A declaration laid out for the routine list: "name(parameters) -> type". */
typedef struct RoutineSignature
{
    RuneList text;
    IntList colors;  /* the syntax color of each character of text; 0 for what was added (" -> ") */
    int name_start;  /* where the name is in text */
    int name_length;
    int tags_start;  /* where the brackets with the modifiers start in text ("[static, proto]"); -1 if there are none */
} RoutineSignature;

void routine_signature_init(RoutineSignature *self);
void routine_signature_free(RoutineSignature *self);
/*
 * Lays out `declaration` with the name first, then the parameters and what follows them (`const`, `throws ...`), then " -> " and
 * the type it returns, from before the name or from behind the parameters' ":" or "->", and last the modifiers (`static`,
 * `public`, `async`, ...) in brackets, in their order, with "proto" for a prototype's ";" (Mikael's choice: the names are found
 * without reading the whole line): "static int helper(int value);" becomes "helper(int value) -> int [static, proto]". Keywords
 * that only say that this is a routine (`function`, `def`, `fn`, ...), attributes and a comment after the parameters are left
 * out. Returns false, and leaves `self` empty, when the declaration can't be split cleanly, so that it is shown as it is: no
 * parameter list after the name (classes, headings), a class or struct being declared, or a macro or a function pointer before
 * the name.
 */
bool routine_signature_arrange(RoutineSignature *self, const RoutineDeclaration *declaration, RoutineSignatureStyle style);

#endif
