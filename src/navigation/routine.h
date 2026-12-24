#ifndef BLITE_ROUTINE_H
#define BLITE_ROUTINE_H

/* A routine (function, method, class, heading...) found in a document. */
typedef struct Routine
{
    int line;
    int index;               /* the character index of the name in its line */
    char *name;              /* as the declaration shows it (tabs expanded): what the list's filter searches */
    /*
     * The declaration as shown in the list: "name(parameters) → type" where it can be laid out so (routine_signature.h), else the
     * line itself, with its indentation and a "{" at its end removed, and tabs expanded.
     */
    char *declaration;
    unsigned char *declaration_colors; /* syntax color of each character of the declaration (0 = normal) */
    int color_count;
    int name_start;          /* where the name is in the declaration, in characters: drawn brighter, and searched by the filter */
    int name_length;
    int tags_start;          /* where the brackets with the modifiers start in the declaration, drawn quieter; -1: none */
} Routine;

void routine_free(Routine *self);

#endif
