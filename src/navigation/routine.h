#ifndef BLITE_ROUTINE_H
#define BLITE_ROUTINE_H

/* A routine (function, method, class, heading...) found in a document. */
typedef struct Routine
{
    int line;
    int index;               /* the character index of the name in its line */
    char *name;
    char *declaration;       /* the line as shown in the list (indentation removed, tabs expanded, "{" removed) */
    unsigned char *declaration_colors; /* syntax color of each character of the declaration (0 = normal) */
    int color_count;
} Routine;

void routine_free(Routine *routine);

#endif
